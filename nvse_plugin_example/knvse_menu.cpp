#include "knvse_menu.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <new>
#include <utility>
#include <vector>

#include "bethesda/bethesda_types.h"
#include "GameAPI.h"
#include "game_types.h"
#include "menu_engine.h"
#include "menu_page.h"
#include "Utilities.h"
#include "utility.h"

namespace KnvseMenu
{
	namespace
	{
		// An ID not used by the game (the default case of MenuManager::CreateMenuByClass) or by Stewie's Tweaks (1069).
		constexpr UInt32 kMenuId = 1072;
		constexpr auto kXmlPath = R"(Data\Menus\kNVSE\knvse_menu.xml)";
		constexpr int kNumPages = 2;
		// rows a turn of the mouse wheel or a click on a scroll arrow moves a list by
		constexpr int kScrollStep = 3;

		// <id> of the tiles that are clicked (the lists themselves are 4 and 5, for the mouse wheel). Not 110 to 112:
		// those are the game's (&glow_branch;, &noglow_branch;, &pipboymenu;), and a tile of id 111 is drawn white, as
		// the search for a tile's <systemcolor> ends at it
		enum TileId : int
		{
			kId_Defaults = 6,
			kId_Back = 7,
			kId_Tab = 10, // 10-11
			kId_LeftRow = 100,
			kId_RightRow = 101,
			kId_Less = 102,
			kId_More = 103,
			kId_Check = 104,
			kId_ScrollUp = 105,
			kId_ScrollDown = 106,
			kId_ScrollMarker = 107,
			kId_ScrollPageUp = 108,
			kId_ScrollPageDown = 109,
		};

		struct Traits
		{
			UInt32 selected;
			UInt32 selectable;
			UInt32 dim;
			UInt32 arrows;
			UInt32 checkable;
			UInt32 checkColumn;
			UInt32 check;
			UInt32 indent;
			UInt32 active;
			// the menu's font and where it has its letters, then the same of Back and Defaults
			struct Letters
			{
				UInt32 font;
				UInt32 left;
				UInt32 capsMiddle;
			};
			Letters letters[2];
		};

		struct RowTile
		{
			Tile* row;
			Tile* text;
			Tile* value;
		};

		// One of the two lists: a fixed number of row tiles that show the rows from the scroll offset on
		struct ListView
		{
			Tile* pane = nullptr;
			Tile* rowParent = nullptr;
			Tile* scroll = nullptr;
			Tile* marker = nullptr;
			// where the scroll bar's marker moves: below its upper arrow, this high
			float trackTop = 0.0f;
			float trackHeight = 0.0f;
			std::vector<RowTile> tiles;
			std::vector<Row> rows;
			int selected = 0;
			int offset = 0;
			// the way the selection last moved: a heading is passed over that way
			int direction = 1;
			// the selection moved: the list scrolls to it when it is shown next. The wheel scrolls away from it
			bool reveal = true;

			int Count() const { return static_cast<int>(rows.size()); }
			int NumVisible() const { return static_cast<int>(tiles.size()); }
			// rows that Page Up / Down and a click on the scroll bar's track move by: one row stays in view
			int PageStep() const { return (std::max)(NumVisible() - 1, 1); }

			bool IsSelectable(int row) const
			{
				return row >= 0 && row < Count() && !rows[row].heading;
			}

			// the row itself, or off a heading: the next row the given way, else back
			int Resolve(int row, int step) const
			{
				if (!Count() || IsSelectable(row))
					return row;
				for (const int way : { step, -step })
				{
					int other = row;
					while (other >= 0 && other < Count() && !IsSelectable(other))
						other += way;
					if (IsSelectable(other))
						return other;
				}
				return row;
			}

			void Reset()
			{
				selected = 0;
				offset = 0;
				direction = 1;
				reveal = true;
			}

			// after the rows changed
			void ClampSelection()
			{
				selected = Resolve(std::clamp(selected, 0, (std::max)(Count() - 1, 0)), direction);
			}

			void Scroll(int step)
			{
				offset = std::clamp(offset + step, 0, (std::max)(Count() - NumVisible(), 0));
			}

			void ScrollToSelection()
			{
				// the heading right above the selection stays in view
				const int top = selected > 0 && selected < Count() && rows[selected - 1].heading ? selected - 1 : selected;
				if (top < offset)
					offset = top;
				else if (selected >= offset + NumVisible())
					offset = selected - NumVisible() + 1;
			}

			// the row a tile of this list shows, or -1
			int RowOf(const Tile* tile) const
			{
				const auto iter = std::ranges::find(tiles, tile, &RowTile::row);
				if (iter == tiles.end())
					return -1;
				const int row = offset + static_cast<int>(iter - tiles.begin());
				return row < Count() ? row : -1;
			}
		};

		class Menu final : public MenuEngine::Menu
		{
		public:
			static Menu* s_open;

			static MenuEngine::Menu* Create()
			{
				return new (GameHeapAlloc(sizeof(Menu))) Menu();
			}

			Menu()
			{
				id = kMenuId;
				pages[0] = MakeSettingsPage();
				pages[1] = MakeAnimationsPage();
			}

			// The game destroys the menu after it fades out, however it was closed. Pages keep their changes, and the
			// start menu behind goes back to its Settings list.
			void Destructor(bool free) override
			{
				if (s_open == this)
				{
					s_open = nullptr;
					MenuEngine::ShowSettingsList();
				}
				for (auto& page : pages)
					page->Close();
				std::destroy_at(this);
				DestroyBase(this);
				if (free)
					GameHeapFree(this);
			}

			UInt32 GetID() override
			{
				return kMenuId;
			}

			// After the XML was read: the tiles it has, the rows of the lists
			bool Init(Tile* tile)
			{
				traits = {
					MenuEngine::TraitId("_selected"), MenuEngine::TraitId("_selectable"), MenuEngine::TraitId("_dim"),
					MenuEngine::TraitId("_arrows"), MenuEngine::TraitId("_checkable"), MenuEngine::TraitId("_check_column"), MenuEngine::TraitId("_check"),
					MenuEngine::TraitId("_indent"), MenuEngine::TraitId("_active"),
					{ { MenuEngine::TraitId("_font"), MenuEngine::TraitId("_letters_left"), MenuEngine::TraitId("_caps_middle") },
						{ MenuEngine::TraitId("_button_font"), MenuEngine::TraitId("_button_letters_left"), MenuEngine::TraitId("_button_caps_middle") } }
				};
				// the XML places its texts by their letters, wherever their font has them
				for (const auto& letters : traits.letters)
				{
					const auto placement = MenuEngine::GetLetterPlacement(static_cast<UInt32>(MenuEngine::GetFloat(tile, letters.font)));
					MenuEngine::SetFloat(tile, letters.left, placement.left);
					MenuEngine::SetFloat(tile, letters.capsMiddle, placement.capsMiddle);
				}
				// Back and Defaults go where the start menu has its own. Back first: without a Defaults there the XML
				// has ours above Back
				const UInt32 x = MenuEngine::TraitId("_x"), y = MenuEngine::TraitId("_y"), margin = MenuEngine::TraitId("_horbuf");
				constexpr std::pair<const char*, MenuEngine::StartMenuButton> buttons[] = {
					{ "Back", MenuEngine::StartMenuButton::Back }, { "Defaults", MenuEngine::StartMenuButton::Defaults }
				};
				for (const auto& [name, button] : buttons)
				{
					auto* ours = MenuEngine::FindTile(tile, name);
					const auto place = MenuEngine::GetStartMenuButtonPlace(button);
					if (!ours || !place)
						continue;
					// the text ends half the margin left of the button's right edge (knvse_button.xml)
					MenuEngine::SetFloat(ours, x, place->right + MenuEngine::GetFloat(ours, margin) / 2.0f);
					MenuEngine::SetFloat(ours, y, place->capsMiddle - MenuEngine::GetFloat(ours, Tile::kTileValue_height) / 2.0f);
				}
				heading = MenuEngine::FindTile(tile, R"(Frame\RightPane\Title)");
				filterText = MenuEngine::FindTile(tile, R"(Frame\LeftPane\Filter)");
				description = MenuEngine::FindTile(tile, "Description");
				for (int i = 0; i < kNumPages; ++i)
					tabs[i] = MenuEngine::FindTile(tile, FormatString(R"(Frame\LeftPane\Tab%d)", i).c_str());
				const char* paneNames[] = { R"(Frame\LeftPane)", R"(Frame\RightPane)" };
				for (int side = 0; side < 2; ++side)
				{
					auto& list = lists[side];
					list.pane = MenuEngine::FindTile(tile, paneNames[side]);
					list.rowParent = MenuEngine::FindTile(list.pane, "Rows");
					list.scroll = MenuEngine::FindTile(list.pane, "Scroll");
					list.marker = MenuEngine::FindTile(list.scroll, "Marker");
					auto* arrow = MenuEngine::FindTile(list.scroll, "Up");
					if (!list.rowParent || !list.marker || !arrow)
						return false;
					list.trackTop = MenuEngine::GetFloat(arrow, Tile::kTileValue_height) + 2.0f;
					list.trackHeight = MenuEngine::GetFloat(list.scroll, Tile::kTileValue_height) - 2.0f * list.trackTop;
					const float height = MenuEngine::GetFloat(list.rowParent, Tile::kTileValue_height);
					for (int i = 0; ; ++i)
					{
						auto* row = AddTileFromTemplate(list.rowParent, "Row");
						auto* text = MenuEngine::FindTile(row, "Text");
						auto* value = MenuEngine::FindTile(row, "Value");
						if (!text || !value)
							return false;
						const float rowHeight = (std::max)(MenuEngine::GetFloat(row, Tile::kTileValue_height), 1.0f);
						MenuEngine::SetFloat(row, Tile::kTileValue_id, side == 0 ? kId_LeftRow : kId_RightRow);
						MenuEngine::SetFloat(row, Tile::kTileValue_y, static_cast<float>(i) * rowHeight);
						list.tiles.push_back({ row, text, value });
						if (static_cast<float>(i + 2) * rowHeight > height)
							break;
					}
				}
				return heading && filterText && description
					&& std::ranges::all_of(tabs, [](Tile* tab) { return tab != nullptr; });
			}

			void ShowPage(int page)
			{
				pageIndex = page;
				focus = Side::Left;
				filter.clear();
				for (auto& list : lists)
					list.Reset();
				Rebuild();
			}

			// Builds the page's rows again and shows them
			void Rebuild()
			{
				auto& page = *pages[pageIndex];
				const auto build = [&]
				{
					for (auto& list : lists)
						list.rows.clear();
					page.Build({ lists[0].selected, filter }, lists[0].rows, lists[1].rows);
				};
				build();
				// the left selection was on a heading or past the end: the right list shows what it moved to
				const int built = lists[0].selected;
				lists[0].ClampSelection();
				if (lists[0].selected != built)
					build();
				lists[1].ClampSelection();
				if (!lists[1].IsSelectable(lists[1].selected))
					focus = Side::Left;
				Show();
			}

			// Shows the rows and what is selected
			void Show()
			{
				const auto& page = *pages[pageIndex];
				for (int i = 0; i < kNumPages; ++i)
				{
					MenuEngine::SetString(tabs[i], Tile::kTileValue_string, pages[i]->GetTitle());
					MenuEngine::SetFloat(tabs[i], traits.active, i == pageIndex);
				}
				const auto title = page.GetHeading();
				MenuEngine::SetString(heading, Tile::kTileValue_string, title.c_str());
				MenuEngine::SetFloat(heading, Tile::kTileValue_visible, !title.empty());
				MenuEngine::SetString(filterText, Tile::kTileValue_string, filter.empty() ? "Type to search" : FormatString("Search: %s", filter.c_str()).c_str());
				MenuEngine::SetFloat(filterText, traits.dim, filter.empty());
				ShowRows(lists[0]);
				ShowRows(lists[1]);
				ShowDescription(focus, Selected().selected);
			}

			void ShowRows(ListView& list)
			{
				// the left list's selection is what the right list is about; the right list has one while the keys move it
				const bool showSelection = &list == &lists[0] || focus == Side::Right;
				if (list.reveal)
					list.ScrollToSelection();
				list.reveal = false;
				list.Scroll(0);
				// in a list with check boxes every row's text starts after them
				const bool hasChecks = std::ranges::any_of(list.rows, [](const Row& row) { return row.check != Row::Check::None; });
				for (int i = 0; i < list.NumVisible(); ++i)
				{
					const auto& tile = list.tiles[i];
					const int index = list.offset + i;
					const bool shown = index < list.Count();
					MenuEngine::SetFloat(tile.row, Tile::kTileValue_visible, shown);
					if (!shown)
						continue;
					const auto& row = list.rows[index];
					MenuEngine::SetString(tile.text, Tile::kTileValue_string, row.text.c_str());
					MenuEngine::SetString(tile.value, Tile::kTileValue_string, row.value.c_str());
					MenuEngine::SetFloat(tile.value, Tile::kTileValue_visible, !row.value.empty());
					MenuEngine::SetFloat(tile.row, traits.check, row.check == Row::Check::On ? 1.0f : row.check == Row::Check::Partly ? 2.0f : 0.0f);
					MenuEngine::SetFloat(tile.row, traits.checkable, row.check != Row::Check::None);
					MenuEngine::SetFloat(tile.row, traits.checkColumn, hasChecks);
					MenuEngine::SetFloat(tile.row, traits.arrows, static_cast<float>(row.arrows));
					MenuEngine::SetFloat(tile.row, traits.dim, row.dim);
					MenuEngine::SetFloat(tile.row, traits.indent, static_cast<float>(row.indent));
					MenuEngine::SetFloat(tile.row, traits.selectable, !row.heading);
					MenuEngine::SetFloat(tile.row, traits.selected, showSelection && index == list.selected && !row.heading);
				}
				// the scroll bar's marker: where the rows shown are among all, unless the mouse holds it
				const int hidden = list.Count() - list.NumVisible();
				MenuEngine::SetFloat(list.scroll, Tile::kTileValue_visible, hidden > 0);
				if (hidden > 0)
				{
					const float length = (std::max)(list.trackHeight * static_cast<float>(list.NumVisible()) / static_cast<float>(list.Count()), 16.0f);
					MenuEngine::SetFloat(list.marker, Tile::kTileValue_height, length);
					if (&list != dragged)
						MenuEngine::SetFloat(list.marker, Tile::kTileValue_y,
							list.trackTop + (list.trackHeight - length) * static_cast<float>(list.offset) / static_cast<float>(hidden));
				}
			}

			void ShowDescription(Side side, int row)
			{
				const auto& list = lists[static_cast<int>(side)];
				const auto text = list.IsSelectable(row) ? pages[pageIndex]->Describe(side, row) : std::string();
				MenuEngine::SetString(description, Tile::kTileValue_string, text.c_str());
			}

			ListView& Selected()
			{
				return lists[static_cast<int>(focus)];
			}

			void Select(Side side, int row, int direction = 1)
			{
				auto& list = lists[static_cast<int>(side)];
				row = list.Resolve(row, direction);
				const bool leftChanged = side == Side::Left && row != list.selected;
				focus = side;
				list.selected = row;
				list.direction = direction;
				list.reveal = true;
				if (leftChanged)
				{
					lists[1].Reset();
					Rebuild();
				}
				else
					Show();
			}

			void Activate(Side side, int row)
			{
				if (pages[pageIndex]->Activate(side, row))
					Rebuild();
			}

			void Adjust(Side side, int row, int direction)
			{
				auto& list = lists[static_cast<int>(side)];
				int selected = row;
				if (!pages[pageIndex]->Adjust(side, row, direction, selected))
					return;
				list.selected = selected;
				list.reveal = true;
				Rebuild();
			}

			void Reset(Side side, int row)
			{
				if (pages[pageIndex]->Reset(side, row))
					Rebuild();
			}

			// the list and row of a row tile or of one of its children
			std::pair<Side, int> Locate(Tile* tile) const
			{
				for (; tile; tile = tile->parent)
				{
					for (int side = 0; side < 2; ++side)
					{
						if (const int row = lists[side].RowOf(tile); row >= 0)
							return { static_cast<Side>(side), row };
					}
				}
				return { Side::Left, -1 };
			}

			// the list a tile is in, or null
			ListView* ListOf(Tile* tile)
			{
				for (; tile; tile = tile->parent)
				{
					for (auto& list : lists)
					{
						if (tile == list.pane)
							return &list;
					}
				}
				return nullptr;
			}

			void Scroll(Tile* tile, int step)
			{
				auto* list = ListOf(tile);
				if (!list)
					return;
				list->Scroll(step);
				ShowRows(*list);
			}

			// The marker of the list's scroll bar follows the mouse that holds it, and the list the marker
			void DragMarker()
			{
				auto& list = *dragged;
				// the game ends a drag by forgetting where it began
				if (MenuEngine::GetFloat(list.marker, Tile::kTileValue_dragstarty) < 0.0f)
				{
					dragged = nullptr;
					ShowRows(list);
					return;
				}
				const int hidden = list.Count() - list.NumVisible();
				const float room = list.trackHeight - MenuEngine::GetFloat(list.marker, Tile::kTileValue_height);
				if (hidden <= 0 || room <= 0.0f)
					return;
				const float y = std::clamp(MenuEngine::GetFloat(list.marker, Tile::kTileValue_dragy)
					- MenuEngine::GetFloat(list.marker, Tile::kTileValue_dragoffsety) - list.trackTop, 0.0f, room);
				MenuEngine::SetFloat(list.marker, Tile::kTileValue_y, list.trackTop + y);
				const int offset = static_cast<int>(std::lround(y / room * static_cast<float>(hidden)));
				if (offset == list.offset)
					return;
				list.offset = offset;
				ShowRows(list);
			}

			// The game begins to drag a tile that is <draggable> right after this
			void HandleLeftClickPress(UInt32 tileId, Tile* tile) override
			{
				if (tileId == kId_ScrollMarker)
					dragged = ListOf(tile);
			}

			void HandleClick(SInt32 tileId, Tile* tile) override
			{
				switch (tileId)
				{
				case kId_Back:
					Close();
					return;
				case kId_Defaults:
					Reset(Side::Left, lists[0].selected);
					return;
				case kId_ScrollUp:
				case kId_ScrollDown:
					Scroll(tile, tileId == kId_ScrollUp ? -kScrollStep : kScrollStep);
					return;
				case kId_ScrollPageUp:
				case kId_ScrollPageDown:
					if (const auto* list = ListOf(tile))
						Scroll(tile, tileId == kId_ScrollPageUp ? -list->PageStep() : list->PageStep());
					return;
				case kId_LeftRow:
				case kId_RightRow:
				case kId_Check:
				case kId_Less:
				case kId_More:
				{
					const auto [side, row] = Locate(tile);
					if (row < 0)
						return;
					Select(side, row);
					if (tileId == kId_Check)
						Activate(side, row);
					else if (tileId == kId_Less || tileId == kId_More)
						Adjust(side, row, tileId == kId_More ? 1 : -1);
					return;
				}
				default:
					break;
				}
				if (tileId >= kId_Tab && tileId < kId_Tab + kNumPages)
					ShowPage(tileId - kId_Tab);
			}

			void HandleMouseover(UInt32 tileId, Tile* tile) override
			{
				if (tileId == kId_LeftRow || tileId == kId_RightRow || tileId == kId_Check || tileId == kId_Less || tileId == kId_More)
				{
					const auto [side, row] = Locate(tile);
					if (row >= 0)
						ShowDescription(side, row);
				}
			}

			void HandleUnmouseover(UInt32 tileId, Tile* tile) override
			{
				ShowDescription(focus, Selected().selected);
			}

			void HandleMousewheel(UInt32 tileId, Tile* tile) override
			{
				Scroll(tile, MenuEngine::GetMouseWheel() > 0 ? -kScrollStep : kScrollStep);
			}

			bool HandleSpecialKeyInput(int key, float keyState) override
			{
				auto& list = Selected();
				const int pageStep = list.PageStep();
				switch (key)
				{
				case MenuEngine::kKey_Up:
				case MenuEngine::kKey_Down:
				case MenuEngine::kKey_PageUp:
				case MenuEngine::kKey_PageDown:
				{
					const int step = key == MenuEngine::kKey_Up ? -1 : key == MenuEngine::kKey_Down ? 1 : key == MenuEngine::kKey_PageUp ? -pageStep : pageStep;
					if (list.Count())
						Select(focus, std::clamp(list.selected + step, 0, list.Count() - 1), step < 0 ? -1 : 1);
					return true;
				}
				case MenuEngine::kKey_Left:
				case MenuEngine::kKey_Right:
				{
					const int direction = key == MenuEngine::kKey_Right ? 1 : -1;
					const auto other = direction > 0 ? Side::Right : Side::Left;
					if (list.IsSelectable(list.selected) && list.rows[list.selected].arrows == Row::Arrows::Value)
						Adjust(focus, list.selected, direction);
					else if (focus != other && lists[static_cast<int>(other)].Count())
						Select(other, lists[static_cast<int>(other)].selected);
					return true;
				}
				case MenuEngine::kKey_Enter:
				case MenuEngine::kKey_Space:
					if (list.IsSelectable(list.selected))
					{
						list.reveal = true;
						Activate(focus, list.selected);
					}
					return true;
				case MenuEngine::kKey_Tab:
				case MenuEngine::kKey_ShiftRight:
					ShowPage((pageIndex + 1) % kNumPages);
					return true;
				case MenuEngine::kKey_ShiftLeft:
					ShowPage((pageIndex + kNumPages - 1) % kNumPages);
					return true;
				default:
					return false;
				}
			}

			bool HandleKeyboardInput(UInt32 input) override
			{
				switch (input)
				{
				case MenuEngine::kInput_Backspace:
					if (!filter.empty())
					{
						filter.pop_back();
						ShowFiltered();
					}
					return true;
				case MenuEngine::kInput_Delete:
					if (const auto& list = Selected(); list.IsSelectable(list.selected))
						Reset(focus, list.selected);
					return true;
				default:
					break;
				}
				if (input >= 0x20 && input < 0x7F && filter.size() < 40)
				{
					filter.push_back(static_cast<char>(input));
					ShowFiltered();
					return true;
				}
				return false;
			}

			void Update() override
			{
				if (MenuEngine::IsEscapePressed())
					Close();
				else if (dragged)
					DragMarker();
			}

		private:
			void ShowFiltered()
			{
				focus = Side::Left;
				for (auto& list : lists)
					list.Reset();
				Rebuild();
			}

			std::array<std::unique_ptr<Page>, kNumPages> pages;
			std::array<ListView, 2> lists;
			int pageIndex = 0;
			Side focus = Side::Left;
			// the list whose scroll bar's marker the mouse holds
			ListView* dragged = nullptr;
			std::string filter;
			Traits traits{};
			Tile* heading = nullptr;
			Tile* filterText = nullptr;
			Tile* description = nullptr;
			std::array<Tile*, kNumPages> tabs{};
		};

		Menu* Menu::s_open = nullptr;

		// Logged, and shown in a message box: the console can't be seen from the start menu
		void ReportError(const std::string& message)
		{
			ERROR_LOG(message);
			ShowMessageBox(message.c_str(), 0, 0, nullptr, 0, 0x17, 0.0f, 0.0f, "OK", nullptr);
		}

		// Whether the menu is open now
		bool Open()
		{
			// With UI Organizer a missing file crashes Tile::ReadFile: its parse hook (0xA01B87) returns no data, which
			// ReadFile dereferences. Users who copy only the DLL have no XML.
			if (!FileFinder::Exists(kXmlPath, ARCHIVE_TYPE_MISC))
			{
				ReportError(FormatString("kNVSE: %s is missing. Install the whole kNVSE archive (its menus folder), not only the DLL.", kXmlPath));
				return false;
			}
			// What the XML's entities stand for: the menu's class, and the color of the start menu, which the tiles take
			// as they are made
			MenuEngine::RegisterEntity("&kNVSEMenu;", kMenuId);
			MenuEngine::RegisterEntity("&kNVSEMenuColor;", MenuEngine::GetStartMenuColor());
			MenuEngine::RegisterEntity("&kNVSEMenuButtonFont;", MenuEngine::GetStartMenuButtonFont());
			if (auto* existing = MenuEngine::GetMenuTile(kMenuId))
				existing->Destroy(true);
			const float depth = MenuEngine::GetMaxDepth();
			auto* tile = MenuEngine::ReadMenuXML(kXmlPath);
			auto* menu = tile ? reinterpret_cast<MenuEngine::Menu*>(static_cast<TileMenu*>(tile)->menu) : nullptr;
			if (!menu || menu->GetID() != kMenuId)
			{
				ReportError(FormatString("kNVSE: the menu could not be loaded from %s", kXmlPath));
				return false;
			}
			auto* knvseMenu = static_cast<Menu*>(menu);
			knvseMenu->SetMenuTile(tile);
			if (!knvseMenu->Init(tile))
			{
				ReportError(FormatString("kNVSE: %s lacks tiles the menu needs. Install the menus folder of the same kNVSE version.", kXmlPath));
				knvseMenu->Close();
				return false;
			}
			MenuEngine::SetFloat(tile, Tile::kTileValue_depth, depth);
			Menu::s_open = knvseMenu;
			knvseMenu->ShowPage(0);
			knvseMenu->PrepForVisibility(false);
			return true;
		}

		// The start menu waits behind as for its own settings, but without its Settings list, which this menu is over,
		// and its Back: this menu's is in its place, and an interface mod may draw the start menu's elsewhere
		void OnSettingsOption()
		{
			if (Open())
				MenuEngine::HideSettingsList();
			else
				MenuEngine::ShowSettingsList();
		}

		bool IsOpenHook()
		{
			return Menu::s_open != nullptr;
		}
	}

	void WriteHooks()
	{
		MenuEngine::WriteHooks(kMenuId, Menu::Create, "kNVSE", OnSettingsOption, IsOpenHook);
	}

	bool IsOpen()
	{
		return Menu::s_open != nullptr;
	}
}
