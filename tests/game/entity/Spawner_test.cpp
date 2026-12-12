#include "fixtures/WorldTest.hpp"
#include "game/entity/Entity.hpp"
#include "game/entity/Spawner.hpp"

namespace
{
	namespace World = Game::World;
	using Game::Entity::SpawnRequest;
	using Game::Enum::Form;
	using Game::Enum::Material;
	using Location = Game::Component::Value::Position;

	class SpawnerTest : public WorldTest
	{
		protected:
			EntityDatabase database;
			Game::Entity::Spawner spawner{registry, database, grid};
			const World::GlobalPosition target = center + Vec2<int>{0, 3};
	};

	TEST_F(SpawnerTest, DefinitionAndEntityChecksAgreeAcrossTerrainAndOccupants)
	{
		const auto tree = Game::Entity::create(registry, database, "plant_tree");
		const auto stone = Game::Entity::create(registry, database, "item_stone");
		const auto check = [&](bool tree_allowed, bool stone_allowed)
		{
			EXPECT_EQ(spawner.can_spawn("plant_tree", target), tree_allowed);
			EXPECT_EQ(spawner.can_spawn(tree, target), tree_allowed);
			EXPECT_EQ(spawner.can_spawn("item_stone", target), stone_allowed);
			EXPECT_EQ(spawner.can_spawn(stone, target), stone_allowed);
		};

		check(false, true);
		auto* cell = grid.find_cell(target);
		ASSERT_NE(cell, nullptr);
		cell->material = Material::Soil;
		check(true, true);
		cell->form = Form::Wall;
		check(false, false);
		cell->form = Form::Floor;

		const auto occupant = spawner.spawn("item_stone", target);
		ASSERT_TRUE(registry.valid(occupant));
		check(false, true);
		registry.get<Game::Component::Value::CollisionMovement>(occupant).value = true;
		check(false, false);
		registry.destroy(occupant);
		check(true, true);
	}

	TEST_F(SpawnerTest, UnloadedOrBlockedExactRequestDoesNotCreateAnEntity)
	{
		const auto before = registry.view<Location>().size();
		EXPECT_TRUE(spawner.spawn("item_stone", {-1, -1}) == entt::null);
		grid.find_cell(target)->form = Form::Wall;
		const SpawnRequest exact{"item_stone", target, 0.99};
		EXPECT_TRUE(spawner.spawn(exact) == entt::null);
		EXPECT_EQ(registry.view<Location>().size(), before);
		EXPECT_TRUE(registry.view<Game::Component::Tag::Item>().empty());
		EXPECT_EQ(grid.get_chunks().size(), 1u);
	}

	TEST_F(SpawnerTest, SearchUsesTheNearestEligibleCellAndDoesNotMutateTheRegistry)
	{
		grid.find_cell(target)->form = Form::Wall;
		const auto nearest = target + Vec2<int>{1, 0};
		grid.find_cell(nearest)->material = Material::Soil;
		grid.find_cell(target + Vec2<int>{-2, 0})->material = Material::Soil;
		const SpawnRequest request{"plant_tree", target, 3.0};
		const auto before = registry.view<Location>().size();

		EXPECT_FALSE(spawner.can_spawn(request));
		EXPECT_EQ(spawner.find_spawn_position_near(request), nearest);
		EXPECT_EQ(registry.view<Location>().size(), before);
		const auto tree = spawner.spawn(request);
		ASSERT_TRUE(registry.valid(tree));
		ASSERT_TRUE(registry.all_of<Location>(tree));
		EXPECT_EQ(registry.get<Location>(tree).value, nearest);
		EXPECT_EQ(registry.view<Location>().size(), before + 1);
	}

	TEST_F(SpawnerTest, OmittedRadiusStaysInChunkEvenWhenAnAdjacentChunkIsCloser)
	{
		auto* chunk = grid.find_chunk(chunk_position);
		ASSERT_NE(chunk, nullptr);
		*chunk = World::Chunk{Material::Stone, Form::Wall};
		ASSERT_TRUE(grid.add({0, -1}, World::Chunk{Material::Stone, Form::Floor}));
		const World::GlobalPosition origin{3, 0};
		const World::GlobalPosition across{3, -1};
		const World::GlobalPosition local{3, 3};
		grid.find_cell(local)->form = Form::Floor;
		const auto item = Game::Entity::create(registry, database, "item_stone");

		EXPECT_EQ(spawner.find_spawn_position_near(item, origin), local);
		EXPECT_EQ(spawner.find_spawn_position_near(item, origin, 1.0), across);
		EXPECT_FALSE(registry.all_of<Location>(item));
	}
}
