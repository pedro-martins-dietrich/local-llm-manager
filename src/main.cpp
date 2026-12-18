#include <exception>
#include <iostream>

#ifdef _WIN32
	#include <windows.h>
#endif

#include "ui/window.hpp"

static int runApplication()
{
	try
	{
		return llm::run();
	}
	catch(const std::exception& e)
	{
		#ifdef _WIN32
			MessageBoxA(nullptr, e.what(), "Local LLM Manager - Error", MB_OK | MB_ICONERROR);
		#else
			std::cerr << e.what() << '\n';
		#endif

		return 1;
	}
}

#ifdef _WIN32
	int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
	{
		return runApplication();
	}
#else
	int main()
	{
		return runApplication();
	}
#endif
