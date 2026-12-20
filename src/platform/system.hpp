#pragma once

#include <string>

namespace llm
{
	struct Hardware
	{
		double ram = 0.0;
		double available = -1.0;
		double vram = 0.0;
		double usedVram = -1.0;
		std::string gpu = "Unknown";
		bool unified = false;
	};

	Hardware hardware();

	#ifdef __APPLE__
		void metal(Hardware& h);
	#endif
}
