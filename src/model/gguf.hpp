#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <cstdint>
namespace llm
{
	struct Model
	{
		std::string path, architecture, error;
		uint64_t bytes=0, layers=0, context=0, heads=0, kvHeads=0, embedding=0, keyLength=0, valueLength=0;
	}
	;
	Model inspect(const std::filesystem::path& path);
	std::vector<std::string> scan(const std::filesystem::path& root);
}

