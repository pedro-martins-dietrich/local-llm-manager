#pragma once

#include "config/config.hpp"

#include <chrono>
#include <future>
#include <string>
#include <vector>

namespace llm
{
	enum class ServiceStatus
	{
		Pending,
		Healthy,
		HttpError,
		Unreachable,
		Invalid
	};

	struct ServiceResult
	{
		ServiceStatus status = ServiceStatus::Pending;
		long httpCode = 0;
		std::string detail;
	};

	struct MonitoredService
	{
		std::string name;
		std::string url;
		ServiceResult result;
		std::future<ServiceResult> request;
		std::chrono::steady_clock::time_point nextCheck{};
	};

	class ServiceMonitor
	{
		public:
			explicit ServiceMonitor(Fields& preferences);
			~ServiceMonitor();

			ServiceMonitor(const ServiceMonitor&) = delete;
			ServiceMonitor& operator=(const ServiceMonitor&) = delete;

			static constexpr size_t MaxServices = 8;

			void tick();
			void refresh();
			bool add(const std::string& name, const std::string& url, std::string& error);
			bool remove(size_t index);
			const std::vector<MonitoredService>& services() const;

			static std::string local_url(const std::string& url);

		private:
			Fields& preferences;
			std::vector<MonitoredService> entries;
			bool curlReady;

			void save() const;
			static ServiceResult probe(std::string url);
	};
}
