#include "server/command.hpp"
#include <algorithm>
#include <iterator>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
int main()
{
	auto fields = llm::defaults();
	std::string error;
	fields["ple"] = "table with spaces.gguf";
	fields["effort"] = "low";
	fields["cpu_moe"] = "2";
	fields["spec_type"] = "draft-mtp";
	fields["draft_max"] = "3";
	auto args = llm::arguments(fields, "model.gguf", error);
	assert(error.empty());
	assert(std::find(args.begin(), args.end(), "--ple") != args.end());
	assert(std::find(args.begin(), args.end(), fields["ple"]) != args.end());
	assert(std::find(args.begin(), args.end(), "--reasoning-effort") != args.end());
	assert(std::find(args.begin(), args.end(), "--n-cpu-moe") != args.end());
	assert(std::find(args.begin(), args.end(), "--spec-draft-n-max") != args.end());
	assert(std::find(args.begin(), args.end(), "--api-key") == args.end());
	fields["api_key"] = "test-key";
	args = llm::arguments(fields, "model.gguf", error);
	const auto key = std::find(args.begin(), args.end(), "--api-key");
	assert(key != args.end());
	assert(std::next(key) != args.end() && *std::next(key) == "test-key");
	fields["jinja"] = "false";
	args = llm::arguments(fields, "model.gguf", error);
	assert(std::find(args.begin(), args.end(), "--no-jinja") != args.end());
	fields["top_p"] = "1.5";
	assert(llm::arguments(fields, "model.gguf", error).empty());
	assert(!error.empty());
}
