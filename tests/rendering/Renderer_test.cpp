#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <ncurses.h>

#include "fixtures/TerminalTest.hpp"
#include "application/PlayerController.hpp"
#include "game/Light.hpp"
#include "game/system/Lighting.hpp"
#include "game/system/Vision.hpp"
#include "application/Layout.hpp"
#include "application/Messages.hpp"
#include "game/component/Runtime.hpp"
#include "rendering/Renderer.hpp"

namespace
{
	class RendererTest : public TerminalTest
	{
		protected:
			std::unique_ptr<Layout> layout;
			Messages messages;
			std::unique_ptr<Renderer> renderer;

			void SetUp() override
			{
				ASSERT_NO_FATAL_FAILURE(TerminalTest::SetUp());

				layout = std::make_unique<Layout>(Layout::Settings{
					.cross_position = {8, 40}});
				renderer = std::make_unique<Renderer>(*layout, messages);
			}

			void TearDown() override
			{
				renderer.reset();
				layout.reset();
				TerminalTest::TearDown();
			}

			Ncurses::Window& window(Layout::Panel panel)
			{
				return layout->get_panel(panel).get_window();
			}

			std::string text_at(Ncurses::Window& surface, int y, int x, int count)
			{
				std::vector<char> text(static_cast<std::size_t>(count) + 1);
				mvwinnstr(surface.get_ptr(), y, x, text.data(), count);
				return text.data();
			}
	};

	TEST_F(RendererTest, RedrawsAllPanelsAndPresentsMessagesWithoutAGame)
	{
		messages.add("older");
		messages.add("newer");
		window(Layout::Panel::Game).write(1, 1, "stale");
		window(Layout::Panel::PlayerStatus).write(1, 1, "stale");

		renderer->redraw();

		auto& log = window(Layout::Panel::MessageLog);
		const auto log_size = log.dimensions();
		EXPECT_EQ(text_at(log, log_size.y - 2, 0, 5), "older");
		EXPECT_EQ(text_at(log, log_size.y - 1, 0, 5), "newer");
		EXPECT_EQ(mvwinch(window(Layout::Panel::Game).get_ptr(), 1, 1) & A_CHARTEXT, ' ');
		EXPECT_EQ(text_at(window(Layout::Panel::PlayerStatus), 1, 1, 5), "     ");
		EXPECT_EQ(mvwinch(log.get_ptr(), 0, 1), ACS_HLINE);
		EXPECT_EQ(mvwinch(window(Layout::Panel::PlayerStatus).get_ptr(), 8, 0), ACS_RTEE);
		EXPECT_EQ(mvwinch(curscr, 39, 0) & A_CHARTEXT, 'n');
	}

	TEST_F(RendererTest, UsesTheFullLogHeightAndReadsNewMessagesOnEveryRedraw)
	{
		for (int i = 0; i < 40; ++i)
			messages.add("message " + std::to_string(i));

		renderer->redraw();

		auto& log = window(Layout::Panel::MessageLog);
		EXPECT_EQ(text_at(log, 1, 0, 9), "message 9");
		EXPECT_EQ(text_at(log, 31, 0, 10), "message 39");

		messages.add("latest");
		renderer->redraw();
		EXPECT_EQ(text_at(log, 1, 0, 10), "message 10");
		EXPECT_EQ(text_at(log, 31, 0, 10), "latest    ");
	}

	TEST_F(RendererTest, MovesBordersWithTheLayoutAndKeepsMenusAboveTheGame)
	{
		Ncurses::Panel menu(3, 14, 2, 2);
		menu.get_window().write(1, 1, "Settings");
		renderer->redraw();

		layout->get_settings().cross_position = {12, 52};
		layout->reset();
		renderer->redraw();

		auto& status = window(Layout::Panel::PlayerStatus);
		EXPECT_EQ(layout->get_panel(Layout::Panel::MessageLog).position().y, 12);
		EXPECT_EQ(layout->get_panel(Layout::Panel::PlayerStatus).position().x, 52);
		EXPECT_EQ(mvwinch(status.get_ptr(), 8, 0), ACS_VLINE);
		EXPECT_EQ(mvwinch(status.get_ptr(), 12, 0), ACS_RTEE);
		EXPECT_EQ(mvwinch(curscr, 12, 52), ACS_RTEE);
		EXPECT_EQ(mvwinch(curscr, 3, 3) & A_CHARTEXT, 'S');
	}

	TEST_F(RendererTest, HandlesAuxiliaryPanelsBeingHiddenAndShownAfterResize)
	{
		messages.add("retained");
		ASSERT_NE(resizeterm(2, 2), ERR);
		layout->reset();
		ASSERT_TRUE(layout->get_panel(Layout::Panel::MessageLog).hidden());
		ASSERT_TRUE(layout->get_panel(Layout::Panel::PlayerStatus).hidden());
		EXPECT_NO_THROW(renderer->redraw());

		ASSERT_NE(resizeterm(40, 80), ERR);
		layout->reset();
		renderer->redraw();

		EXPECT_FALSE(layout->get_panel(Layout::Panel::MessageLog).hidden());
		EXPECT_FALSE(layout->get_panel(Layout::Panel::PlayerStatus).hidden());
		EXPECT_EQ(text_at(window(Layout::Panel::MessageLog), 31, 0, 8), "retained");
		EXPECT_EQ(mvwinch(window(Layout::Panel::PlayerStatus).get_ptr(), 8, 0), ACS_RTEE);
	}

	TEST_F(RendererTest, KeepsTheTargetingCursorAndLogInTheSameRedraw)
	{
		Game::Simulation simulation{
			"item-interactions-test", EntityDatabase{}, "player_default"};
		auto& registry = simulation.get_registry();
		const auto player = simulation.get_player();
		const auto position = registry.get<Game::Component::Value::Position>(player).value;
		auto& vision = registry.get<Game::Component::Runtime::Vision>(player);
		vision.visible_positions = {position};
		vision.seen_positions.clear();
		messages.add("targeting");

		renderer->redraw(&simulation, position);

		auto& game = window(Layout::Panel::Game);
		const auto center = game.content_dimensions() / 2;
		EXPECT_NE(mvwinch(game.get_ptr(), center.y, center.x) & A_REVERSE, 0u);
		EXPECT_EQ(text_at(window(Layout::Panel::MessageLog), 31, 0, 9), "targeting");
		EXPECT_EQ(mvwinch(window(Layout::Panel::PlayerStatus).get_ptr(), 8, 0), ACS_RTEE);

		renderer->redraw(&simulation);
		EXPECT_EQ(mvwinch(game.get_ptr(), center.y, center.x) & A_REVERSE, 0u);
	}

	TEST_F(RendererTest, OutOfBoundsSettingsLeaveRoomForSeparatorsAndContent)
	{
		layout->get_settings().cross_position = {-10, 999};
		layout->reset();
		EXPECT_EQ(window(Layout::Panel::Game).content_dimensions(), Vec2<int>(1, 78));
		EXPECT_EQ(window(Layout::Panel::MessageLog).content_dimensions(), Vec2<int>(38, 78));
		EXPECT_EQ(window(Layout::Panel::PlayerStatus).content_dimensions(), Vec2<int>(40, 1));

		layout->get_settings().cross_position = {999, -10};
		layout->reset();
		EXPECT_EQ(window(Layout::Panel::Game).content_dimensions(), Vec2<int>(38, 1));
		EXPECT_EQ(window(Layout::Panel::MessageLog).content_dimensions(), Vec2<int>(1, 1));
		EXPECT_EQ(window(Layout::Panel::PlayerStatus).content_dimensions(), Vec2<int>(40, 78));
	}

	TEST_F(RendererTest, AShortOrNarrowTerminalHidesOnlyTheAffectedPanel)
	{
		ASSERT_NE(resizeterm(2, 80), ERR);
		layout->reset();
		EXPECT_TRUE(layout->get_panel(Layout::Panel::MessageLog).hidden());
		EXPECT_FALSE(layout->get_panel(Layout::Panel::PlayerStatus).hidden());
		EXPECT_EQ(window(Layout::Panel::Game).dimensions(), Vec2<int>(2, 40));

		ASSERT_NE(resizeterm(40, 2), ERR);
		layout->reset();
		EXPECT_FALSE(layout->get_panel(Layout::Panel::MessageLog).hidden());
		EXPECT_TRUE(layout->get_panel(Layout::Panel::PlayerStatus).hidden());
		EXPECT_EQ(window(Layout::Panel::Game).dimensions(), Vec2<int>(8, 2));
	}

	namespace Component = Game::Component;
	namespace Light = Game::Light;
	using Position = Game::World::GlobalPosition;
	using Location = Component::Value::Position;

	class GameViewTest : public RendererTest
	{
		protected:
			// Construct before newterm so test map generation is independent of terminal size.
			Game::Simulation simulation{"item-interactions-test", EntityDatabase{}, "player_default"};
			entt::registry& registry = simulation.get_registry();
			const entt::entity player = simulation.get_player();
			const Position origin{Game::World::Chunk::height / 2, Game::World::Chunk::width / 2};

			void SetUp() override
			{
				ASSERT_NO_FATAL_FAILURE(RendererTest::SetUp());
				auto* chunk = simulation.get_grid().find_chunk(Game::World::to_chunk(origin));
				ASSERT_NE(chunk, nullptr);
				*chunk = Game::World::Chunk{Game::Enum::Material::Stone, Game::Enum::Form::Floor};
				registry.clear<Location>();
				registry.emplace<Location>(player, origin);
				registry.get<Component::Value::VisionRange>(player).value = 3.0;
				simulation.get_lightmap().clear();
				refresh_vision();
			}

			void refresh_vision()
			{
				Game::System::Vision::update_vision(registry, simulation.get_grid(), player);
			}

			chtype at(int dy, int dx)
			{
				auto& game = window(Layout::Panel::Game);
				const auto center = game.content_offset() + game.content_dimensions() / 2;
				return mvwinch(game.get_ptr(), center.y + dy, center.x + dx);
			}

			void place(const std::string& id, const Position position)
			{
				const auto entity = Game::Entity::create(registry, simulation.get_entity_database(), id);
				ASSERT_TRUE(registry.valid(entity));
				registry.emplace<Location>(entity, position);
			}
	};

	TEST_F(GameViewTest, PreviouslyVisibleFloorDimsBehindANewWallAndUnexploredCellsStayBlank)
	{
		renderer->redraw(&simulation);
		EXPECT_EQ(at(0, 0) & A_CHARTEXT, '@');
		EXPECT_EQ(at(0, 2) & A_CHARTEXT, '_');
		EXPECT_EQ(at(0, 2) & A_DIM, 0u);
		EXPECT_EQ(at(0, 4) & A_CHARTEXT, ' ');

		simulation.get_grid().find_cell(origin + Vec2<int>{0, 1})->form = Game::Enum::Form::Wall;
		refresh_vision();
		renderer->redraw(&simulation);
		EXPECT_EQ(at(0, 1) & A_CHARTEXT, '#');
		EXPECT_EQ(at(0, 1) & A_DIM, 0u);
		EXPECT_EQ(at(0, 2) & A_CHARTEXT, '_');
		EXPECT_NE(at(0, 2) & A_DIM, 0u);
		EXPECT_EQ(at(0, 4) & A_CHARTEXT, ' ');
	}

	TEST_F(GameViewTest, DebugVisibilityDoesNotPermanentlyRevealTerrain)
	{
		const auto& vision = registry.get<Component::Runtime::Vision>(player);
		const auto explored = vision.seen_positions;
		renderer->set_render_all(true);
		renderer->redraw(&simulation);
		EXPECT_EQ(at(0, -6) & A_CHARTEXT, '_');
		renderer->set_render_all(false);
		renderer->redraw(&simulation);
		EXPECT_EQ(at(0, -6) & A_CHARTEXT, ' ');
		EXPECT_EQ(vision.seen_positions, explored);
	}

	TEST_F(GameViewTest, StackedItemsAlternateGlyphsWithoutLeakingStyleToAdjacentTiles)
	{
		const auto target = origin + Vec2<int>{0, 1};
		place("item_stone", target);
		place("item_rusty_pan", target);
		refresh_vision();
		renderer->redraw(&simulation, target);
		const auto first = at(0, 1) & A_CHARTEXT;
		EXPECT_NE(at(0, 1) & A_ITALIC, 0u);
		EXPECT_NE(at(0, 1) & A_REVERSE, 0u);
		EXPECT_EQ(at(0, 2) & (A_ITALIC | A_REVERSE), 0u);

		renderer->redraw(&simulation);
		const auto second = at(0, 1) & A_CHARTEXT;
		EXPECT_TRUE((first == '.' && second == 'p') || (first == 'p' && second == '.'));
		EXPECT_EQ(at(0, 1) & A_REVERSE, 0u);
		renderer->redraw(&simulation);
		EXPECT_EQ(at(0, 1) & A_CHARTEXT, first);
	}

	TEST_F(GameViewTest, UnseenNewItemDoesNotLeakIntoRememberedTerrain)
	{
		const auto target = origin + Vec2<int>{0, 2};
		renderer->redraw(&simulation);
		ASSERT_EQ(at(0, 2) & A_CHARTEXT, '_');
		registry.get<Component::Value::VisionRange>(player).value = 1.0;
		refresh_vision();
		place("item_stone", target);
		refresh_vision();
		renderer->redraw(&simulation);
		EXPECT_NE(at(0, 2) & A_DIM, 0u);
		EXPECT_EQ(at(0, 2) & A_CHARTEXT, '_');

		registry.get<Component::Value::VisionRange>(player).value = 3.0;
		refresh_vision();
		renderer->redraw(&simulation);
		EXPECT_EQ(at(0, 2) & A_DIM, 0u);
		EXPECT_EQ(at(0, 2) & A_CHARTEXT, '.');
	}

	TEST_F(GameViewTest, RemembersTerrainWithoutShowingUnseenChangesOrLighting)
	{
		using Ncurses::Color;
		const auto target = origin + Vec2<int>{0, 2};
		// SetUp observes the floor. No redraw is needed for memory to work.
		registry.get<Component::Value::VisionRange>(player).value = 1.0;
		refresh_vision();
		simulation.get_grid().find_cell(target)->form = Game::Enum::Form::Wall;
		const Color light{1, 0, 0};
		simulation.get_lightmap()[target][Light::make_key(light.id(), Light::West)] = 1;
		renderer->redraw(&simulation);

		EXPECT_EQ(at(0, 2) & A_CHARTEXT, '_');
		EXPECT_NE(at(0, 2) & A_DIM, 0u);
		short foreground = -1;
		short background = -1;
		ASSERT_EQ(pair_content(PAIR_NUMBER(at(0, 2)), &foreground, &background), OK);
		EXPECT_EQ(background, Color(0, 0, 0).id());

		registry.get<Component::Value::VisionRange>(player).value = 3.0;
		refresh_vision();
		renderer->redraw(&simulation);
		EXPECT_EQ(at(0, 2) & A_CHARTEXT, '#');
		EXPECT_EQ(at(0, 2) & A_DIM, 0u);
		ASSERT_EQ(pair_content(PAIR_NUMBER(at(0, 2)), &foreground, &background), OK);
		EXPECT_EQ(background, light.id());
	}

	TEST_F(GameViewTest, ControllerConvertsAllDirectionsAndSpaceWithoutMutatingTheSimulation)
	{
		using namespace Ncurses::Input;
		PlayerController controller{*renderer};
		for (const Key key : {Key::Up, Key::UpRight, Key::Right, Key::DownRight,
			Key::Down, Key::DownLeft, Key::Left, Key::UpLeft})
		{
			const Event input{.key = key};
			const auto action = controller.get_event(simulation, input);
			const auto& bump = std::get<Game::Event::Bump>(action);
			EXPECT_EQ(bump.entity, player);
			EXPECT_EQ(bump.direction, input.to_direction());
		}
		const auto end = controller.get_event(simulation, Event{.key = Key::Space});
		EXPECT_EQ(std::get<Game::Event::EndTurn>(end).entity, player);
		for (const Key key : {Key::None, Key::Resize, Key::Escape, Key::Backspace})
			EXPECT_TRUE(std::holds_alternative<Game::Event::Null>(
				controller.get_event(simulation, Event{.key = key})));
		EXPECT_EQ(registry.get<Location>(player).value, origin);
		EXPECT_EQ(simulation.get_scheduler().get_round(), 0u);
	}

	TEST_F(GameViewTest, AnIndoorLightOnlyTintsTheInsideOfTheShedWall)
	{
		using Ncurses::Color;
		for (int y = -2; y <= 2; ++y)
		for (int x = 1; x <= 5; ++x)
		{
			if (y == -2 || y == 2 || x == 1 || x == 5)
				simulation.get_grid().find_cell(origin + Vec2<int>{y, x})->form =
					Game::Enum::Form::Wall;
		}
		place("mushroom_glowing", origin + Vec2<int>{0, 3});
		Game::System::Lighting::reset(simulation);
		const auto map = simulation.get_lightmap();

		refresh_vision();
		renderer->redraw(&simulation);
		short fg = -1;
		short bg = -1;
		EXPECT_EQ(at(0, 1) & A_CHARTEXT, '#');
		ASSERT_EQ(pair_content(PAIR_NUMBER(at(0, 1)), &fg, &bg), OK);
		EXPECT_EQ(bg, Color(0, 0, 0).id());
		EXPECT_EQ(fg, Color(4, 4, 4).id());

		// View the very same wall from inside without rebuilding the lightmap.
		registry.get<Location>(player).value = origin + Vec2<int>{0, 2};
		refresh_vision();
		renderer->redraw(&simulation);
		EXPECT_EQ(at(0, -1) & A_CHARTEXT, '#');
		ASSERT_EQ(pair_content(PAIR_NUMBER(at(0, -1)), &fg, &bg), OK);
		EXPECT_EQ(bg, Color(0, 0, 1).id());
		EXPECT_EQ(fg, Color(4, 4, 5).id());
		EXPECT_EQ(simulation.get_lightmap(), map);
	}

	TEST_F(GameViewTest, AnObliqueViewOutsideTheShedDoesNotRevealTheIndoorLight)
	{
		using Ncurses::Color;
		const auto wall = origin + Vec2<int>{0, 3};
		for (int dy = -2; dy <= 2; ++dy)
			simulation.get_grid().find_cell(wall + Vec2<int>{dy, 0})->form =
				Game::Enum::Form::Wall;
		// Both observer and light are south of the tile, but its south
		// face is inside the wall. Their exposed faces are opposite.
		place("mushroom_glowing", wall + Vec2<int>{1, 2});
		registry.get<Location>(player).value = origin + Vec2<int>{1, 0};
		registry.get<Component::Value::VisionRange>(player).value = 5.0;
		Game::System::Lighting::reset(simulation);
		refresh_vision();
		renderer->redraw(&simulation);

		const auto tile = at(-1, 3);
		EXPECT_EQ(tile & A_CHARTEXT, '#');
		EXPECT_EQ(tile & A_DIM, 0u);
		short fg = -1;
		short bg = -1;
		ASSERT_EQ(pair_content(PAIR_NUMBER(tile), &fg, &bg), OK);
		EXPECT_EQ(bg, Color(0, 0, 0).id());
	}

	TEST_F(GameViewTest, WallStaysLitWhenTheObserverMovesSidewaysOnTheSameSide)
	{
		using Ncurses::Color;
		const auto wall = origin + Vec2<int>{-2, 2};
		simulation.get_grid().find_cell(wall)->form = Game::Enum::Form::Wall;
		place("mushroom_glowing", wall + Vec2<int>{3, -2});
		Game::System::Lighting::reset(simulation);
		registry.get<Component::Value::VisionRange>(player).value = 5.0;
		const auto map = simulation.get_lightmap();

		for (const int dx : {0, -1})
		{
			SCOPED_TRACE(dx);
			registry.get<Location>(player).value = origin + Vec2<int>{0, dx};
			refresh_vision();
			renderer->redraw(&simulation);
			const auto tile = at(-2, 2 - dx);
			EXPECT_EQ(tile & A_CHARTEXT, '#');
			EXPECT_EQ(tile & A_DIM, 0u);
			short fg = -1;
			short bg = -1;
			ASSERT_EQ(pair_content(PAIR_NUMBER(tile), &fg, &bg), OK);
			EXPECT_EQ(bg, Color(0, 0, 1).id());
		}
		EXPECT_EQ(simulation.get_lightmap(), map);
	}

	TEST_F(GameViewTest, TreeFiltersHiddenFacesBeforeMixingVisibleColors)
	{
		using Ncurses::Color;
		const auto tree = origin + Vec2<int>{1, 1};
		place("plant_tree", tree);
		auto& lights = simulation.get_lightmap()[tree];
		lights[Light::make_key(Color{1, 0, 0}.id(), Light::West)] = 1;
		lights[Light::make_key(Color{0, 2, 0}.id(), Light::North)] = 1;
		lights[Light::make_key(Color{0, 0, 3}.id(), Light::East)] = 1;
		refresh_vision();
		renderer->redraw(&simulation);
		short fg = -1;
		short bg = -1;
		ASSERT_EQ(pair_content(PAIR_NUMBER(at(1, 1)), &fg, &bg), OK);
		EXPECT_EQ(bg, Color(1, 2, 0).id());
	}

	TEST_F(GameViewTest, OverlappingLightsCombinePerChannelAndOnlyBrightenTheLitCell)
	{
		using Ncurses::Color;
		const auto target = origin + Vec2<int>{0, 1};
		auto& lights = simulation.get_lightmap()[target];
		lights[Light::make_key(Color{4, 1, 0}.id())] = 2;
		lights[Light::make_key(Color{1, 2, 1}.id())] = 1;
		renderer->redraw(&simulation);

		short foreground = -1;
		short background = -1;
		ASSERT_EQ(pair_content(PAIR_NUMBER(at(0, 1)), &foreground, &background), OK);
		EXPECT_EQ(background, Color(4, 2, 1).id());
		EXPECT_EQ(foreground, Color(5, 4, 3).id()); // Stone floor starts at (2, 2, 2).
		ASSERT_EQ(pair_content(PAIR_NUMBER(at(0, 2)), &foreground, &background), OK);
		EXPECT_EQ(background, Color(0, 0, 0).id());
		EXPECT_EQ(foreground, Color(2, 2, 2).id());
	}
}
