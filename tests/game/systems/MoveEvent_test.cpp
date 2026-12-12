#include <cmath>
#include <stdexcept>
#include <variant>

#include <gtest/gtest.h>

#include "fixtures/SimulationTest.hpp"

namespace
{
	namespace Component = Game::Component;
	namespace Event = Game::Event;
	using EntityPosition = Component::Value::Position;
	using MovementPoints = Component::Resource::MovementPoints;
	using CollisionMovement = Component::Value::CollisionMovement;

	class MoveEventTest : public SimulationTest
	{
		protected:
			const Vec2<int> direction{0, 1};

			void set_destination_to_wall()
			{
				simulation->get_grid().find_cell(center + direction)->form =
					Game::Enum::Form::Wall;
			}
	};

	TEST_F(MoveEventTest, BumpThroughWallWithCollisionDisabledMovesAndSpendsPointsOnce)
	{
		set_destination_to_wall();
		registry().get<CollisionMovement>(actor).value = false;
		registry().get<MovementPoints>(actor).current = 2.0;

		const auto node = simulation->simulate(Event::Bump{
			.entity = actor, .direction = direction});

		ASSERT_EQ(node.outcome, Event::Outcome::Accepted);
		EXPECT_EQ(std::get<Event::Bump>(node.event).entity, actor);
		ASSERT_EQ(node.consequences.size(), 3u);
		EXPECT_TRUE(std::holds_alternative<Event::LoseMovementPoints>(
			node.consequences[0].event));
		EXPECT_TRUE(std::holds_alternative<Event::LeavePosition>(
			node.consequences[1].event));
		EXPECT_TRUE(std::holds_alternative<Event::EnterPosition>(
			node.consequences[2].event));
		for (const auto& consequence : node.consequences)
			EXPECT_EQ(consequence.outcome, Event::Outcome::Accepted);
		EXPECT_EQ(registry().get<EntityPosition>(actor).value, center + direction);
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current, 1.0);
	}

	TEST_F(MoveEventTest, BumpAgainstWallWithCollisionEnabledHasNoConsequences)
	{
		set_destination_to_wall();
		registry().get<CollisionMovement>(actor).value = true;
		registry().get<MovementPoints>(actor).current = 2.0;

		const auto node = simulation->simulate(Event::Bump{
			.entity = actor, .direction = direction});

		expect_rejected(node);
		EXPECT_EQ(registry().get<EntityPosition>(actor).value, center);
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current, 2.0);
	}

	TEST_F(MoveEventTest, DirectMoveReportsMovementBlockedAndPreservesState)
	{
		set_destination_to_wall();
		registry().get<CollisionMovement>(actor).value = true;
		const auto points = registry().get<MovementPoints>(actor).current;

		const auto node = simulation->simulate(Event::Move{
			.entity = actor, .from = center, .to = center + direction});

		EXPECT_EQ(node.outcome, Event::Outcome::MovementBlocked);
		EXPECT_TRUE(node.consequences.empty());
		EXPECT_EQ(registry().get<EntityPosition>(actor).value, center);
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current, points);
	}

	TEST_F(MoveEventTest, BumpReportsInsufficientResourcesWithoutMovingOrSpendingPoints)
	{
		registry().get<CollisionMovement>(actor).value = false;
		registry().get<MovementPoints>(actor).current = 0.5;

		const auto node = simulation->simulate(Event::Bump{
			.entity = actor, .direction = direction});

		EXPECT_EQ(node.outcome, Event::Outcome::InsufficientResources);
		EXPECT_TRUE(node.consequences.empty());
		EXPECT_EQ(registry().get<EntityPosition>(actor).value, center);
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current, 0.5);
	}

	TEST_F(MoveEventTest, ExactDiagonalCostIsEnoughButOneRepresentableStepLessIsNot)
	{
		const Vec2<int> diagonal{-1, 1};
		const auto target = center + diagonal;
		const double cost = std::sqrt(2.0);
		const double shortfall = std::nextafter(cost, 0.0);
		auto& points = registry().get<MovementPoints>(actor);
		points.current = shortfall;
		const Event::Move move{actor, center, target};
		const auto rejected = simulation->simulate(move);
		EXPECT_EQ(rejected.outcome, Event::Outcome::InsufficientResources);
		EXPECT_TRUE(rejected.consequences.empty());
		EXPECT_EQ(points.current, shortfall);
		EXPECT_EQ(registry().get<EntityPosition>(actor).value, center);

		points.current = cost;
		const auto accepted = simulation->simulate(move);
		ASSERT_EQ(accepted.outcome, Event::Outcome::Accepted);
		ASSERT_EQ(accepted.consequences.size(), 3u);
		const auto& spent = std::get<Event::LoseMovementPoints>(accepted.consequences[0].event);
		EXPECT_EQ(spent.entity, actor);
		EXPECT_DOUBLE_EQ(spent.amount, cost);
		EXPECT_EQ(std::get<Event::LeavePosition>(accepted.consequences[1].event).position, center);
		EXPECT_EQ(std::get<Event::EnterPosition>(accepted.consequences[2].event).position, target);
		EXPECT_EQ(registry().get<EntityPosition>(actor).value, target);
		EXPECT_DOUBLE_EQ(points.current, 0.0);
	}

	TEST_F(MoveEventTest, ReplayingAMoveWithAStaleOriginDoesNotChargeTwice)
	{
		const auto target = center + direction;
		const Event::Move move{actor, center, target};
		ASSERT_EQ(simulation->simulate(move).outcome, Event::Outcome::Accepted);
		const double remaining = registry().get<MovementPoints>(actor).current;
		EXPECT_THROW(simulation->simulate(move), std::runtime_error);
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current, remaining);
		EXPECT_EQ(registry().get<EntityPosition>(actor).value, target);
	}

	TEST_F(MoveEventTest, BlockedDestinationTakesPrecedenceOverExhaustion)
	{
		registry().get<MovementPoints>(actor).current = 0.0;
		set_destination_to_wall();
		const auto direct = simulation->simulate(Event::Move{actor, center, center + direction});
		EXPECT_EQ(direct.outcome, Event::Outcome::MovementBlocked);
		EXPECT_TRUE(direct.consequences.empty());
		expect_rejected(simulation->simulate(Event::Bump{actor, direction}));
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current, 0.0);
		EXPECT_EQ(registry().get<EntityPosition>(actor).value, center);
	}

	TEST_F(MoveEventTest, CrossingANegativeBoundaryRequestsTheDestinationChunkOnce)
	{
		const Position from{3, 0};
		const Position to{3, -1};
		const auto west = Game::World::to_chunk(to);
		auto& grid = simulation->get_grid();
		const Game::World::Chunk floor{Game::Enum::Material::Stone, Game::Enum::Form::Floor};
		if (auto* loaded = grid.find_chunk(west))
			*loaded = floor;
		else
		{
			ASSERT_TRUE(grid.add(west, floor));
		}
		registry().replace<EntityPosition>(actor, from);
		const auto move = simulation->simulate(Event::Move{actor, from, to});

		ASSERT_EQ(move.outcome, Event::Outcome::Accepted);
		ASSERT_EQ(move.consequences.size(), 3u);
		const auto& enter = move.consequences.back();
		ASSERT_EQ(enter.consequences.size(), 1u);
		const auto& load = enter.consequences.front();
		EXPECT_EQ(std::get<Event::LoadChunks>(load.event).position, west);
		EXPECT_EQ(load.outcome, Event::Outcome::Accepted);
		EXPECT_EQ(registry().get<EntityPosition>(actor).value, to);
	}
}
