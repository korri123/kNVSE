#include <algorithm>
#include <format>
#include <map>
#include <ranges>
#include <tuple>
#include <unordered_map>

#include "anim_overrides.h"
#include "GameData.h"
#include "GameObjects.h"
#include "menu_page.h"
#include "override_prefs.h"
#include "string_view_util.h"
#include "utility.h"

namespace KnvseMenu
{
	namespace
	{
		// What a set is registered for, as the menu groups it
		enum class Category : UInt8
		{
			Everyone,
			Weapons,
			NPCs,
			Creatures,
			Races,
			Actors,
			Mods,
			Other,
			Count,
		};

		constexpr const char* kCategoryNames[] = { "Global", "Weapons", "NPCs", "Creatures", "Races", "Actors", "Mods", "Other" };
		static_assert(std::size(kCategoryNames) == static_cast<size_t>(Category::Count));

		Category CategoryOf(UInt32 identifier, bool isModIndex)
		{
			if (isModIndex)
				return identifier == Overrides::kEveryone ? Category::Everyone : Category::Mods;
			const auto* form = LookupFormByID(identifier);
			if (!form)
				return Category::Other;
			switch (form->typeID)
			{
			case kFormType_TESObjectWEAP: return Category::Weapons;
			case kFormType_TESNPC: return Category::NPCs;
			case kFormType_TESCreature: return Category::Creatures;
			case kFormType_TESRace: return Category::Races;
			case kFormType_Character: case kFormType_Creature: return Category::Actors;
			default: return Category::Other;
			}
		}

		// What sets are registered for, by its name: a form's, a mod's, "Global" for everyone's
		std::string NameOf(UInt32 identifier, bool isModIndex)
		{
			if (isModIndex)
			{
				if (identifier == Overrides::kEveryone)
					return kCategoryNames[static_cast<size_t>(Category::Everyone)];
				const char* modName = DataHandler::Get()->GetNthModName(identifier);
				return modName ? modName : "?";
			}
			auto* form = LookupFormByID(identifier);
			const char* name = form ? form->GetTheName() : nullptr;
			if (form && (!name || !*name))
				name = form->GetName();
			return name && *name ? name : std::format("{:08X}", identifier);
		}

		std::string DescribeOrigin(const OverrideOrigin& origin)
		{
			switch (origin.kind)
			{
			case OverrideOrigin::Kind::ModFolder:
				return std::format(R"(AnimGroupOverride\{})", origin.name);
			case OverrideOrigin::Kind::Json:
				return std::format(R"(AnimGroupOverride\{} ({}))", origin.name, origin.jsonFile);
			case OverrideOrigin::Kind::Script:
				return std::format("Script of {}", std::string_view(origin.name).substr(std::string_view("script: ").size()));
			case OverrideOrigin::Kind::Plugin:
				return "Another plugin";
			}
			return {};
		}

		const char* DescribeFolderCondition(FolderCondition condition)
		{
			switch (condition)
			{
			case FolderCondition::Male: return "Male";
			case FolderCondition::Female: return "Female";
			case FolderCondition::Mod1: return "Mod 1";
			case FolderCondition::Mod2: return "Mod 2";
			case FolderCondition::Mod3: return "Mod 3";
			case FolderCondition::Hurt: return "Hurt";
			case FolderCondition::Human: return "Human";
			default: return nullptr;
			}
		}

		bool IsPlayable(const SavedAnims& set)
		{
			return set.IsEnabled() && !set.conditionFailed.load(std::memory_order_relaxed);
		}

		std::string_view PathOf(const SavedAnims& set)
		{
			return !set.anims.empty() ? set.anims[0].path : set.additiveAnimPath;
		}

		// "1st Person, Female": the form is the one shown, the row has the animation's name
		std::string DescribePerspective(const Overrides::SetView& view)
		{
			const char* folder = DescribeFolderCondition(view.set->folderCondition);
			return std::format("{} Person{}{}", view.firstPerson ? "1st" : "3rd", folder ? ", " : "", folder ? folder : "");
		}

		Row::Check FilesCheck(const SavedAnims& set)
		{
			if (set.anims.empty())
				return Row::Check::None;
			const auto enabledFiles = std::ranges::count_if(set.anims, [&](const AnimPath& anim) { return set.IsFileEnabled(anim); });
			return enabledFiles == static_cast<long>(set.anims.size()) ? Row::Check::On : enabledFiles ? Row::Check::Partly : Row::Check::Off;
		}

		bool SetMatches(const SavedAnims& set, std::string_view filter)
		{
			return std::ranges::any_of(set.anims, [&](const AnimPath& anim) { return sv::contains_ci(anim.path, filter); })
				|| (!set.additiveAnimPath.empty() && sv::contains_ci(set.additiveAnimPath, filter));
		}

		// What the registry has, by form (what sets are registered for) and source, made again after it changed
		class Catalog
		{
		public:
			// The sets of one origin for one form
			struct Source
			{
				const OverrideOrigin* origin = nullptr;
				// by file name, then point of view
				std::vector<Overrides::SetView> sets;
				int formRank = 0;
				int originRank = 0;
				UInt32 latest = 0;
				// disabled by the user for this form
				bool formDisabled = false;
				// whether a set of its may play that no other origin's set is tried before without a condition
				bool plays = false;

				bool IsOff() const { return formDisabled || origin->userDisabled.load(std::memory_order_relaxed); }
			};

			struct Form
			{
				UInt32 identifier = 0;
				bool isModIndex = false;
				Category category = Category::Other;
				std::string name;
				// OverridePrefs' key
				std::string key;
				// in the order they are tried for the form
				std::vector<Source> sources;
			};

			// Where a set is in its stack
			struct Status
			{
				bool playable = false;
				// the first set of another origin tried before it that plays whenever it would, else the first that
				// plays at some of those times
				const SavedAnims* above = nullptr;
				// above plays whenever this set would: this one never does
				bool overridden = false;
			};

			// in category and name order
			std::vector<Form> forms;

			void Update()
			{
				if (generation == Overrides::Generation())
					return;
				generation = Overrides::Generation();
				forms.clear();
				stacks.clear();
				pathForms.clear();
				std::map<std::pair<UInt32, bool>, size_t> formIndices;
				Overrides::ForEachSet([&](const Overrides::SetView& view)
				{
					const auto& set = *view.set;
					if (!set.origin)
						return;
					const auto [formIter, newForm] = formIndices.try_emplace({ view.identifier, view.isModIndex }, forms.size());
					if (newForm)
						forms.push_back({ .identifier = view.identifier, .isModIndex = view.isModIndex });
					auto& form = forms[formIter->second];
					auto source = std::ranges::find(form.sources, set.origin, &Source::origin);
					if (source == form.sources.end())
						source = form.sources.insert(form.sources.end(), Source{ .origin = set.origin });
					source->sets.push_back(view);
					// the same for every set of the origin and form
					source->formRank = set.formRank;
					source->originRank = set.origin->rank;
					source->formDisabled = set.formDisabled.load(std::memory_order_relaxed);
					source->latest = (std::max)(source->latest, set.sequence);

					stacks[{ view.identifier, view.isModIndex, view.firstPerson, view.groupId }].push_back(view);
					const std::pair formId(view.identifier, view.isModIndex);
					for (const auto& anim : set.anims)
					{
						auto& users = pathForms[anim.path];
						if (std::ranges::find(users, formId) == users.end())
							users.push_back(formId);
					}
				});
				for (auto& stack : stacks | std::views::values)
					std::ranges::sort(stack, {}, &Overrides::SetView::stackPosition);

				for (auto& form : forms)
				{
					form.category = CategoryOf(form.identifier, form.isModIndex);
					form.name = NameOf(form.identifier, form.isModIndex);
					form.key = Overrides::FormKey(form.identifier, form.isModIndex);
					std::ranges::sort(form.sources, [](const Source& a, const Source& b)
					{
						return std::tuple(a.formRank, a.originRank, a.latest) > std::tuple(b.formRank, b.originRank, b.latest);
					});
					for (auto& source : form.sources)
					{
						std::ranges::sort(source.sets, [](const Overrides::SetView& a, const Overrides::SetView& b)
						{
							return std::tuple(sv::get_file_stem(PathOf(*a.set)), a.firstPerson, a.set->folderCondition)
								< std::tuple(sv::get_file_stem(PathOf(*b.set)), b.firstPerson, b.set->folderCondition);
						});
						source.plays = std::ranges::any_of(source.sets, [&](const Overrides::SetView& view)
						{
							const auto status = StatusOf(view);
							return status.playable && !status.overridden;
						});
					}
				}
				std::ranges::sort(forms, [](const Form& a, const Form& b)
				{
					if (a.category != b.category)
						return a.category < b.category;
					const auto nameA = ToLower(a.name);
					const auto nameB = ToLower(b.name);
					return nameA != nameB ? nameA < nameB : a.identifier < b.identifier;
				});
			}

			Status StatusOf(const Overrides::SetView& view) const
			{
				Status status{ .playable = IsPlayable(*view.set) };
				if (!status.playable)
					return status;
				for (const auto& other : stacks.at({ view.identifier, view.isModIndex, view.firstPerson, view.groupId }))
				{
					if (other.set == view.set)
						break;
					if (other.set->origin == view.set->origin || !IsPlayable(*other.set))
						continue;
					if (Covers(*other.set, *view.set))
					{
						status.above = other.set;
						status.overridden = true;
						break;
					}
					if (!status.above)
						status.above = other.set;
				}
				return status;
			}

			// how many forms have sets with the file
			size_t NumFormsUsing(std::string_view path) const
			{
				const auto iter = pathForms.find(path);
				return iter != pathForms.end() ? iter->second.size() : 0;
			}

			bool IsRegistered(std::string_view path) const
			{
				return pathForms.contains(path);
			}

		private:
			// Whether the set plays whenever the other would: no script condition, and a subfolder that holds when the
			// other's does
			static bool Covers(const SavedAnims& set, const SavedAnims& other)
			{
				return set.conditionScriptText.empty() && !set.conditionScript.load(std::memory_order_relaxed)
					&& (set.folderCondition == FolderCondition::None || set.folderCondition == other.folderCondition);
			}

			using StackKey = std::tuple<UInt32, bool, bool, UInt16>;

			UInt32 generation = 0;
			// the sets of each stack, the one tried first first
			std::map<StackKey, std::vector<Overrides::SetView>> stacks;
			// pooled path -> the forms (identifier, is mod index) it is registered for
			std::unordered_map<std::string_view, std::vector<std::pair<UInt32, bool>>> pathForms;
		};

		std::string DescribeForm(const Catalog::Form& form)
		{
			switch (form.category)
			{
			case Category::Everyone: return "Every actor";
			case Category::Mods: return std::format("Every form of {}", form.name);
			default: return std::format("Form ID {:08X}", form.identifier);
			}
		}

		// A file's path with its source's folder as it is on disk: paths are kept in lower case
		std::string DescribePath(const OverrideOrigin& origin, std::string_view path)
		{
			const auto folder = std::format(R"(animgroupoverride\{}\)", origin.name);
			if (sv::starts_with_ci(path, folder))
				return std::format(R"(AnimGroupOverride\{}\{})", origin.name, path.substr(folder.size()));
			return std::string(path);
		}

		std::string DescribeSet(const Catalog& catalog, const Overrides::SetView& view)
		{
			const auto& set = *view.set;
			auto text = set.anims.size() > 1 ? std::format("{} variants, {}", set.anims.size(), set.hasOrder ? "played in order" : "picked at random")
				: DescribePath(*set.origin, PathOf(set));
			if (const auto status = catalog.StatusOf(view); status.above)
			{
				const auto& name = status.above->origin ? status.above->origin->name : "?";
				text += status.overridden ? std::format("\nOverridden by {}.", name) : std::format("\nOverridden by {} when its condition is met.", name);
			}
			if (set.disabled.load(std::memory_order_relaxed))
				text += "\nDisabled by a script.";
			if (set.conditionFailed.load(std::memory_order_relaxed))
				text += "\nIts condition failed to compile.";
			else if (!set.conditionScriptText.empty())
				text += std::format("\nCondition: {}", set.conditionScriptText);
			return text;
		}

		std::string DescribeFile(const Catalog& catalog, const OverrideOrigin& origin, std::string_view path)
		{
			auto text = DescribePath(origin, path);
			if (const auto numForms = catalog.NumFormsUsing(path); numForms > 1)
				text += std::format("\nShared with {} other {}.", numForms - 1, numForms == 2 ? "form" : "forms");
			return text;
		}

		// A base aim or attack file goes with its up and down files (their variant is picked by the base's)
		void SetFileEnabled(const Catalog& catalog, std::string_view path, bool enabled)
		{
			OverridePrefs::SetFileDisabled(path, !enabled);
			const auto extension = path.rfind('.');
			if (extension == std::string_view::npos)
				return;
			for (const auto* suffix : { "up", "down" })
			{
				const auto sibling = std::format("{}{}{}", path.substr(0, extension), suffix, path.substr(extension));
				if (catalog.IsRegistered(sibling))
					OverridePrefs::SetFileDisabled(sibling, !enabled);
			}
		}

		// all on, else all off
		void ToggleFiles(const Catalog& catalog, const SavedAnims& set)
		{
			const bool allEnabled = std::ranges::all_of(set.anims, [&](const AnimPath& anim) { return set.IsFileEnabled(anim); });
			for (const auto& anim : set.anims)
				SetFileEnabled(catalog, anim.path, !allEnabled);
		}

		// The forms AnimGroupOverride animations are registered for (weapons, actors, races, a mod's forms, everyone),
		// and for the one selected the sources that animate it (a folder, a script's mod) in the order they are tried,
		// with their animations and files. Per form the user orders the sources and turns them off
		// (OverridePrefs::FormPrefs): one author's animations for a weapon over another's
		class AnimationsPage final : public Page
		{
		public:
			const char* GetTitle() const override { return "Animations"; }

			void Build(const Context& context, std::vector<Row>& left, std::vector<Row>& right) override
			{
				catalog.Update();
				leftRows.clear();
				const auto filter = context.filter;
				for (size_t category = 0; category < static_cast<size_t>(Category::Count); ++category)
				{
					// everyone's sets are one form: no heading over it
					const bool headed = category != static_cast<size_t>(Category::Everyone);
					bool any = false;
					for (size_t formIndex = 0; formIndex < catalog.forms.size(); ++formIndex)
					{
						const auto& form = catalog.forms[formIndex];
						if (static_cast<size_t>(form.category) != category || !Matches(form, filter))
							continue;
						if (!any && headed)
						{
							left.push_back({ .text = kCategoryNames[category], .dim = true, .heading = true });
							leftRows.push_back(-1);
						}
						any = true;
						// the number of sources where there is a choice between them, as the game's lists count items
						left.push_back({ .text = form.sources.size() > 1 ? std::format("{} ({})", form.name, form.sources.size()) : form.name,
							.dim = std::ranges::none_of(form.sources, &Catalog::Source::plays), .indent = headed });
						leftRows.push_back(static_cast<int>(formIndex));
					}
				}
				if (leftRows.empty())
				{
					left.push_back({ .text = filter.empty() ? "No animations installed" : "No matches", .dim = true, .heading = true });
					leftRows.push_back(-1);
				}

				rightRows.clear();
				sourceRows.clear();
				selectedForm = context.leftRow < static_cast<int>(leftRows.size()) && leftRows[context.leftRow] >= 0
					? &catalog.forms[leftRows[context.leftRow]] : nullptr;
				if (!selectedForm)
					return;
				const auto& form = *selectedForm;
				const bool showAll = filter.empty() || sv::contains_ci(form.name, filter);
				sourceRows.assign(form.sources.size(), -1);
				for (size_t sourceIndex = 0; sourceIndex < form.sources.size(); ++sourceIndex)
				{
					const auto& source = form.sources[sourceIndex];
					const bool showSets = showAll || sv::contains_ci(source.origin->name, filter);
					if (!showSets && std::ranges::none_of(source.sets, [&](const Overrides::SetView& view) { return SetMatches(*view.set, filter); }))
						continue;
					sourceRows[sourceIndex] = static_cast<int>(right.size());
					right.push_back({ .text = source.origin->name, .check = source.IsOff() ? Row::Check::Off : Row::Check::On,
						.arrows = form.sources.size() > 1 ? Row::Arrows::Order : Row::Arrows::None, .dim = !source.plays });
					rightRows.push_back({ sourceIndex, -1, kSetRow });
					for (size_t setIndex = 0; setIndex < source.sets.size(); ++setIndex)
					{
						const auto& view = source.sets[setIndex];
						const auto& set = *view.set;
						if (!showSets && !SetMatches(set, filter))
							continue;
						const auto status = catalog.StatusOf(view);
						const bool dim = !status.playable || status.overridden;
						right.push_back({ .text = std::string(sv::get_file_stem(PathOf(set))), .value = DescribePerspective(view),
							.check = FilesCheck(set), .dim = dim, .indent = 1 });
						rightRows.push_back({ sourceIndex, static_cast<int>(setIndex), kSetRow });
						if (set.anims.size() < 2)
							continue;
						for (size_t fileIndex = 0; fileIndex < set.anims.size(); ++fileIndex)
						{
							const auto& anim = set.anims[fileIndex];
							const bool enabled = set.IsFileEnabled(anim);
							right.push_back({ .text = std::string(sv::get_file_name(anim.path)),
								.check = enabled ? Row::Check::On : Row::Check::Off, .dim = dim || !enabled, .indent = 2 });
							rightRows.push_back({ sourceIndex, static_cast<int>(setIndex), static_cast<int>(fileIndex) });
						}
					}
				}
			}

			std::string GetHeading() const override
			{
				return selectedForm ? selectedForm->name : std::string();
			}

			std::string Describe(Side side, int row) const override
			{
				if (side == Side::Left)
					return row < static_cast<int>(leftRows.size()) && leftRows[row] >= 0 ? DescribeForm(catalog.forms[leftRows[row]]) : std::string();
				if (!selectedForm || row >= static_cast<int>(rightRows.size()))
					return {};
				const auto& [sourceIndex, setIndex, fileIndex] = rightRows[row];
				const auto& source = selectedForm->sources[sourceIndex];
				if (setIndex < 0)
					return DescribeOrigin(*source.origin);
				const auto& view = source.sets[setIndex];
				if (fileIndex >= 0)
					return DescribeFile(catalog, *source.origin, view.set->anims[fileIndex].path);
				return DescribeSet(catalog, view);
			}

			bool Activate(Side side, int row) override
			{
				if (side == Side::Left || !selectedForm || row >= static_cast<int>(rightRows.size()))
					return false;
				const auto& [sourceIndex, setIndex, fileIndex] = rightRows[row];
				const auto& source = selectedForm->sources[sourceIndex];
				if (setIndex < 0)
				{
					// a source turned off everywhere (in kNVSE_overrides.json) comes back on everywhere
					const bool enable = source.IsOff();
					if (enable)
						OverridePrefs::SetOriginDisabled(source.origin->name, false);
					OverridePrefs::SetFormOriginDisabled(selectedForm->key, source.origin->name, !enable);
				}
				else if (const auto& set = *source.sets[setIndex].set; fileIndex == kSetRow)
					ToggleFiles(catalog, set);
				else
				{
					const auto& anim = set.anims[fileIndex];
					SetFileEnabled(catalog, anim.path, !set.IsFileEnabled(anim));
				}
				Overrides::ApplyPrefs();
				return true;
			}

			// Moves the source of the row past the next source shown that way, for the selected form only
			bool Adjust(Side side, int row, int direction, int& selectedRow) override
			{
				if (side != Side::Right || !selectedForm || row >= static_cast<int>(rightRows.size()) || rightRows[row].set >= 0)
					return false;
				const auto& form = *selectedForm;
				const auto from = rightRows[row].source;
				// the sources shown, in order
				std::vector<size_t> shown;
				for (size_t i = 0; i < sourceRows.size(); ++i)
				{
					if (sourceRows[i] >= 0)
						shown.push_back(i);
				}
				const auto position = static_cast<int>(std::ranges::find(shown, from) - shown.begin());
				const int toPosition = position + direction;
				if (toPosition < 0 || toPosition >= static_cast<int>(shown.size()))
					return false;
				const auto to = shown[toPosition];
				std::vector<std::string> order;
				for (const auto& source : form.sources)
					order.push_back(source.origin->name);
				auto name = order[from];
				order.erase(order.begin() + from);
				order.insert(order.begin() + to, std::move(name));

				// the selection stays on the source: the rows of the two sources swap
				const auto rowsOf = [&](size_t source)
				{
					const auto next = std::ranges::find_if(shown, [&](size_t other) { return sourceRows[other] > sourceRows[source]; });
					return (next != shown.end() ? sourceRows[*next] : static_cast<int>(rightRows.size())) - sourceRows[source];
				};
				selectedRow = direction < 0 ? sourceRows[to] : sourceRows[from] + rowsOf(to);

				OverridePrefs::SetFormOrder(form.key, std::move(order));
				Overrides::ApplyPrefs();
				return true;
			}

			// the selected form: the default order, every source and file on
			bool Reset(Side side, int row) override
			{
				if (!selectedForm)
					return false;
				OverridePrefs::ResetForm(selectedForm->key);
				for (const auto& source : selectedForm->sources)
				{
					for (const auto& view : source.sets)
					{
						for (const auto& anim : view.set->anims)
						{
							if (!view.set->IsFileEnabled(anim))
								SetFileEnabled(catalog, anim.path, true);
						}
					}
				}
				Overrides::ApplyPrefs();
				return true;
			}

			void Close() override
			{
				if (!OverridePrefs::HasChanges())
					return;
				OverridePrefs::Save();
				// the animations playing now come from the sets as they were
				auto* player = PlayerCharacter::GetSingleton();
				if (player && player->parentCell && player->baseProcess)
					player->RestartAnims();
			}

		private:
			static constexpr int kSetRow = -1;

			// a row of the right list: a source (set -1), one of its sets (file kSetRow), or one of the set's files (index
			// into anims)
			struct RightRow
			{
				size_t source;
				int set;
				int file;
			};

			static bool Matches(const Catalog::Form& form, std::string_view filter)
			{
				return filter.empty() || sv::contains_ci(form.name, filter) || sv::contains_ci(kCategoryNames[static_cast<size_t>(form.category)], filter)
					|| std::ranges::any_of(form.sources, [&](const Catalog::Source& source)
					{
						return sv::contains_ci(source.origin->name, filter)
							|| std::ranges::any_of(source.sets, [&](const Overrides::SetView& view) { return SetMatches(*view.set, filter); });
					});
			}

			Catalog catalog;
			// per row of the left list: the index of the catalog's form, -1 for a heading
			std::vector<int> leftRows;
			std::vector<RightRow> rightRows;
			// per source of the selected form: its row, -1 when the filter hides it
			std::vector<int> sourceRows;
			const Catalog::Form* selectedForm = nullptr;
		};
	}

	std::unique_ptr<Page> MakeAnimationsPage()
	{
		return std::make_unique<AnimationsPage>();
	}
}
