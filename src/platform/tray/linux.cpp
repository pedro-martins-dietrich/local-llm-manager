#include <libayatana-appindicator/app-indicator.h>
#include <gtk/gtk.h>

#include "tray.hpp"
#include "backend.hpp"

namespace llm::tray::backend
{
	AppIndicator* indicator = nullptr;
	GtkWidget* menu = nullptr;
	gulong connectionHandler = 0;
	bool connected = false;
	bool registered = false;

	void connectionChanged(AppIndicator*, gboolean available, gpointer)
	{
		connected = available != FALSE;
		if(!connected && registered)
			requestRestore();
	}

	void restoreWindow(GtkMenuItem*, gpointer)
	{
		requestRestore();
	}

	void initialize(GLFWwindow*) {}

	void pump()
	{
		if(indicator)
		{
			for(int i = 0; i < 16; i++)
			{
				if(!g_main_context_iteration(nullptr, FALSE))
					break;
			}
		}
	}

	State showIcon()
	{
		if(!indicator)
		{
			gtk_disable_setlocale();
			if(!gtk_init_check(nullptr, nullptr))
				return State::Unavailable;

			indicator = app_indicator_new
			(
				"local-llm-manager", "applications-development", APP_INDICATOR_CATEGORY_APPLICATION_STATUS
			);
			if(!indicator)
				return State::Unavailable;

			connectionHandler = g_signal_connect(indicator, "connection-changed", G_CALLBACK(connectionChanged), nullptr);
			menu = gtk_menu_new();
			g_object_ref_sink(menu);
			GtkWidget* restore = gtk_menu_item_new_with_label("Restore Local LLM Manager");
			g_signal_connect(restore, "activate", G_CALLBACK(restoreWindow), nullptr);
			gtk_menu_shell_append(GTK_MENU_SHELL(menu), restore);
			gtk_widget_show_all(menu);
			app_indicator_set_title(indicator, "Local LLM Manager");
			app_indicator_set_menu(indicator, GTK_MENU(menu));
		}

		app_indicator_set_status(indicator, APP_INDICATOR_STATUS_ACTIVE);
		return status();
	}

	State status()
	{
		if(!indicator)
			return State::Unavailable;
		if(!connected)
			return State::Waiting;

		registered = true;
		return State::Ready;
	}

	void removeIcon()
	{
		registered = false;
		if(indicator)
			app_indicator_set_status(indicator, APP_INDICATOR_STATUS_PASSIVE);
	}

	void shutdown()
	{
		if(indicator)
		{
			g_signal_handler_disconnect(indicator, connectionHandler);
			g_object_unref(indicator);
			indicator = nullptr;
			gtk_widget_destroy(menu);
			g_object_unref(menu);
			menu = nullptr;
		}
		connected = false;
	}
}
