#include "system.hpp"

#include <fstream>
#include <filesystem>

#ifdef _WIN32
	#include <windows.h>
	#include <dxgi.h>
	#include <pdh.h>
	#include <cwchar>
#elif defined(__APPLE__)
	#include <sys/sysctl.h>
#endif

namespace llm
{
	Hardware hardware()
	{
		Hardware h;
		constexpr double G = 1073741824.0;

		#ifdef _WIN32
			MEMORYSTATUSEX m{};
			m.dwLength = sizeof(m);
			if(GlobalMemoryStatusEx(&m))
			{
				h.ram = m.ullTotalPhys / G;
				h.available = m.ullAvailPhys / G;
			}

			IDXGIFactory1* f = nullptr;
			if(SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&f))))
			{
				IDXGIAdapter1* a = nullptr;
				for(UINT i = 0; f->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND; i++)
				{
					DXGI_ADAPTER_DESC1 d{};
					if(SUCCEEDED(a->GetDesc1(&d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && d.DedicatedVideoMemory/ G >= h.vram)
					{
						h.vram = d.DedicatedVideoMemory / G;
						char s[512]{};
						WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, s, sizeof(s), nullptr, nullptr);
						h.gpu = s;
						h.usedVram = -1;
						PDH_HQUERY query = nullptr;
						if(PdhOpenQueryW(nullptr, 0, &query) == ERROR_SUCCESS)
						{
							wchar_t counterPath[256]{};
							swprintf
							(
								counterPath, 256, L"\\GPU Adapter Memory(luid_0x%08x_0x%08x_phys_0)\\Dedicated Usage",
								static_cast<unsigned>(d.AdapterLuid.HighPart), static_cast<unsigned>(d.AdapterLuid.LowPart)
							);
							PDH_HCOUNTER counter = nullptr;
							if
							(
								PdhAddEnglishCounterW(query, counterPath, 0, &counter) == ERROR_SUCCESS
								&& PdhCollectQueryData(query) == ERROR_SUCCESS
							)
							{
								PDH_FMT_COUNTERVALUE value{};
								if
								(
									PdhGetFormattedCounterValue(counter, PDH_FMT_LARGE, nullptr, &value) == ERROR_SUCCESS
									&& (value.CStatus == 0 || value.CStatus == 1)
								) h.usedVram = value.largeValue / G;
							}
							PdhCloseQuery(query);
						}
					}
					a->Release();
				}
				f->Release();
			}
		#elif defined(__APPLE__)
			uint64_t n = 0UL;
			size_t len = sizeof(n);
			sysctlbyname("hw.memsize", &n, &len, nullptr, 0);
			h.ram = n / G;
			metal(h);
		#else
			std::ifstream in("/proc/meminfo");
			std::string k, u;
			uint64_t n;
			while(in >> k >> n)
			{
				std::getline(in,u);
				if(k=="MemTotal:")
					h.ram = n * 1024 / G;
				if(k=="MemAvailable:")
					h.available = n * 1024 / G;
			}
			std::error_code ec;
			for(auto& e:std::filesystem::directory_iterator("/sys/class/drm", ec))
			{
				std::ifstream v(e.path()/"device/mem_info_vram_total");
				uint64_t bytes;
				if(v >> bytes && bytes / G > h.vram)
				{
					h.vram = bytes / G;
					h.gpu=e.path().filename().string()+" (DRM)";
					h.usedVram = -1;
					std::ifstream used(e.path()/"device/mem_info_vram_used");
					if(used >> bytes) h.usedVram = bytes / G;
				}
			}
		#endif
		return h;
	}
}
