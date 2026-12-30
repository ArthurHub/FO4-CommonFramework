# `src/` — FO4 Common Framework source

Every plugin has one [`ModBase`](core/ModBase.h) instance and a [`ConfigBase`](core/config/ConfigBase.h)
subclass. `ModBase` delivers F4SE and per-frame callbacks. `ConfigBase` loads the mod's settings and
dispatches changes.

**[Lifecycle](#plugin-lifecycle)** · **[Frame order](#frame-order)** ·
**[Config example](#the-config-derive-from-configbase)** · **[Plugin example](#the-mod-derive-from-modbase)** ·
**[Settings](#settings)** · **[Logging](#logging)** · **[Source layout](#layout)**

To create a project, follow the [VR tutorial](../docs/creating-a-new-mod.md) or the
[flat guide](../docs/building-for-flat.md). The examples assume the
[template precompiled header](../mod-template/src/PCH.h.template), which imports `f4cf` and includes
the mod's generated `Version.h`.

## Plugin lifecycle

| When | Callback | Typical work |
| --- | --- | --- |
| F4SE loads the DLL | `onModLoaded(f4se)` | Register Papyrus functions and hooks. Config is ready. Game data is still loading. |
| The game reaches the main menu | `onGameLoaded()` | Initialize resources that last for the entire run. There may be no loaded player. |
| Before a save loads or a new game starts | `onGameSessionUnloading()` | Release old world pointers and clear per-save state, even on the first load. |
| F4SE reads this mod's saved records | `onCoSaveRead(reader)` | Restore [co-save data](core/game/README.md#co-save). A save without records skips this callback. |
| After loading a save or starting a new game | `onGameSessionLoaded()` | The framework has reloaded the config. Initialize the session without erasing restored records. |
| Each hooked game frame | `onFrameUpdate()` | Check `game::isPlayerLoaded()` before accessing player data. Use `game::getLoadedPlayer()` when you also need the pointer. |
| During a save | `onCoSaveWrite(writer)` | Write the mod's own records if it has a `coSaveId`. |
| On the next frame after saving | `onGameSaved(saveName)` | React to the UTF-8 save name. The file may still be finishing on disk. |

Returning to the main menu sends no session-unload message. A player pointer can exist while the
player's 3D is unavailable. Check readiness each frame and reacquire nodes for the new session.
See [saves](core/game/README.md#saves) for save timing and [temporary changes](core/game/README.md#temporary-changes)
for keeping transient changes out of saves.

## Frame order

The template enables `Settings::setupMainGameLoop`. With it enabled, [`onFrameUpdateSafe`](core/ModBase.cpp)
runs this sequence on the game thread.

1. Refresh [VR controller state](vr/input/README.md) or [flat input](flat/game/GameInput.h).
2. Drain [queued game-thread tasks](core/game/README.md#game-thread), apply pending config edits
   and notify [reload subscribers](core/config/README.md#loads-and-their-threads).
3. Prepare the VR UI, deliver completed saves and run frame-start callbacks such as [hit processing](core/game/README.md#hits).
4. Call the mod's `onFrameUpdate()`. An early return here still allows the framework to finish the frame.
5. Maintain temporary changes, update VR UI and debug controls, capture any requested state snapshot,
   then run frame-end callbacks and process debug requests.

Without a frame hook, the framework cannot drain the queue, dispatch reload subscribers or deliver
`onGameSaved()`. A file edit can still reload values on the watcher thread. Keep engine work out
of `loadConfigInternal()`.

## The config: derive from `ConfigBase`

```cpp
// Config.h
#include "core/config/ConfigBase.h"
#include "Resources.h" // IDR_CONFIG, the embedded default config

namespace my_mod
{
    class Config : public ConfigBase
    {
    public:
        Config()
            : ConfigBase(Version::PROJECT, IDR_CONFIG) // Mods_Config\MyMod\MyMod.toml
        {}

        float myValue = 1.0f;

    protected:
        void loadConfigInternal(const toml::table& config) override;
    };

    inline Config g_config;
}

// Config.cpp
void my_mod::Config::loadConfigInternal(const toml::table& config)
{
    // the default for a key that is missing or of another type; an integer reads as a float
    myValue = config["MyMod"]["fMyValue"].value_or(1.0f);
}
```

On first run, the template writes its embedded TOML to
`Documents\My Games\Fallout4VR\Mods_Config\MyMod\MyMod.toml`. Flat builds use `Fallout4`.
If a live edit breaks TOML syntax, the mod logs the line and keeps the last valid values.

To run game code after a setting changes, register a subscriber once, for example in `onModLoaded`.

```cpp
g_config.subscribeForConfigChangedEvent("MyMod.value", { { "MyMod", "fMyValue" } },
    [](const std::vector<f4cf::config::ConfigKey>&) {
        logger::info("New value = {}", g_config.myValue);
    });
```

Keyed subscribers react to changes. Initialize the feature from the current value as well.
See [saving settings](core/config/README.md#saving), [temporary overrides](core/config/README.md#session-overrides)
and [migrating existing files](core/config/README.md#version-migration).

## The mod: derive from `ModBase`

```cpp
// MyMod.h
#include "Config.h"
#include "core/ModBase.h"

namespace my_mod
{
    class MyMod : public ModBase
    {
    public:
        MyMod()
            : ModBase(Version::PROJECT, Version::NAME, &g_config, { .trampolineAllocationSize = 64, .setupMainGameLoop = true })
        {}

    protected:
        void onModLoaded(const F4SE::LoadInterface* f4se) override; // F4SE load: Papyrus, hooks
        void onGameLoaded() override;                               // once at the main menu, before a session loads
        void onGameSessionLoaded() override;                        // each new game and save load
        void onGameSessionUnloading() override;                     // optional: before each, to drop the old world's pointers
        void onGameSaved(std::string_view saveName) override;       // optional: in the frame after each save
        void onFrameUpdate() override;                              // also at the main menu and during loads
    };

    inline MyMod g_myMod; // constructing it makes it ModBase::get()
}

// MyMod.cpp
F4CF_PLUGIN_EXPORTS() // F4SE's entry points: logging and config, then onModLoaded
```

`F4CF_PLUGIN_EXPORTS()` belongs in one translation unit. It exports `F4SEPlugin_Query`,
`F4SEPlugin_Load` and the constant `F4SEPlugin_Version` data. F4SE for VR and flat 1.10.163 calls
the query. Newer flat versions read the version data before any plugin code runs.
See [runtime support](../README.md#choose-a-build).

`ModBase` owns the plugin's F4SE listener. Override `onF4SEMessage(const F4SE::MessagingInterface::Message&)`
to handle additional messages after the framework processes them. For `kPreLoadGame`, the message
data contains the save name in the game's ANSI code page. Use `dataLen` and `common::ansiToUtf8`
to compare it with names from `game::getSaveFiles`.

## Settings

Pass the mod name, version and a non-null config to [`ModBase`](core/ModBase.h). The optional fourth
argument is a `Settings` aggregate. Give designated initializers in declaration order.

| Field | Default | What it does |
|-------|---------|--------------|
| `f4seName`, `logFileName` | the mod's name (empty) | The name reported to F4SE and the log file's name. |
| `trampolineAllocationSize` | 256 | Trampoline bytes for the mod's own hooks: 14 for each `write_call` or `write_branch`. The framework's hooks have their own. |
| `setupMainGameLoop` | `false` | Install the frame hook that runs `onFrameUpdate()`. |
| `setupMainGameLoopLate` | `false` | When the loop is enabled, install the hook at game load so it runs before earlier hooks. Useful for a skeleton update. |
| `devbenchTool` | `true` | Register the mod's [devbench tool](core/devbench/README.md) when devbench is installed. |
| `modsConfigClient`, `modsConfigMinVersion` | `true`, 1 | Connect to [Mods Config FO4 VR](core/modsconfig/README.md) at `kPostLoad`, when installed with at least that API version. |
| `coSaveId` | 0 | The mod's ID in F4SE's [co-save](core/game/README.md#co-save), such as `game::coSaveTag("MYMD")`. It turns on `onCoSaveWrite` and `onCoSaveRead`. 0 keeps nothing. |

## Logging

Logging starts during the plugin query or, if F4SE skips the query, when the plugin loads.
The rotating log is `Documents\My Games\Fallout4VR\F4SE\<logFileName>.log` (`Fallout4` on flat).
Change `[Debug]` keys `iLogLevel` and `sLogPattern` in the live config to adjust
[verbosity and formatting](../docs/debug-config.md).

```cpp
logger::info("value = {}", x);        // trace, debug, info, warn, error, critical
logger::sampleInfo(1000, "spammy {}", x); // at most once per 1000 ms, keyed by the format's text, with how many were dropped
logger::sampleWarn("spammy {}", x);       // once a second; sampleTrace, sampleDebug, sampleInfo, sampleWarn, sampleError
logger::sampleWarn(SampleKey(client), "client '{}' refused", client); // each client's at its own rate
logger::infoRaw("a line with no timestamp or prefix");
if (logger::isDebugEnabled()) { /* skip expensive work otherwise */ }
```

### If updates stop

Look for a stack trace in the log. A caught `std::exception` has different consequences depending on
where it occurred.

| Failure | Result |
| --- | --- |
| `onModLoaded` | Plugin load fails. |
| `onGameLoaded` | The framework skips frames, session hooks and co-save hooks for the rest of the run. |
| Session hook, co-save hook or frame processing | Frames stop until the next load or new game begins. |
| Additional `onF4SEMessage` handler | The error is logged and message delivery continues. |

When frames stop, the framework releases suppressed VR input and blocked game actions and stops
accepting queued tasks. The [devbench health response](core/devbench/README.md) includes the reason
in `frameStopped`. Access violations can still crash the game.

## Layout

The source is split by game. A build leaves out the other game's folder.

| Folder | Runs in |
| --- | --- |
| `core/` | Both games |
| `vr/` | Fallout 4 VR |
| `flat/` | Flat Fallout 4 |

Each area's README covers shared and runtime-specific files. For example, `vr/game/` extends `core/game/`
with VR-only game utilities. Include a header using its path relative to `src/`, such as
`#include "core/imgui/ImGuiCanvas.h"`.

### Areas

| Folder / file | Namespace | What it is |
| ------------- | --------- | ---------- |
| [`ModBase`](core/ModBase.h) | `f4cf` | The base of every mod: the F4SE lifecycle, logging and the frame hook. |
| [`core/config/`](core/config/README.md) | `f4cf`, `f4cf::config` | `ConfigBase`: TOML with hot reload, layout-keeping saves, session overrides, migration. |
| [`Logger.h`](core/Logger.h) | `f4cf::logger` | [Logging](#logging) through spdlog, with rate-limited versions of each level. |
| [`core/common/`](core/common/README.md) | `f4cf::common` | Math (quaternions, matrices, transforms) and utilities (strings, files, resources, time). |
| [`core/actions/`](core/actions/README.md) | `f4cf::actions` | Block what the game's own buttons start (a jump, VATS), or start it from code. |
| [`vr/input/`](vr/input/README.md) | `f4cf::input` | VR controllers, haptics and hiding input from the game. `core/input/` has the bindings and haptic patterns as values. |
| [`vr/vrui/`](vr/vrui/README.md) | `f4cf::vrui` | The in-world VR UI: panels, buttons, toggles and containers. |
| [`core/imgui/`](core/imgui/README.md) | `f4cf::imgui` | Dear ImGui panels and their theme: quads in the VR world, or parts of the screen on flat. Has the VR wand pointer and keyboard. |
| [`core/imgui/controls/`](core/imgui/controls/README.md) | `f4cf::imgui::controls` | A panel's controls in the theme's look, which devbench can also operate. |
| [`core/render/`](core/render/README.md) | `f4cf::render` | Overlay drawing, text and textures: over the view in VR, in the game's UI pass on flat. |
| [`vr/debug/`](vr/debug/README.md) | `f4cf::debug` | In-world debug lines, labels and a watch table, and the live tuning of `[Debug] sAdjustTarget`. |
| [`core/game/`](core/game/README.md) | `f4cf::game` | Game state: nodes, menus, Scaleform, the console and Papyrus. Has VR's skeleton, wands and activation spheres, and flat's game input. |
| [`core/devbench/`](core/devbench/README.md) | `f4cf::devbench` | The mod's devbench tool: actions an agent or script calls in the running game. |
| [`core/modsconfig/`](core/modsconfig/README.md) | `mods_config::api` | The mod's Mods Config FO4 VR client: functions, states, quick launch, live preview. |
| [`core/perf/`](core/perf/README.md) | `f4cf::perf` | Hot-path timing that nests into a tree, read on demand. |
| [`GameRuntime.h`](core/GameRuntime.h) | `f4cf` | Internal: what `ModBase` does differently in [VR](vr/GameRuntimeVR.cpp) and on [flat](flat/GameRuntimeFlat.cpp). |
| [`MainLoopHook.h`](core/MainLoopHook.h) | `f4cf` | Internal: the hook into the game's main loop that drives `onFrameUpdate`. |
| [`PCH.h`](PCH.h) | | The precompiled header. |

## Conventions

- **Namespaces:** the root is `f4cf`, each subsystem nested in it.
- **One instance each,** by the rule in [CLAUDE.md](../CLAUDE.md#code-style): `ModBase::get()`, `input::controllers()`,
  `input::suppressor()`, `input::haptics()`, `actions::gameActions()`, `vrui::uiManager()`, `debug::dd()`.
- **Style:** clang-format (180 columns, 4-space indent, CRLF), applied by
  `pre-commit run --files <changed files>`.
- **Addresses:** the framework has none of its own. A game function, global or hook site it needs goes
  in FO4-CommonLib ([reverse engineering](../CLAUDE.md#reverse-engineering)).
