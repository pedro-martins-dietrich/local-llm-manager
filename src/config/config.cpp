#include "config.hpp"

#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <stdexcept>

#ifdef _WIN32
	#include <shlobj.h>
	#include <windows.h>
#endif

namespace llm
{
	Fields defaults()
	{
		return
		{
			{"context", "24576"},
			{"layers", "99"},
			{"parallel", "1"},
			{"port", "8080"},
			{"host", "127.0.0.1"},
			{"flash", "auto"},
			{"cache_k", "f16"},
			{"cache_v", "f16"},
			{"jinja", "true"},
			{"threads", "0"},
			{"batch", "2048"},
			{"ubatch", "512"},
			{"alias", ""},
			{"api_key", ""},
			{"device", ""},
			{"extra", ""},
			{"ple", ""},
			{"effort", ""},
			{"budget", ""},
			{"temp", ""},
			{"top_p", ""},
			{"top_k", ""},
			{"min_p", ""},
			{"seed", ""},
			{"cpu_moe", ""},
			{"spec_type", ""},
			{"draft_max", ""}
		};
	}

	Config::Config()
	{
		#ifdef _WIN32
			PWSTR p = nullptr;
			if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p)))
				throw std::runtime_error("Cannot locate LocalAppData");
			directory = std::filesystem::path(p);
			CoTaskMemFree(p);
		#else
			const char* home = std::getenv("HOME");
			if(!home)
				throw std::runtime_error("HOME is unset");
			#ifdef __APPLE__
				directory = std::filesystem::path(home) / "Library/Application Support";
			#else
				const char* xdg = std::getenv("XDG_CONFIG_HOME");
				directory = (xdg && std::filesystem::path(xdg).is_absolute())
					? std::filesystem::path(xdg)
					: std::filesystem::path(home) / ".config";
			#endif
		#endif
		directory /= "LocalLLMManager";
		preferences =
		{
			{"width", "1280"}, {"height", "800"},
			{"x", "100"}, {"y", "100"},
			{"folder", ""},
			{"executable", ""},
			{"model", ""},
			{"profile", "Default"}
		};
		profiles["Default"] = defaults();
	}

	void Config::load()
	{
		std::ifstream in(directory / "settings.cfg");
		std::string kind, name, key, value;
		while(in >> std::quoted(kind) >> std::quoted(name) >> std::quoted(key) >> std::quoted(value))
		{

			if(kind == "pref")
				preferences[key] = value;
			else if(kind == "profile")
				profiles[name][key] = value;
			else if(kind == "model")
				models[name][key] = value;
		}
	}

	void Config::save() const
	{
		std::filesystem::create_directories(directory);
		std::filesystem::path temp = directory / "settings.tmp", dest = directory / "settings.cfg";
		std::ofstream out(temp, std::ios::trunc);

		auto write = [&](const std::string& kind, const std::string& name, const Fields& fields)
		{
			for(auto& [k, v]: fields)
			{
				out << std::quoted(kind) << ' '
					<< std::quoted(name) << ' '
					<< std::quoted(k) << ' '
					<< std::quoted(v) << '\n';
			}
		};

		write("pref", "", preferences);
		for(auto& [n, f]: profiles)
			write("profile", n, f);
		for(auto& [n, f]: models)
			write("model", n, f);

		out.close();
		if(!out)
			throw std::runtime_error("Cannot save settings");

		#ifdef _WIN32
			if(!MoveFileExW(temp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
				throw std::runtime_error("Cannot replace settings");
		#else
			std::filesystem::rename(temp, dest);
		#endif
	}
}
