#pragma once

#include <cstdio>

#include <gtest/gtest.h>
#include <ncurses.h>
#include <panel.h>

#if defined(__SANITIZE_ADDRESS__)
#define ROGUEPUPU_TERMINAL_TEST_ASAN
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define ROGUEPUPU_TERMINAL_TEST_ASAN
#endif
#endif

#ifdef ROGUEPUPU_TERMINAL_TEST_ASAN
#include <sanitizer/lsan_interface.h>
#endif

// A real ncurses screen with no interactive terminal or stdin dependency.
class TerminalTest : public ::testing::Test
{
	protected:
		FILE* input = nullptr;
		FILE* output = nullptr;
		SCREEN* screen = nullptr;
#if !NCURSES_REENTRANT
		int previous_lines = LINES;
		int previous_columns = COLS;
#endif

		void SetUp() override
		{
			input = std::tmpfile();
			output = std::tmpfile();
			ASSERT_NE(input, nullptr);
			ASSERT_NE(output, nullptr);
			screen = newterm("xterm-256color", output, input);
			ASSERT_NE(screen, nullptr);
			ASSERT_NE(start_color(), ERR);
			ASSERT_NE(resizeterm(40, 80), ERR);

			// ncurses retains an internal stdscr pseudo-panel after delscreen().
			// Exclude only its initialization; all application panels stay tracked.
			PANEL* initialization_panel = nullptr;
			{
#ifdef ROGUEPUPU_TERMINAL_TEST_ASAN
				const __lsan::ScopedDisabler ignore_ncurses_root;
#endif
				initialization_panel = new_panel(stdscr);
			}
			ASSERT_NE(initialization_panel, nullptr);
			ASSERT_EQ(del_panel(initialization_panel), OK);
		}

		void TearDown() override
		{
			if (screen != nullptr)
			{
				// The ignored root must not keep application panels reachable.
				EXPECT_EQ(panel_above(nullptr), nullptr);
				endwin();
				delscreen(screen);
			}
			if (output != nullptr)
				std::fclose(output);
			if (input != nullptr)
				std::fclose(input);
#if !NCURSES_REENTRANT
			LINES = previous_lines;
			COLS = previous_columns;
#endif
		}
};

#undef ROGUEPUPU_TERMINAL_TEST_ASAN
