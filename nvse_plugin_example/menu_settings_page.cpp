#include <algorithm>
#include <cmath>
#include <format>

#include "GameAPI.h"
#include "menu_page.h"
#include "settings.h"
#include "string_view_util.h"

namespace KnvseMenu
{
	namespace
	{
		// The settings of kNVSE.ini by category: changed in memory at once (Setting::apply says when they take
		// effect), saved to the INI when the menu closes. Text settings are edited in the INI only
		class SettingsPage final : public Page
		{
		public:
			const char* GetTitle() const override { return "Settings"; }

			void Build(const Context& context, std::vector<Row>& left, std::vector<Row>& right) override
			{
				// those with a setting the filter matches
				categories.clear();
				for (const auto* category : Settings::Categories())
				{
					if (std::ranges::any_of(Settings::All(), [&](const Settings::Setting& setting) { return IsShown(setting, category, context.filter); }))
						categories.push_back(category);
				}
				for (const auto* category : categories)
					left.push_back({ .text = category });

				shown.clear();
				selectedCategory = context.leftRow < static_cast<int>(categories.size()) ? categories[context.leftRow] : nullptr;
				for (const auto& setting : Settings::All())
				{
					if (!IsShown(setting, selectedCategory, context.filter))
						continue;
					shown.push_back(&setting);
					Row row{ .text = setting.label, .dim = !Settings::IsRequirementMet(setting) };
					if (setting.IsBool())
						row.check = Settings::GetNumber(setting) != 0.0 ? Row::Check::On : Row::Check::Off;
					else
					{
						row.value = GetValueText(setting);
						row.arrows = Row::Arrows::Value;
					}
					right.push_back(std::move(row));
				}
			}

			std::string GetHeading() const override
			{
				return selectedCategory ? selectedCategory : "";
			}

			std::string Describe(Side side, int row) const override
			{
				const auto* shownSetting = Shown(side, row);
				if (!shownSetting)
					return {};
				const auto& setting = *shownSetting;
				// its summary, and on a second line what it takes to be in effect
				std::string text = setting.summary;
				const char* separator = "\n";
				if (const auto missing = MissingRequirements(setting); !missing.empty())
				{
					text += std::format("{}Requires {}.", separator, missing);
					separator = " ";
				}
				switch (setting.apply)
				{
				case Settings::Apply::Live:
					break;
				case Settings::Apply::NewAnimations:
					text += std::format("{}Applies to animations loaded after the change.", separator);
					break;
				case Settings::Apply::RestartToEnable:
					text += std::format("{}Enabling requires a restart.", separator);
					break;
				case Settings::Apply::Restart:
					text += std::format("{}Requires a restart.", separator);
					break;
				}
				return text;
			}

			bool Activate(Side side, int row) override
			{
				const auto* setting = Shown(side, row);
				if (!setting || !setting->IsBool())
					return false;
				Settings::SetNumber(*setting, Settings::GetNumber(*setting) == 0.0);
				Settings::MarkEdited(*setting);
				return true;
			}

			bool Adjust(Side side, int row, int direction, int& selectedRow) override
			{
				const auto* shownSetting = Shown(side, row);
				if (!shownSetting)
					return false;
				const auto& setting = *shownSetting;
				if (setting.IsBool())
					return Activate(side, row);
				const double step = setting.step > 0.0 ? setting.step : std::holds_alternative<float*>(setting.value) ? (setting.max - setting.min) / 20.0 : 1.0;
				// on the grid of steps, so that a value typed into the INI comes back to it
				const double value = Settings::GetNumber(setting);
				const double next = std::round(value / step + direction) * step;
				Settings::SetNumber(setting, next);
				Settings::MarkEdited(setting);
				return true;
			}

			// a setting, or on the left every setting of the category
			bool Reset(Side side, int row) override
			{
				if (side == Side::Right)
				{
					const auto* setting = Shown(side, row);
					if (!setting)
						return false;
					ResetSetting(*setting);
					return true;
				}
				if (row < 0 || row >= static_cast<int>(categories.size()))
					return false;
				for (const auto& setting : Settings::All())
				{
					if (IsShown(setting, categories[row], {}))
						ResetSetting(setting);
				}
				return true;
			}

			void Close() override
			{
				Settings::Save();
				const bool restart = std::ranges::any_of(Settings::All(), [](const Settings::Setting& setting)
				{
					return Settings::WasEdited(setting) && Settings::NeedsRestart(setting);
				});
				if (restart)
					QueueUIMessage("kNVSE: Restart the game to apply your changes.", 0, nullptr, nullptr, 4.0f, false);
			}

		private:
			// The setting of a row of the right list; null for the left list or a row the filter left empty
			const Settings::Setting* Shown(Side side, int row) const
			{
				if (side != Side::Right || row < 0 || row >= static_cast<int>(shown.size()))
					return nullptr;
				return shown[row];
			}

			static bool IsShown(const Settings::Setting& setting, const char* category, std::string_view filter)
			{
				return setting.category == category && !setting.IsString()
					&& (filter.empty() || sv::contains_ci(setting.label, filter) || sv::contains_ci(setting.key, filter)
						|| sv::contains_ci(setting.summary, filter));
			}

			// A value's name where it has one, else the number
			static std::string GetValueText(const Settings::Setting& setting)
			{
				const auto index = static_cast<size_t>(std::lround(Settings::GetNumber(setting) - setting.min));
				return index < setting.valueNames.size() ? setting.valueNames[index] : Settings::GetText(setting);
			}

			static void ResetSetting(const Settings::Setting& setting)
			{
				Settings::ResetToDefault(setting);
				Settings::MarkEdited(setting);
			}

			static std::string MissingRequirements(const Settings::Setting& setting)
			{
				std::string missing;
				for (const auto* key : setting.requirements)
				{
					const auto* required = key ? Settings::Find(key) : nullptr;
					if (required && Settings::GetNumber(*required) == 0.0)
						missing += missing.empty() ? required->label : std::format(" and {}", required->label);
				}
				return missing;
			}

			std::vector<const char*> categories;
			const char* selectedCategory = nullptr;
			std::vector<const Settings::Setting*> shown;
		};
	}

	std::unique_ptr<Page> MakeSettingsPage()
	{
		return std::make_unique<SettingsPage>();
	}
}
