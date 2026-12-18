#include <algorithm>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_set>

#include <gtest/gtest.h>

#include "game/Query.hpp"
#include "game/Simulation.hpp"
#include "game/system/Vision.hpp"

namespace
{
	namespace Component = Game::Component;
	namespace Event = Game::Event;
	namespace World = Game::World;
	using Location = Component::Value::Position;
	using Owner = Component::Value::ContainedIn;
	using Inventory = Component::List::Inventory;
	using Movement = Component::Resource::MovementPoints;
	using Vision = Component::Runtime::Vision;

	TEST(NewGame, MissingPlayerDefinitionFailsDuringConstruction)
	{
		EXPECT_THROW((Game::Simulation{"seed", EntityDatabase{}, "missing_player"}),
			std::runtime_error);
	}

	// Keep the generated world intact. The small system tests replace its terrain
	// and so cannot detect disagreements between the generator and spawner.
	TEST(NewGame, GeneratedEntitiesHaveValidLocationsAndBidirectionalOwnership)
	{
		const EntityDatabase database;
		for (const auto* seed : {"item-interactions-test", "0", "negative-coordinates"})
		{
			SCOPED_TRACE(seed);
			Game::Simulation game{seed, database, "player_default"};
			auto& registry = game.get_registry();
			const auto player = game.get_player();
			ASSERT_TRUE(registry.valid(player));
			ASSERT_TRUE(registry.all_of<Location>(player));
			EXPECT_TRUE(Game::Query::living_actors(registry).contains(player));
			EXPECT_EQ(game.current_actor().entity, player);
			EXPECT_EQ(game.current_actor().controller, Game::Turn::Controller::Player);
			EXPECT_TRUE(game.get_generator().get_spawn_requests().empty());

			for (auto entity : registry.view<Location>())
			{
				const auto p = registry.get<Location>(entity).value;
				SCOPED_TRACE(p.to_string());
				const auto* cell = game.get_grid().find_cell(p);
				ASSERT_NE(cell, nullptr);
				EXPECT_EQ(cell->form, Game::Enum::Form::Floor);
				EXPECT_TRUE(Game::Entity::valid_entity(registry, entity));
				EXPECT_FALSE(registry.all_of<Owner>(entity));
				if (registry.all_of<Component::Tag::Plant>(entity))
				{
					EXPECT_EQ(cell->material, Game::Enum::Material::Soil);
				}
				if (registry.get<Component::Value::CollisionMovement>(entity).value)
				{
					EXPECT_EQ(Game::Query::find_all(registry, Location{p}).size(), 1u);
				}
			}

			std::unordered_set<entt::entity> carried;
			for (auto holder : registry.view<Inventory>())
			for (auto item : registry.get<Inventory>(holder).values)
			{
				ASSERT_TRUE(registry.valid(item));
				ASSERT_TRUE(registry.all_of<Owner>(item));
				EXPECT_EQ(registry.get<Owner>(item).value, holder);
				EXPECT_FALSE(registry.all_of<Location>(item));
				EXPECT_TRUE(carried.insert(item).second);
			}
			EXPECT_EQ(carried.size(), registry.view<Owner>().size());
		}
	}

	TEST(NewGame, SeededWalkMaintainsPositionResourcesTurnsAndExploration)
	{
		Game::Simulation game{"item-interactions-test", EntityDatabase{}, "player_default"};
		auto& registry = game.get_registry();
		const auto player = game.get_player();
		ASSERT_TRUE(registry.all_of<Location>(player));
		const auto& points = registry.get<Movement>(player);
		std::mt19937 directions{219};
		std::size_t rounds = 0;
		std::size_t moved = 0;

		for (int step = 0; step < 120; ++step)
		{
			SCOPED_TRACE(step);
			const auto from = registry.get<Location>(player).value;
			const auto neighbors = World::neighbors(from);
			const auto to = neighbors[directions() % neighbors.size()];
			const auto cost = World::distance(from, to);
			const auto before = points.current;
			SCOPED_TRACE(from.to_string() + " -> " + to.to_string());
			const auto action = game.simulate(Event::Bump{player, to - from});

			ASSERT_TRUE(action.outcome.has_value());
			ASSERT_TRUE(registry.all_of<Location>(player));
			const auto position = registry.get<Location>(player).value;
			if (action.outcome == Event::Outcome::Accepted)
			{
				++moved;
				EXPECT_EQ(position, to);
				EXPECT_DOUBLE_EQ(points.current, before - cost);
				EXPECT_GE(points.current, 0.0);
				const auto* cell = game.get_grid().find_cell(position);
				ASSERT_NE(cell, nullptr);
				EXPECT_EQ(cell->form, Game::Enum::Form::Floor);
				const auto blockers = Game::Query::find_all(registry,
					Location{position}, Component::Value::CollisionMovement{true});
				EXPECT_EQ(blockers, std::vector<entt::entity>{player});
			}
			else
			{
				EXPECT_EQ(position, from);
				EXPECT_EQ(points.current, before);
				EXPECT_TRUE(action.consequences.empty());
				if (action.outcome == Event::Outcome::InsufficientResources)
				{
					EXPECT_LT(before, cost);
					ASSERT_EQ(game.simulate(Event::EndTurn{player}).outcome, Event::Outcome::Accepted);
					EXPECT_EQ(points.current, points.maximum);
					++rounds;
				}
				else
				{
					EXPECT_EQ(action.outcome, Event::Outcome::Rejected);
				}
			}
			ASSERT_EQ(game.current_actor().entity, player);
			ASSERT_EQ(game.get_scheduler().get_round(), rounds);

			if (step % 20 == 0)
			{
				const auto explored = registry.get<Vision>(player).seen_positions;
				Game::System::Vision::update_vision(registry, game.get_grid(), player);
				const auto& vision = registry.get<Vision>(player);
				EXPECT_TRUE(vision.seen_positions.contains(position));
				EXPECT_NE(std::find(vision.visible_entities.begin(), vision.visible_entities.end(), player),
					vision.visible_entities.end());
				for (const auto p : explored)
					ASSERT_TRUE(vision.seen_positions.contains(p)) << p;
			}
		}
		EXPECT_GT(moved, 0u);
		EXPECT_GT(rounds, 0u);
	}
}
