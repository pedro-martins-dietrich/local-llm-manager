#include "command.hpp"

#include <charconv>
#include <sstream>
#include <iomanip>
#include <cmath>

namespace llm
{
	struct NumericOption
	{
		const char* key;
		double minimum;
		double maximum;
		bool integer;
	};

	static bool valid_number(const std::string& text, const NumericOption& option)
	{
		if(text.empty()) return true;
		double value = 0.0;
		auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
		return error == std::errc{}
			&& end == text.data() + text.size()
			&& std::isfinite(value)
			&& value >= option.minimum
			&& value <= option.maximum
			&& (!option.integer || std::trunc(value) == value);
	}

	static void append(std::vector<std::string>& args, const Fields& fields, const char* flag, const char* key)
	{
		Fields::const_iterator it = fields.find(key);
		if(it == fields.end() || it->second.empty()) return;

		args.emplace_back(flag);
		args.push_back(it->second);
	}

	std::vector<std::string> arguments(const Fields& f, const std::string& model, std::string& error)
	{
		error.clear();
		const NumericOption options[] =
		{
			{"context", 1, 10000000, true}, {"layers", 0, 9999, true},
			{"parallel", 1, 1024, true}, {"port", 1, 65535, true},
			{"threads", 0, 4096, true}, {"batch", 1, 1000000, true},
			{"ubatch", 1, 1000000, true}, {"budget", -1, 10000000, true},
			{"temp", 0, 100, false}, {"top_p", 0, 1, false}, {"top_k", 0, 1000000, true},
			{"min_p", 0, 1, false}, {"seed", -1, 4294967295.0, true},
			{"cpu_moe", 0, 9999, true}, {"draft_max", 1, 1024, true}
		};

		for(const NumericOption& option: options)
		{
			Fields::const_iterator it = f.find(option.key);
			if(it != f.end() && !valid_number(it->second, option))
			{
				error = std::string("Invalid parameter: ") + option.key;
				return {};
			}
		}

		int batch = 0;
		int micro = 0;
		const std::string& b = f.at("batch");
		const std::string& u = f.at("ubatch");
		std::from_chars(b.data(), b.data()+b.size(), batch);
		std::from_chars(u.data(), u.data()+u.size(), micro);
	
		if(batch && micro > batch)
		{
			error = "Micro batch exceeds batch";
			return {};
		}

		std::vector<std::string> args = {"-m", model};
		const char* pairs[][2] =
		{
			{"-c","context"}, {"-ngl","layers"}, {"-np","parallel"},
			{"--port","port"}, {"--host","host"}, {"--flash-attn","flash"},
			{"--cache-type-k","cache_k"}, {"--cache-type-v","cache_v"},
			{"-b","batch"}, {"-ub","ubatch"}, {"--alias","alias"}, {"--api-key","api_key"}, {"--device","device"},
			{"--ple","ple"}, {"--reasoning-effort","effort"}, {"--reasoning-budget","budget"},
			{"--temp","temp"}, {"--top-p","top_p"}, {"--top-k","top_k"},
			{"--min-p","min_p"}, {"--seed","seed"}, {"--n-cpu-moe","cpu_moe"},
			{"--spec-type","spec_type"}, {"--spec-draft-n-max","draft_max"}
		};

		for(const auto& pair: pairs)
			append(args, f, pair[0], pair[1]);
		if(f.at("threads") != "0")
			append(args, f, "-t", "threads");
		if(f.at("jinja") == "true")
			args.emplace_back("--jinja");
		else
			args.emplace_back("--no-jinja");

		std::istringstream input(f.at("extra"));
		std::string line;
		while(std::getline(input, line))
		{
			if(!line.empty() && line.back() == '\r')
				line.pop_back();
			if(!line.empty())
				args.push_back(line);
		}

		return args;
	}

	std::string preview(const std::string& exe, const std::vector<std::string>& args)
	{
		std::ostringstream out;
		out << std::quoted(exe);
		for(const auto& arg : args) out << ' ' << std::quoted(arg);
		return out.str();
	}
}
