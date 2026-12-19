#pragma once

#include <filesystem>
#include <map>
#include <string>

namespace llm
{
	using Fields = std::map<std::string, std::string>;

	struct Config
	{
		Fields preferences;
		std::map<std::string, Fields> profiles;
		std::map<std::string, Fields> models;
		std::filesystem::path directory;

		Config();
		void load();
		void save() const;
	};

	Fields defaults();
}
