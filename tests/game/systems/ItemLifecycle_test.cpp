#include <algorithm>
#include <vector>

#include "fixtures/ItemInteractionTest.hpp"
#include "game/system/Equipment.hpp"

namespace
{
	namespace Event = Game::Event;
	using Game::Component::List::EquippedItems;
	using Location = Game::Component::Value::Position;

	class ItemLifecycleTest : public ItemInteractionTest
	{
		protected:
			entt::entity other = entt::null;
			const Position adjacent = center + Vec2<int>{1, 0};

			void SetUp() override
			{
				ASSERT_NO_FATAL_FAILURE(ItemInteractionTest::SetUp());
				other = registry().create();
				registry().emplace<Inventory>(other);
				registry().emplace<EquippedItems>(other);
				registry().emplace<Location>(other, adjacent);
			}

			void expect_owner(entt::entity item, entt::entity owner, bool equipped) const
			{
				ASSERT_TRUE(registry().valid(item));
				for (const auto holder : {actor, other})
				{
					const auto& items = registry().get<Inventory>(holder).values;
					const auto& gear = registry().get<EquippedItems>(holder).values;
					EXPECT_EQ(std::count(items.begin(), items.end(), item), holder == owner ? 1 : 0);
					const bool wearing = holder == owner && equipped;
					EXPECT_EQ(std::count(gear.begin(), gear.end(), item), wearing ? 1 : 0);
					EXPECT_EQ(Game::System::Equipment::is_equipped(registry(), holder, item), wearing);
				}

				if (owner == entt::null)
				{
					EXPECT_FALSE(registry().all_of<Owner>(item));
					EXPECT_TRUE(registry().all_of<Location>(item));
				}
				else
				{
					ASSERT_TRUE(registry().all_of<Owner>(item));
					EXPECT_EQ(registry().get<Owner>(item).value, owner);
					EXPECT_FALSE(registry().all_of<Location>(item));
				}
			}
	};

	TEST_F(ItemLifecycleTest, RepeatedTransfersDropAndPickupKeepExactlyOneOwnerOrLocation)
	{
		const auto item = make_ground_item(center);
		const auto spare = make_carried_item();
		ASSERT_EQ(simulation->simulate(Event::Equip{actor, spare}).outcome, Event::Outcome::Accepted);

		for (int cycle = 0; cycle < 5; ++cycle)
		{
			SCOPED_TRACE(cycle);
			const auto step = [&](Event::Any event, entt::entity owner, bool equipped)
			{
				const auto node = simulation->simulate(event);
				ASSERT_EQ(node.outcome, Event::Outcome::Accepted);
				expect_owner(item, owner, equipped);
				expect_owner(spare, actor, true);
			};
			step(Event::PickUp{actor, item}, actor, false);
			step(Event::Equip{actor, item}, actor, true);
			step(Event::Take{other, item}, other, false);
			step(Event::Equip{other, item}, other, true);
			expect_rejected(simulation->simulate(Event::Throw{actor, item, center}));
			expect_owner(item, other, true);
			step(Event::Drop{other, item}, entt::null, false);
			expect_on_ground(item, adjacent);
			step(Event::PickUp{other, item}, other, false);
			step(Event::Throw{other, item, actor}, entt::null, false);
			expect_on_ground(item, center);
		}
	}

	TEST_F(ItemLifecycleTest, DuplicateReceiptAndForeignLossDoNotAlterEquipment)
	{
		const auto item = make_carried_item();
		ASSERT_EQ(simulation->simulate(Event::Equip{actor, item}).outcome, Event::Outcome::Accepted);

		expect_rejected(simulation->simulate(Event::ReceiveItem{actor, item}));
		expect_rejected(simulation->simulate(Event::LoseItem{other, item}));
		expect_owner(item, actor, true);
	}

	TEST_F(ItemLifecycleTest, DroppingWithoutAPositionPreservesOwnershipAndEquipment)
	{
		const auto item = make_carried_item();
		ASSERT_EQ(simulation->simulate(Event::Equip{actor, item}).outcome, Event::Outcome::Accepted);
		registry().remove<Location>(actor);

		expect_rejected(simulation->simulate(Event::Drop{actor, item}));
		expect_owner(item, actor, true);
	}

	TEST_F(ItemLifecycleTest, StaleItemHandleCannotPickUpAReplacementEntity)
	{
		const auto stale = make_ground_item(center);
		registry().destroy(stale);
		const auto replacement = make_ground_item(center);
		ASSERT_NE(stale, replacement);

		expect_rejected(simulation->simulate(Event::PickUp{actor, stale}));
		expect_on_ground(replacement, center);
		EXPECT_TRUE(inventory().empty());
	}

	TEST_F(ItemLifecycleTest, DISABLED_TakingAnAlreadyOwnedItemMustNotUnequipIt)
	{
		const auto item = make_carried_item();
		ASSERT_EQ(simulation->simulate(Event::Equip{actor, item}).outcome, Event::Outcome::Accepted);
		simulation->simulate(Event::Take{actor, item});
		expect_owner(item, actor, true);
	}

	TEST_F(ItemLifecycleTest, DISABLED_ReceivingAGroundItemCannotLeaveItBothCarriedAndOnTheMap)
	{
		const auto item = make_ground_item(center);
		simulation->simulate(Event::ReceiveItem{actor, item});
		const bool carried = registry().get<Inventory>(actor).contains(item);
		expect_owner(item, carried ? actor : entt::null, false);
	}

	TEST_F(ItemLifecycleTest, DISABLED_ActorCannotPickItselfUp)
	{
		const auto node = simulation->simulate(Event::PickUp{actor, actor});
		expect_rejected(node);
		EXPECT_FALSE(registry().all_of<Owner>(actor));
		EXPECT_FALSE(registry().get<Inventory>(actor).contains(actor));
		EXPECT_TRUE(registry().all_of<Location>(actor));
	}
}
