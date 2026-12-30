# Building for flat Fallout 4

Build a single flat DLL for Fallout 4 **1.10.163, 1.10.984 and 1.11.240**. To support Fallout 4 VR
too, build and package a separate VR DLL. See the [runtime table](../README.md#choose-a-build) for
player requirements.

- For a **new mod**, complete [steps 1–3 of the VR tutorial](creating-a-new-mod.md#1-create-the-repo), then
  replace the template gesture below. The examples use the template's original names.
- For an **existing plugin**, [link the framework](../README.md#add-to-your-mod), then [build and test](#build-and-test).

## Replace the template gesture

The template reads the offhand trigger near the headset. A flat build excludes the framework's
`src/vr/` sources and OpenVR. It still compiles **your mod's** sources, including the config and tests.
For a first flat plugin, use F10 to display a notification.

1. **Config.** In [`Config.h`](../mod-template/src/Config.h), remove the `WandActivationSphere.h` include and
   `headActivation` member. In [`Config.cpp`](../mod-template/src/Config.cpp), remove `HEAD_ACTIVATION_SECTION`,
   `headActivationDefaults()` and the `loadWandActivationConfig` assignment. Keep `DEFAULT_SECTION` and
   `myConfigValue` so the existing slider still works.
2. **Plugin.** In [`MyMod.h`](../mod-template/src/MyMod.h), remove the sphere and its counters. In
   [`MyMod.cpp`](../mod-template/src/MyMod.cpp), remove the VR includes, gesture state struct and the
   state provider that reads the sphere. Update the tool description. Leave `onGameSessionLoaded()` empty
   and replace `onFrameUpdate()` with the example below. Keep the exports and all required overrides.
3. **Settings.** Remove the entire `[MyMod_HeadActivation]` section from the shipped TOML and the
   `cf.activationSphere` row from the [config spec](../mod-template/data/mod/ModsConfigFO4/Config/MyMod/spec.json).
   Replace the `VR` category with one that describes your mod. Keep the slider and its default.
   A flat build has no debug overlay, so also remove the spec's **Debug draw** switcher and these VR-only
   keys from `[Debug]` in the TOML: `bDebugDrawEnabled`, `kDebugDrawToggleBinding`,
   `aDebugDrawDisabledChannels`, `sDebugDrawHudPlacement`, `sAdjustTarget`, `sSceneDepthStrategy`,
   `sOverlayDrawPass`, `bSceneDepthDiagnostics` and `bVRUIShowFingerTip`. Nothing reads them on flat.
4. **Tests.** In [`ConfigTests.cpp`](../mod-template/tests/linked/ConfigTests.cpp) remove the checks for
   `headActivation`. Keep the test that loads the embedded defaults and checks `myConfigValue`.

```cpp
#include "core/game/GameUtils.h"
#include "core/game/PlayerNodes.h"
#include "flat/game/GameInput.h"

namespace my_mod
{
    void MyMod::onFrameUpdate()
    {
        if (!game::isPlayerLoaded() || game::isGameMenuTakingInput(true)) {
            return;
        }

        if (game::GameInput::get().wasPressed(0x79)) { // F10
            game::showNotification("Hello from Fallout 4!");
        }
    }
}
```

[`GameInput`](../src/flat/game/GameInput.h) reads the game's input queue. `wasPressed` reports a
press once, while `isHeld` stays true across frames. Reading a key leaves its game binding active.
For a configurable shortcut, use [`getKeyComboValue`](../src/core/config/README.md#reading-values)
and pass the resulting `input::KeyCombo` to `wasPressed`.

## Build and test

Run these commands from the mod root with the [build prerequisites](../README.md#prerequisites).
For VS 2022, add `-G "Visual Studio 17 2022" -T v143` to the first command.

```sh
cmake --preset default -B build-flat -DF4CF_RUNTIME=FLAT -DPOST_BUILD_COPY_PLUGIN=OFF
cmake --build build-flat --config Release
ctest --test-dir build-flat -C Release --output-on-failure
```

### Verify the build

Check for `Runtime: FLAT` in the configure output. Use the explicit directory on every command.
The template's `release` and `package` presets use `build/`. For a local flat package, run
`cmake --build build-flat --config Release --target package_mod`. The archive is in `build-flat/package/`.

### Validate the config spec

Run the [config spec checker](../tools/config-spec-check/README.md) with your renamed paths.

```sh
external/FO4-CommonFramework/tools/config-spec-check/ModsConfigSpecCheck.exe data/mod/ModsConfigFO4/Config/MyMod --data data/mod --file config=data/config/MyMod.toml --game flat
```

For a flat-only mod, set the same runtime in the configure step of the copied build workflow and
pass `--game flat` to its spec check and the local pre-commit hook.
### Prepare the package

Before publishing, update the template's player requirements, paths and control descriptions.
A flat-only mod also deletes the framework's VR assets before packaging: `data/mod/Meshes/MyMod/f4cf/` and
`data/mod/Textures/MyMod/f4cf/`, under your mod's name. Keep any file your own code loads.

### Verify in game

Launch through the matching F4SE loader and load a save. Press and hold F10.
Expect one notification. Release and press again for a second. Open the pause menu and verify
the shortcut stays inactive there. The log is under `Documents\My Games\Fallout4\F4SE\`.

## Support both games

- Keep game-independent logic in shared files. Guard runtime-specific includes and code with
  `#ifdef ENABLE_FALLOUT_VR` and `#else`. If you split files, filter the mod's source list in CMake.
  The template collects every `.cpp` under its own `src/`.
- Use [`PanelSurface`](../src/core/imgui/README.md#a-mods-panel) to share panel contents between
  a VR panel and a flat window. For button-driven gameplay available in both games, see
  [game actions](../src/core/actions/README.md).
- Repeat the build and test commands with `build-vr` and `-DF4CF_RUNTIME=VR` for the other DLL.
  Give the archives distinct names before uploading. Run the spec checker for each game.
- The same build directories work for standalone framework development. Omit the mod's copy flag,
  spec check and packaging target. [Mods Config FO4](https://github.com/ArthurHub/FO4-Mods-Config)
  is an example of a plugin with both builds.
