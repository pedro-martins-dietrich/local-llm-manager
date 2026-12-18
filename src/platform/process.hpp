#pragma once
#include <string>
#include <vector>
#include <memory>
namespace llm
{
	class Process
	{
		struct Impl;
		std::unique_ptr<Impl> impl;
		public:
		Process();
		~Process();
		void start(const std::string& exe,const std::vector<std::string>& args);
		void stop();
		bool running();
		std::string drain();
	}
	;
}

