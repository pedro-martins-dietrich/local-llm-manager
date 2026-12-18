#include "controls.hpp"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <initializer_list>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <nfd.h>

namespace llm
{
	struct Parameter
	{
		int group;
		const char* key;
		const char* label;
		const char* help;
	};

	void apply_theme()
	{
		ImGui::StyleColorsDark();
		ImGuiStyle& s = ImGui::GetStyle();
		s.WindowPadding = ImVec2(18, 16);
		s.FramePadding = ImVec2(10, 7);
		s.ItemSpacing = ImVec2(10, 10);
		s.WindowRounding = 10;
		s.ChildRounding = 10;
		s.FrameRounding = 6;
		s.GrabRounding = 6;
		s.TabRounding = 6;
		s.PopupRounding = 8;
		s.HoverDelayNormal = 1.0f;

		ImVec4* c = s.Colors;
		c[ImGuiCol_WindowBg] = ImVec4(0.045f, 0.065f, 0.09f, 1);
		c[ImGuiCol_ChildBg] = ImVec4(0.075f, 0.10f, 0.14f, 1);
		c[ImGuiCol_PopupBg] = ImVec4(0.09f, 0.13f, 0.18f, 1);
		c[ImGuiCol_Border] = ImVec4(0.19f, 0.25f, 0.31f, 1);
		c[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.17f, 0.22f, 1);
		c[ImGuiCol_FrameBgHovered] = ImVec4(0.17f, 0.24f, 0.30f, 1);
		c[ImGuiCol_FrameBgActive] = ImVec4(0.20f, 0.30f, 0.35f, 1);
		c[ImGuiCol_Button] = ImVec4(0.12f, 0.34f, 0.35f, 1);
		c[ImGuiCol_ButtonHovered] = ImVec4(0.16f, 0.48f, 0.46f, 1);
		c[ImGuiCol_ButtonActive] = ImVec4(0.12f, 0.40f, 0.38f, 1);
		c[ImGuiCol_Header] = ImVec4(0.13f, 0.30f, 0.33f, 1);
		c[ImGuiCol_HeaderHovered] = c[ImGuiCol_ButtonHovered];
		c[ImGuiCol_HeaderActive] = c[ImGuiCol_ButtonActive];
		c[ImGuiCol_Tab] = c[ImGuiCol_FrameBg];
		c[ImGuiCol_TabHovered] = c[ImGuiCol_ButtonHovered];
		c[ImGuiCol_TabSelected] = c[ImGuiCol_Header];
		c[ImGuiCol_CheckMark] = ImVec4(0.35f, 0.85f, 0.75f, 1);
		c[ImGuiCol_Text] = ImVec4(0.89f, 0.93f, 0.96f, 1);
		c[ImGuiCol_TextDisabled] = ImVec4(0.53f, 0.63f, 0.70f, 1);
	}

	bool parameter(const char* label, std::string& value, const char* help, bool multiline, bool password)
	{
		ImGui::PushID(label);
		ImGui::BeginGroup();
		ImGui::TextUnformatted(label);
		std::vector<char> buffer(std::max<size_t>(8192, value.size() + 1024), 0);
		std::memcpy(buffer.data(), value.data(), value.size());
		ImGui::SetNextItemWidth(-1);

		ImGuiInputTextFlags textFlags = password ? ImGuiInputTextFlags_Password : ImGuiInputTextFlags_None;
		bool changed = multiline
			? ImGui::InputTextMultiline("##value", buffer.data(), buffer.size(), ImVec2(-1,90))
			: ImGui::InputText("##value", buffer.data(), buffer.size(), textFlags);
		if(changed) value = buffer.data();

		ImGui::EndGroup();
		if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay))
		{
			ImGui::BeginTooltip();
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 32);
			ImGui::TextUnformatted(help);
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}

		ImGui::PopID();
		return changed;
	}

	static void tooltip(const char* help)
	{
		if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay))
		{
			ImGui::BeginTooltip();
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 32);
			ImGui::TextUnformatted(help);
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}
	}

	bool path_parameter
	(
		const char* label, std::string& value, const char* help,
		bool folder, std::string& error, bool gguf
	)
	{
		ImGui::PushID(label);
		ImGui::BeginGroup();
		ImGui::TextUnformatted(label);
		std::vector<char> buffer(std::max<size_t>(8192, value.size() + 1024), 0);
		std::memcpy(buffer.data(), value.data(), value.size());
		ImGui::SetNextItemWidth(std::max(40.0f, ImGui::GetContentRegionAvail().x - 85));
		bool changed = ImGui::InputText("##path", buffer.data(), buffer.size());
		if(changed)
			value = buffer.data();
		ImGui::SameLine();

		if(ImGui::Button("Browse"))
		{
			if(NFD_Init() == NFD_OKAY)
			{
				nfdu8char_t* selected = nullptr;
				nfdu8filteritem_t filter[] = {{"GGUF model", "gguf"}};
				nfdresult_t result = folder
					? NFD_PickFolderU8(&selected, nullptr)
					: NFD_OpenDialogU8(&selected, gguf ? filter : nullptr, gguf ? 1 : 0, nullptr);
				if(result == NFD_OKAY)
				{
					value = selected;
					NFD_FreePathU8(selected);
					changed = true;
				}
				else if(result == NFD_ERROR)
					error = NFD_GetError();
				NFD_Quit();
			}
			else
				error = NFD_GetError();
		}
		ImGui::EndGroup();
		tooltip(help);
		ImGui::PopID();
		return changed;
	}

	void checkbox_parameter(const char* label, std::string& value, const char* help)
	{
		bool enabled = value == "true";
		if(ImGui::Checkbox(label, &enabled)) value = enabled ? "true" : "false";
		tooltip(help);
	}

	static void context_parameter(std::string& value, const char* help)
	{
		struct Preset
		{
			const char* label;
			const char* value;
		};

		static constexpr Preset presets[] =
		{
			{"Server default", ""},
			{"2K (2 048 tokens)", "2048"},
			{"4K (4 096 tokens)", "4096"},
			{"8K (8 192 tokens)", "8192"},
			{"16K (16 384 tokens)", "16384"},
			{"24K (24 576 tokens)", "24576"},
			{"32K (32 768 tokens)", "32768"},
			{"48K (49 152 tokens)", "49152"},
			{"64K (65 536 tokens)", "65536"},
			{"96K (98 304 tokens)", "98304"},
			{"128K (131 072 tokens)", "131072"},
			{"192K (196 608 tokens)", "196608"},
			{"256K (262 144 tokens)", "262144"}
		};

		ImGui::PushID("context_parameter");
		const Preset* selected = nullptr;
		for(const Preset& preset: presets)
		{
			if(value == preset.value)
			{
				selected = &preset;
				break;
			}
		}

		ImGuiStorage* storage = ImGui::GetStateStorage();
		const ImGuiID customId = ImGui::GetID("custom_mode");
		bool custom = storage->GetBool(customId, false);
		if(selected == nullptr)
			custom = true;
		const char* preview = custom ? "Custom" : selected->label;

		if(ImGui::BeginCombo("Context size", preview))
		{
			for(const Preset& preset: presets)
			{
				const bool active = !custom && (selected == &preset);
				if(ImGui::Selectable(preset.label, active))
				{
					value = preset.value;
					custom = false;
				}
				if(active)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::Separator();
			if(ImGui::Selectable("Custom", custom))
			{
				custom = true;
				if(value.empty())
					value = "32768";
			}
			ImGui::EndCombo();
		}
		if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay))
			ImGui::SetTooltip("%s", help);
		storage->SetBool(customId, custom);

		if(custom)
			parameter("Custom context (tokens)", value, help);
		ImGui::PopID();
	}

	static void choices
	(
		const char* label, std::string& value, const char* help,
		std::initializer_list<const char*> options
	)
	{
		ImGui::PushID(label);
		ImGui::BeginGroup();
		ImGui::TextUnformatted(label);
		ImGui::SetNextItemWidth(-1);
		if(ImGui::BeginCombo("##choice", value.empty() ? "Server default" : value.c_str()))
		{
			for(const char* option: options)
			{
				if(ImGui::Selectable(*option ? option : "Server default", value == option))
					value = option;
			}
			ImGui::EndCombo();
		}
		ImGui::EndGroup();
		tooltip(help);
		ImGui::PopID();
	}

	template<class T>
	static void numeric
	(
		const char* label, std::string& value, const char* help,
		T minimum, T maximum, T initial, ImGuiDataType type, const char* format
	)
	{
		ImGui::PushID(label);
		ImGui::BeginGroup();
		ImGui::TextUnformatted(label);
		bool useDefault = value.empty();
		if(ImGui::Checkbox("Server default", &useDefault))
			value = useDefault ? "" : std::to_string(initial);
		T number = initial;
		auto parsed = std::from_chars(value.data(), value.data() + value.size(), number);
		bool valid = parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size();
		ImGui::BeginDisabled(useDefault);
		ImGui::SetNextItemWidth(-1);
		if(!useDefault && valid && number >= minimum && number <= maximum)
		{
			if(ImGui::SliderScalar("##number", type, &number, &minimum, &maximum, format))
				value = std::to_string(number);
		}
		else if(!useDefault)
			parameter("Custom value", value, help);
		else
			ImGui::SliderScalar("##number", type, &initial, &minimum, &maximum, format);
		ImGui::EndDisabled();
		ImGui::EndGroup();
		tooltip(help);
		ImGui::PopID();
	}

	void parameter_group(Fields& fields, int group, std::string& error)
	{
		static const Parameter parameters[] =
		{
			{0, "host", "Host", "Listening address. Common: 127.0.0.1 (local only)."},
			{0, "port", "Port", "HTTP listening port. Common: 8080."},
			{0, "alias", "Model alias", "Name exposed to clients. Blank: server default."},
			{0, "api_key", "API key", "Bearer token required by clients. Blank: no authentication. Saved in plain text in settings.cfg and included in copied commands."},
			{0, "parallel", "Parallel slots", "Concurrent inference slots. Common: 1 for a single user."},
			{0, "ple", "PLE / n-gram table", "Path to compatible external embedding GGUF. Blank for ordinary models. Requires server support."},
			{1, "context", "Context size (tokens)", "Maximum context capacity in tokens. Increases the memory usage. Common values: 8192-65536 tokens."},
			{1, "layers", "GPU layers", "Layers to offload. Common: 99 for all, 0 for CPU."},
			{1, "cache_k", "Key cache type", "KV key precision. Common: f16 or q8_0 to save memory."},
			{1, "cache_v", "Value cache type", "KV value precision. Common: f16 or q8_0; backend support varies."},
			{1, "flash", "Flash attention", "Attention optimization. Common: auto or on; off for troubleshooting."},
			{1, "cpu_moe", "CPU MoE layers", "Keep experts of initial layers on CPU. Common: blank or 0; try 2-4 if VRAM is tight."},
			{2, "threads", "CPU threads", "Inference worker threads. 0 leaves the server default."},
			{2, "batch", "Batch size", "Logical prompt batch. Common: 1024 or 2048."},
			{2, "ubatch", "Micro batch", "Physical batch; affects temporary memory. Common: 256 or 512."},
			{2, "device", "Inference device", "Backend device identifier from List server devices. Blank: automatic."},
			{2, "spec_type", "Speculative decoding type", "Blank: server default; draft-mtp for compatible MTP models."},
			{2, "draft_max", "Maximum draft tokens", "Speculative tokens per draft. Common MTP starting value: 3."},
			{3, "effort", "Reasoning effort", "Server default, overridable by compatible clients. Common: low; high for complex tasks. Blank omits flag."},
			{3, "budget", "Reasoning budget", "Thinking token limit. Common: 2048 for a bounded test; blank uses server default."},
			{3, "temp", "Temperature", "Sampling randomness. Common: 0.7; Qwen4 thinking example: 1.0."},
			{3, "top_p", "Top-p", "Cumulative probability cutoff. Common: 0.95."},
			{3, "top_k", "Top-k", "Maximum candidate tokens. Common: 20 or 40; 0 disables cutoff."},
			{3, "min_p", "Min-p", "Relative probability cutoff. Common: 0.05; 0 disables it."},
			{3, "seed", "Seed", "Random seed for repeatability. Blank or -1: random/default."}
		};
		for(const Parameter& p: parameters)
		{
			if(p.group != group) continue;

			std::string& value = fields[p.key];
			std::string_view key = p.key;
			if(key == "api_key")
				parameter(p.label, value, p.help, false, true);
			else if(key == "ple")
				path_parameter(p.label, value, p.help, false, error, true);
			else if(key == "flash")
				choices(p.label, value, p.help, {"", "auto", "on", "off"});
			else if(key == "cache_k" || key == "cache_v")
				choices(p.label, value, p.help, {"", "f32", "f16", "bf16", "q8_0", "q4_0", "q4_1", "iq4_nl", "q5_0", "q5_1"});
			else if(key == "effort")
				choices(p.label, value, p.help, {"", "off", "low", "high", "xhigh"});
			else if(key == "spec_type")
				choices(p.label, value, p.help, {"", "none", "draft-mtp"});
			else if(key == "context")
				context_parameter(value, p.help);
			else if(key == "batch" || key == "ubatch")
			{
				choices(p.label, value, p.help, {"", "32", "64", "128", "256", "512", "1024", "2048", "4096", "8192"});
				parameter(key == "batch" ? "Custom batch" : "Custom micro batch", value, p.help);
			}
			else if(key == "temp" || key == "top_p" || key == "min_p")
			{
				if(key == "temp")
					numeric(p.label, value, p.help, 0.0f, 2.0f, 0.7f, ImGuiDataType_Float, "%.2f");
				else
					numeric(p.label, value, p.help, 0.0f, 1.0f, key == "top_p" ? 0.95f : 0.05f, ImGuiDataType_Float, "%.2f");
			}
			else if(key == "layers" || key == "cpu_moe" || key == "threads" || key == "parallel" || key == "top_k" || key == "draft_max" || key == "budget")
			{
				int minimum = key == "parallel" || key == "draft_max" ? 1 : key == "budget" ? -1 : 0;
				int maximum = key == "budget" ? 32768 : key == "top_k" ? 200 : key == "parallel" ? 16 : key == "draft_max" ? 32 : 128;
				int initial = key == "layers" ? 99 : key == "top_k" ? 40 : key == "budget" ? 2048 : key == "draft_max" ? 3 : minimum;
				numeric(p.label, value, p.help, minimum, maximum, initial, ImGuiDataType_S32, "%d");
			}
			else
				parameter(p.label, value, p.help);
		}
	}
}
