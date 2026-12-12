#include <limits>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "application/EntityDescriber.hpp"
#include "application/Messages.hpp"
#include "game/component/Component.hpp"
#include "external/entt/entt.hpp"

namespace
{
	TEST(MessageHistory, BatchesPreserveOrderAndGetLastDoesNotConsumeHistory)
	{
		Messages log;
		EXPECT_TRUE(log.get_last(1).empty());
		log.add("first");
		log.add(std::vector<std::string>{"second", "third"});
		log.add(std::vector<std::string>{});
		log.add("fourth");
		EXPECT_TRUE(log.get_last(0).empty());
		const std::vector<std::string> tail{"third", "fourth"};
		const std::vector<std::string> all{"first", "second", "third", "fourth"};
		EXPECT_EQ(log.get_last(2), tail);
		EXPECT_EQ(log.get_last(std::numeric_limits<std::size_t>::max()), all);
		EXPECT_EQ(log.get_last(2), tail);
	}

	TEST(EntityDescriptions, InvalidUnnamedAndRecycledEntitiesAreDistinguishable)
	{
		entt::registry registry;
		const EntityDescriber describe{registry};
		const auto original = registry.create();
		const auto id = std::to_string(entt::to_integral(original));
		EXPECT_EQ(describe.describe(entt::null), "<null entity>");
		EXPECT_EQ(describe.describe(original), "<unnamed entity " + id + ">");
		registry.destroy(original);
		const auto replacement = registry.create();
		registry.emplace<Game::Component::Value::Name>(replacement, "Replacement");
		EXPECT_EQ(describe.describe(original), "<invalid entity " + id + ">");
		EXPECT_EQ(describe.describe(replacement), "Replacement");
	}

	TEST(EntityDescriptions, ColorIsScopedToTheNameAndReflectsChanges)
	{
		entt::registry registry;
		const auto entity = registry.create();
		const EntityDescriber describe{registry};
		registry.emplace<Game::Component::Value::Name>(entity, "Tree");
		EXPECT_EQ(describe.describe(entity), "Tree");
		registry.emplace<Game::Component::Value::Color>(entity, Ncurses::Color{2, 1, 0});
		EXPECT_EQ(describe.describe(entity), "{2,1,0}Tree{reset}");
		registry.get<Game::Component::Value::Name>(entity).value = "Stump";
		EXPECT_EQ(describe.describe(entity), "{2,1,0}Stump{reset}");
	}
}
