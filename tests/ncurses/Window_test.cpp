#include <stdexcept>
#include <utility>

#include "fixtures/TerminalTest.hpp"
#include "ncurses/Panel.hpp"

namespace
{
	using Ncurses::Panel;
	using Ncurses::Window;

	class WindowTest : public TerminalTest {};

	TEST_F(WindowTest, ContentAreaAccountsForEveryCombinationOfBorders)
	{
		Window window{6, 12, 0, 0};
		for (unsigned mask = 0; mask < 16; ++mask)
		{
			SCOPED_TRACE(mask);
			const bool top = mask & 1;
			const bool bottom = mask & 2;
			const bool left = mask & 4;
			const bool right = mask & 8;
			window.set_borders({top, bottom, left, right});
			EXPECT_EQ(window.content_offset(), Vec2<int>(top, left));
			EXPECT_EQ(window.content_dimensions(), Vec2<int>(6 - top - bottom, 12 - left - right));
		}
		window.resize(1, 1);
		EXPECT_EQ(window.content_dimensions(), Vec2<int>(0, 0));
	}

	TEST_F(WindowTest, InvalidResizesFailBeforeChangingTheExistingWindow)
	{
		Window empty;
		EXPECT_THROW(empty.resize(2, 2), std::logic_error);
		Window window{5, 6, 1, 2};
		EXPECT_THROW(window.resize(0, 2), std::invalid_argument);
		EXPECT_THROW(window.resize(2, 0), std::invalid_argument);
		EXPECT_EQ(window.dimensions(), Vec2<int>(5, 6));
		EXPECT_EQ(window.position(), Vec2<int>(1, 2));
	}

	TEST_F(WindowTest, ColorAndAttributeResetIndependentlyAndDoNotPrintMarkup)
	{
		Window window{3, 20, 0, 0};
		window.write(1, 2, "{2,1,3}a[A_BOLD]b{reset}c[reset]d");
		auto* surface = window.get_ptr();
		EXPECT_EQ(window.cursor_x(), 6);
		for (int i = 0; i < 4; ++i)
		{
			const auto ch = mvwinch(surface, 1, i + 2);
			EXPECT_EQ(ch & A_CHARTEXT, static_cast<chtype>('a' + i));
			EXPECT_EQ((ch & A_BOLD) != 0, i == 1 || i == 2);
			EXPECT_EQ(PAIR_NUMBER(ch) != 0, i < 2);
		}
	}

	TEST_F(WindowTest, MovingAPanelTransfersOwnershipAndReleasesTheOldDestination)
	{
		Panel source{5, 10, 0, 0};
		source.get_window().set_title("Map");
		source.get_window().set_borders({false, false, false, true});
		source.get_window().put(1, 1, '@');
		auto* panel = source.get_ptr();
		auto* surface = source.get_window().get_ptr();
		Panel moved{std::move(source)};
		EXPECT_FALSE(source.valid());
		Panel destination{3, 3, 2, 2};
		destination = std::move(moved);

		EXPECT_FALSE(moved.valid());
		ASSERT_TRUE(destination.valid());
		EXPECT_EQ(destination.get_ptr(), panel);
		EXPECT_EQ(panel_window(panel), surface);
		EXPECT_EQ(destination.get_window().get_ptr(), surface);
		EXPECT_EQ(destination.get_window().get_title(), "Map");
		EXPECT_EQ(destination.get_window().content_dimensions(), Vec2<int>(5, 9));
		EXPECT_EQ(mvwinch(surface, 1, 1) & A_CHARTEXT, '@');
		EXPECT_EQ(panel_above(nullptr), panel);
		EXPECT_EQ(panel_below(nullptr), panel);
	}

	TEST_F(WindowTest, HidingReorderingAndMovingPanelsUpdatesTheCompositedScreen)
	{
		Panel back{5, 10, 0, 0};
		Panel front{3, 3, 1, 1};
		back.get_window().put(2, 2, 'B');
		front.get_window().put(1, 1, 'F');
		const auto read = []
		{
			update_panels();
			doupdate();
			return mvwinch(curscr, 2, 2) & A_CHARTEXT;
		};
		EXPECT_EQ(read(), 'F');
		front.send_to_bottom();
		EXPECT_EQ(read(), 'B');
		front.bring_to_top();
		EXPECT_EQ(read(), 'F');
		front.hide();
		EXPECT_EQ(read(), 'B');
		front.show();
		EXPECT_EQ(read(), 'F');
		front.set_position(5, 10);
		EXPECT_EQ(read(), 'B');
		EXPECT_EQ(mvwinch(curscr, 6, 11) & A_CHARTEXT, 'F');
	}
}
