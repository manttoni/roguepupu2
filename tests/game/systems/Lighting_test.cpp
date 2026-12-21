#include <string>
#include <vector>

#include "fixtures/SimulationTest.hpp"
#include "game/Light.hpp"
#include "game/system/Lighting.hpp"

namespace
{
	namespace Lighting = Game::System::Lighting;
	namespace Light = Game::Light;
	namespace Component = Game::Component;
	namespace Event = Game::Event;
	using Lighting::Operation;
	using Color = Ncurses::Color;

	class LightingTest : public SimulationTest
	{
		protected:
			const Color blue{0, 0, 1};
			const Color red{2, 0, 0};

			entt::entity light(double radius, Color color)
			{
				const auto entity = registry().create();
				registry().emplace<Component::Value::Radius>(entity, radius);
				registry().emplace<Component::Value::Color>(entity, color);
				return entity;
			}

			void attach_light(entt::entity entity)
			{
				registry().emplace<Component::Tag::LightSource>(entity);
				registry().emplace<Component::List::Lights>(entity,
					std::vector<std::string>{"light_mushroom_blue"});
			}

			void expect_count(Position position, Color color, std::size_t count,
				Light::FaceMask faces = Light::All) const
			{
				SCOPED_TRACE(position.to_string());
				const auto& map = simulation->get_lightmap();
				const auto key = Light::make_key(color.id(), faces);
				ASSERT_TRUE(map.contains(position));
				ASSERT_TRUE(map.at(position).contains(key));
				EXPECT_EQ(map.at(position).at(key), count);
			}
	};

	TEST(LightKeyTest, KeepsColorAndFacesInSeparateBytes)
	{
		static_assert(sizeof(Light::Key) == 2);
		static_assert(sizeof(Light::FaceMask) == 1);
		for (short id = 16; id <= 231; ++id)
		for (Light::FaceMask mask = 1; mask <= Light::All; ++mask)
		{
			const auto key = Light::make_key(id, mask);
			EXPECT_EQ(Light::color_id(key), id);
			EXPECT_EQ(Light::faces(key), mask);
		}
	}

	TEST_F(LightingTest, LightsExactlyTheCellsInsideAnUnobstructedDisk)
	{
		Lighting::update_light(*simulation, light(2.0, blue), center, Operation::Add);
		const auto& map = simulation->get_lightmap();
		EXPECT_EQ(map.size(), 13u);
		for (int dy = -2; dy <= 2; ++dy)
		for (int dx = -2; dx <= 2; ++dx)
		{
			const auto p = center + Vec2<int>{dy, dx};
			if (dy * dy + dx * dx <= 4)
				expect_count(p, blue, 1);
			else
				EXPECT_FALSE(map.contains(p)) << p;
		}
	}

	TEST_F(LightingTest, OverlappingSourcesAreCountedAndRemovedIndependently)
	{
		const auto a = light(1.0, blue);
		const auto b = light(1.0, blue);
		const auto c = light(0.0, red);
		const auto east = center + Vec2<int>{0, 1};
		const auto& map = simulation->get_lightmap();

		Lighting::update_light(*simulation, a, center, Operation::Add);
		Lighting::update_light(*simulation, b, east, Operation::Add);
		Lighting::update_light(*simulation, c, center, Operation::Add);
		expect_count(center, blue, 2);
		expect_count(east, blue, 2);
		expect_count(center, red, 1);

		Lighting::update_light(*simulation, a, center, Operation::Remove);
		expect_count(center, blue, 1);
		EXPECT_FALSE(map.contains(center - Vec2<int>{0, 1}));
		Lighting::update_light(*simulation, b, east, Operation::Remove);
		ASSERT_EQ(map.size(), 1u);
		expect_count(center, red, 1);
		EXPECT_EQ(map.at(center).size(), 1u);
		Lighting::update_light(*simulation, c, center, Operation::Remove);
		Lighting::update_light(*simulation, c, center, Operation::Remove);
		EXPECT_TRUE(map.empty());
	}

	TEST_F(LightingTest, LightsTheFaceOfAWallAndAnOpaqueEntityButNotBehindThem)
	{
		const auto wall = center + Vec2<int>{0, 1};
		const auto tree = center + Vec2<int>{1, 0};
		simulation->get_grid().find_cell(wall)->form = Game::Enum::Form::Wall;
		registry().emplace<Component::Value::Position>(create_entity("plant_tree"), tree);

		Lighting::update_light(*simulation, light(3.0, blue), center, Operation::Add);

		expect_count(wall, blue, 1, Light::West);
		expect_count(tree, blue, 1, Light::North);
		const auto& map = simulation->get_lightmap();
		EXPECT_FALSE(map.contains(center + Vec2<int>{0, 2}));
		EXPECT_FALSE(map.contains(center + Vec2<int>{2, 0}));
		EXPECT_FALSE(map.contains(center + Vec2<int>{1, 1}));
		expect_count(center - Vec2<int>{0, 2}, blue, 1);
	}

	TEST_F(LightingTest, CountsAndRemovesIdenticalColorsPerWallFace)
	{
		const auto wall = center + Vec2<int>{0, 1};
		simulation->get_grid().find_cell(wall)->form = Game::Enum::Form::Wall;
		const auto west = light(2.0, blue);
		const auto farther_west = light(2.0, blue);
		const auto east = light(2.0, blue);
		const auto left = center - Vec2<int>{0, 1};
		const auto right = wall + Vec2<int>{0, 1};
		const auto& map = simulation->get_lightmap();

		Lighting::update_light(*simulation, west, center, Operation::Add);
		Lighting::update_light(*simulation, farther_west, left, Operation::Add);
		Lighting::update_light(*simulation, east, right, Operation::Add);
		expect_count(wall, blue, 2, Light::West);
		expect_count(wall, blue, 1, Light::East);

		Lighting::update_light(*simulation, west, center, Operation::Remove);
		expect_count(wall, blue, 1, Light::West);
		Lighting::update_light(*simulation, farther_west, left, Operation::Remove);
		ASSERT_EQ(map.at(wall).size(), 1u);
		expect_count(wall, blue, 1, Light::East);
		Lighting::update_light(*simulation, east, right, Operation::Remove);
		EXPECT_TRUE(map.empty());
	}

	TEST_F(LightingTest, ObliqueLightReachesBothExposedFaces)
	{
		const auto wall = center + Vec2<int>{1, 1};
		simulation->get_grid().find_cell(wall)->form = Game::Enum::Form::Wall;
		Lighting::update_light(*simulation, light(3.0, blue), center, Operation::Add);
		expect_count(wall, blue, 1, Light::North | Light::West);
		EXPECT_EQ(simulation->get_lightmap().at(wall).size(), 1u);

		const auto oblique = wall + Vec2<int>{2, -1};
		Lighting::update_light(*simulation, light(3.0, red), oblique, Operation::Add);
		expect_count(wall, red, 1, Light::South | Light::West);
	}

	TEST_F(LightingTest, AnAdjacentWallHidesTheSharedFace)
	{
		const auto wall = center + Vec2<int>{-2, 1};
		const auto adjacent = wall + Vec2<int>{0, -1};
		auto& grid = simulation->get_grid();
		grid.find_cell(wall)->form = Game::Enum::Form::Wall;
		grid.find_cell(adjacent)->form = Game::Enum::Form::Wall;

		Lighting::update_light(*simulation, light(3.0, blue), center, Operation::Add);
		expect_count(wall, blue, 1, Light::South);
		EXPECT_EQ(simulation->get_lightmap().at(wall).size(), 1u);
	}

	TEST_F(LightingTest, LightStopsAtUnloadedTerrainAndCrossesALoadedSeam)
	{
		auto& grid = simulation->get_grid();
		const Game::World::ChunkPosition left{-6, -7};
		const auto floor = Game::World::Chunk{Game::Enum::Material::Stone, Game::Enum::Form::Floor};
		ASSERT_TRUE(grid.add(left, floor));
		const auto edge = Game::World::to_global(left, {3, Game::World::Chunk::width - 1});
		const auto across = edge + Vec2<int>{0, 1};
		const auto source = light(1.0, blue);

		Lighting::update_light(*simulation, source, edge, Operation::Add);
		EXPECT_EQ(simulation->get_lightmap().size(), 4u);
		EXPECT_FALSE(simulation->get_lightmap().contains(across));

		Lighting::update_light(*simulation, source, edge, Operation::Remove);
		ASSERT_TRUE(grid.add(left + Vec2<int>{0, 1}, floor));
		Lighting::update_light(*simulation, source, edge, Operation::Add);
		EXPECT_EQ(simulation->get_lightmap().size(), 5u);
		expect_count(across, blue, 1);
	}

	TEST_F(LightingTest, RebuildIgnoresUnplacedSourcesAndDoesNotAccumulateTemporaryLights)
	{
		const auto placed = create_entity("mushroom_glowing");
		const auto unplaced = create_entity("mushroom_glowing");
		registry().emplace<Component::Value::Position>(placed, center);
		const auto light_count = registry().view<Component::Tag::Light>().size();
		Lighting::update(*simulation, unplaced, Operation::Add);
		Lighting::update(*simulation, actor, Operation::Add);
		EXPECT_TRUE(simulation->get_lightmap().empty());

		Lighting::reset(*simulation);
		const auto expected = simulation->get_lightmap();
		expect_count(center, blue, 1);
		simulation->get_lightmap()[center][Light::make_key(red.id())] = 42;
		Lighting::reset(*simulation);
		EXPECT_EQ(simulation->get_lightmap(), expected);
		EXPECT_EQ(registry().view<Component::Tag::Light>().size(), light_count);
	}

	TEST_F(LightingTest, MovingALightSourceMatchesAFullRebuildAfterEveryStep)
	{
		const auto wall = center + Vec2<int>{1, 2};
		simulation->get_grid().find_cell(wall)->form = Game::Enum::Form::Wall;
		attach_light(actor);
		Lighting::reset(*simulation);
		const auto original = simulation->get_lightmap();
		ASSERT_FALSE(original.empty());
		const Vec2<int> path[] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
		for (const auto& step : path)
		{
			SCOPED_TRACE(step.to_string());
			ASSERT_EQ(simulation->simulate(Event::Bump{actor, step}).outcome,
				Event::Outcome::Accepted);
			const auto after_move = simulation->get_lightmap();
			Lighting::reset(*simulation);
			EXPECT_EQ(after_move, simulation->get_lightmap());
		}
		EXPECT_EQ(simulation->get_lightmap(), original);
	}

	TEST_F(LightingTest, PickingUpAndThrowingALuminousItemRelocatesItsLight)
	{
		const auto item = create_entity("item_stone");
		attach_light(item);
		const auto start = center + Vec2<int>{0, 1};
		const auto target = center - Vec2<int>{0, 5};
		ASSERT_EQ(simulation->simulate(Event::Spawn{item, start, 0.0}).outcome,
			Event::Outcome::Accepted);
		expect_count(start, blue, 1);

		ASSERT_EQ(simulation->simulate(Event::PickUp{actor, item}).outcome, Event::Outcome::Accepted);
		EXPECT_TRUE(simulation->get_lightmap().empty());
		Lighting::reset(*simulation);
		EXPECT_TRUE(simulation->get_lightmap().empty());

		ASSERT_EQ(simulation->simulate(Event::Throw{actor, item, target}).outcome,
			Event::Outcome::Accepted);
		expect_count(target, blue, 1);
		EXPECT_FALSE(simulation->get_lightmap().contains(start));
	}

	TEST_F(LightingTest, SpawningAnOpaqueTreeCastsAShadowImmediately)
	{
		const auto source = create_entity("mushroom_glowing");
		const auto tree = create_entity("plant_tree");
		const auto between = center + Vec2<int>{0, 2};
		const auto behind = center + Vec2<int>{0, 3};
		simulation->get_grid().find_cell(between)->material = Game::Enum::Material::Soil;
		ASSERT_EQ(simulation->simulate(Event::Spawn{source, center + Vec2<int>{0, 1}, 0.0}).outcome,
			Event::Outcome::Accepted);
		ASSERT_TRUE(simulation->get_lightmap().contains(behind));
		const auto before_tree = simulation->get_lightmap();

		ASSERT_EQ(simulation->simulate(Event::Spawn{tree, between, 0.0}).outcome,
			Event::Outcome::Accepted);
		expect_count(between, blue, 1, Light::West);
		EXPECT_FALSE(simulation->get_lightmap().contains(behind));
		Lighting::reset(*simulation);
		EXPECT_FALSE(simulation->get_lightmap().contains(behind));

		ASSERT_EQ(simulation->simulate(Event::LeavePosition{tree, between}).outcome,
			Event::Outcome::Accepted);
		EXPECT_EQ(simulation->get_lightmap(), before_tree);
	}
}
