#include "window.hpp"

#include <array>
#include <algorithm>
#include <cstring>
#include <future>
#include <regex>
#include <chrono>
#include <charconv>
#include <stdexcept>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>

#include "controls.hpp"
#include "config/config.hpp"
#include "model/gguf.hpp"
#include "server/command.hpp"
#include "services/service_monitor.hpp"
#include "platform/process.hpp"
#include "platform/system.hpp"
#include "platform/window_style.hpp"
#include "platform/tray/tray.hpp"
#include "ui/services_panel.hpp"

namespace fs = std::filesystem;

namespace llm
{
	static fs::path pathFromUtf8(const std::string& value)
	{
		return fs::path(std::u8string(value.begin(), value.end()));
	}

	static std::string utf8(const fs::path& p)
	{
		std::u8string s = p.u8string();
		return {s.begin(), s.end()};
	}

	static void restore_fields(Config& config, Fields& fields)
	{
		fields = defaults();
		Fields& p = config.preferences;

		if(config.profiles.contains(p["profile"]))
			for(const auto& [key, value]: config.profiles[p["profile"]])
				fields[key] = value;

		if(config.models.contains(p["model"]))
			for(const auto& [key, value]: config.models[p["model"]])
				if(key != "profile")
					fields[key] = value;
	}

	static void refresh_models(std::future<std::vector<std::string>>& scanning, Fields& p)
	{
		if(!scanning.valid())
			scanning = std::async(std::launch::async, scan, pathFromUtf8(p["folder"]));
	}

	static void inspect_model(std::future<Model>& reading, Fields& p)
	{
		if(!reading.valid() && !p["model"].empty())
			reading = std::async(std::launch::async, inspect, pathFromUtf8(p["folder"])/pathFromUtf8(p["model"]));
	}

	static std::string executable(Fields& p)
	{
		if(p["executable"].empty()) return {};

		std::error_code ec;
		fs::path path = pathFromUtf8(p["executable"]);
		if(fs::is_directory(path, ec))
		{
			#ifdef _WIN32
				path /= "llama-server.exe";
			#else
				path /= "llama-server";
			#endif
		}
		return utf8(fs::absolute(path, ec));
	}

	static std::vector<std::string> launch_arguments(Fields& p, Fields& f, std::string& error)
	{
		std::error_code ec;
		fs::path model = fs::absolute(pathFromUtf8(p["folder"])/pathFromUtf8(p["model"]), ec);
		if(ec || p["model"].empty() || !fs::is_regular_file(model, ec))
		{
			error = "Select a GGUF model";
			return {};
		}
		if(!f["ple"].empty() && !fs::is_regular_file(pathFromUtf8(f["ple"]), ec))
		{
			error = "PLE file does not exist";
			return {};
		}
		return arguments(f, utf8(model), error);
	}

	static void save_session(Config& config, const Fields& fields, std::string& error)
	{
		config.models["@session"] = fields;
		try
		{
			config.save();
		}
		catch(const std::exception& e)
		{
			error = e.what();
		}
	}

	static bool start_server(Process& process, Fields& p, Fields& f, std::string& error)
	{
		std::error_code ec;
		std::string exe = executable(p);
		if(exe.empty() || !fs::is_regular_file(pathFromUtf8(exe), ec))
		{
			error = "Select a server executable";
			return false;
		}
		std::vector<std::string> args = launch_arguments(p, f, error);
		if(!error.empty()) return false;

		try
		{
			process.start(exe, args);
		}
		catch(const std::exception& e)
		{
			error = e.what();
			return false;
		}
		return true;
	}
}

int llm::run()
{
	Config config;
	config.load();

	ServiceMonitor serviceMonitor{config.preferences};
	ServicesPanel servicesPanel{};

	fs::create_directories(config.directory);
	Fields& p = config.preferences;
	Fields f = defaults();
	restore_fields(config, f);

	if(config.models.contains("@session"))
		for(auto& [k,v]: config.models["@session"])
			f[k]=v;

	if(!glfwInit())
		throw std::runtime_error("GLFW initialization failed");

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);

	#ifdef _WIN32
		glfwWindowHint(GLFW_WIN32_KEYBOARD_MENU, GLFW_TRUE);
	#endif
	#ifdef __APPLE__
		glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);
	#endif

	GLFWwindow* w = glfwCreateWindow(std::max(800,std::stoi(p["width"])),std::max(500,std::stoi(p["height"])),"Local LLM Manager",nullptr,nullptr);
	if(!w)
	{
		glfwTerminate();
		throw std::runtime_error("Window creation failed");
	}

	applyWindowStyle(w);
	glfwSetWindowSizeLimits(w, 800, 720, GLFW_DONT_CARE, GLFW_DONT_CARE);
	glfwSetWindowPos(w,std::stoi(p["x"]),std::stoi(p["y"]));
	glfwMakeContextCurrent(w);
	glfwSwapInterval(1);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	std::string ini = utf8(config.directory/"imgui.ini");
	ImGui::GetIO().IniFilename=ini.c_str();
	apply_theme();
	ImGui_ImplGlfw_InitForOpenGL(w,true);
	ImGui_ImplOpenGL3_Init("#version 330");

	Process process;
	Process probe;

	std::string console;
	std::string devices;
	std::string error;
	std::string profileName;
	std::string promptSpeed="--";
	std::string genSpeed = "--";
	std::string pending;
	std::vector<std::string> models;
	Model meta;
	Hardware hw = hardware();

	std::future<std::vector<std::string>> scanning;
	std::future<Model> reading;

	refresh_models(scanning, p);
	inspect_model(reading, p);

	auto last = std::chrono::steady_clock::now();
	bool dirty = false;
	bool ready = false;
	bool launched = false;

	std::regex speed(R"(([0-9]+(?:\.[0-9]+)?)\s+tokens per second)");

	tray::initialize(w);

	while(!glfwWindowShouldClose(w))
	{
		glfwWaitEventsTimeout(0.05);
		serviceMonitor.tick();

		tray::update();

		auto now = std::chrono::steady_clock::now();
		if(now-last>std::chrono::seconds(2))
		{
			hw = hardware();
			save_session(config, f, error);
			dirty = false;
			last = now;
		}

		if(scanning.valid() && scanning.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
			models = scanning.get();
		if(reading.valid() && reading.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
			meta = reading.get();
		std::string chunk = process.drain();
		console += chunk;
		if
		(
			console.find("listening on") != std::string::npos
			|| console.find("server is listening") != std::string::npos
			|| console.find("server is ready") != std::string::npos
			|| console.find("all slots are idle") != std::string::npos
		) ready = true;

		pending += chunk;
		if(console.size() > 500000)
			console.erase(0, console.size() - 400000);
		size_t end;
		while((end = pending.find('\n')) != std::string::npos)
		{
			std::basic_string<char> line = pending.substr(0, end);
			pending.erase(0, end + 1);
			std::smatch match;
			if(std::regex_search(line,match,speed))
			{
				if(line.find("prompt eval") != std::string::npos)
					promptSpeed=match[1];
				else if(line.find("eval time") != std::string::npos)
					genSpeed=match[1];
			}
		}

		if(pending.size() > 65536)
			pending.clear();
		devices += probe.drain();
		if(devices.size() > 100000)
			devices.erase(0, devices.size() - 100000);

		if(tray::hidden()) continue;

		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();

		ImGui::NewFrame();
		ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(vp->Pos);
		ImGui::SetNextWindowSize(vp->Size);
		ImGui::Begin("Manager", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

		const float trayRight = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
		const float trayWidth = ImGui::CalcTextSize("Minimize to tray").x + 2.0f * ImGui::GetStyle().FramePadding.x;

		ImGui::AlignTextToFramePadding();
		ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.75f, 1.0f), "LOCAL LLM MANAGER");
		if(trayRight - trayWidth >= ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + ImGui::GetStyle().ItemSpacing.x)
			ImGui::SameLine(trayRight - trayWidth);

		if(ImGui::Button("Minimize to tray", ImVec2(trayWidth, 0.0f)))
			tray::requestHide();

		if(tray::error())
			ImGui::TextWrapped("%s", tray::error());

		const bool running = process.running();
		const char* status = running
			? (ready ? "SERVER READY" : "STARTING / LOADING")
			: (launched ? "SERVER EXITED" : "SERVER STOPPED");
		ImVec4 statusColor = running
			? (ready ? ImVec4(0.25f, 0.9f, 0.55f, 1.0f) : ImVec4(1.0f, 0.75f, 0.25f, 1.0f))
			: (launched ? ImVec4(1.0f, 0.4f, 0.35f, 1.0f) : ImVec4(0.65f, 0.7f, 0.75f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.15f, 0.20f, 1.0f));
		ImGui::BeginChild("ServerStatus", ImVec2(0, 45), ImGuiChildFlags_Borders);
		ImGui::TextColored(statusColor, "%s", status);
		ImGui::EndChild();

		servicesPanel.draw(serviceMonitor);

		ImGui::PopStyleColor();
		ImGui::Separator();

		const float sidebarWidth = 280.0f;
		const float spacing = ImGui::GetStyle().ItemSpacing.y;
		const float hardwareHeight =
			7.0f * ImGui::GetTextLineHeightWithSpacing() + 2.0f * ImGui::GetStyle().WindowPadding.y
			+ ImGui::GetFrameHeight() + ImGui::GetFrameHeightWithSpacing();
		const float upper = std::max(hardwareHeight + spacing + 145.0f, ImGui::GetContentRegionAvail().y * 0.65f);
		const float modelsHeight = upper - hardwareHeight - spacing;

		ImGui::BeginGroup();
		ImGui::BeginChild("Models", ImVec2(sidebarWidth, modelsHeight), ImGuiChildFlags_Borders);
		
		dirty |= path_parameter("Models folder", p["folder"], "Directory recursively scanned for GGUF files.", true, error);
		if(ImGui::Button("Scan directory"))
		{
			refresh_models(scanning, p);
			inspect_model(reading, p);
		}

		ImGui::Separator();

		ImGui::BeginChild("list", ImVec2(0.0f, 0.0f), 0);
		for(std::string& m: models)
		{
			if(ImGui::Selectable(m.c_str(), p["model"] == m))
			{
				p["model"] = m;
				if(config.models[m].contains("profile"))
					p["profile"] = config.models[m]["profile"];

				restore_fields(config, f);
				if(reading.valid())
					static_cast<void>(reading.get());

				inspect_model(reading, p);
				dirty=true;
			}
		}
		ImGui::EndChild();
		ImGui::EndChild();

		ImGui::BeginChild("Hardware", ImVec2(sidebarWidth, hardwareHeight), ImGuiChildFlags_Borders);
		ImGui::TextUnformatted("Hardware usage");

		ImGui::Separator();

		if(hw.ram > 0.0 && hw.available >= 0.0)
		{
			const double usedRam = std::clamp(hw.ram - hw.available, 0.0, hw.ram);
			const float ramUsage = static_cast<float>(usedRam / hw.ram);
			ImGui::Text("RAM: %.1f / %.1f GiB", usedRam, hw.ram);
			ImGui::ProgressBar(ramUsage, ImVec2(-1.0f, 0.0f));
		}
		else
		{
			ImGui::TextDisabled("Live RAM usage unavailable");
		}

		ImGui::Separator();

		ImGui::TextWrapped("GPU: %s", hw.gpu.c_str());
		if(hw.usedVram >= 0.0 && hw.vram > 0.0)
		{
			ImGui::Text("VRAM usage: %.2f / %.1f GiB", hw.usedVram, hw.vram);
			ImGui::ProgressBar(std::clamp(static_cast<float>(hw.usedVram / hw.vram), 0.0f, 1.0f), ImVec2(-1.0f, 0.0f));
		}
		else
		{
			ImGui::TextDisabled("Live GPU usage unavailable.");
		}
		ImGui::EndChild();
		ImGui::EndGroup();

		ImGui::SameLine();

		ImGui::BeginChild("Settings", ImVec2(0, upper), ImGuiChildFlags_Borders);

		bool active = process.running();
		ImGui::BeginDisabled(active);
		if(ImGui::Button("Start server") && start_server(process, p, f, error))
		{
			console.clear();
			pending.clear();
			promptSpeed = genSpeed = "--";
			ready = false;
			launched = true;
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(!active);
		if(ImGui::Button("Stop"))
		{
			process.stop();
			launched = false;
			ready = false;
		}
		ImGui::SameLine();
		if(ImGui::Button("Restart"))
		{
			process.stop();
			launched = false;
			ready = false;
			if(start_server(process, p, f, error))
			{
				console.clear();
				pending.clear();
				promptSpeed = genSpeed = "--";
				ready = false;
				launched = true;
			}
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if(ImGui::Button("Copy command"))
		{
			try
			{
				std::vector<std::string> launchArgs = launch_arguments(p, f, error);
				if(error.empty())
					ImGui::SetClipboardText(preview(executable(p), launchArgs).c_str());
			}
			catch(const std::exception& e)
			{
				error=e.what();
			}
		}
		if(!error.empty())
			ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1.0f), "%s", error.c_str());

		ImGui::Separator();

		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.85f, 0.75f, 1.0f));
		ImGui::TextWrapped("%s", p["model"].empty() ? "No model selected" : p["model"].c_str());
		ImGui::PopStyleColor();
		ImGui::Text
		(
			"%s | %.2f GiB | %llu layers | train ctx %llu",
			meta.architecture.c_str(),
			meta.bytes / 1073741824.0f,
			static_cast<uint64_t>(meta.layers),
			static_cast<uint64_t>(meta.context)
		);

		if(!meta.error.empty())
			ImGui::TextWrapped("Metadata: %s",meta.error.c_str());
		if(ImGui::BeginCombo("Profile", p["profile"].c_str()))
		{
			for(auto& [name, fields]: config.profiles)
			{
				if(ImGui::Selectable(name.c_str(), name == p["profile"]))
				{
					p["profile"] = name;
					f = defaults();
					for(auto& [k,v]: fields)
						f[k] = v;
					dirty=true;
				}
			}
			ImGui::EndCombo();
		}

		const float saveButtonWidth =
			ImGui::CalcTextSize("Save named profile").x + 2.0f * ImGui::GetStyle().FramePadding.x;
		if(ImGui::BeginTable("ProfileSave", 2, ImGuiTableFlags_NoPadOuterX))
		{
			ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupColumn("Save", ImGuiTableColumnFlags_WidthFixed, saveButtonWidth);

			ImGui::TableNextColumn();
			parameter
			(
				"New profile name", profileName,
				"Name for a reusable configuration. Leave it blank to update selected profile."
			);

			ImGui::TableNextColumn();
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ImGui::GetTextLineHeightWithSpacing());
			if(ImGui::Button("Save named profile"))
			{
				std::string name = profileName.empty() ? p["profile"] : profileName;

				config.profiles[name] = f;
				p["profile"] = name;

				save_session(config, f, error);
			}
			ImGui::EndTable();
		}

		if(ImGui::Button("Save model settings") && !p["model"].empty())
		{
			config.models[p["model"]] = f;
			config.models[p["model"]]["profile"] = p["profile"];
			save_session(config, f, error);
		}
		ImGui::SameLine();
		if(ImGui::Button("Reset fields"))
			f = defaults();

		ImGui::Separator();

		if(ImGui::BeginTabBar("tabs"))
		{
			if(ImGui::BeginTabItem("General"))
			{
				path_parameter("Server executable / folder", p["executable"], "Select executable or type installation directory.", false, error);
				if(ImGui::Button("Select installation folder"))
					ImGui::OpenPopup("Installation folder");
				if(ImGui::BeginPopup("Installation folder"))
				{
					if(path_parameter("Installation directory", p["executable"], "Directory containing llama-server.", true, error)) ImGui::CloseCurrentPopup();
					ImGui::EndPopup();
				}
				parameter_group(f, 0, error);
				ImGui::TextWrapped("API keys are saved in plain text. Copied commands include the key.");
				checkbox_parameter("Jinja", f["jinja"], "Enable chat templates and tool calling. Common: enabled.");
				ImGui::EndTabItem();
			}

			if(ImGui::BeginTabItem("Memory"))
			{
				parameter_group(f, 1, error);
				int layers = 0;
				int context = 0;
				const std::string& l = f["layers"];
				const std::string& c = f["context"];
				std::from_chars_result lr = std::from_chars(l.data(), l.data() + l.size(), layers);
				std::from_chars_result cr = std::from_chars(c.data(), c.data() + c.size(), context);
				if(lr.ec == std::errc{} && cr.ec == std::errc{} && meta.layers && layers >= 0 && context > 0)
				{
					double ratio = std::min(1.0, double(layers)/meta.layers);
					double dim = meta.heads ? double(meta.embedding)/meta.heads : 0;
					double kv = double(meta.layers)*context*meta.kvHeads*((meta.keyLength?meta.keyLength:dim)+(meta.valueLength?meta.valueLength:dim))*2;
					ImGui::Text("Rough GPU weights + FP16 KV: %.2f GiB", (meta.bytes+kv)*ratio/1073741824.0);
				}

				ImGui::TextWrapped("Approximation excludes compute buffers, external PLE, hybrid architecture and quantized cache effects.");
				ImGui::EndTabItem();
			}

			if(ImGui::BeginTabItem("Performance"))
			{
				parameter_group(f, 2, error);
				if(ImGui::Button("List server devices"))
				{
					try
					{
						devices.clear();
						probe.start(executable(p), {"--list-devices"});
					}
					catch(const std::exception& e)
					{
						error=e.what();
					}
				}
				ImGui::TextWrapped("%s", devices.c_str());
				ImGui::EndTabItem();
			}

			if(ImGui::BeginTabItem("Sampling"))
			{
				ImGui::TextDisabled("Server defaults; clients may override them.");
				parameter_group(f, 3, error);
				ImGui::EndTabItem();
			}

			if(ImGui::BeginTabItem("Advanced"))
			{
				parameter("Additional arguments", f["extra"], "One argument per line, no shell quoting. Blank by default. Avoid duplicate structured flags.", true);
				ImGui::EndTabItem();
			}

			ImGui::EndTabBar();
		}

		ImGui::EndChild();

		ImGui::Text("Server console | Prompt: %s t/s | Generation: %s t/s", promptSpeed.c_str(), genSpeed.c_str());
		ImGui::SameLine();
		if(ImGui::Button("Clear"))
			console.clear();
		ImGui::SameLine();
		if(ImGui::Button("Copy log"))
			ImGui::SetClipboardText(console.c_str());
		ImGui::BeginChild("Console", ImVec2(0, 0), ImGuiChildFlags_Borders);
		bool bottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 5;
		ImGui::TextUnformatted(console.c_str());
		if(bottom && !chunk.empty())
			ImGui::SetScrollHereY(1);
		ImGui::EndChild();

		ImGui::End();
		ImGui::Render();

		int width;
		int height;

		glfwGetFramebufferSize(w, &width, &height);
		glViewport(0, 0, width, height);
		glClearColor(0.08f, 0.09f, 0.11f, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
		glfwSwapBuffers(w);
	}

	process.stop();
	probe.stop();

	int x;
	int y;
	int width;
	int height;

	glfwGetWindowPos(w, &x, &y);
	glfwGetWindowSize(w, &width, &height);
	p["x"] = std::to_string(x);
	p["y"] = std::to_string(y);
	p["width"] = std::to_string(width);
	p["height"] = std::to_string(height);
	save_session(config, f, error);

	tray::shutdown();

	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	glfwDestroyWindow(w);
	glfwTerminate();

	return 0;
}
