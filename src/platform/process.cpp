#include "process.hpp"

#include <stdexcept>
#include <filesystem>
#include <thread>
#include <chrono>

#ifdef _WIN32
	#include <windows.h>
#else
	#include <unistd.h>
	#include <spawn.h>
	#include <sys/wait.h>
	#include <fcntl.h>
	#include <signal.h>

	extern char** environ;
#endif

namespace llm
{
	struct Process::Impl
	{
		#ifdef _WIN32
			HANDLE child=nullptr, pipe=nullptr, job=nullptr;
		#else
			pid_t child = -1;
			int pipe = -1;
		#endif
	};

	Process::Process() : impl(std::make_unique<Impl>()) {}
	Process::~Process()
	{
		stop();
	}

#ifdef _WIN32
	static std::filesystem::path pathFromUtf8(const std::string& value)
	{
		return std::filesystem::path(std::u8string(value.begin(), value.end()));
	}

	static std::wstring wide(const std::string& s)
	{
		return pathFromUtf8(s).wstring();
	}

	static std::wstring quote(const std::wstring& s)
	{
		std::wstring r = L"\"";
		size_t sl = 0;
		for(wchar_t c: s)
		{
			if(c==L'\\')
			{
				sl++;
				continue;
			}
			if(c == L'\"')
				r.append(2 * sl + 1, L'\\');
			else
				r.append(sl, L'\\');
			sl = 0;
			r += c;
		}
		r.append(sl * 2, L'\\');
		return r + L"\"";
	}
#endif

	void Process::start(const std::string& exe, const std::vector<std::string>& args)
	{
		stop();

		#ifdef _WIN32
			SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
			HANDLE writer = nullptr;
			if(!CreatePipe(&impl->pipe, &writer, &sa, 0))
				throw std::runtime_error("CreatePipe failed");
			SetHandleInformation(impl->pipe, HANDLE_FLAG_INHERIT, 0);

			HANDLE input = CreateFileW
			(
				L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
				&sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr
			);
			if(input == INVALID_HANDLE_VALUE)
			{
				CloseHandle(writer);
				stop();
				throw std::runtime_error("Cannot open NUL device.");
			}

			STARTUPINFOW si{};
			si.cb = sizeof(si);
			si.dwFlags = STARTF_USESTDHANDLES;
			si.hStdOutput = writer;
			si.hStdError = writer;
			si.hStdInput = input;

			PROCESS_INFORMATION pi{};
			std::wstring path = wide(exe);
			std::wstring cmd = quote(path);
			for(auto& a: args)
				cmd += L" " + quote(wide(a));
			impl->job=CreateJobObjectW(nullptr, nullptr);

			JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
			info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

			if
			(
				!impl->job
				|| !SetInformationJobObject(impl->job, JobObjectExtendedLimitInformation, &info, sizeof(info))
				|| !CreateProcessW(path.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)
			)
			{
				CloseHandle(writer);
				stop();
				throw std::runtime_error("Cannot launch server");
			}

			CloseHandle(writer);
			impl->child = pi.hProcess;
			if(!AssignProcessToJobObject(impl->job, pi.hProcess))
			{
				TerminateProcess(pi.hProcess, 1);
				CloseHandle(pi.hThread);
				stop();
				throw std::runtime_error("Cannot assign process job.");
			}
			ResumeThread(pi.hThread);
			CloseHandle(pi.hThread);
			CloseHandle(input);
		#else
			int p[2];
			if(pipe(p) != 0)
				throw std::runtime_error("Pipe failed.");

			posix_spawn_file_actions_t actions;
			posix_spawn_file_actions_init(&actions);
			posix_spawn_file_actions_adddup2(&actions,p[1],STDOUT_FILENO);
			posix_spawn_file_actions_adddup2(&actions,p[1],STDERR_FILENO);
			posix_spawn_file_actions_addclose(&actions,p[0]);
			posix_spawn_file_actions_addclose(&actions,p[1]);

			std::vector<char*> av{const_cast<char*>(exe.c_str())};
			for(auto& a: args)
				av.push_back(const_cast<char*>(a.c_str()));
			av.push_back(nullptr);

			int rc = posix_spawn(&impl->child, exe.c_str(), &actions, nullptr, av.data(), environ);
			posix_spawn_file_actions_destroy(&actions);
			close(p[1]);
			if(rc)
			{
				close(p[0]);
				impl->child = -1;
				throw std::runtime_error("Cannot launch server: " + std::to_string(rc));
			}

			impl->pipe = p[0];
			fcntl(p[0], F_SETFL, fcntl(p[0], F_GETFL) | O_NONBLOCK);
		#endif
	}

	bool Process::running()
	{
		#ifdef _WIN32
			return impl->child && WaitForSingleObject(impl->child, 0) == WAIT_TIMEOUT;
		#else
			if(impl->child<0) return false;
			int status;
			auto r = waitpid(impl->child,&status,WNOHANG);
			if(r != 0)
			{
				impl->child = -1;
				return false;
			}
			return true;
		#endif
	}

	std::string Process::drain()
	{

		std::string result;
		char b[4096];
		for(int i = 0; i < 64; i++)
		{
			#ifdef _WIN32
				DWORD available = 0;
				DWORD n = 0;
				if
				(
					!impl->pipe
					|| !PeekNamedPipe(impl->pipe, nullptr, 0, nullptr, &available, nullptr)
					|| !available
					|| !ReadFile(impl->pipe, b, available < sizeof(b) ? available:sizeof(b), &n, nullptr)
					|| !n
				) break;
			#else
				if(impl->pipe<0) break;
				auto n = read(impl->pipe, b, sizeof(b));
				if(n <= 0) break;
			#endif
			result.append(b,n);
		}
		return result;
	}

	void Process::stop()
	{
		#ifdef _WIN32
			if(impl->job)
			{
				CloseHandle(impl->job);
				impl->job = nullptr;
			}
			if(impl->child)
			{
				WaitForSingleObject(impl->child, 2000);
				CloseHandle(impl->child);
				impl->child = nullptr;
			}
			if(impl->pipe)
			{
				CloseHandle(impl->pipe);
				impl->pipe = nullptr;
			}
		#else
			if(running())
			{
				kill(impl->child, SIGTERM);
				for(int i=0; i < 20 && running(); i++)
					std::this_thread::sleep_for(std::chrono::milliseconds(25));
				if(running())
				{
					kill(impl->child, SIGKILL);
					waitpid(impl->child, nullptr, 0);
					impl->child = -1;
				}
			}
			if(impl->pipe >= 0)
			{
				close(impl->pipe);
				impl->pipe = -1;
			}
		#endif
	}
}
