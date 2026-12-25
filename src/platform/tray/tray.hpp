#pragma once

struct GLFWwindow;

namespace llm::tray
{
	void initialize(GLFWwindow* window);
	void requestHide();
	void update();
	bool hidden();
	const char* error();
	void shutdown();
}
