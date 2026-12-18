#include <string>

#include "fixtures/TerminalTest.hpp"
#include "ui/Menu.hpp"

namespace
{
	namespace Element = UI::Element;

	class MenuTest : public TerminalTest
	{
		protected:
			void SetUp() override
			{
				ASSERT_NO_FATAL_FAILURE(TerminalTest::SetUp());
				flushinp(); // Discard the resize notification from resizeterm.
			}
	};

	TEST_F(MenuTest, CursorClampsAtBothEndsAndSurvivesATimeout)
	{
		UI::Menu menu("Pick");
		menu.set_timeout(0);
		menu.add(Element::Button{"One"});
		menu.add(Element::Button{"Two"});

		ASSERT_NE(ungetch(KEY_UP), ERR);
		const auto first = menu.get_selection(0);
		EXPECT_TRUE(first.timed_out());
		EXPECT_EQ(first.index, 0u);
		ASSERT_NE(ungetch(KEY_DOWN), ERR);
		const auto next = menu.get_selection(first.index);
		EXPECT_TRUE(next.timed_out());
		EXPECT_EQ(next.index, 1u);
		ASSERT_NE(ungetch(KEY_DOWN), ERR);
		EXPECT_EQ(menu.get_selection(next.index).index, 1u);

		ASSERT_NE(ungetch(KEY_ENTER), ERR);
		const auto selected = menu.get_selection(99);
		ASSERT_TRUE(selected.selected());
		EXPECT_EQ(selected.index, 1u);
		EXPECT_EQ(selected.label, "Two");
	}

	TEST_F(MenuTest, OnlyActualChangesInvokeTheCallbackAndItSeesTheNewValue)
	{
		int setting = 1;
		int observed = -1;
		int calls = 0;
		UI::Menu menu("Settings");
		menu.set_timeout(0);
		menu.add(Element::ValueSelector<int>{"Width", &setting, {0, 5}});
		menu.set_on_change([&]
		{
			observed = setting;
			++calls;
		});

		ASSERT_NE(ungetch(KEY_SRIGHT), ERR);
		EXPECT_TRUE(menu.get_selection().timed_out());
		EXPECT_TRUE(menu.changed());
		EXPECT_EQ(calls, 1);
		EXPECT_EQ(observed, 5);
		ASSERT_NE(ungetch(KEY_RIGHT), ERR);
		EXPECT_TRUE(menu.get_selection().timed_out());
		EXPECT_FALSE(menu.changed());
		EXPECT_EQ(calls, 1);
	}

	TEST_F(MenuTest, EscapeAndCancelBothCancelWhileConfirmAndMultiChoiceStayDistinct)
	{
		UI::Menu menu("Edit");
		menu.set_timeout(0);
		menu.add(Element::MultiChoice{"Tags", 2});
		menu.add(Element::confirm());
		menu.add(Element::cancel());
		ASSERT_NE(ungetch(27), ERR);
		EXPECT_TRUE(menu.get_selection(1).cancelled());
		ASSERT_NE(ungetch('\n'), ERR);
		EXPECT_TRUE(menu.get_selection(2).cancelled());
		ASSERT_NE(ungetch('\n'), ERR);
		EXPECT_TRUE(menu.get_selection(1).confirmed());
		ASSERT_NE(ungetch('\n'), ERR);
		const auto edit = menu.get_selection(0);
		EXPECT_EQ(edit.state, UI::Selection::State::MultiChoice);
		EXPECT_EQ(edit.label, "Tags");
	}

	TEST_F(MenuTest, RebuildingAShorterMenuCannotSelectAStaleElement)
	{
		UI::Menu menu("Filtered");
		menu.set_timeout(0);
		menu.add(Element::Button{"Hidden"});
		menu.add(Element::Button{"Also hidden"});
		menu.clear_elements();
		menu.add(Element::Button{"Result"});
		EXPECT_EQ(menu.get_label(1), "");

		ASSERT_NE(ungetch('\n'), ERR);
		const auto selected = menu.get_selection(1);
		ASSERT_TRUE(selected.selected());
		EXPECT_EQ(selected.index, 0u);
		EXPECT_EQ(selected.label, "Result");
	}
}
