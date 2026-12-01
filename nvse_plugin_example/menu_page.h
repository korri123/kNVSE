#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A page of kNVSE's menu (knvse_menu.h): two lists side by side, the right one showing what is selected on the left,
// and a description of the row selected or under the cursor. Pages build their rows from the state they show every
// time something changes, and act on rows by index.
namespace KnvseMenu
{
	enum class Side : unsigned char
	{
		Left,
		Right,
	};

	struct Row
	{
		enum class Check : signed char
		{
			None = -1,
			Off,
			On,
			Partly,
		};
		// What Adjust changes: a value (arrows left and right of it), or the row's place in its list (up and down)
		enum class Arrows : unsigned char
		{
			None,
			Value,
			Order,
		};
		std::string text;
		// right aligned
		std::string value;
		Check check = Check::None;
		Arrows arrows = Arrows::None;
		// greyed: off, not in effect, a heading
		bool dim = false;
		// steps the text is moved to the right
		int indent = 0;
		// a heading of the rows below it: never selected (the selection passes over it)
		bool heading = false;
	};

	struct Context
	{
		// the row selected in the left list
		int leftRow = 0;
		// what the user typed: rows that do not have it may be left out
		std::string_view filter;
	};

	class Page
	{
	public:
		virtual ~Page() = default;

		// its tab
		virtual const char* GetTitle() const = 0;
		virtual void Build(const Context& context, std::vector<Row>& left, std::vector<Row>& right) = 0;
		// the right list's heading: what the last Build had selected on the left
		virtual std::string GetHeading() const = 0;
		// what is shown below the lists for a row of the last Build
		virtual std::string Describe(Side side, int row) const = 0;

		// Each returns whether anything changed (the rows are built again): Enter or a click on the row's check box,
		virtual bool Activate(Side side, int row) { return false; }
		// its arrows, or left / right on a row with a value (direction -1 / 1). selectedRow: where the selection goes
		// when the row moved,
		virtual bool Adjust(Side side, int row, int direction, int& selectedRow) { return false; }
		// Delete on the row, or Defaults for the row selected on the left
		virtual bool Reset(Side side, int row) { return false; }

		// The menu closes: keep what was changed
		virtual void Close() {}
	};

	std::unique_ptr<Page> MakeSettingsPage();
	std::unique_ptr<Page> MakeAnimationsPage();
}
