#pragma once

// kNVSE's menu: Settings > kNVSE in the start and pause menu. Pages: the settings of kNVSE.ini, and the
// AnimGroupOverride animations by what they are for (what is installed, from where, which play; the user disables and
// orders them: OverridePrefs). Data\Menus\kNVSE\knvse_menu.xml
namespace KnvseMenu
{
	// At kMessage_PostPostLoad: after other plugins patched the start menu, before it builds its lists
	void WriteHooks();
	bool IsOpen();
}
