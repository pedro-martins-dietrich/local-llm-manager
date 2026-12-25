#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include "tray.hpp"
#include "backend.hpp"

namespace llm::tray::backend
{
	constexpr UINT HideCommand = 0x1D10;
	constexpr UINT_PTR SubclassId = 0x4C4C;
	HWND window = nullptr;
	NOTIFYICONDATAW icon{};
	UINT taskbarCreated = 0U;
	UINT callback = 0U;
	bool installed = false;
	bool active = false;
	bool menuAdded = false;

	LRESULT CALLBACK handleMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
	{
		if(message == WM_SYSCOMMAND && (wParam & 0xFFF0) == HideCommand)
		{
			requestHide();
			return 0;
		}

		if(message == callback && active)
		{
			switch(LOWORD(lParam))
			{
				case WM_LBUTTONUP:
				case NIN_SELECT:
				case NIN_KEYSELECT:
				case WM_CONTEXTMENU:
				case WM_RBUTTONUP:
					requestRestore();
					break;
			}
			return 0;
		}

		if(message == taskbarCreated && active)
			requestRestore();

		return DefSubclassProc(hwnd, message, wParam, lParam);
	}

	HICON windowIcon()
	{
		HICON result = reinterpret_cast<HICON>(SendMessageW(window, WM_GETICON, ICON_SMALL, 0));
		if(!result)
			result = reinterpret_cast<HICON>(SendMessageW(window, WM_GETICON, ICON_BIG, 0));
		if(!result)
			result = reinterpret_cast<HICON>(GetClassLongPtrW(window, GCLP_HICON));
		if(!result)
			result = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));

		return result;
	}

	void initialize(GLFWwindow* glfwWindow)
	{
		window = glfwGetWin32Window(glfwWindow);
		taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
		callback = RegisterWindowMessageW(L"LocalLLMManager.Tray.1");
		if(!window || !callback || !taskbarCreated)
			return;

		installed = SetWindowSubclass(window, handleMessage, SubclassId, 0) != FALSE;
		if(!installed)
			return;

		HMENU menu = GetSystemMenu(window, FALSE);
		if(menu)
		{
			menuAdded = InsertMenuW(menu, SC_CLOSE, MF_BYCOMMAND | MF_STRING, HideCommand, L"Minimize to &tray") != FALSE;
			if(!menuAdded)
				menuAdded = AppendMenuW(menu, MF_STRING, HideCommand, L"Minimize to &tray") != FALSE;
		}
	}

	void pump() {}

	State showIcon()
	{
		if(!installed)
			return State::Unavailable;

		icon = {};
		icon.cbSize = sizeof(icon);
		icon.hWnd = window;
		icon.uID = 1;
		icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
		icon.uCallbackMessage = callback;
		icon.hIcon = windowIcon();
		lstrcpynW(icon.szTip, L"Local LLM Manager - Restore window", ARRAYSIZE(icon.szTip));

		active = icon.hIcon && Shell_NotifyIconW(NIM_ADD, &icon);
		if(active)
		{
			icon.uVersion = NOTIFYICON_VERSION_4;
			Shell_NotifyIconW(NIM_SETVERSION, &icon);
		}

		return status();
	}

	State status()
	{
		return active ? State::Ready : State::Unavailable;
	}

	void removeIcon()
	{
		if(active)
			Shell_NotifyIconW(NIM_DELETE, &icon);
		active = false;
	}

	void shutdown()
	{
		if(menuAdded)
			DeleteMenu(GetSystemMenu(window, FALSE), HideCommand, MF_BYCOMMAND);
		if(installed)
			RemoveWindowSubclass(window, handleMessage, SubclassId);

		menuAdded = false;
		installed = false;
		window = nullptr;
	}
}
