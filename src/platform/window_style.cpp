#include "window_style.hpp"

#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32

#include <windows.h>
#include <dwmapi.h>
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

static void setWindowIcon(HWND handle)
{
	const HINSTANCE instance = GetModuleHandleW(nullptr);

	const HICON largeIcon = static_cast<HICON>(LoadImageW
	(
		instance,
		MAKEINTRESOURCEW(101),
		IMAGE_ICON,
		GetSystemMetrics(SM_CXICON),
		GetSystemMetrics(SM_CYICON),
		LR_SHARED
	));

	const HICON smallIcon = static_cast<HICON>(LoadImageW
	(
		instance,
		MAKEINTRESOURCEW(101),
		IMAGE_ICON,
		GetSystemMetrics(SM_CXSMICON),
		GetSystemMetrics(SM_CYSMICON),
		LR_SHARED
	));

	if(largeIcon)
	{
		SendMessageW
		(
			handle,
			WM_SETICON,
			ICON_BIG,
			reinterpret_cast<LPARAM>(largeIcon)
		);
	}
	if(smallIcon)
	{
		SendMessageW
		(
			handle,
			WM_SETICON,
			ICON_SMALL,
			reinterpret_cast<LPARAM>(smallIcon)
		);
	}
}

void applyWindowStyle(GLFWwindow* window)
{
	const HWND handle = glfwGetWin32Window(window);

	setWindowIcon(handle);

	const BOOL darkMode = TRUE;
	const COLORREF captionColor = RGB(20, 28, 37);
	const COLORREF textColor = RGB(220, 230, 240);
	const COLORREF borderColor = RGB(48, 62, 75);

	DwmSetWindowAttribute
    (
		handle,
		DWMWA_USE_IMMERSIVE_DARK_MODE,
		&darkMode, sizeof(darkMode)
	);
	DwmSetWindowAttribute
    (
		handle,
		DWMWA_CAPTION_COLOR,
		&captionColor, sizeof(captionColor)
	);
	DwmSetWindowAttribute
    (
		handle,
		DWMWA_TEXT_COLOR,
		&textColor, sizeof(textColor)
	);
	DwmSetWindowAttribute
    (
		handle,
		DWMWA_BORDER_COLOR,
		&borderColor, sizeof(borderColor)
	);
}
#else
void applyWindowStyle(GLFWwindow* window) {}
#endif
