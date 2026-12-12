# Roguepupu 2 tests

Run from the repository root so the game can read `data/`. The [build script](../scripts/build.sh) rebuilds the test executable before running CTest. New `.cpp` files under `tests/` are discovered automatically.

```bash
./scripts/build.sh test
```

To replay the tests in a single process, vary their order, or run one subsystem, use the same binary directly.

```bash
./build/debug/bin/roguepupu2_tests --gtest_shuffle --gtest_random_seed=47813
./build/debug/bin/roguepupu2_tests --gtest_filter='LightingTest.*:GameViewTest.*'
```

## Reproducing known failures

The checks below assert the expected behavior and fail on [4a9914e](https://github.com/manttoni/roguepupu2/commit/4a9914ebc58fed18f1d86e5d80c5612c545fe368). They have GoogleTest’s `DISABLED_` prefix to keep the default run usable while fixes are pending. CTest lists them as disabled. Run them explicitly with GoogleTest. A nonzero exit is expected while any remain broken.

```bash
./build/debug/bin/roguepupu2_tests --gtest_also_run_disabled_tests --gtest_filter='*.DISABLED_*'
```

For one case, use a narrower filter such as `--gtest_filter='LightingTest.DISABLED_*'`. After fixing the behavior, remove the prefix from the passing test and rerun `./scripts/build.sh test` to include it in normal CI.

| Suite | Observed behavior | Where to investigate |
| --- | --- | --- |
| [EditorDependencies](editor/EntityEditor_test.cpp) | Equipment incorrectly reports a direct dependency on WorldObject. The search compares iterators from different vectors, which is undefined behavior. | [Entity::requires_component](../sources/game/entity/Entity.cpp) compares the non-tag search result with `required_tags.end()` instead of `required_non_tags.end()`. |
| [LightingTest](game/systems/Lighting_test.cpp) | A new tree between a light and a tile leaves the tile lit until a full rebuild. | [EnterPosition and LeavePosition](../sources/game/system/System.cpp) update the moving source. Other sources can also gain or lose line of sight. |
| [GameViewTest](rendering/Renderer_test.cpp) | A newly placed stone appears on a dimmed tile outside current vision. | [Renderer::render_game](../sources/rendering/Renderer.cpp) queries live entities for previously explored terrain. The test assumes unseen changes stay hidden. |
| [LootTest](game/systems/Loot_test.cpp) | Repeating one ID in a table yields two copies with `AllowDuplicates=false`. | [Loot::generate](../sources/game/system/Loot.cpp) stops repeats within one entry only. |
| [ItemLifecycleTest](game/systems/ItemLifecycle_test.cpp) | An actor can pick itself up, lose its position and contain itself. | [PickUp](../sources/game/system/System.cpp) accepts a positioned entity without checking that it is an item. |
| [ItemLifecycleTest](game/systems/ItemLifecycle_test.cpp) | Direct receipt of a ground item leaves it in the inventory and on the ground. | [ReceiveItem](../sources/game/system/System.cpp) adds ownership while the position remains. |
| [ItemLifecycleTest](game/systems/ItemLifecycle_test.cpp) | Taking an item already owned by the recipient unequips it. | [Take](../sources/game/system/System.cpp) generates a loss followed by a receipt for the same owner. |
| [EntityData](game/entity/Database_test.cpp) | An unknown tag can silently suppress a valid tag later in the same list. | [Entity creation](../sources/game/entity/Entity.cpp) ignores the failure returned by `emplace_tags`. |
| [EntityData](game/entity/Database_test.cpp) | An invalid size throws after registering a partial entity with a name and color. | [Entity::create](../sources/game/entity/Entity.cpp) allocates before conversion completes. |
| [TerminalMarkup](ncurses/Color_test.cpp) | A long numeric channel throws while measuring text width. | [Color::is_markup](../headers/ncurses/Color.hpp) calls `std::stoi` on unbounded digits. |
| [TerminalMarkup](ncurses/Color_test.cpp) | Color markup accepts channel 6 even though palette and JSON channels range from 0 to 5. | [Color::is_markup](../headers/ncurses/Color.hpp) permits up to 1000. |
| [JsonMatching](utils/Data_test.cpp) | Different values of the same primitive type can match, even in nested objects. | [JsonUtils::contains_all](../sources/utils/JsonUtils.cpp) falls through to success for unequal primitives. |
| [JsonText](utils/Data_test.cpp) | The maximum unsigned JSON integer becomes `-1`. | [JsonUtils::to_string](../sources/utils/JsonUtils.cpp) tests the broader integer category first. |
| [RangeParsing](utils/Data_test.cpp) | Strings such as `1x-5` and `1-5x` parse as valid ranges. | [Parser::parse_range](../headers/utils/Parser.hpp) ignores both end pointers from `from_chars`. |
| [NumericBounds](utils/Data_test.cpp) | Clamping a JSON number returns a one-element array. | [Math::clamp](../headers/utils/Math.hpp) uses JSON initializer-list construction. |

The three inventory cases call the simulation directly. They exercise invalid or repeated event sequences that the interactive menus may prevent. The malformed input checks use synthetic data. The shipped definitions have separate validation tests.

## Choosing a fixture

- [WorldTest](fixtures/WorldTest.hpp) provides a floor chunk and a registry for spatial queries.
- [SimulationTest](fixtures/SimulationTest.hpp) runs the real simulation with generated positions and lights cleared, then centers the player on a flat chunk. [ItemInteractionTest](fixtures/ItemInteractionTest.hpp) adds inventory and ownership helpers.
- [NewGame](game/Simulation_test.cpp) keeps the generated world intact, checks three seeds and follows a reproducible 120-step walk.
- [TerminalTest](fixtures/TerminalTest.hpp) uses a real ncurses screen backed by temporary files. Use bounded input waits for menu tests.
- [TempDirectoryTest](fixtures/TempDirectoryTest.hpp) isolates file writes so tests can run in parallel without editing the game's data.
