#pragma once

struct GLFWwindow;

namespace llm::tray
{
	void requestRestore();

	namespace backend
	{
		enum class State
		{
			Waiting,
			Ready,
			Unavailable
		};

		void initialize(GLFWwindow* window);
		void pump();
		State showIcon();
		State status();
		void removeIcon();
		void shutdown();
	}
}
