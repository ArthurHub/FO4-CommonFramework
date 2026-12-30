# CLAUDE.md

My Mod (`MyMod`) is a C++23 F4SE plugin for Fallout 4 VR, built on the [FO4 Common Framework](external/FO4-CommonFramework/README.md).

TODO Replace this paragraph with the feature's trigger, visible effect, exceptions and reset conditions.
Include one short in-game check with the expected result.

## Build and test

```bash
cmake --preset default -DPOST_BUILD_COPY_PLUGIN=OFF        # VS 2026, local build
cmake --build --preset release                            # or debug / tracy / package
ctest --test-dir build -C Release --output-on-failure     # the unit tests
```

- For VS 2022 add `-G "Visual Studio 17 2022" -T v143` to the configure command in a fresh build directory.
- For deployment, verify the destination in `CMakeUserPresets.json` and configure with [the custom preset](external/FO4-CommonFramework/docs/creating-a-new-mod.md#4-point-the-build-at-the-game). Both presets share `build/` and its cached copy settings. Reconfigure before switching. A file deleted from `data/mod/` stays in the game folder.
- **Package:** the `package` preset writes a versioned `.7z` of the DLL and `data/mod/` to `build/package/`.
- **Unit tests:** Catch2, listed in [tests/CMakeLists.txt](tests/CMakeLists.txt) with the sources they cover ([guide](external/FO4-CommonFramework/docs/mod-tests.md)). The first choice is `tests/<area>/`, **plain std** with no PCH, F4SE or CommonLibF4: keep game-free logic in a plain-std file of its own. `tests/linked/<area>/` links the framework but has no game: a test that calls it crashes. Behavior in the game is tested by hand.
- After editing, `pre-commit run --files <changed files>` formats and runs the repo's checks, the config spec check among them.

## Code style

- camelCase variables and functions, PascalCase types; all project code in `namespace my_mod`.
- Log with the framework's `logger::trace/debug/info/warn/error`.
- Widely used includes go in the precompiled header [src/PCH.h](src/PCH.h).
- Code or a library added to the mod is GPL-compatible: the framework and FO4-CommonLib are linked into the DLL (`LICENSE`, `EXCEPTIONS.md`).

## Architecture

[src/MyMod.cpp](src/MyMod.cpp) holds the F4SE exports, which forward to `g_myMod`, a `ModBase` subclass. Its lifecycle hooks are in the [framework's src/README](external/FO4-CommonFramework/src/README.md); `onFrameUpdate()` runs at the main menu and during loads too, so it returns early while `game::isPlayerLoaded()` is false.

| Component  | Files                                                 | Responsibility                                                                                     |
| ---------- | ----------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| **MyMod**  | [src/MyMod.h](src/MyMod.h) / [.cpp](src/MyMod.cpp)    | The mod class, the F4SE entry points, the head gesture, the devbench tool's description and state |
| **Config** | [src/Config.h](src/Config.h) / [.cpp](src/Config.cpp) | The mod's TOML config through `ConfigBase` (global `g_config`), reloaded live                      |

When replacing the sample gesture, update this table, its config and spec, the linked config test and
the [devbench](external/FO4-CommonFramework/src/core/devbench/README.md) description and state provider together.
Capture plain values on the game thread. For a live check, read `health` and confirm `state.liveness.frame`
advances before interpreting the feature's state.

## Config and data

[data/config/MyMod.toml](data/config/MyMod.toml) is the shipped config, embedded in the DLL and written on first run to `Documents\My Games\Fallout4VR\Mods_Config\MyMod\MyMod.toml` ([config README](external/FO4-CommonFramework/src/core/config/README.md)).

- `[MyMod]` is the main section and matches `NAME` in `CMakeLists.txt`. `[Debug]` holds the framework's keys ([debug-config.md](external/FO4-CommonFramework/docs/debug-config.md)); `[MyMod_HeadActivation]` is the head gesture's activation sphere.
- A new value is a member in `Config.h`, a read in `Config::loadConfigInternal()`, the key in the shipped file, and its row in `data/mod/ModsConfigFO4/Config/MyMod/spec.json`, the mod's Mods Config FO4 VR page, with the same default ([config spec guide](https://github.com/ArthurHub/FO4-Mods-Config/blob/main/docs/for-mod-authors/README.md)).
- `loadConfigInternal()` only reads values; engine work goes in a `subscribeForConfigChangedEvent` callback or `onFrameUpdate()`.
- A change to the shipped file bumps `[Debug] iVersion`, so existing users' files are migrated. Saves go through `saveConfigValue(s)`.
- `data/mod/` is the mod's game `Data` tree, packaged beside the DLL. Its `f4cf\` folders under `Meshes\MyMod\` and `Textures\MyMod\` are the framework's assets: ship them as they came, copied again from `external/FO4-CommonFramework/mod-template/` on a framework update.

## Framework

Before using a framework subsystem, read the framework's [CLAUDE.md](external/FO4-CommonFramework/CLAUDE.md), which maps each to its README and lists the traps (most bugs come from the wrong thread or a lifetime that ends too soon), then that README.

`vcpkg.json`'s `builtin-baseline` is the framework's, `5cd4931b18d49c77074703cf293a7837ac7506fa`, which CommonLibF4 builds with: keep it unless CommonLibF4 is verified to build with a new one.
