#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "game/world/Grid.hpp"

namespace
{
	using namespace Game::World;
	using Game::Enum::Form;
	using Game::Enum::Material;

	TEST(Coordinates, EveryCellRoundTripsOnBothSidesOfChunkBoundaries)
	{
		for (int cy = -2; cy <= 2; ++cy)
		for (int cx = -2; cx <= 2; ++cx)
		{
			const ChunkPosition chunk{cy, cx};
			SCOPED_TRACE(chunk.to_string());
			for (int y = 0; y < Chunk::height; ++y)
			for (int x = 0; x < Chunk::width; ++x)
			{
				const LocalPosition local{y, x};
				const GlobalPosition global{cy * Chunk::height + y, cx * Chunk::width + x};
				ASSERT_EQ(to_global(chunk, local), global);
				ASSERT_EQ(to_chunk(global), chunk) << global;
				ASSERT_EQ(to_local(chunk, global), local) << global;
			}
		}
	}

	TEST(Coordinates, NeighborsAreTheEightDistinctAdjacentPositions)
	{
		const GlobalPosition origin{-1, 0};
		const auto adjacent = neighbors(origin);
		std::unordered_set<GlobalPosition> unique;
		for (const auto& cell : adjacent)
		{
			const auto offset = cell - origin;
			EXPECT_EQ(std::max(std::abs(offset.y), std::abs(offset.x)), 1);
			EXPECT_EQ(cell - offset, origin);
			EXPECT_TRUE(unique.insert(cell).second);
		}
		EXPECT_EQ(unique.size(), 8u);
	}

	TEST(Coordinates, JsonPreservesAxisOrderAndNegativeValues)
	{
		const GlobalPosition p{-72, 4};
		const nlohmann::json data = p;
		EXPECT_EQ(data.at("y"), -72);
		EXPECT_EQ(data.at("x"), 4);
		EXPECT_EQ(data.get<GlobalPosition>(), p);
		EXPECT_THROW((nlohmann::json{{"y", 1}}.get<GlobalPosition>()),
			nlohmann::json::out_of_range);
	}

	TEST(Nearby, MatchesABruteForceDiskInNearestFirstOrder)
	{
		const GlobalPosition center{-50, 7};
		for (double radius : {0.0, 0.99, 1.0, 1.41, 1.42, 2.5, 5.0, 7.25})
		{
			SCOPED_TRACE(radius);
			std::unordered_set<GlobalPosition> expected;
			for (int y = -8; y <= 8; ++y)
			for (int x = -8; x <= 8; ++x)
			{
				if (std::hypot(y, x) <= radius)
					expected.insert(center + Vec2<int>{y, x});
			}

			const auto positions = nearby(center, radius);
			double previous = 0.0;
			for (const auto& p : positions)
			{
				ASSERT_EQ(expected.erase(p), 1u) << "Duplicate or outside disk at " << p;
				const double current = (p - center).length();
				EXPECT_GE(current, previous);
				previous = current;
			}
			EXPECT_TRUE(expected.empty()) << "Missing " << expected.size() << " cells";
		}
	}

	TEST(Nearby, InvalidRadiiReturnNoCells)
	{
		using Limits = std::numeric_limits<double>;
		for (double radius : {-0.1, -Limits::infinity(), Limits::infinity(), Limits::quiet_NaN()})
			EXPECT_TRUE(nearby(GlobalPosition{}, radius).empty()) << radius;
	}

	TEST(Nearby, ClipsAtBothIntegerLimitsWithoutWrapping)
	{
		constexpr int lo = std::numeric_limits<int>::min();
		constexpr int hi = std::numeric_limits<int>::max();
		const GlobalPosition corner{lo, hi};
		const auto cells = nearby(corner, 1.0);
		const std::unordered_set<GlobalPosition> expected{
			corner, {lo + 1, hi}, {lo, hi - 1}};
		EXPECT_EQ(cells.size(), expected.size());
		EXPECT_EQ(std::unordered_set<GlobalPosition>(cells.begin(), cells.end()), expected);
		EXPECT_DOUBLE_EQ(distance(corner, GlobalPosition{hi, hi}),
			static_cast<double>(hi) - lo);
	}

	TEST(Grid, MissingLookupsNeverCreateTerrain)
	{
		Grid grid;
		EXPECT_EQ(grid.find_cell({-1, 0}), nullptr);
		EXPECT_EQ(grid.find_chunk({-1, 0}), nullptr);
		EXPECT_EQ(std::as_const(grid).find_cell({0, -1}), nullptr);
		EXPECT_EQ(std::as_const(grid).find_chunk({0, -1}), nullptr);
		EXPECT_TRUE(grid.get_chunks().empty());
	}

	TEST(Grid, RefusesToOverwriteEditedTerrainOnDuplicateAdd)
	{
		Grid grid;
		ASSERT_TRUE(grid.add({-1, 0}, Chunk{Material::Stone, Form::Floor}));
		auto* cell = grid.find_cell({-1, 0});
		ASSERT_NE(cell, nullptr);
		cell->form = Form::Wall;

		EXPECT_FALSE(grid.add({-1, 0}, Chunk{Material::Soil, Form::Floor}));
		ASSERT_EQ(grid.get_chunks().size(), 1u);
		const auto* saved = std::as_const(grid).find_cell({-1, 0});
		ASSERT_NE(saved, nullptr);
		EXPECT_EQ(saved->form, Form::Wall);
		EXPECT_EQ(saved->material, Material::Stone);
	}

	TEST(Grid, EveryGlobalCellMapsToADistinctSlotAcrossTheOrigin)
	{
		Grid grid;
		std::unordered_set<const Cell*> slots;
		for (int cy : {-1, 0})
		for (int cx : {-1, 0})
		{
			const ChunkPosition chunk{cy, cx};
			ASSERT_TRUE(grid.add(chunk, Chunk{Material::Stone, Form::Floor}));
			const auto* stored = std::as_const(grid).find_chunk(chunk);
			ASSERT_NE(stored, nullptr);
			for (int y = 0; y < Chunk::height; ++y)
			for (int x = 0; x < Chunk::width; ++x)
			{
				const GlobalPosition p{cy * Chunk::height + y, cx * Chunk::width + x};
				auto* cell = grid.find_cell(p);
				ASSERT_EQ(cell, &stored->get_cell({y, x})) << p;
				ASSERT_EQ(cell, std::as_const(grid).find_cell(p)) << p;
				ASSERT_TRUE(slots.insert(cell).second) << p;
			}
		}
	}
}
