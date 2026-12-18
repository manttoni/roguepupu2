#pragma once

#include <algorithm>
#include <vector>

#include "fixtures/SimulationTest.hpp"

class ItemInteractionTest : public SimulationTest
{
	protected:
		using Inventory = Game::Component::List::Inventory;
		using Owner = Game::Component::Value::ContainedIn;

		const std::vector<entt::entity>& inventory() const
		{
			return registry().get<Inventory>(actor).values;
		}

		entt::entity make_carried_item()
		{
			const auto item = create_entity("item_stone");
			registry().get<Inventory>(actor).values.push_back(item);
			registry().emplace<Owner>(item, actor);
			return item;
		}

		entt::entity make_ground_item(Position position)
		{
			const auto item = create_entity("item_stone");
			registry().emplace<Game::Component::Value::Position>(item, position);
			return item;
		}

		void expect_carried(entt::entity item) const
		{
			ASSERT_TRUE(registry().valid(item));
			const auto* owner = registry().try_get<Owner>(item);
			ASSERT_NE(owner, nullptr);
			EXPECT_EQ(owner->value, actor);
			EXPECT_EQ(std::count(inventory().begin(), inventory().end(), item), 1);
			EXPECT_FALSE(registry().all_of<Game::Component::Value::Position>(item));
		}

		void expect_on_ground(entt::entity item, Position expected) const
		{
			ASSERT_TRUE(registry().valid(item));
			const auto* position =
				registry().try_get<Game::Component::Value::Position>(item);
			ASSERT_NE(position, nullptr);
			EXPECT_EQ(position->value, expected);
			EXPECT_FALSE(registry().all_of<Owner>(item));
			EXPECT_EQ(std::count(inventory().begin(), inventory().end(), item), 0);
		}
};
