#pragma once

#include "services/service_monitor.hpp"

namespace llm
{
	class ServicesPanel
	{
		public:
			void draw(ServiceMonitor& monitor);

		private:
			std::string name;
			std::string url = "http://127.0.0.1:3000/health";
			std::string error;
	};
}
