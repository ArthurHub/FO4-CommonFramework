# Upgrading a mod to 0.8

Use this page to move a mod from an older framework to 0.8.0. A script makes most of the change, and a short list is left
to do by hand.

0.8.0 splits the framework's sources by the game they run in and renames the framework to the FO4 Common Framework. A
mod's code does what it did. What changes is its includes, a few names, the way it builds `ModBase`, and the targets its
CMake files link.

**[Upgrade](#upgrade)** · **[By hand](#by-hand)** · **[What changed](#what-changed)** ·
**[Where a folder's files went](#where-a-folders-files-went)**

A mod for flat Fallout 4 also reads the [CHANGELOG](CHANGELOG.md)'s 0.8.0 notes on the flat build.

## Upgrade

1. Start in the mod's folder, with the framework's submodule at 0.8.0 and a clean working tree.
2. Move the submodule to its new name, then run the script:

```
git mv external/F4VR-CommonFramework external/FO4-CommonFramework
git submodule set-url external/FO4-CommonFramework https://github.com/ArthurHub/FO4-CommonFramework.git
git submodule update --init --recursive
python external/FO4-CommonFramework/tools/upgrade_to_0_8.py .
```

3. Delete the old CommonLib folder, `external/CommonLibF4VR` in the framework's folder. The framework's CommonLib now
   checks out at `external/FO4-CommonFramework/external/FO4-CommonLib`, from the git folder it had, and the old folder
   stays behind.
4. If a local `CMakeUserPresets.json` has a `F4VR_COMMON_FRAMEWORK_PATH` or `COMMON_LIB_F4VR_PATH` that points at a
   renamed folder, correct the path.
5. Format the changed files (`pre-commit run --files ...`), because the includes' new paths sort into a new order.
6. Do the changes [by hand](#by-hand).
7. Delete the build folder, which keeps the old paths, and configure again.

The script lists what it changed. Running it again changes nothing.

**In the sources** (`.h`, `.cpp`, `.inl`, `.rc` and `.template` files under `src/` and `tests/`, in code and comments) it:

- rewrites the includes of the framework's headers, and adds the header of a moved function where it is called
- renames the two namespaces, `F4VRThumbstickControls`, the names with F4VR in them and the calls of what moved (the flow
  flags' helpers go through `ModBase::get().getConfig()`)
- replaces the singletons with their new functions, and `fs::` with `std::filesystem::`
- rewrites a `ModBase(Settings(...))` as `ModBase`'s new constructor, with its arguments as they were
- drops `preloadRendering`, which is gone

**In the CMake files** it changes the check for the framework, the targets and the framework's folder.

### By hand

- **The framework's folder elsewhere:** `git grep F4VR-CommonFramework` finds what still names it, such as the mod's
  `.pre-commit-config.yaml`, its `.github/workflows/`, its scripts and its docs.
- **A null check of `g_uiManager`:** the script turns it into `if (vrui::uiManager())`, which does not compile. Remove
  the check, as the UI manager is always there.
- **A `Settings` built elsewhere,** as in a function the constructor calls, is left as it is. Give its fields to
  `ModBase`'s constructor, as [below](#what-changed). A field set in the constructor's body
  (`_settings.setupMainGameLoopLate = true;`) keeps working, and can move into the designated initializers.
- **A string literal** that names `f4vr` or `vrcf` is listed and left as it is. It may be data, such as a texture path or
  a config key.
- **A local named `input`** hides the namespace `input` in its scope, so `input::Hand` there does not compile. Rename the
  local, or write `f4cf::input::Hand`.
- **A mod's docs** that link into the framework's `src/`: update the links to the new paths.
- **A mod built for flat too:** the script turns an include of the old haptics header into the VR player's. In shared
  files that only name a pattern, include `core/input/HapticPatterns.h` instead.
- **`BASE_PATH`** is now `config::modsConfigPath()`. The script leaves it, as a mod may have a `BASE_PATH` of its own, and
  renames only `MY_GAMES_PATH`, to `config::myGamesPath()`. A config of the default file takes
  `ConfigBase(Version::PROJECT, IDR_CONFIG)` and needs no path, as in the template.

A mod's tests that use the framework's test pieces keep working. The framework's own test names now start with their
runtime folder (`core: config: ...`).

## What changed

### Folders and files

- **The layout:** `src/core/` runs in both games, `src/vr/` in Fallout 4 VR only, and `src/flat/` in flat Fallout 4 only.
  A build leaves out the other game's folder. A mod includes a header by its path under `src/`, runtime first:
  `#include "core/imgui/ImGuiCanvas.h"`, `#include "vr/input/VRControllersManager.h"`.
- **Two folders and namespaces:** `f4vr/` is `game/`, namespace `f4cf::game`, and `vrcf/` is `input/`, namespace
  `f4cf::input`. `vrui`, `imgui`, `render`, `config`, `common`, `perf`, `debug`, `devbench` and `modsconfig` keep their
  names and namespaces.
- **The top of `src/`:** `ModBase.h`, `Logger.h` and `MainLoopHook.h` are in `core/`. `DebugAdjuster.h` is in `vr/debug/`,
  namespace `f4cf::debug`. `PCH.h` stays at `src/PCH.h`.
- **`fs`:** `Logger.h` no longer declares `namespace fs = std::filesystem;` for every file that includes it.

### Names and calls

| Was | Is | In |
| --- | --- | --- |
| `F4VRUtils` (file) | `GameUtils` | `core/game/` |
| `F4VRSkelly` (file) | `Skelly` | `vr/game/` |
| `F4VRThumbstickControls` (file and type) | `ThumbstickControls` | `vr/game/` |
| `VRControllersManager::DisabledBinding` | `input::DISABLED_BINDING` | `core/input/InputBinding.h` |
| `VRControllersHaptic::getPattern(p)` | `getHapticPattern(p)` | `core/input/HapticPatterns.h` |
| `theme.panelStyle()` | `imgui::panelStyle(theme)` | `vr/imgui/ImGuiThemeVR.h` |
| `theme.keyboardStyle(base)` | `imgui::keyboardStyle(theme, base)` | `vr/imgui/ImGuiThemeVR.h` |
| `common::getPointFromDebugFlowFlags()` | `config.debug.flowFlagsAsPoint()` | the `[Debug]` section |
| `getMatrixFromDebugFlowFlags()` | `config.debug.flowFlagsAsRotation()` | the `[Debug]` section |
| `logger::sample` | `logger::sampleInfo`, beside one for each level (`sampleWarn`, ...) | `core/Logger.h` |
| `input::VRControllers` | `input::controllers()` | |
| `VRHaptics` | `input::haptics()` | `vr/input/VRControllersHaptic.h` |
| `VRControllersSuppress` | `input::suppressor()` | |
| `vrui::g_uiManager->` | `vrui::uiManager().` | |
| `g_mod->` | `ModBase::get().` | |
| `vrui::F4VR_PANEL_STYLE`, `F4VR_BUTTON_STYLE` | `F4CF_PANEL_STYLE`, `F4CF_BUTTON_STYLE` | |
| `render::SubmitFrame`, `SubmitDrawCallback` (a draw callback's) | `DrawFrame`, `DrawCallback` | |

Each singleton is a class of one instance, made on first use. The UI manager is there before the game has loaded, so a
check that it is not null goes.

These moved to a header of their own and keep their names:

- the binding types (`Hand`, `InputBinding`, …): `core/input/InputBinding.h`, which `VRControllersManager.h` includes
- `getVRPlayerNodes()` and the wand accessors: `vr/game/VRPlayerNodes.h`
- `isPrimaryHand` and `setWandsVisibility`: `vr/game/Hands.h`
- `StereoCameraConstants`: `vr/render/StereoCamera.h`
- `render::screenSize()`: `flat/render/ScreenSize.h`

### `ModBase`'s constructor

It takes the mod's name, version and config, then `Settings`, a struct of the rest given with designated initializers:
`ModBase(Version::PROJECT, Version::NAME, &g_config, { .trampolineAllocationSize = 64, .setupMainGameLoop = true })`.
`Settings`' constructors are gone. So are its `name`, `version` and `config`: read them with `getName()`, `getVersion()`
and `getConfig()`.

### CMake and the repos

- **Finding and linking the framework:** a mod's `CMakeLists.txt` checks for `src/core/ModBase.h` in place of
  `src/ModBase.h`. Its CMake files link `F4CF::framework`, `F4CF::test_main` and `F4CF::test_no_game` in place of
  `F4VRCommon::`. `F4VR_COMMON_FRAMEWORK_PATH` and `COMMON_LIB_F4VR_PATH` keep their names.
- **The repos' names:** the framework is `ArthurHub/FO4-CommonFramework`, its CommonLib `ArthurHub/FO4-CommonLib` and Mods
  Config FO4 VR `ArthurHub/FO4-Mods-Config`. GitHub sends the old URLs to the new ones, so an old clone still fetches.
- **The submodules' folders:** a mod's submodule moves to `external/FO4-CommonFramework`, and the framework's own to
  `external/FO4-CommonLib`.

### Where a folder's files went

| Was | Is |
| --- | --- |
| `f4vr/` | `core/game/`; VR's skeleton, thumbstick, turning, weapon tracking, wands and activation spheres in `vr/game/`; flat's `GameInput` and `HiddenMenu` in `flat/game/` |
| `vrcf/` | `vr/input/`; the binding parser and the haptic patterns, which a mod edits as values, in `core/input/` |
| `vrui/` | `vr/vrui/` |
| `debug/` | `vr/debug/` |
| `imgui/` | `core/imgui/`; the wand pointer, the VR keyboard and `UIImGuiPanel` in `vr/imgui/`; flat's cursor in `flat/imgui/` |
| `render/` | `core/render/`; the Submit hook, the primitives and the scene depth in `vr/render/`; flat's draw host in `flat/render/` |
| `common/`, `config/`, `perf/`, `devbench/`, `modsconfig/` | `core/…` |

The script's `HEADERS` table has every header's old and new path.
