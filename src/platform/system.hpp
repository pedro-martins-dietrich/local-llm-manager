#pragma once
#include <string>
namespace llm
{
	struct Hardware { double ram=0, available=0, vram=0;
		double usedVram = -1;
		std::string gpu="Unknown";
		bool unified=false;
	}
	;
	Hardware hardware();
#ifdef __APPLE__
	void metal(Hardware& h);
#endif
}
