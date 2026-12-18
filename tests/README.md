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

## Regression coverage

The previously opt-in checks now run as part of the default suite. They cover inventory transfers and loot uniqueness, lighting and fog of war, entity and editor validation, JSON helpers, and terminal color markup. The inventory regressions call the simulation directly, so they also cover event sequences that the interactive menus may prevent. Malformed input checks use synthetic data; the shipped definitions have separate validation tests.

## Choosing a fixture

- [WorldTest](fixtures/WorldTest.hpp) provides a floor chunk and a registry for spatial queries.
- [SimulationTest](fixtures/SimulationTest.hpp) runs the real simulation with generated positions and lights cleared, then centers the player on a flat chunk. [ItemInteractionTest](fixtures/ItemInteractionTest.hpp) adds inventory and ownership helpers.
- [NewGame](game/Simulation_test.cpp) keeps the generated world intact, checks three seeds and follows a reproducible 120-step walk.
- [TerminalTest](fixtures/TerminalTest.hpp) uses a real ncurses screen backed by temporary files. Use bounded input waits for menu tests.
- [TempDirectoryTest](fixtures/TempDirectoryTest.hpp) isolates file writes so tests can run in parallel without editing the game's data.
