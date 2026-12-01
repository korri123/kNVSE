#include "menu_engine.h"

#include <cstddef>
#include <cstring>

#include "SafeWrite.h"
#include "Utilities.h"

namespace MenuEngine
{
	namespace
	{
		// InterfaceManager
		void* GetInterface()
		{
			return *reinterpret_cast<void**>(0x11D8A80);
		}

		// Menu::GetMaxDepth (0xA1DFB0) also puts the cursor above the deepest menu: a depth other than before marks the
		// cursor's tile as moved, and the game's next update of the tiles (Tile::UpdateAll) then places the cursor
		// where its tile is, the middle of the screen: where the mouse has it is in its model alone. The model has the
		// new depth already, so the tile has nothing left to do: with the mark gone the cursor stays where it is.
		void KeepCursorInPlace()
		{
			constexpr UInt32 kTileFlag_Position = 0x1;
			if (auto* cursor = *reinterpret_cast<Tile**>(static_cast<char*>(GetInterface()) + 0x28))
				cursor->flags &= ~kTileFlag_Position;
		}

		// The start menu's option (StartMenuOption, 0x10 bytes): a line of its lists
		struct StartMenuOption
		{
			void* vtable;
			const char* text;
			void (*callback)();
			UInt32 flags;
		};
		constexpr UInt32 kVtbl_StartMenuOption = 0x1076EE0;
		// shown in the main menu's list / the pause menu's / the Settings list
		constexpr UInt32 kOption_Main = 0x1;
		constexpr UInt32 kOption_Pause = 0x2;
		constexpr UInt32 kOption_Settings = 0x4;
		// StartMenu::ButtonsArray: every option of the start menu's lists
		const auto& s_startMenuOptions = *reinterpret_cast<const BSSimpleArray<StartMenuOption*>*>(0x11DAB88);

		// MenuManager::CreateMenuByClass (0x71E420) picks a menu's class by a switch over its ID: case 37 is the
		// default ("MENUS: Unknown menu"), and the code at 0x71F142 returns the menu in eax
		constexpr UInt32 kCreateCaseTable = 0x71F154;
		constexpr UInt32 kCreateCaseIndices = 0x71F1EC;
		constexpr UInt8 kDefaultCase = 37;

		// A font file as the game loads it (FontData) and the letters in it (FontLetter)
		struct FontLetter
		{
			UInt32 texture;
			float uvs[8];
			float width;
			float height;
			float leadingEdge;
			float spacing;
			float topEdge; // its top above the pen
		};
		static_assert(sizeof(FontLetter) == 0x38);
		struct FontData
		{
			float baseLine;
			UInt32 numTextures;
			char textures[8][0x24];
			FontLetter letters[0x100];
		};
		static_assert(offsetof(FontData, letters) == 0x128);
		struct Font
		{
			UInt8 unk00[0x2C];
			float height; // 0x2C: the base line plus how far the lowest letter goes below it
			float maxDrop;
			UInt32 lineOverlap;
			FontData* data; // 0x38
		};
		static_assert(offsetof(Font, data) == 0x38);
		// FontManager::pInstance, which begins with its fonts
		constexpr UInt32 kFontManager = 0x11F33F8;
		constexpr UInt32 kNumFonts = 8;

		UInt32 s_menuId = 0;
		Menu* (*s_create)() = nullptr;
		UInt32 s_defaultCase = 0;

		const char* s_optionName = nullptr;
		void (*s_onOption)() = nullptr;
		bool (*s_isOpen)() = nullptr;
		UInt32 s_addSettingsOption = 0;
		UInt32 s_initSettingsList = 0;
		UInt32 s_mainMenuIsActive = 0;

		__declspec(naked) void CreateMenuDefaultCase()
		{
			__asm
			{
				mov eax, [ebp + 8]
				cmp eax, s_menuId
				jne other
				call s_create
				push 0x71F142 // returns the menu in eax
				ret
			other:
				jmp s_defaultCase
			}
		}

		// StartMenu::SetupButtons adds the Settings option to its list (BSSimpleArray::Add 0x7CB2E0): kNVSE's goes
		// after it and whatever else was added there (Stewie's Tweaks)
		void __fastcall AddSettingsOptions(void* options, void*, StartMenuOption** settings)
		{
			ThisStdCall(s_addSettingsOption, options, settings);
			auto* option = static_cast<StartMenuOption*>(GameHeapAlloc(sizeof(StartMenuOption)));
			*option = { reinterpret_cast<void*>(kVtbl_StartMenuOption), s_optionName, s_onOption, kOption_Settings };
			ThisStdCall(0x7CB2E0, options, &option);
		}

		// StartMenu::_Create gives its Settings list (ListBox::Initialize) the settings_container tile. The list sizes the
		// container when it adds its first item (ListBox::AddItem): the first item's height times the container's
		// _number_of_visible_items, read then, 5 in the game's and Vanilla UI Plus's XML. Rows past it are cut off (the
		// list has no scroll bar): with Stewie's Tweaks' option and kNVSE's, Controls. The game sets the trait to the
		// list's count only after filling it, which doesn't resize the container: raise it to the count before
		void __fastcall InitSettingsList(void* list, void*, Tile* container, const char* templateName)
		{
			ThisStdCall(s_initSettingsList, list, container, templateName);
			// an option also shown in the main or pause menu's list goes there instead (none does)
			UInt32 count = 0;
			for (UInt32 i = 0; i < s_startMenuOptions.size; ++i)
			{
				const auto flags = s_startMenuOptions.data[i]->flags;
				if ((flags & (kOption_Settings | kOption_Main | kOption_Pause)) == kOption_Settings)
					++count;
			}
			// a container sized by its XML instead (no trait) is left alone
			const auto trait = TraitId("_number_of_visible_items");
			const auto visibleItems = GetFloat(container, trait);
			if (visibleItems > 0.0f && visibleItems < static_cast<float>(count))
				SetFloat(container, trait, static_cast<float>(count));
		}

		// InterfaceManager::Idle asks whether Escape is for the start menu's main page (StartMenu::MainMenuIsActive):
		// with kNVSE's menu open it closes that menu only, not the start menu as well
		bool MainMenuIsActiveHook()
		{
			return CdeclCall<bool>(s_mainMenuIsActive) || s_isOpen();
		}
	}

	void SetFloat(Tile* tile, UInt32 trait, float value)
	{
		if (tile)
			ThisStdCall(0xA012D0, tile, trait, value, true);
	}

	void SetString(Tile* tile, UInt32 trait, const char* text)
	{
		if (tile)
			ThisStdCall(0xA01350, tile, trait, text, true);
	}

	float GetFloat(Tile* tile, UInt32 trait)
	{
		const auto* value = tile ? tile->GetValue(trait) : nullptr;
		return value ? value->num : 0.0f;
	}

	UInt32 TraitId(const char* name)
	{
		return Tile::TraitNameToID(name);
	}

	Tile* FindTile(Tile* parent, const char* path)
	{
		if (!parent)
			return nullptr;
		char buffer[0x100];
		strcpy_s(buffer, path);
		return parent->GetComponentTile(buffer);
	}

	Tile* ReadMenuXML(const char* path)
	{
		auto* menuRoot = *reinterpret_cast<Tile**>(static_cast<char*>(GetInterface()) + 0x9C);
		return ThisStdCall<Tile*>(0xA01B00, menuRoot, path);
	}

	Tile* GetMenuTile(UInt32 menuId)
	{
		// NiTArray<TileMenu*>: the menus' tiles by ID
		auto** tiles = *reinterpret_cast<Tile***>(0x11F3508 + 4);
		return tiles[menuId - kMinMenuId];
	}

	int GetMouseWheel()
	{
		return ThisStdCall<int>(0x70EC70, GetInterface());
	}

	bool IsEscapePressed()
	{
		constexpr UInt32 kControl_Escape = 0x1C;
		constexpr UInt32 kIsPressed = 1;
		return ThisStdCall<bool>(0xA24660, *reinterpret_cast<void**>(0x11F35CC), kControl_Escape, kIsPressed);
	}

	void RegisterEntity(const char* name, UInt32 value)
	{
		CdeclCall(0x9FF8A0, name, value);
	}

	LetterPlacement GetLetterPlacement(UInt32 font)
	{
		auto* fonts = *reinterpret_cast<Font***>(kFontManager);
		const auto* loaded = fonts && font >= 1 && font <= kNumFonts ? fonts[font - 1] : nullptr;
		if (!loaded || !loaded->data)
			return {};
		// Font::CreateText (0xA12880) starts a text's pen 2 * (height - baseLine) below the tile's y, and a letter is
		// drawn from topEdge above the pen down (Font::AddChar).
		// The pen moves on by leadingEdge + width + spacing: a font whose letters have a margin in their cells (the
		// start menu's, for its glow) overlaps the cells by it, half of it on each side of a letter
		const auto& capital = loaded->data->letters['H'];
		const float top = 2.0f * (loaded->height - loaded->data->baseLine) - capital.topEdge;
		return { capital.leadingEdge - capital.spacing / 2.0f, top + capital.height / 2.0f };
	}

	float GetMaxDepth()
	{
		const float depth = StdCall<float>(0xA1DFB0);
		KeepCursorInPlace();
		return depth;
	}

	void ShowSettingsList()
	{
		CdeclCall(0x7D0700); // MenuButton:Settings
	}

	namespace
	{
		// StartMenu::pMe and its tiles (from 0x28) by index: StartMenuButton, and its Settings list
		constexpr UInt32 kStartMenu = 0x11DAAC0;
		constexpr int kStartMenuTile_Settings = 1;

		// The text of a button of the start menu: that of the game's text_box.xml, which interface mods' own versions
		// of it name the same
		Tile* GetStartMenuButtonText(StartMenuButton button)
		{
			auto* startMenu = *reinterpret_cast<char**>(kStartMenu);
			auto* tile = startMenu ? *reinterpret_cast<Tile**>(startMenu + 0x28 + 4 * static_cast<int>(button)) : nullptr;
			return FindTile(tile, "button_text");
		}
	}

	void HideSettingsList()
	{
		// StartMenu::Fade's trait argument for the tile's _alpha, and its default time
		constexpr UInt32 kTrait_Alpha = 0x80000000;
		constexpr float kDefaultTime = -1.0f;
		if (auto* startMenu = *reinterpret_cast<void**>(kStartMenu))
			for (const int tile : { kStartMenuTile_Settings, static_cast<int>(StartMenuButton::Back) })
				ThisStdCall(0x7D61E0, startMenu, tile, false, kTrait_Alpha, kDefaultTime);
	}

	UInt32 GetStartMenuColor()
	{
		// a tile is drawn in the color of the nearest tile above it that has one: a menu's tile has the HUD's
		for (auto* tile = GetStartMenuButtonText(StartMenuButton::Back); tile; tile = tile->parent)
		{
			if (const auto* value = tile->GetValue(Tile::kTileValue_systemcolor))
				return static_cast<UInt32>(value->num);
		}
		constexpr UInt32 kColor_HUD = 1;
		return kColor_HUD;
	}

	UInt32 GetStartMenuButtonFont()
	{
		const auto font = static_cast<UInt32>(GetFloat(GetStartMenuButtonText(StartMenuButton::Back), Tile::kTileValue_font));
		constexpr UInt32 kFont_StartMenu = 7;
		return font >= 1 && font <= kNumFonts ? font : kFont_StartMenu;
	}

	std::optional<TextPlace> GetStartMenuButtonPlace(StartMenuButton button)
	{
		auto* text = GetStartMenuButtonText(button);
		if (!text)
			return std::nullopt;
		// a text is drawn from its x to the right, around it, or up to it (Font::CreateText)
		constexpr float kJustify_Center = 2.0f;
		constexpr float kJustify_Right = 4.0f;
		const float justify = GetFloat(text, Tile::kTileValue_justify);
		const float width = GetFloat(text, Tile::kTileValue_width);
		const float fromX = justify == kJustify_Right ? 0.0f : justify == kJustify_Center ? width / 2.0f : width;
		const auto letters = GetLetterPlacement(static_cast<UInt32>(GetFloat(text, Tile::kTileValue_font)));
		// Tile::GetRealX, GetRealY: on the screen, x and y being relative to the tiles above
		return TextPlace{ ThisStdCall<float>(0xA013D0, text) + fromX + letters.left, ThisStdCall<float>(0xA01440, text) + letters.capsMiddle };
	}

	Menu::Menu()
	{
		ThisStdCall(0xA1C4A0, this);
	}

	void Menu::DestroyBase(Menu* menu)
	{
		ThisStdCall(0xA1C520, menu);
	}

	void Menu::SetMenuTile(Tile* tile)
	{
		ThisStdCall(0xA1DC70, this, tile, false);
	}

	void Menu::PrepForVisibility(bool stayHidden)
	{
		// asks for the depth again, now with this menu
		ThisStdCall(0xA1DC20, this, stayHidden);
		KeepCursorInPlace();
	}

	Tile* Menu::AddTileFromTemplate(Tile* parent, const char* templateName)
	{
		return ThisStdCall<Tile*>(0xA1DDB0, this, parent, templateName, 0);
	}

	void Menu::Close()
	{
		// the trait Menu::StartFadeOut (0xA1D910) checks to take the menu off the stack of menus that have the focus
		SetFloat(rootTile, 6002, 1.0f);
		ThisStdCall(0xA1D910, this);
	}

	void WriteHooks(UInt32 menuId, Menu* (*create)(), const char* optionName, void (*onOption)(), bool (*isOpen)())
	{
		s_menuId = menuId;
		s_create = create;
		s_optionName = optionName;
		s_onOption = onOption;
		s_isOpen = isOpen;

		if (*reinterpret_cast<UInt8*>(kCreateCaseIndices + menuId - kMinMenuId) != kDefaultCase)
		{
			_MESSAGE("kNVSE menu: menu ID %u is taken by another plugin, the menu is not available", menuId);
			return;
		}
		const auto caseEntry = kCreateCaseTable + 4 * kDefaultCase;
		s_defaultCase = *reinterpret_cast<UInt32*>(caseEntry);
		SafeWrite32(caseEntry, reinterpret_cast<UInt32>(CreateMenuDefaultCase));

		WriteRelCall(0x7CC96A, AddSettingsOptions, &s_addSettingsOption);
		WriteRelCall(0x7CBBFD, InitSettingsList, &s_initSettingsList);
		WriteRelCall(0x70E686, MainMenuIsActiveHook, &s_mainMenuIsActive);
	}
}
