#include "fixtures/SimulationTest.hpp"

namespace
{
	namespace Event = Game::Event;
	namespace Component = Game::Component;
	using namespace Game::Component::Resource;
	using Game::Turn::Controller;

	class TurnTest : public SimulationTest
	{
		protected:
			void exhaust(entt::entity entity)
			{
				registry().get<ActionPoints>(entity).current = 0;
				registry().get<BonusActionPoints>(entity).current = 0;
				registry().get<MovementPoints>(entity).current = 0.25;
			}

			void expect_turn_change(entt::entity from, entt::entity to)
			{
				ASSERT_EQ(simulation->current_actor().entity, from);
				const auto end = simulation->simulate(Event::EndTurn{from});
				ASSERT_EQ(end.outcome, Event::Outcome::Accepted);
				ASSERT_EQ(end.consequences.size(), 1u);
				const auto& begin = end.consequences.front();
				ASSERT_EQ(begin.outcome, Event::Outcome::Accepted);
				EXPECT_EQ(std::get<Event::BeginTurn>(begin.event).entity, to);
				EXPECT_TRUE(begin.consequences.empty());
				EXPECT_EQ(simulation->current_actor().entity, to);
			}
	};

	TEST_F(TurnTest, BeginTurnRestoresChangedMaximaWithoutHealingOrAdvancing)
	{
		registry().replace<ActionPoints>(actor, 3);
		registry().replace<BonusActionPoints>(actor, 2);
		registry().replace<MovementPoints>(actor, 4.5);
		registry().replace<HitPoints>(actor, 15).current = 4;
		exhaust(actor);

		const auto result = simulation->simulate(Event::BeginTurn{actor});

		EXPECT_EQ(result.outcome, Event::Outcome::Accepted);
		EXPECT_EQ(registry().get<ActionPoints>(actor).current, 3);
		EXPECT_EQ(registry().get<BonusActionPoints>(actor).current, 2);
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current, 4.5);
		EXPECT_EQ(registry().get<HitPoints>(actor).current, 4);
		EXPECT_EQ(simulation->current_actor().entity, actor);
		EXPECT_EQ(simulation->get_scheduler().get_round(), 0u);
	}

	TEST_F(TurnTest, EndingATurnReplenishesOnlyTheIncomingActor)
	{
		const auto npc = create_entity("player_default");
		ASSERT_TRUE(registry().valid(npc));
		registry().remove<Component::Tag::Player>(npc);
		const auto spawn = simulation->simulate(Event::Spawn{
			npc, center + Vec2<int>{0, 1}, 0.0});
		ASSERT_EQ(spawn.outcome, Event::Outcome::Accepted);
		exhaust(actor);
		exhaust(npc);

		ASSERT_NO_FATAL_FAILURE(expect_turn_change(actor, npc));
		EXPECT_EQ(simulation->current_actor().controller, Controller::AI);
		EXPECT_EQ(simulation->get_scheduler().get_round(), 0u);
		EXPECT_EQ(registry().get<ActionPoints>(actor).current, 0);
		EXPECT_EQ(registry().get<BonusActionPoints>(actor).current, 0);
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current, 0.25);
		EXPECT_EQ(registry().get<ActionPoints>(npc).current,
			registry().get<ActionPoints>(npc).maximum);
		EXPECT_EQ(registry().get<BonusActionPoints>(npc).current,
			registry().get<BonusActionPoints>(npc).maximum);

		exhaust(npc);
		ASSERT_NO_FATAL_FAILURE(expect_turn_change(npc, actor));
		EXPECT_EQ(simulation->current_actor().controller, Controller::Player);
		EXPECT_EQ(simulation->get_scheduler().get_round(), 1u);
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current,
			registry().get<MovementPoints>(actor).maximum);
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(npc).current, 0.25);
	}

	TEST_F(TurnTest, ExhaustedPlayerCanRetryTheSameStepNextRound)
	{
		exhaust(actor);
		const Event::Bump step{actor, {1, 0}};
		ASSERT_EQ(simulation->simulate(step).outcome, Event::Outcome::InsufficientResources);
		EXPECT_EQ(simulation->get_scheduler().get_round(), 0u);

		ASSERT_NO_FATAL_FAILURE(expect_turn_change(actor, actor));
		ASSERT_EQ(simulation->simulate(step).outcome, Event::Outcome::Accepted);

		EXPECT_EQ(simulation->get_scheduler().get_round(), 1u);
		EXPECT_EQ(registry().get<Component::Value::Position>(actor).value, center + step.direction);
		const auto& points = registry().get<MovementPoints>(actor);
		EXPECT_DOUBLE_EQ(points.current, points.maximum - 1.0);
	}

	TEST_F(TurnTest, NullEventAndMissingResourceDoNotAdvanceOrSpendPoints)
	{
		exhaust(actor);
		expect_rejected(simulation->simulate(Event::Null{}));
		const auto item = create_entity("item_stone");
		expect_rejected(simulation->simulate(Event::LoseMovementPoints{item, 1.0}));
		EXPECT_FALSE(registry().all_of<MovementPoints>(item));
		EXPECT_DOUBLE_EQ(registry().get<MovementPoints>(actor).current, 0.25);
		EXPECT_EQ(simulation->get_scheduler().get_round(), 0u);
	}
}
