#include "system.hpp"
#import <Metal/Metal.h>

namespace llm
{
	void metal(Hardware& h)
	{
		@autoreleasepool {
			id<MTLDevice> d=MTLCreateSystemDefaultDevice();
			if(d){
				h.gpu = [[d name] UTF8String];
				h.unified = [d hasUnifiedMemory];
				h.vram = [d recommendedMaxWorkingSetSize] / 1073741824.0;
			}
		}
	}
}
