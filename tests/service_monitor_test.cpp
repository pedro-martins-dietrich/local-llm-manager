#include "services/service_monitor.hpp"

#include <chrono>
#include <iostream>
#include <thread>

using namespace llm;

static bool expect(bool condition, const char* message)
{
	if(!condition)
		std::cerr << message << '\n';
	return condition;
}

int main(int argc, char** argv)
{
	bool passed = true;
	passed &= expect
	(
		ServiceMonitor::local_url("http://localhost:3000/health")
		== "http://127.0.0.1:3000/health", "localhost normalization"
	);
	passed &= expect
	(
		ServiceMonitor::local_url("http://[::1]:3000/health")
		== "http://[::1]:3000/health", "IPv6 loopback"
	);
	passed &= expect(ServiceMonitor::local_url("http://127.0.0.1:65536/health").empty(), "Invalid port");
	passed &= expect(ServiceMonitor::local_url("http://localhost:3000@evil.test/health").empty(), "Userinfo");
	passed &= expect(ServiceMonitor::local_url("http://evil.test:3000/health").empty(), "Remote host");
	passed &= expect(ServiceMonitor::local_url("file:///etc/passwd").empty(), "Invalid protocol");

	Fields preferences;

	{
		ServiceMonitor monitor(preferences);
		passed &= expect(monitor.services().size() == 1, "Default service");
		passed &= expect(monitor.remove(0), "Remove default");
		std::string error;
		passed &= expect(!monitor.add("Invalid", "http://evil.test:3000/health", error), "Reject remote");
		passed &= expect(monitor.add("Other tool", "http://localhost:9000/health", error), "Add service");
	}

	{
		ServiceMonitor monitor(preferences);
		passed &= expect
		(
			monitor.services().size() == 1 && monitor.services()[0].name == "Other tool",
			"Restore configured service"
		);
		passed &= expect(monitor.remove(0), "Remove configured service");
	}

	{
		ServiceMonitor monitor(preferences);
		passed &= expect(monitor.services().empty(), "Restore empty service list");

		if(argc == 3)
		{
			std::string base = std::string("http://127.0.0.1:") + argv[1];
			std::string error;
			monitor.add("OK", base + "/health", error);
			monitor.add("HTTP error", base + "/missing", error);
			monitor.add("Redirect", base + "/redirect", error);
			monitor.add("Unreachable", std::string("http://127.0.0.1:") + argv[2] + "/health", error);
			monitor.add("Timeout", base + "/slow", error);

			std::chrono::steady_clock::time_point deadline =
				std::chrono::steady_clock::now() + std::chrono::seconds(4);

			while(std::chrono::steady_clock::now() < deadline)
			{
				monitor.tick();
				bool complete = true;
				for(const MonitoredService& entry : monitor.services())
				{
					if(entry.result.status == ServiceStatus::Pending)
						complete = false;
				}
				if(complete)
					break;
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
			}

			const std::vector<MonitoredService>& entries = monitor.services();
			passed &= expect(entries.size() == 5, "All services added");
			if(entries.size() == 5)
			{
				passed &= expect(entries[0].result.status == ServiceStatus::Healthy, "HTTP 200");
				passed &= expect
				(
					entries[1].result.status == ServiceStatus::HttpError
					&& entries[1].result.httpCode == 404, "HTTP 404"
				);
				passed &= expect
				(
					entries[2].result.status == ServiceStatus::HttpError
					&& entries[2].result.httpCode == 302, "No redirect"
				);
				passed &= expect(entries[3].result.status == ServiceStatus::Unreachable, "Connection refused");
				passed &= expect(entries[4].result.status == ServiceStatus::Unreachable, "Timeout");
			}
		}
	}

	return passed ? 0 : 1;
}
