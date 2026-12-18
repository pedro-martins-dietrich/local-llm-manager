#pragma once
#include "config/config.hpp"
namespace llm
{
	void apply_theme();
	bool parameter(const char* label, std::string& value, const char* help, bool multiline = false, bool password = false);
	bool path_parameter(const char* label, std::string& value, const char* help,
		bool folder, std::string& error, bool gguf = false);
	void checkbox_parameter(const char* label, std::string& value, const char* help);
	void parameter_group(Fields& fields, int group, std::string& error);
}

