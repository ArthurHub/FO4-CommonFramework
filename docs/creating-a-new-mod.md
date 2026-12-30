# Creating a new mod

Build **HelloVR**, a Fallout 4 VR F4SE plugin that displays a notification when you pull the weapon-hand
trigger. You'll copy the [mod template](../mod-template/), add the trigger binding and make the
notification text editable while the game runs.

**[Set up the project](#1-create-the-repo)** · **[Build](#5-build)** ·
**[Implement the feature](#6-add-the-feature)** · **[Test in game](#8-test-in-game)** ·
**[Troubleshooting](#troubleshooting)**

For flat Fallout 4, complete steps 1–3 and continue with [Building for flat Fallout 4](building-for-flat.md).
To start with a coding agent, use the [new-mod prompts](creating-a-mod-with-ai.md).

## Prerequisites

- **`VCPKG_ROOT`** set to a [vcpkg](https://github.com/microsoft/vcpkg) checkout.
- **Visual Studio 2022 (v143) or 2026 (v145)**, x64, with the *Desktop development with C++* workload.
- **CMake 4.2+** and **Git**.
- **For in-game testing**, Fallout 4 VR with [F4SEVR](https://f4se.silverlock.org/) and
  [VR Address Library](https://www.nexusmods.com/fallout4/mods/64879) 1.14.0 or newer.
  Launch once through `f4sevr_loader.exe` to check that F4SE loads.

See the [build prerequisites](../README.md#prerequisites) for Windows setup and vcpkg installation.

## 1. Create the repo

```sh
git init HelloVR
cd HelloVR
mkdir external
git submodule add https://github.com/ArthurHub/FO4-CommonFramework.git external/FO4-CommonFramework
git submodule update --init --recursive
```

Keep `--recursive`: the framework has a submodule of its own, FO4-CommonLib. Your repo records the exact
framework commit it builds against, so the framework changes only when you update it. To use a checkout
elsewhere instead, set `F4VR_COMMON_FRAMEWORK_PATH` in step 4.

## 2. Copy the template

Use Git Bash for these commands. The trailing `/.` includes hidden files such as
`.github/` and `.pre-commit-config.yaml`.

```sh
cp -r external/FO4-CommonFramework/mod-template/. .
mv src/PCH.h.template src/PCH.h
python -m pip install pre-commit
pre-commit install
```

You now have a complete mod with one gesture: reach the offhand to your face, then tap or hold the
trigger. A notification says which one you did.

| Path | What it is |
| --- | --- |
| `src/` | The mod class and its F4SE entry points (`MyMod.h/.cpp`), its config (`Config.h/.cpp`) and the precompiled header. |
| `data/config/MyMod.toml` | The shipped config, also embedded in the DLL as the default. `[MyMod_HeadActivation]` is the gesture's section. |
| `data/mod/` | A game `Data` tree shipped beside the DLL. It has the framework's meshes and textures, and `spec.json`, the mod's page in [Mods Config FO4 VR](../src/core/modsconfig/README.md). |
| `data/resources/` | A reference sheet of the framework's UI look. Not shipped. |
| `CMakeLists.txt` | `NAME`, `FRIENDLY_NAME` and `VERSION` at the top. Change the version only here: the DLL and the package name take it from this file. |
| `CMakeUserPresets.json.template` | Optional deployment to your machine, for step 4. |
| `.pre-commit-config.yaml` | The checks that run on each commit, see below. |
| `.github/workflows/` | The same checks on GitHub, see below. |
| `CLAUDE.md` | Guidance for coding agents. Describe the feature, its reset conditions and how to test it. |
| `LICENSE`, `EXCEPTIONS.md` | The framework's terms, GPL-3.0-or-later with the Modding Exception. Keep both files. |

- **On each commit,** pre-commit runs clang-format for C++, Prettier for JSON outside `data/config/` and some
  basic checks. It also runs the [config spec checker](../tools/config-spec-check/README.md), which compares
  `spec.json` with the shipped config.
- **On each push and pull request to `main`,** GitHub runs the same checks and commits the fixes. It also
  builds Release, runs the tests and checks the config spec.
- **License:** your DLL contains the framework and FO4-CommonLib. The mod must stay GPL-compatible and
  release its source with its binaries ([License](../README.md#license)).
- **[devbench tool](../src/core/devbench/README.md):** the template's tool has a description for you to fill
  in, and its `state` shows the gesture.

## 3. Rename `MyMod`

Replace these names case-sensitively in the copied text files, including hooks and CI. Leave
`external/`, `.git/` and binary assets alone.

| Find     | Replace    | What it is                                         |
| -------- | ---------- | -------------------------------------------------- |
| `MyMod`  | `HelloVR`  | The code name and the DLL's: no spaces             |
| `My Mod` | `Hello VR` | The display name                                   |
| `my_mod` | `hello_vr` | The C++ namespace, which a search for `MyMod` misses |
| `myMod`  | `helloVR`  | The global, `g_myMod`                              |
| `f4vr-my-mod` | `f4vr-hello-vr` | The package name in `vcpkg.json` |

Then rename the files and asset folders that carry the name:

```sh
mv src/MyMod.h src/HelloVR.h
mv src/MyMod.cpp src/HelloVR.cpp
mv data/config/MyMod.toml data/config/HelloVR.toml
mv data/mod/Meshes/MyMod data/mod/Meshes/HelloVR
mv data/mod/Textures/MyMod data/mod/Textures/HelloVR
mv data/mod/ModsConfigFO4/Config/MyMod data/mod/ModsConfigFO4/Config/HelloVR
```

> **The config section is the CMake `NAME`.** `NAME` is both the config file's name and its default
> section, so `[HelloVR]` in the config has to match it exactly, or the mod finds no settings.

### Rename the asset folders

The `f4cf\` folders hold the framework's assets: the activation-sphere mesh and textures, controller icons
for binding prompts and shared VR UI button icons.

- Renaming the folders above them is enough: nothing inside names the mod.
- Ship them unchanged, and copy them again from `mod-template/` when you update the framework.
- Put your own assets beside them, for example in `Textures\HelloVR\vrui\`. A VR UI button draws its face at
  runtime from text and a `.dds` ([vrui assets](../src/vr/vrui/README.md#assets)).

## 4. Point the build at the game

For a **local build only**, skip to [step 5](#5-build). To deploy on each build, copy
`CMakeUserPresets.json.template` to `CMakeUserPresets.json`, remove the comment block at the top and
set the destination to your MO2 mod folder or the game's `Data` folder.
For VS 2022, change `custom` to inherit `["cmake-dev", "vcpkg", "windows", "vs2022"]` instead of `"default"`.

```json
"cacheVariables": {
  "POST_BUILD_COPY_PLUGIN": true,
  "COPY_PLUGIN_CONFIGURATIONS": "all",
  "COPY_PLUGIN_BASE_PATH": "C:/Path/To/MO2/mods/HelloVR",
  "F4VR_COMMON_FRAMEWORK_PATH": ""
}
```

- **`COPY_PLUGIN_BASE_PATH`:** each build copies the DLL and its `.pdb` to `<path>/F4SE/Plugins/`, and the
  changed files of `data/mod/` to `<path>/`. Separate several paths with `;`. Use forward slashes, because a
  backslash is an escape in JSON.
- **`COPY_PLUGIN_CONFIGURATIONS`:** `all`, or only the configurations to copy, such as `"Release;Tracy"`.
- **`F4VR_COMMON_FRAMEWORK_PATH`:** empty uses the submodule.

## 5. Build

For a **local build** with VS 2026, run these commands. For VS 2022 add
`-G "Visual Studio 17 2022" -T v143` to the configure command in a fresh build directory.

```sh
cmake --preset default -DPOST_BUILD_COPY_PLUGIN=OFF
cmake --build --preset release
ctest --test-dir build -C Release --output-on-failure
```

To **deploy** using the paths from step 4, run these instead.

```sh
cmake --preset custom
cmake --build --preset custom-debug
ctest --test-dir build -C Debug --output-on-failure
```

The first configure is slow as vcpkg builds the dependencies. Both paths use `build/`, so reconfigure
when switching deployment on or off. The custom presets also include the following builds.

- **`custom-release`:** a Release build.
- **`custom-package`:** a Release build, then a versioned `.7z` of the DLL and `data/mod/` in `build/package/`.
  A mod manager can install it, and it is the file you upload to Nexus.
- **`custom-tracy`:** a Release build the [Tracy](https://github.com/wolfpld/tracy) profiler connects to
  ([perf README](../src/core/perf/README.md#tracy)).

CTest runs the [example tests](mod-tests.md), including a check that the shipped config loads.
Once installed, the template already shows a notification when you bring your offhand to your face
and tap or hold its trigger. The next step adds a separate action on the weapon hand.

## 6. Add the feature

In `src/HelloVR.cpp`, add the include, a log line in `onGameLoaded`, and a trigger check at the end of
`onFrameUpdate`:

```cpp
#include "vr/input/VRControllersManager.h"

// ... the F4SE entry points stay as they are ...

namespace hello_vr
{
    void HelloVR::onGameLoaded()
    {
        logger::info("HelloVR loaded - pull the trigger to say hi");
    }

    void HelloVR::onFrameUpdate()
    {
        // ... the player check and the head gesture stay as they are ...

        if (input::controllers().isPressed(input::Hand::Primary, vr::k_EButton_SteamVR_Trigger)) {
            game::showNotification("Hello from HelloVR!");
            logger::info("trigger pressed - greeting shown");
        }
    }
}
```

- **`input::controllers().isPressed`** is true only on the frame the button goes down, not while it is held.
- **`Hand::Primary`** is the weapon hand, and follows left-handed mode.
- **`showNotification`** is the corner message; `showMessagebox` is a modal box.
- **`logger::sampleInfo(3000, ...)`** logs at most once every 3 s and says how many lines it dropped. Every level
  has one, such as `sampleWarn`.
- **The head gesture** is a [`WandActivationSphere`](../src/core/game/README.md#activation-spheres), set up in the
  config's `[HelloVR_HeadActivation]`. It takes the offhand trigger from the game only while that hand is at your face.

The trigger also fires your weapon, which is fine for a test. To take a button from the game, see
[suppressing the game input](input-binding.md#suppressing-the-game-input).

`onModLoaded` runs at F4SE load and `onGameLoaded` runs once at the main menu. Use
`onGameSessionUnloading` to drop pointers to the previous world and `onGameSessionLoaded` to initialize
each new game or loaded save. See [the lifecycle guide](../src/README.md) for exception handling.

## 7. Add a config value

**Declare it** in `src/Config.h`, beside `myConfigValue`:

```cpp
std::string greeting = "Hello from HelloVR!";
```

**Read it** in `Config::loadConfigInternal` in `src/Config.cpp`. `value_or` gives the default for a key
that is missing or of another type:

```cpp
greeting = config[DEFAULT_SECTION]["sGreeting"].value_or(std::string("Hello from HelloVR!"));
```

**Use it** in `HelloVR.cpp`: `game::showNotification(g_config.greeting);`

**Ship it** under the existing `[HelloVR]` section in `data/config/HelloVR.toml`.

```toml
sGreeting = "Hello from HelloVR!"
```

Raise `iVersion` under `[Debug]` from `1` to `2` so
[config migration](../src/core/config/README.md#version-migration) adds the key if you already ran the example.
Rebuild and install the updated DLL. While the game runs, edit
`Documents\My Games\Fallout4VR\Mods_Config\HelloVR\HelloVR.toml` and save it. Pull the trigger, and the new
text shows.

Keep `loadConfigInternal()` limited to reading values because it can run off the game thread. Use a
[config change subscriber](../src/core/config/README.md#loads-and-their-threads) if a change needs to run game code.

**Show it in the menu** for players with Mods Config FO4 VR. Add this row to the General page's `content` in
`data/mod/ModsConfigFO4/Config/HelloVR/spec.json`. A change in the menu applies at once, like a file edit.

```json
{
  "type": "textinput",
  "valueType": "string",
  "text": "Greeting",
  "help": "The text shown when you pull the trigger.",
  "default": "Hello from HelloVR!",
  "storage": { "path": ["HelloVR", "sGreeting"] }
}
```

Every row type is in [the config spec guide](https://github.com/ArthurHub/FO4-Mods-Config/blob/main/docs/for-mod-authors/README.md).

To make the button configurable too, read an `InputBinding` with `getInputBindingValue` and check it with
`input::controllers().check(binding)`. Players then rebind it in the config:
`kGreetButton = { hand = "offhand", type = "longpress", button = "b" }`
([bindings](input-binding.md), [`vr/input/`](../src/vr/input/README.md#config-driven-bindings)).

## 8. Test in game

With `COPY_PLUGIN_BASE_PATH` set, each build puts the DLL and `data/mod/` in place. Otherwise, copy them yourself:

1. Copy `HelloVR.dll` to `Data/F4SE/Plugins/`. Add `HelloVR.pdb` for crash symbols.
2. Copy the content of `data/mod/` into `Data/`. Without the `f4cf\` assets, activation spheres, their icons and
   binding prompts draw nothing.

Launch through `f4sevr_loader.exe` and load a save.

1. Pull and hold the weapon-hand trigger. Expect one greeting. Release and pull it again to see another.
2. Edit the live `sGreeting` value and save the TOML. Pull the trigger again to confirm that the new text appears.
3. With Mods Config FO4 VR installed, change **Greeting** on the mod's General page and check it in game.

Check `Documents\My Games\Fallout4VR\F4SE\HelloVR.log` for `HelloVR loaded` at startup and
`trigger pressed` on each press. See [debug settings](debug-config.md) for more detailed logging.

## Troubleshooting

| Symptom                                    | Fix                                                                                          |
| ------------------------------------------ | -------------------------------------------------------------------------------------------- |
| CMake: `FO4-CommonFramework path not found` | `git submodule update --init --recursive`                                                  |
| CMake: `VCPKG_ROOT` not set                | Set it to your vcpkg checkout, then open a new terminal                                      |
| CMake: can't parse `CMakeUserPresets.json` | Delete the comment block at its top                                                          |
| vcpkg fails to build FO4-CommonLib         | Keep `vcpkg.json`'s `builtin-baseline`, the one the framework is tested against              |
| The DLL never loads                        | Launch through `f4sevr_loader.exe`, and check the DLL is in `Data/F4SE/Plugins/`             |
| It loads, but no notification              | Load a save fully, and pull the trigger of your weapon hand                                  |
| Config edits don't apply                   | Edit the live file under `Documents\My Games\...\Mods_Config\HelloVR\`, not `data/config/`   |

## Related guides

- **[`src/README.md`](../src/README.md):** how the subsystems fit, and `ModBase::Settings`.
- **[Unit tests in a mod](mod-tests.md):** testing the mod's logic with no game, and the tests' tree in VS Code.
- **[Making a mod translatable](translations.md):** optional: the mod's texts by key, translated by files it ships.
- **[Controller bindings](input-binding.md)** and **[activation spheres](activation-spheres.md):**
  rebindable inputs and reach-into-a-zone gestures, as players see them.
- **[`vr/input/`](../src/vr/input/README.md):** controller input, haptics, and taking buttons from the game.
- **[`core/actions/`](../src/core/actions/README.md):** blocking what the game's own buttons start, and starting it from code.
- **[`core/game/`](../src/core/game/README.md):** nodes, skeleton, weapon and menu state, the HUD, activation spheres,
  and [Papyrus](../src/core/game/README.md#papyrus): natives a script calls, and calling scripts.
- **[`vr/vrui/`](../src/vr/vrui/README.md):** in-world VR UI: panels and buttons drawn from text and images.
- **[`core/imgui/`](../src/core/imgui/README.md):** Dear ImGui on a world-space quad, and its
  [controls](../src/core/imgui/controls/README.md) in one themed look.
- **[`core/render/`](../src/core/render/README.md):** your own lines, images and text over the VR view.
- **[`core/modsconfig/`](../src/core/modsconfig/README.md):** the mod's page in Mods Config FO4 VR.
- **[`core/devbench/`](../src/core/devbench/README.md):** actions an agent calls in the running game.
- **[`vr/debug/`](../src/vr/debug/README.md)** and **[`core/perf/`](../src/core/perf/README.md):** debug draw, and timing.
