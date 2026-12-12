#include <limits>

#include <gtest/gtest.h>

#include "game/Scheduler.hpp"

namespace
{
	using Game::Turn::Controller;
	using Game::Turn::Scheduler;

	class SchedulerTest : public ::testing::Test
	{
		protected:
			entt::registry registry;
			Scheduler turns;
			const entt::entity player = registry.create();
			const entt::entity first = registry.create();
			const entt::entity second = registry.create();
			const entt::entity third = registry.create();
	};

	TEST_F(SchedulerTest, SingleActorStartsANewRoundOnEveryTurn)
	{
		turns.add({player, Controller::Player, 12});
		for (std::size_t round = 0; round < 4; ++round)
		{
			EXPECT_EQ(turns.get_round(), round);
			EXPECT_EQ(turns.current_actor().entity, player);
			EXPECT_EQ(turns.current_actor().controller, Controller::Player);
			EXPECT_EQ(turns.current_actor().initiative, 12);
			turns.next_turn();
		}
	}

	TEST_F(SchedulerTest, InitiativeOrdersTurnsAndTiesPreserveArrivalOrder)
	{
		turns.add({player, Controller::Player, std::numeric_limits<int>::max()});
		turns.add({first, Controller::AI, -5});
		turns.add({second, Controller::AI, std::numeric_limits<int>::min()});
		turns.add({third, Controller::AI, -5});

		for (std::size_t round = 0; round < 3; ++round)
		for (auto expected : {player, first, third, second})
		{
			ASSERT_EQ(turns.get_round(), round);
			ASSERT_EQ(turns.current_actor().entity, expected);
			EXPECT_EQ(turns.current_actor().controller,
				expected == player ? Controller::Player : Controller::AI);
			turns.next_turn();
		}
	}

	TEST_F(SchedulerTest, JoiningBeforeCurrentActorDoesNotInterruptOrRepeatItsTurn)
	{
		turns.add({first, Controller::AI, 10});
		turns.add({player, Controller::Player, 5});
		turns.next_turn();

		turns.add({second, Controller::AI, 7});
		turns.add({third, Controller::AI, 11});
		EXPECT_EQ(turns.current_actor().entity, player);
		EXPECT_EQ(turns.get_round(), 0u);

		for (auto expected : {third, first, second, player})
		{
			turns.next_turn();
			EXPECT_EQ(turns.current_actor().entity, expected);
			EXPECT_EQ(turns.get_round(), 1u);
		}
	}

	TEST_F(SchedulerTest, JoiningAtOrBelowCurrentInitiativeGetsATurnThisRound)
	{
		turns.add({player, Controller::Player, 10});
		turns.add({first, Controller::AI, 5});
		turns.next_turn();
		turns.add({second, Controller::AI, 3});
		turns.add({third, Controller::AI, 5});

		for (auto expected : {first, third, second})
		{
			EXPECT_EQ(turns.current_actor().entity, expected);
			EXPECT_EQ(turns.get_round(), 0u);
			turns.next_turn();
		}
		EXPECT_EQ(turns.current_actor().entity, player);
		EXPECT_EQ(turns.get_round(), 1u);
	}
}
