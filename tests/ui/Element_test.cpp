#include <cstdint>
#include <limits>
#include <string>

#include <gtest/gtest.h>

#include "ui/Element.hpp"

namespace
{
	using namespace UI::Element;
	using State = UI::Selection::State;
	using Ncurses::Input::Key;

	TEST(ButtonInput, InvalidRoleReturnsError)
	{
		Button button{.label = "Invalid", .role = static_cast<Role>(-1)};
		EXPECT_EQ(handle_input(button, {Key::Enter}), State::Error);
	}

	TEST(TextInput, EditsPrintableCharactersUpToCapacityAndBackspacesToEmpty)
	{
		std::string text;
		TextIn field{"Seed", &text, {1, 4}, true};
		EXPECT_EQ(handle_input(field, {Key::Backspace}), State::Ignored);
		EXPECT_EQ(handle_input(field, {Key::Alphabetic, 'A'}), State::Changed);
		EXPECT_EQ(handle_input(field, {Key::Space, ' '}), State::Changed);
		EXPECT_EQ(handle_input(field, {Key::Symbol, '-'}), State::Changed);
		EXPECT_EQ(handle_input(field, {Key::Number, '5'}), State::Changed);
		EXPECT_EQ(handle_input(field, {Key::Number, '6'}), State::Ignored);
		EXPECT_EQ(handle_input(field, {Key::Left}), State::Ignored);
		EXPECT_EQ(text, "A -5");
		for (int i = 0; i < 4; ++i)
			EXPECT_EQ(handle_input(field, {Key::Backspace}), State::Changed);
		EXPECT_TRUE(text.empty());
		EXPECT_EQ(handle_input(field, {Key::Backspace}), State::Ignored);
	}

	TEST(TextInput, EnterRequiresBothMinimumLengthAndConfirmationMode)
	{
		std::string text{"a"};
		TextIn field{"Name", &text, {2, 4}, true};
		EXPECT_EQ(handle_input(field, {Key::Enter}), State::Ignored);
		text += "b";
		EXPECT_EQ(handle_input(field, {Key::Enter}), State::Confirmed);
		field.confirm = false;
		EXPECT_EQ(handle_input(field, {Key::Enter}), State::Ignored);
		EXPECT_EQ(text, "ab");
	}

	TEST(NumericInput, ShiftMultipliesTheStepAndClampsAtBothSignedBounds)
	{
		int number = -3;
		ValueSelector<int> selector{"Offset", &number, {-11, 12}, 2};
		EXPECT_EQ(handle_input(selector, {Key::Right}), State::Changed);
		EXPECT_EQ(number, -1);
		EXPECT_EQ(handle_input(selector, {.key = Key::Right, .shift = true}), State::Changed);
		EXPECT_EQ(number, 12);
		EXPECT_EQ(handle_input(selector, {Key::Right}), State::Ignored);
		EXPECT_EQ(handle_input(selector, {.key = Key::Left, .shift = true}), State::Changed);
		EXPECT_EQ(number, -8);
		EXPECT_EQ(handle_input(selector, {.key = Key::Left, .shift = true}), State::Changed);
		EXPECT_EQ(number, -11);
		EXPECT_EQ(handle_input(selector, {Key::Left}), State::Ignored);
	}

	TEST(NumericInput, UnsignedValuesDoNotWrapNearZeroOrTheTypeMaximum)
	{
		const auto maximum = std::numeric_limits<std::uint64_t>::max();
		std::uint64_t number = 1;
		ValueSelector<std::uint64_t> selector{"Count", &number, {0, maximum}, 3};
		EXPECT_EQ(handle_input(selector, {Key::Left}), State::Changed);
		EXPECT_EQ(number, 0u);
		number = maximum - 1;
		EXPECT_EQ(handle_input(selector, {Key::Right}), State::Changed);
		EXPECT_EQ(number, maximum);
		EXPECT_EQ(handle_input(selector, {Key::Right}), State::Ignored);
	}

	TEST(NumericInput, FractionalStepsAndUnrelatedKeysPreservePrecision)
	{
		double number = 1.0;
		ValueSelector<double> selector{"Weight", &number, {0.0, 1.25}, 0.125};
		EXPECT_EQ(handle_input(selector, {Key::Enter}), State::Ignored);
		EXPECT_EQ(handle_input(selector, {Key::Right}), State::Changed);
		EXPECT_DOUBLE_EQ(number, 1.125);
		EXPECT_EQ(handle_input(selector, {.key = Key::Left, .shift = true}), State::Changed);
		EXPECT_DOUBLE_EQ(number, 0.0);
	}

	TEST(ChoiceInput, SingleChoiceCyclesBothWaysAndIgnoresUnrelatedKeys)
	{
		std::string current = "A";
		SingleChoice<std::string> input{"Type", &current, {"A", "B", "C"}};
		EXPECT_EQ(handle_input(input, {Key::Left}), State::Changed);
		EXPECT_EQ(current, "C");
		EXPECT_EQ(handle_input(input, {Key::Right}), State::Changed);
		EXPECT_EQ(current, "A");
		EXPECT_EQ(handle_input(input, {Key::Enter}), State::Ignored);
		input.choices = {"A"};
		EXPECT_EQ(handle_input(input, {Key::Right}), State::Ignored);
		EXPECT_EQ(current, "A");
	}

	TEST(ChoiceInput, InvalidChoicesReportErrorsWithoutChangingTheBoundValue)
	{
		std::string current = "absent";
		SingleChoice<std::string> input{"Type", &current, {"A"}};
		EXPECT_EQ(handle_input(input, {Key::Right}), State::Error);
		input.choices.clear();
		EXPECT_EQ(handle_input(input, {Key::Left}), State::Error);
		input.choices = {"A"};
		input.chosen = nullptr;
		EXPECT_EQ(handle_input(input, {Key::Right}), State::Error);
		EXPECT_EQ(current, "absent");
	}

	TEST(ChoiceInput, CheckboxOnlyTogglesOnEnterAndShowsItsCurrentValue)
	{
		bool flag = false;
		Checkbox input{"Visible", &flag};
		EXPECT_EQ(handle_input(input, {Key::Space, ' '}), State::Ignored);
		EXPECT_FALSE(flag);
		EXPECT_EQ(handle_input(input, {Key::Enter}), State::Changed);
		EXPECT_TRUE(flag);
		EXPECT_NE(to_string(input).find("[X]"), std::string::npos);
		EXPECT_EQ(handle_input(input, {Key::Enter}), State::Changed);
		EXPECT_FALSE(flag);
		EXPECT_NE(to_string(input).find("[ ]"), std::string::npos);
	}
}
