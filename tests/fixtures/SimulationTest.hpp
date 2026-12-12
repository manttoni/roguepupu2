#pragma once

#include <memory>

#include <gtest/gtest.h>

#include "databases/EntityDatabase.hpp"
#include "game/Simulation.hpp"
#include "game/component/Component.hpp"
#include "game/entity/Entity.hpp"

// Exercise complete event trees against the registry owned by Simulation.
// CTest runs from the repository root so the normal data files are available.
class SimulationTest : public ::testing::Test
{
	protected:
		using Position = Game::World::GlobalPosition;
		std::unique_ptr<Game::Simulation> simulation;
		entt::entity actor = entt::null;
		const Position center{
			Game::World::Chunk::height / 2,
			Game::World::Chunk::width / 2};

		void SetUp() override
		{
			simulation = std::make_unique<Game::Simulation>(
				"item-interactions-test", EntityDatabase{}, "player_default");
			actor = simulation->get_player();

			auto* chunk = simulation->get_grid().find_chunk(
				Game::World::to_chunk(center));
			ASSERT_NE(chunk, nullptr);
			*chunk = Game::World::Chunk{
				Game::Enum::Material::Stone, Game::Enum::Form::Floor};

			// Replacing the chunk alone leaves generated trees, items and lights
			// in the registry. Start spatial queries with only the player.
			using Location = Game::Component::Value::Position;
			ASSERT_TRUE(registry().all_of<Location>(actor));
			registry().clear<Location>();
			simulation->get_lightmap().clear();
			registry().emplace<Location>(actor, center);
		}

		entt::registry& registry()
		{
			return simulation->get_registry();
		}

		const entt::registry& registry() const
		{
			return simulation->get_registry();
		}

		entt::entity create_entity(const Game::Entity::Definition::ID& id)
		{
			return Game::Entity::create(registry(), simulation->get_entity_database(), id);
		}

		void expect_rejected(const Game::Event::Node& result) const
		{
			EXPECT_EQ(result.outcome, Game::Event::Outcome::Rejected);
			EXPECT_TRUE(result.consequences.empty());
		}
};
