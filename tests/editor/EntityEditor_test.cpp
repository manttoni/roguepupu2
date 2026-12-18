#include <algorithm>
#include <optional>

#include <gtest/gtest.h>

#include "editor/EntityEditor.hpp"
#include "game/component/Dependency.hpp"
#include "fixtures/TempDirectoryTest.hpp"
#include "utils/IO.hpp"

namespace
{
	using namespace EntityEditor;
	namespace Component = Game::Component;

	class DefinitionEditTest : public TempDirectoryTest
	{
		protected:
			const Definition tree{"test_tree", EntityDatabase{}.definitions.at("plant_tree")};
			Definition stone{"test_stone", EntityDatabase{}.definitions.at("item_stone")};
			Json data = Json::object();
	};

	TEST_F(DefinitionEditTest, SavesACopyAndRecognizesAnUnsavedNestedChange)
	{
		ASSERT_TRUE(add_definition(data, stone));
		ASSERT_TRUE(definition_matches(data, stone));
		stone.data.at("Tags").push_back("Door");
		EXPECT_FALSE(definition_matches(data, stone));
		EXPECT_NE(data.at(stone.id).at("Tags"), stone.data.at("Tags"));
		EXPECT_TRUE(add_definition(data, stone));
		EXPECT_EQ(data.size(), 1u);
		EXPECT_TRUE(definition_matches(data, stone));
	}

	TEST_F(DefinitionEditTest, CancellingActivationKeepsUnsavedChangesWithoutWritingThem)
	{
		ASSERT_TRUE(add_definition(data, tree));
		ASSERT_TRUE(add_definition(data, stone));
		const auto saved = data;
		auto active = tree;
		activate_definition(data, active, stone);
		EXPECT_EQ(active, stone);
		active.data["Name"] = "Unsaved";
		const auto edited = active;
		activate_definition(data, active, std::nullopt);
		EXPECT_EQ(active, edited);
		EXPECT_EQ(data, saved);
	}

	TEST_F(DefinitionEditTest, EditedDataReloadsThroughTheDatabaseAndEntityFactory)
	{
		ASSERT_TRUE(add_definition(data, tree));
		stone.data["Name"] = "New name";
		stone.data["Color"] = 231;
		ASSERT_TRUE(add_definition(data, stone));
		ASSERT_TRUE(erase_definition(data, tree));
		EXPECT_FALSE(erase_definition(data, tree));
		EXPECT_TRUE(definition_matches(data, stone));

		const auto file = directory / "edited.json";
		ASSERT_TRUE(IO::write_json(file, data));
		const EntityDatabase loaded{file};
		EXPECT_FALSE(loaded.definitions.contains(tree.id));
		entt::registry registry;
		const auto item = Game::Entity::create(registry, loaded, stone.id);
		ASSERT_TRUE(Game::Entity::valid_entity(registry, item));
		EXPECT_EQ(registry.get<Component::Value::Name>(item).value, "New name");
		EXPECT_EQ(registry.get<Component::Value::Color>(item).value.id(), 231);
	}

	TEST_F(DefinitionEditTest, DatabaseSkipsInvalidEntriesWithoutDiscardingTheValidOnes)
	{
		add_definition(data, tree);
		data["invalid id"] = tree.data;
		data[stone.id] = stone.data;
		data[stone.id].erase("Glyph");
		const auto file = directory / "filtered.json";
		ASSERT_TRUE(IO::write_json(file, data));

		const EntityDatabase loaded{file};
		ASSERT_EQ(loaded.definitions.size(), 1u);
		EXPECT_EQ(loaded.definitions.at(tree.id), tree.data);
	}

	TEST_F(DefinitionEditTest, DatabaseRejectsWrongExtensionAndNonObjectRoot)
	{
		const auto wrong = directory / "not-json.txt";
		ASSERT_TRUE(IO::write_json(wrong, tree.data));
		EXPECT_THROW((void)EntityDatabase{wrong}, std::invalid_argument);
		const auto array = directory / "array.json";
		ASSERT_TRUE(IO::write_json(array, Json::array({tree.data})));
		EXPECT_THROW((void)EntityDatabase{array}, std::runtime_error);
	}

	TEST(EditorDependencies, SeparatesDirectTagRequirementsFromNonTagsAndTransitiveOnes)
	{
		const Definition data{"test", {{"Tags", Json::array({"Equipment"})}}};
		using namespace Component::Dependency;
		EXPECT_EQ(get_required_tag_ids("Equipment"), std::vector<std::string>{"Item"});
		EXPECT_TRUE(get_required_non_tag_ids("Equipment").empty());
		EXPECT_TRUE(is_directly_required(data, "Item"));
		EXPECT_FALSE(is_directly_required(data, "GoldValue"));
		EXPECT_FALSE(is_directly_required(data, "WorldObject"));
		const auto direct = get_required_non_tag_ids("Item");
		EXPECT_NE(std::find(direct.begin(), direct.end(), "GoldValue"), direct.end());
	}

	TEST(EditorDependencies, EntityHelperDoesNotReportIndirectRequirementsAsDirect)
	{
		const Definition data{"test", {{"Tags", Json::array({"Equipment"})}}};
		// Equipment directly requires Item. Only Item directly requires WorldObject.
		EXPECT_TRUE(Game::Entity::requires_component(data, "Item"));
		EXPECT_FALSE(Game::Entity::requires_component(data, "WorldObject"));
		EXPECT_FALSE(Game::Entity::requires_component(data, "GoldValue"));
		const Definition item{"test", {{"Tags", Json::array({"Item"})}}};
		EXPECT_TRUE(Game::Entity::requires_component(item, "GoldValue"));
	}

	TEST(EditorDependencies, RecognizesEnumAndDefinitionListsWithoutTreatingNamesAsIds)
	{
		EXPECT_TRUE(Component::value_is_entity_id("Lights"));
		EXPECT_TRUE(Component::value_is_entity_id("SpawnLoot"));
		EXPECT_FALSE(Component::value_is_entity_id("Name"));
		EXPECT_FALSE(Component::value_is_entity_id("Inventory"));
		EXPECT_TRUE(Component::value_is_game_enum("Rarity"));
		EXPECT_TRUE(Component::value_is_game_enum("WeaponProperties"));
		EXPECT_FALSE(Component::value_is_game_enum("GoldValue"));
		EXPECT_TRUE(Component::get_enum_value_strings("Weight").empty());
		const auto choices = Component::get_enum_value_strings("Rarity");
		ASSERT_FALSE(choices.empty());
		for (const auto& choice : choices)
		{
			const auto value = Game::Enum::from_string<Game::Enum::Rarity>(choice);
			EXPECT_EQ(Game::Enum::to_string(value), choice);
		}
	}
}
