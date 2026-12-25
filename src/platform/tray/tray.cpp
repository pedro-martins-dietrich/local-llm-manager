#include "tray.hpp"
#include "backend.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <chrono>

namespace llm::tray
{
	using Clock = std::chrono::steady_clock;

	enum class Mode
	{
		Visible,
		Registering,
		Hidden
	};

	GLFWwindow* mainWindow = nullptr;
	Mode mode = Mode::Visible;
	Clock::time_point deadline;
	bool hideRequested = false;
	bool restoreRequested = false;
	const char* message = nullptr;

	void restore()
	{
		if(mode == Mode::Hidden)
		{
			glfwShowWindow(mainWindow);
			if(glfwGetWindowAttrib(mainWindow, GLFW_ICONIFIED))
				glfwRestoreWindow(mainWindow);

			glfwFocusWindow(mainWindow);
		}

		mode = Mode::Visible;
		backend::removeIcon();
	}

	void initialize(GLFWwindow* window)
	{
		mainWindow = window;
		message = nullptr;
		backend::initialize(window);
	}

	void requestHide()
	{
		hideRequested = true;
	}

	void requestRestore()
	{
		restoreRequested = true;
	}

	void update()
	{
		backend::pump();
		if(restoreRequested)
		{
			restoreRequested = false;
			hideRequested = false;
			restore();
			return;
		}

		backend::State state;
		if(hideRequested && mode == Mode::Visible)
		{
			message = nullptr;
			mode = Mode::Registering;
			deadline = Clock::now() + std::chrono::seconds(3);
			state = backend::showIcon();
		}
		else if(mode != Mode::Visible)
			state = backend::status();
		else
			return;

		hideRequested = false;
		if(state == backend::State::Unavailable || (state == backend::State::Waiting && Clock::now() >= deadline))
		{
			restore();
			message = "System tray unavailable. The manager will remain visible.";
		}
		else if(mode == Mode::Registering && state == backend::State::Ready)
		{
			glfwHideWindow(mainWindow);
			mode = Mode::Hidden;
		}
	}

	bool hidden()
	{
		return mode == Mode::Hidden;
	}

	const char* error()
	{
		return message;
	}

	void shutdown()
	{
		backend::removeIcon();
		backend::shutdown();
		mode = Mode::Visible;
		mainWindow = nullptr;
		hideRequested = false;
		restoreRequested = false;
	}
}
