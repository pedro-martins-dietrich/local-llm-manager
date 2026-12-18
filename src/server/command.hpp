#pragma once
#include "config/config.hpp"
#include <vector>
namespace llm
{
	std::vector<std::string> arguments(const Fields& fields, const std::string& model, std::string& error);
	std::string preview(const std::string& executable,const std::vector<std::string>& args);
}

