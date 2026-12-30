# FO4 Common Framework

[![License: GPLv3](https://img.shields.io/badge/license-GPLv3-blue.svg?style=flat-square)](LICENSE)

The FO4 Common Framework is a static C++23 library for F4SE plugins. It handles plugin startup, save and
load events, frame updates, live TOML settings, input and UI. It uses
[FO4-CommonLib](https://github.com/ArthurHub/FO4-CommonLib) for engine types and functions. Distribute your
mod's DLL and assets together.

**[Create a VR mod](docs/creating-a-new-mod.md)** ·
**[Build for flat Fallout 4](docs/building-for-flat.md)** ·
**[Add to an existing plugin](#add-to-your-mod)** ·
**[Build the framework](#build-the-framework-standalone)**

## Choose a build

| `F4CF_RUNTIME` | Supported game versions | Required at run time |
| --- | --- | --- |
| `VR` (default) | Fallout 4 VR 1.2.72 | [F4SEVR](https://f4se.silverlock.org/) and [VR Address Library](https://www.nexusmods.com/fallout4/mods/64879) 1.14.0 or newer |
| `FLAT` | Fallout 4 1.10.163, 1.10.984 and 1.11.240 | [F4SE](https://f4se.silverlock.org/) and [Address Library](https://www.nexusmods.com/fallout4/mods/47327) for the installed game version |

One flat DLL covers all three listed flat versions. VR uses different engine layouts and needs a separate
build. Shared code lives in [`src/core/`](src/core/). Each build adds either [`src/vr/`](src/vr/) or
[`src/flat/`](src/flat/). The [template](mod-template/) uses a VR controller gesture.

## What you get

- **Plugin lifecycle** covers startup, save and load events, frame updates and logging.
- **Live settings** use TOML with comment-preserving saves, version migration and support for Mods Config FO4.
- **UI** includes Dear ImGui in both games, with fingertip buttons and world-space overlays in VR.
- **Input** includes rebindable controllers, gestures and haptics in VR, and keyboard, mouse and gamepad on flat.
- **Game utilities** cover the player, inventory, menus, Papyrus, saves and actions such as jumping and entering VATS.
- **Development tools** include game-free tests, devbench for inspecting a running mod and profiling with Tracy.

## Guides

| If you're working on… | Start here |
| --- | --- |
| Your first plugin | [HelloVR tutorial](docs/creating-a-new-mod.md), [flat Fallout 4](docs/building-for-flat.md), or [setup with a coding agent](docs/creating-a-mod-with-ai.md) |
| Plugin behavior | [Lifecycle](src/README.md#plugin-lifecycle), [frame order](src/README.md#frame-order) and the [module references](#modules) |
| Settings and player controls | [Controller bindings](docs/input-binding.md), [activation spheres](docs/activation-spheres.md) and [debug settings](docs/debug-config.md) |
| Tests and validation | [Mod tests](docs/mod-tests.md) and the [config spec checker](tools/config-spec-check/README.md) |
| Packaging a release | [In-game testing](docs/creating-a-new-mod.md#8-test-in-game), [packaging](docs/creating-a-new-mod.md#5-build), [translations](docs/translations.md) and [license](#license) |
| A framework upgrade | [Changelog](docs/CHANGELOG.md) and [upgrade to 0.8](docs/upgrading-to-0.8.md) |
| The framework itself | [Standalone build](#build-the-framework-standalone), [source layout](src/README.md#layout) and [contributor guidance](CLAUDE.md) |

<a name="install"></a>

## Set up a build

### Prerequisites

Use Windows x64, Git, CMake 4.2 or newer and Visual Studio 2026 (v145) or 2022 (v143) with
**Desktop development with C++** and the Windows SDK. You can build and run unit tests without a game installation.

Set `VCPKG_ROOT` to a bootstrapped [vcpkg](https://github.com/microsoft/vcpkg) checkout.
For a new installation, run these commands in PowerShell from the directory where you keep development tools.

```powershell
git clone https://github.com/microsoft/vcpkg.git
.\vcpkg\bootstrap-vcpkg.bat
$env:VCPKG_ROOT = (Resolve-Path .\vcpkg).Path
setx VCPKG_ROOT "$env:VCPKG_ROOT"
```

The assignment covers this shell. Restart already open terminals and IDEs to pick up the saved variable.

### Add to your mod

For a new project, follow the [template walkthrough](docs/creating-a-new-mod.md).
For an existing plugin, run these commands from its Git repository.

```sh
git submodule add https://github.com/ArthurHub/FO4-CommonFramework.git external/FO4-CommonFramework
git submodule update --init --recursive
```

Merge the [template manifest](mod-template/vcpkg.json) dependencies and baseline into the mod's
top-level `vcpkg.json`. Match its [x64 static runtime and triplet](mod-template/CMakePresets.json).
Add the framework once and link your existing DLL target, shown here as `MyMod`.

```cmake
add_subdirectory(external/FO4-CommonFramework EXCLUDE_FROM_ALL)
target_link_libraries(MyMod PRIVATE F4CF::framework)
```

The framework brings in CommonLibF4. Remove a duplicate CommonLibF4 `add_subdirectory` if your project
already adds it. To adopt [`ModBase`](src/README.md#the-mod-derive-from-modbase), move initialization into
its callbacks and replace the plugin's existing F4SE exports with one `F4CF_PLUGIN_EXPORTS()`.
The [template CMake file](mod-template/CMakeLists.txt) shows how to generate `Version.h` and embed the config.

### Build the framework standalone

Run this to build the static library and its tests. To produce a loadable mod DLL, build the mod project instead.

```sh
git clone --recurse-submodules https://github.com/ArthurHub/FO4-CommonFramework.git
cd FO4-CommonFramework
cmake --preset default
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The default preset selects VS 2026. For VS 2022, configure a fresh build directory with
`cmake --preset default -G "Visual Studio 17 2022" -T v143`. To build both games from one checkout,
use [separate build directories](docs/building-for-flat.md#build-and-test).

### Build options

Pass options at configure time, for example `cmake --preset default -DF4CF_WITH_TRACY=OFF`.

| Option | Default | Effect |
| --- | --- | --- |
| `F4CF_RUNTIME` | `VR` | Selects the [game and engine layouts](#choose-a-build). |
| `F4CF_WITH_IMGUI_UI` | `ON` | Builds the Dear ImGui layer. To skip the vcpkg download too, [remove the port from the mod's manifest](src/core/imgui/README.md#building-without-it). |
| `F4CF_WITH_TRACY` | `ON` | Adds a [Tracy profiling configuration](src/core/perf/README.md#tracy) and fetches its source at configure time. |
| `F4CF_BUILD_TESTS` | `ON` standalone, `OFF` as a dependency | Builds framework tests. The template controls its own tests with `MOD_BUILD_TESTS`. |
| `COMMON_LIB_F4VR_PATH` | `external/FO4-CommonLib` | Uses a different CommonLib checkout. The template also accepts `F4VR_COMMON_FRAMEWORK_PATH` for a different framework checkout. |

## Usage

A plugin derives from [`ModBase`](src/README.md#the-mod-derive-from-modbase). The template enables
`setupMainGameLoop`, so its update runs even at the main menu and during loads. For example, to
show a message once per new game or save load, add a `bool _greetingPending = false;` member to
`MyMod` and use these callbacks in place of the example gesture.

```cpp
void MyMod::onGameSessionLoaded()
{
    _greetingPending = true;
}

void MyMod::onFrameUpdate()
{
    if (!_greetingPending || !game::isPlayerLoaded() || game::isGameMenuTakingInput()) {
        return;
    }
    _greetingPending = false;
    game::showNotification("Welcome back!");
}
```

The session callback arms the greeting. The first frame with player data and no menu taking input
displays it. Closing the pause menu later cannot trigger a second greeting.
See [`PlayerNodes.h`](src/core/game/PlayerNodes.h) and [`GameUtils.h`](src/core/game/GameUtils.h).

## Modules

| What you need | Reference |
| --- | --- |
| Plugin startup, callbacks and logging | [ModBase and the source tree](src/README.md) |
| Settings and live updates | [ConfigBase](src/core/config/README.md) and [Mods Config integration](src/core/modsconfig/README.md) |
| Player state, inventory, forms, saves or Papyrus | [Game utilities](src/core/game/README.md) |
| Block or trigger a game action | [Game actions](src/core/actions/README.md) |
| Read controls | [VR controllers and haptics](src/vr/input/README.md) or [flat keyboard, mouse and gamepad](src/flat/game/GameInput.h) |
| Build a UI | [Dear ImGui panels](src/core/imgui/README.md), [themed controls](src/core/imgui/controls/README.md) and [VR fingertip UI](src/vr/vrui/README.md) |
| Draw overlays or inspect the scene | [Rendering](src/core/render/README.md) and [VR debug drawing](src/vr/debug/README.md) |
| Diagnose a running mod | [Logging](src/README.md#logging), [performance and Tracy](src/core/perf/README.md) and [devbench](src/core/devbench/README.md) |
| Math, transforms, strings and files | [Common utilities](src/core/common/README.md) |

## Mods built on the framework

These projects include plugins and development tools. For new code, start with the
[template](mod-template/) that matches your checkout. Older projects use the framework under its
previous names, `F4VR-CommonFramework` and `F4VRCommonFramework`.

| Repository owner | Examples using `F4CF::framework` |
| --- | --- |
| rollingrock | [FRIK – Full Player Body with IK](https://github.com/rollingrock/Fallout-4-VR-Body) |
| crazychicken0 | [VReload](https://github.com/crazychicken0/VReload) |
| ArthurHub | [Immersive Flashlight VR](https://github.com/ArthurHub/F4VR-ImmersiveFlashlight), [Floating Damage VR](https://github.com/ArthurHub/F4VR-Floating-Damage), [Mods Config FO4](https://github.com/ArthurHub/FO4-Mods-Config), [Cheats and Tools FO4](https://github.com/ArthurHub/FO4-Cheats-Tools), [RE Bench FO4](https://github.com/ArthurHub/FO4-RE-Bench) |

| Author or repository owner | Examples using earlier versions |
| --- | --- |
| 1001Bits | [Heisenberg – Physical Interactions](https://github.com/1001Bits/Heisenberg-Physical-Interactions), [Inventory 3D Fix](https://github.com/1001Bits/Inventory-3D-fix), [F4VR Controls Config](https://github.com/1001Bits/F4VRControlsConfig), [Tiled Lighting](https://github.com/1001Bits/F4VR-Tiled-Lighting), [VR Shadow Boost](https://github.com/1001Bits/VR-Shadow-Boost) |
| COTYWALT | [FRIK Smooth Movement](https://github.com/COTYWALT/FRIK-Smooth-Movement-Only) |
| kebabkenraali | [Swing Sprint VR](https://github.com/kebabkenraali/Kat_s_fallout4vr) |
| PERRAOCUIZ | [PipboyInventoryVR](https://www.nexusmods.com/fallout4/mods/110808?tab=description) (Nexus Mods) |
| ArthurHub | [Comfort Swim VR](https://github.com/ArthurHub/F4VR-ComfortSwim), [Immersive HUD](https://github.com/ArthurHub/F4VR-ImmersiveHUD), [Instant Equip VR](https://github.com/ArthurHub/F4VR-InstantEquip) |

## Maintainers

[@ArthurHub](https://github.com/ArthurHub)

## Contributing

PRs accepted. For larger changes, please open an issue first to discuss what you would like to change.

Code style is enforced by clang-format (LLVM-based, 180-column, 4-space indent, CRLF). After cloning,
run `pre-commit install` once so the formatter runs on every commit. See [CLAUDE.md](CLAUDE.md) for
contributor conventions and the [source overview](src/README.md) for architecture.

## Acknowledgements

Modding is built on the community — this wouldn't exist without others' public code:

- Ryan-rsm-McKenzie, alandtse, and the other [CommonLib](https://github.com/alandtse/CommonLibVR/tree/vr) contributors.
- RollingRock, alandtse, shizof, and CylonSurfer for open-source mods like FRIK and VirtualHolsters to learn and adapt code from.

## License

[GPL-3.0-or-later](LICENSE) WITH [Modding Exception AND GPL-3.0 Linking Exception (with Corresponding Source)](EXCEPTIONS.md)
© 2025 Arthur T. Specifically, the Modded Code is Fallout 4 and Fallout 4 VR, and the Modding Libraries are
[F4SE and F4SEVR](https://f4se.silverlock.org/) and Windows. [FO4-CommonLib](https://github.com/ArthurHub/FO4-CommonLib)
is under the same terms since its 2.0.0.

The exceptions cover interoperation with the game, not mod code: a mod that links the framework forms a
combined work with it, so it must itself be licensed under the GPL-3.0-or-later (or a GPL-compatible
license), and its source released with its binaries. [`mod-template/`](mod-template/) ships under these
terms.

Every mod binary carries the framework's license notice with its version, and writes it to the debugger
output (DebugView) when F4SE loads the mod.
