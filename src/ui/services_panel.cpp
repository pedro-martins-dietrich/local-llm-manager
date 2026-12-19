#include "ui/services_panel.hpp"

#include <imgui.h>

#include "ui/controls.hpp"

namespace llm
{
	ImVec4 status_color(ServiceStatus status)
	{
		switch(status)
		{
			case ServiceStatus::Healthy:
				return ImVec4(0.38f, 0.85f, 0.55f, 1.0f);
			case ServiceStatus::Pending:
				return ImVec4(0.65f, 0.68f, 0.74f, 1.0f);
			default:
				return ImVec4(0.96f, 0.49f, 0.37f, 1.0f);
		}
	}

	const char* status_label(ServiceStatus status)
	{
		switch(status)
		{
			case ServiceStatus::Healthy:
				return "Online";
			case ServiceStatus::HttpError:
				return "HTTP error";
			case ServiceStatus::Unreachable:
				return "Unreachable / probe failed";
			case ServiceStatus::Invalid:
				return "Invalid configuration";
			default:
				return "Waiting for first check";
		}
	}
}

void llm::ServicesPanel::draw(ServiceMonitor& monitor)
{
	const std::vector<MonitoredService>& entries = monitor.services();
	size_t online = 0;
	bool pending = false;

	for(const MonitoredService& entry: entries)
	{
		if(entry.result.status == ServiceStatus::Healthy)
			online++;
		if(entry.result.status == ServiceStatus::Pending)
			pending = true;
	}

	ServiceStatus summary = ServiceStatus::HttpError;
	if(entries.empty() || pending)
		summary = ServiceStatus::Pending;
	else if(online == entries.size())
		summary = ServiceStatus::Healthy;

	static bool isModalOpen = false;
	ImGui::TextColored(status_color(summary), "MCP servers: %zu/%zu online", online, entries.size());
	ImGui::SameLine();
	if(ImGui::Button("Services..."))
	{
		ImGui::OpenPopup("Tool services");
		isModalOpen = true;
	}

	ImGui::SetNextWindowSize(ImVec2(560, 440), ImGuiCond_FirstUseEver);
	if(!ImGui::BeginPopupModal("Tool services", &isModalOpen, 0))
		return;

	ImGui::GetStyle().Colors[ImGuiCol_ModalWindowDimBg] = ImVec4{0.0f, 0.0f, 0.0f, 0.5f};

	ImGui::TextWrapped("Checks local HTTP health endpoints independently of llama-server.");
	if(ImGui::Button("Check now"))
		monitor.refresh();

	ImGui::Separator();

	size_t removeIndex = entries.size();

	if(ImGui::BeginChild("ServiceList", ImVec2(0, 180), ImGuiChildFlags_Borders))
	{
		for(size_t i = 0; i < entries.size(); i++)
		{
			const MonitoredService& entry = entries[i];
			ImGui::PushID(static_cast<int>(i));
			ImGui::TextUnformatted(entry.name.c_str());
			ImGui::SameLine();
			ImGui::TextColored(status_color(entry.result.status), "%s", status_label(entry.result.status));
			if(entry.request.valid())
			{
				ImGui::SameLine();
				ImGui::TextDisabled("(checking)");
			}

			ImGui::TextWrapped("%s", entry.url.c_str());
			if(entry.result.httpCode != 0)
				ImGui::Text("HTTP %ld", entry.result.httpCode);
			if(!entry.result.detail.empty())
				ImGui::TextWrapped("%s", entry.result.detail.c_str());

			ImGui::BeginDisabled(entry.request.valid());
			if(ImGui::SmallButton("Remove"))
				removeIndex = i;
			ImGui::EndDisabled();
			ImGui::Separator();
			ImGui::PopID();
		}
	}
	ImGui::EndChild();

	ImGui::Separator();

	if(removeIndex < entries.size())
		monitor.remove(removeIndex);

	parameter("Service name", name, "Display name for the MCP server or local tool.");
	parameter("Health URL", url, "Local HTTP GET health endpoint. Example: http://127.0.0.1:3000/health.");
	if(ImGui::Button("Add service") && monitor.add(name, url, error))
		name.clear();

	if(!error.empty())
		ImGui::TextColored(status_color(ServiceStatus::HttpError), "%s", error.c_str());

	ImGui::EndPopup();
}
