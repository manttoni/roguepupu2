#include <algorithm>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <gtest/gtest.h>

#include "game/Query.hpp"
#include "game/entity/Entity.hpp"
#include "utils/IO.hpp"

namespace
{
	namespace Entity = Game::Entity;
	namespace Component = Game::Component;
	namespace Value = Component::Value;
	namespace Tag = Component::Tag;
	namespace Query = Game::Query;

	TEST(EntityId, AcceptsLowercaseNamesWithInternalSeparatorsAndDigits)
	{
		for (const auto* id : {"a", "z9", "a_0", "player_default", "room_2_nw"})
			EXPECT_TRUE(Entity::valid_id(id)) << id;

		for (const auto* id : {"", "_", "_item", "9lives", "A", "iT", "a_", "a__b",
			"two words", "a-b", "a.b", "a/b", "abc\n"})
			EXPECT_FALSE(Entity::valid_id(id)) << id;
	}

	TEST(EntityData, EveryShippedDefinitionLoadsAndCreatesAValidEntity)
	{
		const auto raw = IO::read_json(EntityDatabase::entity_definitions_path);
		const EntityDatabase database;
		entt::registry registry;
		ASSERT_FALSE(raw.empty());
		ASSERT_EQ(database.definitions.size(), raw.size());
		for (const auto& [id, data] : raw.items())
		{
			SCOPED_TRACE(id);
			ASSERT_TRUE(database.definitions.contains(id));
			EXPECT_EQ(database.definitions.at(id), data);
			const auto entity = Entity::create(registry, database, id);
			ASSERT_TRUE(registry.valid(entity));
			EXPECT_TRUE(Entity::valid_entity(registry, entity));
			EXPECT_EQ(registry.all_of<Component::Runtime::Vision>(entity),
				registry.all_of<Tag::Creature>(entity));
			registry.destroy(entity);
			EXPECT_FALSE(Entity::valid_entity(registry, entity));
		}
	}

	TEST(EntityData, AllShippedKeysAndTagsAreKnownAndTagsAreUnique)
	{
		const auto tags = Tag::get_ids();
		const std::unordered_set<std::string> components{
			"Tags",
#define X(name, type) #name,
#include "game/component/Value.def"
#include "game/component/Resource.def"
#include "game/component/List.def"
#undef X
		};
		const auto definitions = IO::read_json(EntityDatabase::entity_definitions_path);
		for (const auto& [id, data] : definitions.items())
		{
			SCOPED_TRACE(id);
			std::unordered_set<std::string> seen;
			for (const auto& tag : data.at("Tags").get<std::vector<std::string>>())
			{
				EXPECT_NE(std::find(tags.begin(), tags.end(), tag), tags.end()) << tag;
				EXPECT_TRUE(seen.insert(tag).second) << "Duplicate tag " << tag;
			}
			for (const auto& [name, value] : data.items())
			{
				EXPECT_TRUE(components.contains(name)) << name;
				if (name == "Glyph")
				{
					EXPECT_EQ(value.get<std::string>().size(), 1u);
				}
			}
		}
	}

	TEST(EntityData, AllReferencedDefinitionsExistAndHaveTheRequiredTags)
	{
		const EntityDatabase database;
		const std::unordered_map<std::string, std::string> expected{
			{"Lights", "Light"}, {"SpawnLoot", "LootTable"},
			{"EntityIDs", "Item"}, {"DamageRolls", "DamageRoll"}};
		for (const auto& [id, data] : database.definitions)
		for (const auto& [key, values] : data.items())
		{
			if (!Component::value_is_entity_id(key))
				continue;

			SCOPED_TRACE(id + "." + key);
			ASSERT_TRUE(values.is_array());
			for (const auto& ref : values.get<std::vector<std::string>>())
			{
				ASSERT_TRUE(database.definitions.contains(ref)) << ref;
				if (expected.contains(key))
				{
					const auto& tags = database.definitions.at(ref).at("Tags");
					EXPECT_NE(std::find(tags.begin(), tags.end(), expected.at(key)), tags.end())
						<< ref << " requires " << expected.at(key);
				}
			}
		}
	}

	TEST(EntityData, AllGeneratorLayersAndSpawnsResolve)
	{
		const auto config = IO::read_json("data/generator/conf.json");
		const auto& layers = config.at("layers");
		const EntityDatabase database;
		for (const auto& base : config.at("bases"))
			EXPECT_TRUE(layers.contains(base.get<std::string>())) << base;
		for (const auto& [id, layer] : layers.items())
		{
			SCOPED_TRACE(id);
			if (layer.contains("noise"))
			{
				for (const auto& region : layer.at("noise").at("regions"))
					EXPECT_TRUE(layers.contains(region.at("id").get<std::string>())) << region;
			}
			if (!layer.contains("entities"))
				continue;
			for (const auto& entry : layer.at("entities"))
			{
				const auto target = entry.at("id").get<std::string>();
				ASSERT_TRUE(database.definitions.contains(target)) << target;
				const auto& tags = database.definitions.at(target).at("Tags");
				EXPECT_NE(std::find(tags.begin(), tags.end(), "WorldObject"), tags.end()) << target;
				const auto chance = entry.value("chance", 1.0);
				EXPECT_GE(chance, 0.0);
				EXPECT_LE(chance, 1.0);
			}
		}
	}

	TEST(EntityData, CopiesHaveIndependentResourcesInventoriesAndVision)
	{
		entt::registry registry;
		const EntityDatabase database;
		const auto first = Entity::create(registry, database, "player_default");
		const auto second = Entity::create(registry, database, "player_default");
		using Movement = Component::Resource::MovementPoints;
		using Inventory = Component::List::Inventory;
		using Vision = Component::Runtime::Vision;
		registry.get<Movement>(first).current = 0.0;
		const auto item = Entity::create(registry, database, "item_stone");
		registry.get<Inventory>(first).values.push_back(item);
		registry.get<Vision>(first).seen_positions.insert(Game::World::GlobalPosition{-2, 1});

		const auto& movement = registry.get<Movement>(second);
		EXPECT_GT(movement.maximum, 0.0);
		EXPECT_EQ(movement.current, movement.maximum);
		EXPECT_TRUE(registry.get<Inventory>(second).values.empty());
		EXPECT_TRUE(registry.get<Vision>(second).seen_positions.empty());
		EXPECT_TRUE(database.definitions.at("player_default").at("Inventory").empty());
	}

	TEST(EntityData, MalformedTagListsFailValidationWithoutThrowing)
	{
		EXPECT_FALSE(Entity::valid_definition(nullptr));
		EXPECT_FALSE(Entity::valid_definition(Json::array()));
		EXPECT_FALSE(Entity::valid_definition(Json::object()));
		EXPECT_FALSE(Entity::valid_definition({{"Tags", "Item"}}));
		EXPECT_FALSE(Entity::valid_definition({{"Tags", Json::array({"Item", 5})}}));
	}

	TEST(EntityData, UnknownTagCannotSilentlyDisableAValidTagThatFollowsIt)
	{
		const Json data{{"Tags", Json::array({"Typo", "Door"})}};
		const Json known{{"Tags", Json::array({"Door"})}};
		EXPECT_FALSE(Entity::valid_definition(data));
		EXPECT_TRUE(Entity::valid_definition(known));
		entt::registry registry;
		EXPECT_TRUE(Entity::create(registry, Entity::Definition{"door", data}) == entt::null);
		EXPECT_EQ(registry.storage<entt::entity>().free_list(), 0u);
		const auto door = Entity::create(registry, Entity::Definition{"door", known});
		ASSERT_TRUE(registry.valid(door));
		EXPECT_TRUE(registry.all_of<Tag::Door>(door));
	}

	TEST(EntityData, ConversionFailureDoesNotLeaveAPartiallyConstructedEntity)
	{
		entt::registry registry;
		EntityDatabase database;
		database.definitions.at("item_stone")["Size"] = "NotASize";
		EXPECT_THROW(Entity::create(registry, database, "item_stone"), std::invalid_argument);
		EXPECT_TRUE(registry.view<Value::Name>().empty());
		EXPECT_TRUE(registry.view<Value::Color>().empty());
		EXPECT_EQ(registry.storage<entt::entity>().free_list(), 0u);
	}

	TEST(EntityData, RuntimeValidationDetectsLostDependenciesAndRecovers)
	{
		entt::registry registry;
		const auto player = Entity::create(registry, EntityDatabase{}, "player_default");
		ASSERT_TRUE(Entity::valid_entity(registry, player));
		registry.remove<Tag::Renderable>(player);
		EXPECT_FALSE(Entity::valid_entity(registry, player));
		registry.emplace<Tag::Renderable>(player);
		EXPECT_TRUE(Entity::valid_entity(registry, player));
		registry.remove<Component::Resource::BonusActionPoints>(player);
		EXPECT_FALSE(Entity::valid_entity(registry, player));
	}

	TEST(EntityQuery, ValueAndTagFiltersRespectChangesAndDestroyedEntities)
	{
		entt::registry registry;
		const Game::World::GlobalPosition target{-5, 6};
		const auto matching = registry.create();
		const auto unrelated = registry.create();
		const auto missing = registry.create();
		for (auto entity : {matching, unrelated, missing})
			registry.emplace<Value::Position>(entity, target);
		registry.emplace<Tag::Item>(matching);
		registry.emplace<Tag::Item>(unrelated);
		registry.emplace<Value::CollisionMovement>(matching, false);
		registry.emplace<Value::CollisionMovement>(unrelated, true);
		registry.emplace<Value::CollisionMovement>(missing, false);

		const auto query = [&]
		{
			return Query::find_all(registry, Tag::Item{}, Value::Position{target},
				Value::CollisionMovement{false});
		};
		EXPECT_EQ(query(), std::vector<entt::entity>{matching});
		registry.get<Value::Position>(matching).value.x++;
		EXPECT_TRUE(query().empty());
		registry.get<Value::CollisionMovement>(unrelated).value = false;
		EXPECT_EQ(query(), std::vector<entt::entity>{unrelated});
		registry.destroy(unrelated);
		EXPECT_TRUE(query().empty());
	}

	TEST(EntityQuery, LivingActorsRespondToDeathAndRevival)
	{
		entt::registry registry;
		const auto actor = registry.create();
		const auto non_actor = registry.create();
		registry.emplace<Tag::Actor>(actor);
		const auto living = Query::living_actors(registry);
		EXPECT_TRUE(living.contains(actor));
		EXPECT_FALSE(living.contains(non_actor));
		registry.emplace<Tag::Dead>(actor);
		EXPECT_FALSE(living.contains(actor));
		registry.remove<Tag::Dead>(actor);
		EXPECT_TRUE(living.contains(actor));
		registry.destroy(actor);
		EXPECT_FALSE(living.contains(actor));
	}
}
