#include <limits>
#include <stdexcept>
#include <string>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "ncurses/Color.hpp"
#include "ncurses/Attribute.hpp"
#include "ui/Format.hpp"

namespace
{
	using Ncurses::Attribute;
	using Ncurses::Color;
	using Json = nlohmann::json;

	TEST(ColorCube, EveryPaletteIdRoundTripsThroughRgbAndJson)
	{
		int id = 16;
		for (int r = 0; r <= 5; ++r)
		for (int g = 0; g <= 5; ++g)
		for (int b = 0; b <= 5; ++b, ++id)
		{
			SCOPED_TRACE(id);
			const Color expected{r, g, b};
			EXPECT_EQ(Color{id}, expected);
			EXPECT_EQ(expected.id(), id);
			EXPECT_EQ(Json(id).get<Color>(), expected);
			EXPECT_EQ(Json::array({r, g, b}).get<Color>(), expected);
		}
	}

	TEST(ColorCube, RejectsInvalidIdsAndMalformedChannels)
	{
		for (int id : {-1, 0, 15, 232, 255})
		{
			EXPECT_THROW((void)Color{id}, std::out_of_range);
			EXPECT_THROW(Json(id).get<Color>(), std::invalid_argument);
		}
		for (const auto& data : {
			Json((Json::number_unsigned_t{1} << 32) + 17),
			Json(std::numeric_limits<Json::number_unsigned_t>::max())})
			EXPECT_THROW(data.get<Color>(), std::invalid_argument);
		for (const auto& data : {Json("17"), Json(17.5), Json::array({1, 2}),
			Json::array({1, 2, 3, 4}), Json::array({-1, 2, 3}),
			Json::array({1, 6, 3}), Json::array({1, 2, 0.5})})
			EXPECT_THROW(data.get<Color>(), std::invalid_argument) << data;
	}

	TEST(ColorCube, AddingLightSaturatesEachChannelIndependently)
	{
		Color pixel{4, 1, 0};
		pixel += Color{3, 2, 5};
		EXPECT_EQ(pixel, Color(5, 3, 5));
		pixel += Color{1, 1, 1};
		EXPECT_EQ(pixel, Color(5, 4, 5));
	}

	TEST(TerminalMarkup, RecognizesStylesAndColorsAtNonzeroOffsets)
	{
		const Color color{5, 0, 2};
		const std::string text = "a" + color.markup() + "b{reset}";
		ASSERT_TRUE(Color::is_markup(text, 1));
		EXPECT_EQ(Color::from_markup(text, 1), color);
		EXPECT_EQ(UI::Format::visible_width(text), 2u);
		EXPECT_EQ(Color::from_markup("a{005,00,002}b", 1), color);
		EXPECT_FALSE(Color::is_markup(text, text.size()));
		const chtype styles[] = {A_NORMAL, A_BOLD, A_DIM, A_REVERSE, A_BLINK};
		for (chtype style : styles)
		{
			const auto tagged = "a" + Attribute{style}.markup() + "b[reset]";
			ASSERT_TRUE(Attribute::is_markup(tagged, 1));
			EXPECT_EQ(Attribute::from_markup(tagged, 1).type, style);
			EXPECT_EQ(UI::Format::visible_width(tagged), 2u);
		}
	}

	TEST(TerminalMarkup, LongDigitStringsRemainLiteralInsteadOfThrowing)
	{
		const std::string text = "{9999999999999999999999999,0,0}";
		EXPECT_EQ(UI::Format::visible_width(text), text.size());
	}

	TEST(TerminalMarkup, OutOfPaletteChannelsAreNotConsumedAsColors)
	{
		for (const std::string text : {"{6,0,0}", "{0,6,0}", "{0,0,6}"})
		{
			EXPECT_FALSE(Color::is_markup(text, 0)) << text;
			EXPECT_EQ(UI::Format::visible_width(text), text.size());
			EXPECT_THROW(Color::from_markup(text, 0), std::runtime_error);
		}
	}
}
