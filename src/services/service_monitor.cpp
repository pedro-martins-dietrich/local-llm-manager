#include "services/service_monitor.hpp"

#include <charconv>
#include <string_view>
#include <utility>

#include <curl/curl.h>

namespace llm
{
	constexpr std::chrono::seconds PollInterval(5);
	constexpr size_t BodyLimit = 16 * 1024;

	size_t discard_body(char*, size_t size, size_t count, void* data)
	{
		size_t& received = *static_cast<size_t*>(data);
		if(size != 0 && count > (BodyLimit - received) / size)
			return 0;

		size_t bytes = size * count;
		received += bytes;
		return bytes;
	}

	std::string preference(const Fields& fields, const std::string& key)
	{
		Fields::const_iterator it = fields.find(key);
		return it == fields.end() ? std::string() : it->second;
	}
}

llm::ServiceMonitor::ServiceMonitor(Fields& preferences)
	: preferences{preferences}, curlReady{curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK}
{
	std::string error;
	if(!preferences.contains("services.count"))
	{
		add("Web search (MCP)", "http://127.0.0.1:3000/health", error);
		return;
	}

	std::string countText = preference(preferences, "services.count");
	size_t count = 0;
	std::from_chars_result parsed = std::from_chars(countText.data(), countText.data() + countText.size(), count);

	if(parsed.ec != std::errc() || parsed.ptr != countText.data() + countText.size())
		return;

	for(size_t i = 0; i < count && i < MaxServices; i++)
	{
		std::string prefix = "services." + std::to_string(i) + ".";
		MonitoredService entry;
		entry.name = preference(preferences, prefix + "name");
		entry.url = preference(preferences, prefix + "url");
		if(!entry.name.empty())
			entries.push_back(std::move(entry));
	}
}

llm::ServiceMonitor::~ServiceMonitor()
{
	entries.clear();
	if(curlReady)
		curl_global_cleanup();
}

void llm::ServiceMonitor::tick()
{
	std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

	for(MonitoredService& entry: entries)
	{
		if(entry.request.valid())
		{
			if(entry.request.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
			{
				entry.result = entry.request.get();
				entry.nextCheck = now + PollInterval;
			}
			continue;
		}

		if(now < entry.nextCheck)
			continue;

		std::string url = local_url(entry.url);
		if(url.empty() || !curlReady)
		{
			entry.result =
			{
				ServiceStatus::Invalid, 0,
				url.empty() ? "Invalid loopback health URL" : "HTTP client initialization failed"
			};
			entry.nextCheck = now + PollInterval;
			continue;
		}
		entry.request = std::async(std::launch::async, probe, std::move(url));
	}
}

void llm::ServiceMonitor::refresh()
{
	for(MonitoredService& entry: entries)
		entry.nextCheck = {};
}

bool llm::ServiceMonitor::add(const std::string& name, const std::string& url, std::string& error)
{
	if(entries.size() >= MaxServices)
		error = "Maximum number of services reached.";
	else if(name.empty() || name.size() > 100 || name.find_first_of("\r\n") != std::string::npos)
		error = "Enter a service name (1-100 characters).";
	else if(local_url(url).empty())
		error = "Use http://127.0.0.1:PORT/path or http://[::1]:PORT/path.";
	else
	{
		MonitoredService entry;
		entry.name = name;
		entry.url = url;
		entries.push_back(std::move(entry));
		save();
		error.clear();
		return true;
	}
	return false;
}

bool llm::ServiceMonitor::remove(size_t index)
{
	if(index >= entries.size() || entries[index].request.valid())
		return false;

	entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(index));
	save();
	return true;
}

const std::vector<llm::MonitoredService>& llm::ServiceMonitor::services() const
{
	return entries;
}

std::string llm::ServiceMonitor::local_url(const std::string& url)
{
	constexpr std::string_view scheme = "http://";
	if(url.size() > 2048 || !url.starts_with(scheme))
		return {};

	for(unsigned char c: url)
	{
		if(c <= 32 || c >= 127 || c == '\\' || c == '#' || c == '?')
			return {};
	}

	size_t path = url.find('/', scheme.size());
	if(path == std::string::npos)
		return {};

	std::string_view authority(url.data() + scheme.size(), path - scheme.size());
	size_t colon = authority.rfind(':');
	if(colon == std::string_view::npos)
		return {};

	std::string_view host = authority.substr(0, colon);
	if(host != "localhost" && host != "127.0.0.1" && host != "[::1]")
		return {};

	std::string_view portText = authority.substr(colon + 1);
	uint32_t port = 0U;
	std::from_chars_result parsed = std::from_chars(portText.data(), portText.data() + portText.size(), port);

	if
	(
		parsed.ec != std::errc()
		|| parsed.ptr != portText.data() + portText.size()
		|| port == 0 || port > 65535
	) return {};

	std::string address = host == "[::1]" ? "[::1]" : "127.0.0.1";
	return "http://" + address + ":" + std::to_string(port) + url.substr(path);
}

void llm::ServiceMonitor::save() const
{
	for(size_t i = 0; i < MaxServices; i++)
	{
		std::string prefix = "services." + std::to_string(i) + ".";
		preferences.erase(prefix + "name");
		preferences.erase(prefix + "url");
	}

	preferences["services.count"] = std::to_string(entries.size());
	for(size_t i = 0; i < entries.size(); i++)
	{
		std::string prefix = "services." + std::to_string(i) + ".";
		preferences[prefix + "name"] = entries[i].name;
		preferences[prefix + "url"] = entries[i].url;
	}
}

llm::ServiceResult llm::ServiceMonitor::probe(std::string url)
{
	CURL* handle = curl_easy_init();
	if(!handle)
		return {ServiceStatus::Unreachable, 0, "Could not initialize HTTP client"};

	size_t received = 0;
	curl_easy_setopt(handle, CURLOPT_URL, url.c_str());
	curl_easy_setopt(handle, CURLOPT_PROTOCOLS_STR, "http");
	curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 0L);
	curl_easy_setopt(handle, CURLOPT_PROXY, "");
	curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT_MS, 1000L);
	curl_easy_setopt(handle, CURLOPT_TIMEOUT_MS, 2000L);
	curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, discard_body);
	curl_easy_setopt(handle, CURLOPT_WRITEDATA, &received);

	CURLcode code = curl_easy_perform(handle);
	long httpCode = 0L;
	curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &httpCode);
	curl_easy_cleanup(handle);

	if(code != CURLE_OK)
		return {ServiceStatus::Unreachable, httpCode, curl_easy_strerror(code)};

	if(httpCode >= 200 && httpCode < 300)
		return {ServiceStatus::Healthy, httpCode, "Health endpoint responded"};

	return {ServiceStatus::HttpError, httpCode, "Health endpoint returned an error"};
}
