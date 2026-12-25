#include "tray.hpp"
#include "backend.hpp"
#import <AppKit/AppKit.h>

@interface LLMMTrayActions : NSObject
- (void)hideManager:(id)sender;
- (void)restoreManager:(id)sender;
@end

@implementation LLMMTrayActions
- (void)hideManager:(id)sender
{
	llm::tray::requestHide();
}

- (void)restoreManager:(id)sender
{
	llm::tray::requestRestore();
}
@end

namespace llm::tray::backend
{
	namespace
	{
		LLMMTrayActions* actions = nil;
		NSMenuItem* command = nil;
		NSStatusItem* item = nil;
	}

	void initialize(GLFWwindow*)
	{
		@autoreleasepool
		{
			actions = [[LLMMTrayActions alloc] init];
			command = [[NSMenuItem alloc] initWithTitle:@"Minimize to Menu Bar"
				action:@selector(hideManager:) keyEquivalent:@""];
			command.target = actions;
			[NSApp.windowsMenu addItem:command];
		}
	}

	void pump() {}

	State showIcon()
	{
		@autoreleasepool
		{
			item = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
			if(!item.button)
				return State::Unavailable;

			item.button.title = @"LLM";
			item.button.toolTip = @"Restore Local LLM Manager";
			item.button.target = actions;
			item.button.action = @selector(restoreManager:);
			command.hidden = YES;
			return status();
		}
	}

	State status()
	{
		return item.button ? State::Ready : State::Unavailable;
	}

	void removeIcon()
	{
		@autoreleasepool
		{
			if(item)
				[NSStatusBar.systemStatusBar removeStatusItem:item];
			item = nil;
			command.hidden = NO;
		}
	}

	void shutdown()
	{
		[command.menu removeItem:command];
		command = nil;
		actions = nil;
	}
}
