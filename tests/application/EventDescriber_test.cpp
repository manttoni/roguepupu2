#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "application/EventDescriber.hpp"
#include "fixtures/ItemInteractionTest.hpp"
#include "utils/Utils.hpp"

namespace
{
	namespace Event = Game::Event;

	class EventDescriberTest : public ItemInteractionTest
	{
		protected:
			entt::entity make_unplaced_item()
			{
				return Game::Entity::create(
					registry(), simulation->get_entity_database(), "item_stone");
			}
	};

	TEST_F(EventDescriberTest, PlayerReceiptProducesOneMessage)
	{
		const auto item = make_unplaced_item();
		const auto root = simulation->simulate(Event::ReceiveItem{
			.entity = actor, .item = item});
		ASSERT_EQ(root.outcome, Event::Outcome::Accepted);

		const auto messages = EventDescriber::describe(*simulation, root);

		ASSERT_EQ(messages.size(), 1u);
		EXPECT_NE(messages.front().find(" receives "), std::string::npos);
	}

	TEST_F(EventDescriberTest, OtherActorsReceiptProducesNoBlankOrVisibleMessage)
	{
		const auto item = make_unplaced_item();
		const auto other = registry().create();
		registry().emplace<Inventory>(other);
		const auto root = simulation->simulate(Event::ReceiveItem{
			.entity = other, .item = item});
		ASSERT_EQ(root.outcome, Event::Outcome::Accepted);
		EXPECT_TRUE(registry().get<Inventory>(other).contains(item));

		EXPECT_TRUE(EventDescriber::describe(*simulation, root).empty());
	}

	TEST_F(EventDescriberTest, TraversesPastASilentChildToDescribeAPlayerReceipt)
	{
		const auto other_item = make_unplaced_item();
		const auto player_item = make_unplaced_item();
		const auto other = registry().create();
		registry().emplace<Inventory>(other);
		auto other_receipt = simulation->simulate(Event::ReceiveItem{
			.entity = other, .item = other_item});
		auto player_receipt = simulation->simulate(Event::ReceiveItem{
			.entity = actor, .item = player_item});
		ASSERT_EQ(other_receipt.outcome, Event::Outcome::Accepted);
		ASSERT_EQ(player_receipt.outcome, Event::Outcome::Accepted);

		auto root = Event::Node::accepted();
		root.consequences.push_back(std::move(other_receipt));
		root.consequences.push_back(std::move(player_receipt));
		const auto messages = EventDescriber::describe(*simulation, root);

		ASSERT_EQ(messages.size(), 1u);
		EXPECT_NE(messages.front().find(" receives "), std::string::npos);
	}

	TEST_F(EventDescriberTest, SimulatedItemActionsProduceExactlyOneMessageEach)
	{
		const auto item = make_ground_item(center);
		registry().get<Game::Component::Value::Name>(item).value = "Pebble";
		registry().get<Game::Component::Value::Name>(actor).value = "Player";
		auto check = [&](const Event::Any& action, const std::string& expected)
		{
			SCOPED_TRACE(expected);
			const auto result = simulation->simulate(action);
			ASSERT_EQ(result.outcome, Event::Outcome::Accepted);
			const auto lines = EventDescriber::describe(*simulation, result);
			ASSERT_EQ(lines.size(), 1u);
			EXPECT_EQ(Utils::without_markups(lines.front()), expected);
		};
		check(Event::PickUp{actor, item}, "Player receives Pebble");
		check(Event::Equip{actor, item}, "Player equips Pebble");
		check(Event::Unequip{actor, item}, "Player unequips Pebble");
		check(Event::Drop{actor, item}, "Player drops Pebble");
		const auto second_drop = simulation->simulate(Event::Drop{actor, item});
		expect_rejected(second_drop);
		EXPECT_TRUE(EventDescriber::describe(*simulation, second_drop).empty());
	}

	TEST_F(EventDescriberTest, ThrowNamesAnEntityTargetButNotACoordinateTarget)
	{
		const auto target = create_entity("plant_tree");
		registry().emplace<Game::Component::Value::Position>(target, center + Vec2<int>{1, 1});
		registry().get<Game::Component::Value::Name>(target).value = "Tree";
		const auto aimed = simulation->simulate(Event::Throw{actor, make_carried_item(), target});
		const auto ground = simulation->simulate(Event::Throw{actor, make_carried_item(), center});
		const auto named = EventDescriber::describe(*simulation, aimed);
		const auto unnamed = EventDescriber::describe(*simulation, ground);
		ASSERT_EQ(named.size(), 1u);
		ASSERT_EQ(unnamed.size(), 1u);
		EXPECT_EQ(Utils::without_markups(named.front()),
			Utils::without_markups(unnamed.front()) + " at Tree");
	}

	TEST_F(EventDescriberTest, DescriptionsFollowParentThenChildOrderAndSkipRejections)
	{
		// Descriptions can be tested independently of the unimplemented combat handlers.
		const auto roll = [](int result)
		{
			auto node = Event::Node::accepted();
			node.event = Event::DiceRoll{Game::Dice{"d20+2"}, result, 15};
			return node;
		};
		auto root = roll(4);
		auto first = roll(8);
		first.consequences.push_back(roll(12));
		auto rejected = Event::Node::rejected();
		rejected.event = Event::Death{actor};
		root.consequences = {first, rejected, roll(16)};

		const std::vector<std::string> expected{
			"Roll: 1d20+2 = 4 against 15.", "Roll: 1d20+2 = 8 against 15.",
			"Roll: 1d20+2 = 12 against 15.", "Roll: 1d20+2 = 16 against 15."};
		EXPECT_EQ(EventDescriber::describe(*simulation, root), expected);
	}
}
