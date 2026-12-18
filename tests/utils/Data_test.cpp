#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "fixtures/TempDirectoryTest.hpp"
#include "utils/IO.hpp"
#include "utils/JsonUtils.hpp"
#include "utils/Math.hpp"
#include "utils/Parser.hpp"
#include "utils/Vec2.hpp"

namespace
{
	using Json = nlohmann::json;

	class FileTest : public TempDirectoryTest {};

	TEST_F(FileTest, TextOverwriteAndAppendPreserveAllBytes)
	{
		const auto path = directory / "text";
		const std::string first{"a\0b", 3};
		ASSERT_TRUE(IO::write_text(path, first));
		ASSERT_TRUE(IO::append_text(path, "\r\nnext"));
		EXPECT_EQ(IO::read_text(path), first + "\r\nnext");
		ASSERT_TRUE(IO::write_text(path, "z"));
		EXPECT_EQ(IO::read_text(path), "z");
	}

	TEST_F(FileTest, JsonRoundTripPreservesNestedTypesAndEscapes)
	{
		const auto path = directory / "save.json";
		const Json data{
			{"Name", "blue\n\"mushroom\""},
			{"Lights", Json::array({"blue", "green"})},
			{"Values", Json::array({true, false, 1.25, -4, nullptr})}};
		ASSERT_TRUE(IO::write_json(path, data));
		EXPECT_EQ(IO::read_json(path), data);
	}

	TEST_F(FileTest, MissingDirectoryAndMalformedDataAreReported)
	{
		const auto path = directory / "missing" / "data.json";
		EXPECT_THROW(IO::read_json(path), std::runtime_error);
		EXPECT_THROW(IO::read_text(path), std::runtime_error);
		EXPECT_FALSE(IO::write_json(path, Json::object()));
		EXPECT_FALSE(IO::write_text(path, "text"));
		EXPECT_FALSE(IO::append_text(path, "more"));
		const auto malformed = directory / "broken.json";
		ASSERT_TRUE(IO::write_text(malformed, "{broken"));
		EXPECT_THROW(IO::read_json(malformed), Json::parse_error);
	}

	TEST(JsonMatching, DistinguishesAllAnyAndNoMatchesForNestedLists)
	{
		const Json source{{"entity", {{"Tags", Json::array({"Actor", "Item"})}}}};
		const Json all{{"entity", {{"Tags", Json::array({"Item", "Actor"})}}}};
		const Json partial{{"entity", {{"Tags", Json::array({"Item", "Tree"})}}}};
		const Json none{{"entity", {{"Tags", Json::array({"Tree"})}}}};
		EXPECT_TRUE(JsonUtils::contains_all(source, all));
		EXPECT_TRUE(JsonUtils::contains_any(source, all));
		EXPECT_FALSE(JsonUtils::contains_all(source, partial));
		EXPECT_TRUE(JsonUtils::contains_any(source, partial));
		EXPECT_FALSE(JsonUtils::contains_none(source, partial));
		EXPECT_TRUE(JsonUtils::contains_none(source, none));
		EXPECT_FALSE(JsonUtils::contains_all(source, none));
		EXPECT_FALSE(JsonUtils::contains_all(source, Json::array()));
		EXPECT_FALSE(JsonUtils::contains_all(source, {{"unknown", 1}}));
	}

	TEST(JsonMatching, DistinctPrimitiveValuesCannotMatchAll)
	{
		const Json source{{"entity", {{"Name", "Tree"}, {"Weight", 5}}}};
		EXPECT_FALSE(JsonUtils::contains_all(source, {{"entity", {{"Name", "Stone"}}}}));
		EXPECT_FALSE(JsonUtils::contains_all(source, {{"entity", {{"Weight", 6}}}}));
		EXPECT_FALSE(JsonUtils::contains_all(true, false));
	}

	TEST(JsonText, ConvertsPrimitivesWithoutAddingStringQuotes)
	{
		EXPECT_EQ(JsonUtils::to_string("Stone"), "Stone");
		EXPECT_EQ(JsonUtils::to_string(false), "false");
		EXPECT_EQ(JsonUtils::to_string(-13), "-13");
		EXPECT_THROW(JsonUtils::to_string(Json::array()), std::runtime_error);
	}

	TEST(JsonText, UnsignedValuesAboveTheSignedMaximumStayPositive)
	{
		const auto number = std::numeric_limits<Json::number_unsigned_t>::max();
		EXPECT_EQ(JsonUtils::to_string(number), std::to_string(number));
	}

	TEST(RangeParsing, SupportsNumbersStringsArraysAndWrappedRanges)
	{
		EXPECT_EQ(Parser::parse_range<int>(7), Range<int>(7, 7));
		EXPECT_EQ(Parser::parse_range<int>("2-19"), Range<int>(2, 19));
		EXPECT_EQ(Parser::parse_range<int>("-5--1"), Range<int>(-5, -1));
		EXPECT_EQ(Parser::parse_range<double>("1e-2-2e-2"), Range<double>(0.01, 0.02));
		EXPECT_EQ(Parser::parse_range<double>(Json::array({-1.5, 2.0})), Range<double>(-1.5, 2.0));
		EXPECT_EQ(Parser::parse_range<int>({{"range", "1-4"}}), Range<int>(1, 4));
	}

	TEST(RangeParsing, RejectsInvertedOrMissingBounds)
	{
		for (const auto& data : {Json("3-2"), Json("1-"), Json("-"), Json("5"),
			Json("abc-def"), Json::array({5, 3}), Json::array(), Json::array({1}),
			Json::array({1, 2, 3}), Json::array({"1", 2}), Json::object()})
			EXPECT_THROW(Parser::parse_range<int>(data), std::runtime_error) << data;
	}

	TEST(RangeParsing, DoesNotSilentlyIgnoreJunkAfterEitherBound)
	{
		EXPECT_THROW(Parser::parse_range<int>("1x-5"), std::runtime_error);
		EXPECT_THROW(Parser::parse_range<int>("1-5x"), std::runtime_error);
	}

	TEST(NumericBounds, JsonClampingPreservesNumericTypeAndShape)
	{
		const auto integer = Math::clamp<Json>(12, 0, 10);
		EXPECT_EQ(integer, Json(10));
		EXPECT_EQ(integer.type(), Json::value_t::number_integer);
		const auto decimal = Math::clamp<Json>(-1.0, 0.25, 1.5);
		EXPECT_EQ(decimal, Json(0.25));
		EXPECT_TRUE(decimal.is_number_float());
		const auto maximum = std::numeric_limits<Json::number_unsigned_t>::max();
		const auto positive = Math::clamp<Json>(maximum, -1, maximum - 1);
		EXPECT_EQ(positive, Json(maximum - 1));
		EXPECT_TRUE(positive.is_number_unsigned());
		EXPECT_EQ(Math::clamp<Json>(5u, -10, 12), Json(5u));
		EXPECT_EQ(Math::clamp<Json>(5u, -10, -1), Json(0u));
		const auto signed_max = std::numeric_limits<Json::number_integer_t>::max();
		EXPECT_EQ(Math::clamp<Json>(signed_max, 0, 12), Json(12));
		EXPECT_EQ(Math::clamp<Json>(signed_max, -1, maximum), Json(signed_max));
		EXPECT_EQ(Math::clamp<Json>(signed_max, 0, 1e30), Json(signed_max));
		EXPECT_EQ(Math::clamp<Json>(-2, -1.5, 2.5), Json(-1));
	}

	TEST(VectorInput, RequiresExactlyTwoWholeCoordinatesForIntegralVectors)
	{
		EXPECT_EQ(Json::array({-3, 5}).get<Vec2<int>>(), Vec2<int>(-3, 5));
		EXPECT_EQ(Json::array({0.5, -2.0}).get<Vec2<double>>(), Vec2<double>(0.5, -2.0));
		for (const auto& bad : {Json::array(), Json::array({1}), Json::array({1, 2, 3}),
			Json::array({1.5, 2}), Json::array({false, 0}), Json::object()})
			EXPECT_THROW(bad.get<Vec2<int>>(), std::invalid_argument) << bad;
	}

	TEST(VectorInput, CellIndicesRoundTripEveryRowAndColumn)
	{
		constexpr std::size_t width = 17;
		for (std::size_t i = 0; i < width * width; ++i)
		{
			const auto p = Vec2<int>::from_idx(i, width);
			EXPECT_EQ(p.y, static_cast<int>(i / width));
			EXPECT_EQ(p.x, static_cast<int>(i % width));
			EXPECT_EQ(p.to_idx(width), i);
		}
	}
}
