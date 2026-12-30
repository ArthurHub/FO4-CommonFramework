# `core/devbench/` — devbench Integration

[devbench](https://github.com/ArthurHub/devbench) is a separate F4SE plugin that runs a local MCP + REST server inside
the game, so an AI agent or a script can inspect and drive it. The framework gives your mod its own devbench tool. Use
it to read the mod's state, change its config and time its code while the game runs.

| I want to | Section |
|-----------|---------|
| See what every mod's tool can do | [One tool per mod](#one-tool-per-mod) |
| Give the tool an action of my mod | [Add your own actions](#add-your-own-actions) |
| Report what my mod is doing | [State](#state) |
| Tell a client that something happened | [Events](#events) |
| Read the timings | [The `perf` answer](#the-perf-answer) |
| Test a panel or the VR keyboard | [ImGui and VR input actions](#imgui-and-vr-input-actions) |

> Part of the [FO4 Common Framework](../../README.md) source tree.

## One tool per mod

`ModBase` registers one devbench tool for the mod once the game has loaded, named after the mod's name in lowercase
(`FRIK` → `frik`). You don't write any code for it. Set `Settings::devbenchTool = false` to opt out. When devbench isn't
installed, the mod logs one line and carries on.

Everything the tool does is an **action**, chosen by its required `action` argument. There is no default, so a call that
names none is an error. Every framework mod has the generic actions:

| Action | Arguments | What it does |
|--------|-----------|--------------|
| `health` | — | Which mod and framework this is, and whether the tool and the mod's frame are running. |
| `state` | — | What the mod is doing as of its last frame: `liveness` plus the mod's own [state](#state). |
| `config` | `key`, `section` | One config value as the mod sees it: the session override if one is set, otherwise the file's. |
| `set` | `key`, `value`, `section` | Overrides one config value for the session. The file is not written. |
| `clear` | `key`, `section`, or `all` | Drops one session override that `set` made, or all of them. |
| `overrides` | — | The session overrides in effect, each with the owner that set it. |
| `perf` | `reset`, `format` | Time spent in every [perf site](../perf/README.md) in the mod since the last reset ([the answer](#the-perf-answer)). |

Parts of the framework add their own as they start, listed with the generic ones
([details](#imgui-and-vr-input-actions)):

| Action | Arguments | Available | What it does |
|--------|-----------|-----------|--------------|
| `input` | — | VR, from the game's load | The controller input the mod suppresses or inverts now. |
| `keyboard` | `key` | VR, once the ImGui layer is up (a canvas is drawn) | Reports the framework's VR keyboard, and presses a key on it. |
| `snapshot` | `path` | From the mod's first ImGui canvas on | Saves the texture the ImGui canvases are drawn into as a PNG. |
| `theme` | `set`, `reset` | From the mod's first ImGui canvas on | Reads the ImGui controls' theme, and tunes it live. |
| `targets` | — | From the mod's first ImGui canvas on | Where the targets of the mod's ImGui panel were in its last frame. |

### Health

`health` answers with:

- the mod and framework versions, the tool's `contract` number and the devbench build,
- whether the tool is [armed](#add-your-own-actions), whether a state snapshot exists, and its `liveness`,
- `tracy`: whether this is a [Tracy](../perf/README.md#tracy) build (`built`) and a Tracy viewer is connected
  (`connected`),
- `frameStopped`: why the mod's frame is stopped after the mod threw, null while it runs,
- the names of the actions.

### Config values

- **`key`** is a TOML dotted key in `config`, `set` and `clear`, so `hand.x` is a value in a nested table.
- **`section`** defaults to the mod's name, the section the mod template uses. If your main section is named
  differently, say so with `devbench::setDefaultConfigSection`.
- **`set`** takes the value in the type the file has for the key (`ConfigBase::setConfigOverride`, as the owner
  `devbench`). A value that is not of the type is an error, and nothing is set. The reply has the value as it applies:
  `no` over a bool is `false`.
- **`clear`** leaves an override of another [owner](../config/README.md#session-overrides) in place.

### Add your own actions

Add actions, and the opening line of the tool's description, in `onModLoaded`. `mod-template/` sets the description and
a state provider there.

```cpp
#include "core/devbench/DevBench.h"

void MyMod::onModLoaded(const F4SE::LoadInterface*)
{
    // an agent picks the mod's tool by this line, so name the features someone would ask about
    devbench::setToolDescription("MyMod: swimming comfort for VR - reduced bob, auto-surface, stamina");
    devbench::addAction({
        .name = "surface",
        .description = "float the player to the surface now",
        .arguments = { { "speed", { { "type", "number" }, { "description", "surface: units per second, default 50" } } } },
        .handler = [](const nlohmann::json& args) -> nlohmann::json {
            startSurfacing(args.value("speed", 50.0f));
            return { { "surfacing", true } };
        },
    });
}
```

- **Answers.** A handler returns a JSON object and gets `"ok": true` added. Throwing turns the call into
  `{ "ok": false, "error": "<message>" }`, which carries no other keys.
- **Arguments.** All actions share one flat input schema, so start each argument's description with the actions that
  read it (`"surface: ..."`). When several actions declare one argument, as a mod's own `value` beside the generic
  `set`'s, their descriptions are joined. If their types differ, it takes any type. If they differ in anything else, as
  an `enum`, the first is kept and a warning logged.
- **Adding late.** Actions and the description added before `onGameLoaded` returns go out in the first registration. A
  later change re-registers the tool.
- **Threads.** An action runs on the game thread by default, at the start of the next frame, right before the mod's
  `onFrameUpdate`. The caller waits up to 2 seconds for it. `RunOn::Listener` runs it at once on devbench's listener
  thread instead, for answers that must work while the game is stalled. Such a handler may only read atomics and data
  that no longer changes. `health`, `state` and `perf` run this way.
- **Arming.** Anything that costs per-frame work waits for the tool to be armed (`devbench::isArmed()`): perf site
  recording, the per-frame state snapshot, and whatever the mod's state provider does with it.

The tool arms, for the rest of the session, as soon as something can read what it collects:

- devbench is installed (the tool registers when the game loads),
- a [Tracy](../perf/README.md#tracy) viewer connects, or
- `perf_reset` in `aDumpDataOnce` starts a perf window.

A game with none of them pays two relaxed loads a frame. Arming does not wait for a devbench client, since the plugin
can't tell whether one is attached. A trace therefore sees the mod's state events from the start.

**A mod without `setupMainGameLoop`** has no frame to run the queue in, so its actions go through devbench's own
main-thread queue. On a devbench without that queue, F4SE's task interface is the fallback. On Fallout 4 VR it runs them
on worker threads, not the game thread.

### State

The `state` action answers with what your mod reports about itself. Add it with a provider: a plain-values struct,
filled on the game thread and turned into JSON on devbench's thread.

```cpp
struct SwimState
{
    bool underwater = false;
    float depth = 0;
    std::uint32_t sessionGeneration = 0;
};

devbench::setStateProvider<SwimState>(
    "swim: underwater and depth in game units",
    [](SwimState& state) { state.underwater = isUnderwater(); state.depth = currentDepth(); state.sessionGeneration = g_generation; },
    [](const SwimState& state) -> nlohmann::json {
        return { { "swim", { { "underwater", state.underwater }, { "depth", state.depth } } },
            { "liveness", { { "sessionGeneration", state.sessionGeneration } } } };
    });
```

- **Plain values only** in the struct. A snapshot outlives its frame, and a node or form a pointer pointed to may be
  gone by the time a reader formats it.
- **The JSON's keys** become the top level of the `state` answer, beside `liveness`.
- **Your own `liveness` object:** its keys are added to the framework's block and never replace the framework's keys.
  Use it for whatever tells whether the state is current, such as a generation counter.
- **The description** goes into the `state` action's description, so an agent knows what the keys mean.
- **State events:** the capture is also the place to emit an event when a value changes. It runs every armed frame, so
  the event reaches a devbench trace or the Tracy timeline without any action called first.
- **Cost:** one allocation and a copy per frame, and only while the tool is armed.

While armed, `ModBase` publishes a snapshot after every `onFrameUpdate`, including the frames the mod's update returned
early from. `state` answers from the latest one without waiting for the game thread, so it replies while the game is
stalled. All of its values come from the same frame. A call before the first snapshot waits for it.

Every snapshot carries the framework's `liveness`, which a reader checks first:

| Key | Meaning |
|-----|---------|
| `frame` | Snapshots published since the tool was armed. This tool's counter, not the engine's frame. |
| `ageMs` | How old the snapshot is. A growing `ageMs` means the game thread stopped publishing. |
| `publishedAtMs` | When it was published, on `steady_clock`. Every DLL in the game process shares it, so snapshots of different mods line up. |

### Events

`devbench::emit(topic, makePayload)` publishes an event through devbench. MCP clients get it as a notification, and REST
clients poll `GET /api/events?since=N`. devbench stamps each one with the engine frame.

```cpp
devbench::emit("skeleton.ready", [&] { return nlohmann::json{ { "generation", _skeletonGeneration } }; });
devbench::emit("modeEntered");   // no payload
```

- **The topic** is prefixed with the tool's name: `emit("skeleton.ready")` in FRIK is published as
  `frik.skeleton.ready`.
- **The payload** is a function, called only when the event can go somewhere. While devbench is absent, and before the
  game has loaded, an emit is one atomic load and builds nothing.
- **When to emit:** when something changes (a skeleton rebuilt, a mode entered), never every frame. Events of every mod
  share one ring of 256 in devbench.
- **Any thread** can emit. Before the tool is registered, and when devbench is absent, it does nothing.
- **In a [Tracy build](../perf/README.md#tracy),** while a Tracy viewer is connected, every event is also a message on
  its timeline where it happened, with or without devbench. The message has the topic without the tool's prefix, and the
  payload.

The framework publishes these for every mod:

| Event | When | Payload |
|-------|------|---------|
| `sessionLoaded` | After each save load and new game, once the mod's own `onGameSessionLoaded` has run | — |
| `config.reloaded` | The file watcher applied a config change from disk, or `ConfigBase::reload()` ran | `file`, `trigger` (`file` or `reload`) |
| `config.error` | A load found that the config file is not TOML | `file`, `error` |
| `config.override` | An owner set a session override of a key it did not override before, or cleared one | `owner`, and `section`, `key`, `value` (the one it was first set with, `null` when cleared), or `all: true` |

- **`config.override`** is published whoever the owner is: a devbench call, the mod, or another mod through the mod's
  API. A new value for a key the owner already overrides is not an event, since a previewed value changes many times a
  second.
- **Suppressed controller input** has no event. The ImGui pointer takes and releases a wand's input each time its ray
  comes onto a panel or leaves it. Read it with the `input` action.

### Several mods at once

Each mod DLL links its own copy of the framework, so each has its own tool, queue and config, and they can't see each
other.

They do share devbench's list of tool names, where registering a name that exists **silently replaces** the earlier
tool. The mod's name, which is also the DLL's, keeps yours unique. The framework logs a warning when its registration
replaced something.

The generic actions are identical in every mod. `health`'s `framework` and `contract` fields say which version of them a
mod has.

## The `perf` answer

`perf` reads every site without the game thread, so reading never stalls a frame. `reset: true` clears every site after
reading it. `format` chooses the shape:

| `format` | Answer |
|----------|--------|
| `tree` (the default) | A JSON tree per thread, each site under the site it runs inside |
| `flat` | One map keyed by function and label |
| `text` | The tree as an indented table in `text`, the quickest to read |

### As a table

```powershell
(irm http://127.0.0.1:8931/api/tool/frik -Method Post -ContentType application/json -Body '{"action":"perf","format":"text"}').text
```

The `perf` debug dump (`aDumpDataOnce`) writes the same table to the log. An excerpt from FRIK, sites under a caller in
the order they run:

```
perf: 20.0s window, 1793 frames (89.6 fps), times in ms
frame: 90 Hz, budget 11.11 | interval p50 11.27 p95 11.80 p99 17.30 max 68.68
gpu:   p50 5.37 p95 5.64 p99 5.90 max 6.34 | game p95 5.37 | compositor p95 0.02
vr:    1761 frames | reprojected cpu 0, gpu 0 | dropped 0 | mispresented 8 | late start p95 1.34 | headroom p50 8.65
site                                                  n      avg      p50      p95      p99      max     self   /frame  %budget
game thread 46428
  ModBase::onFrameUpdateSafe                       1793    0.463    0.451    0.573    0.705    0.805    0.002     1.00      4.2
    VRControllersManager::update                   1793    0.016    0.005    0.084    0.088    0.107    0.002     1.00      0.1
      GetControllerStateWithPose                   3586    0.007    0.002    0.076    0.080    0.100    0.007     2.00      0.1
    FRIK::onFrameUpdate                            1793    0.443    0.434    0.541    0.672    0.765    0.001     1.00      4.0
      FRIK::onFrameUpdateInner                     1793    0.423    0.401    0.516    0.672    0.746    0.002     1.00      3.8
        Skeleton::onFrameUpdate                    1793    0.305    0.287    0.369    0.541    0.621    0.001     1.00      2.7
          arms                                     1793    0.241    0.225    0.303    0.483    0.556    0.001     1.00      2.2
            phaseAfterArmSolve                     1793    0.211    0.193    0.270    0.451    0.527    0.000     1.00      1.9
              AfterArmSolve:ROCK                   1793    0.211    0.193    0.270    0.451    0.527    0.207     1.00      1.9
        AfterWorldFinal:ROCK                       1793    0.072    0.072    0.080    0.104    0.199    0.072     1.00      0.6
```

### As a tree

The outermost sites are grouped by thread, the game thread (the one `ModBase::onFrameUpdateSafe` runs on) first:

```json
{ "windowMs": 30012.4, "frames": 2701, "reset": false,
  "frame": { "hz": 90, "budgetMs": 11.11, "fps": 90.0, "intervalMs": { "avg": 11.11, "p50": 11.11, "p95": 11.52, "p99": 13.87, "max": 48.21 },
    "compositorFrames": 2690, "gpuMs": { "p95": 10.41 }, "gameGpuMs": { "p95": 9.12 }, "compositorGpuMs": { "p95": 0.84 },
    "lateStartMs": { "p95": 0.12 }, "headroomMs": { "p50": 1.64 }, "reprojected": { "cpu": 41, "gpu": 12 }, "dropped": 3, "misPresented": 5 },
  "threads": [
  { "thread": "8412", "gameThread": true, "sites": [
    { "label": "ModBase::onFrameUpdateSafe", "key": "ModBase::onFrameUpdateSafe", "n": 2701, "p95Ms": 0.61, "selfAvgMs": 0.04, "callsPerFrame": 1,
      "children": [ { "label": "FRIK::onFrameUpdate", "children": [ { "label": "FRIK::onFrameUpdateInner", "children": [ { "label": "Skeleton::onFrameUpdate",
        "children": [ { "label": "arms", "key": "Skeleton::onFrameUpdate/arms", "children": [ { "label": "solveArms" } ] } ] } ] } ] } ] },
    { "label": "SmoothMovementVR::onFrameUpdate" } ] } ] }
```

**Each site** has:

| Field | Meaning |
|-------|---------|
| `n` | The number of calls |
| `totalMs`, `avgMs`, `p50Ms`, `p95Ms`, `p99Ms`, `minMs`, `maxMs` | Its time |
| `selfTotalMs`, `selfAvgMs` | Its time minus the sites under it |
| `busyPct` | Its share of the window |
| `callsPerFrame` | Its calls per call of the frame site, which `frames` counts |
| `budgetPct` | Its time per frame as a share of the frame budget, once the refresh rate is known |
| `multipleCallers: true` | It also runs under other sites, and is shown under the first one seen |
| `key` | Its name in the `flat` view: its function, plus the label for a block |

A site that recorded nothing since the reset is left out, unless a site under it recorded.

**`windowMs`** counts from the last reset. Arming the tool is that reset, so without one it counts from when the game
loaded.

**`frame`** is the whole frame over the same window, to read the sites against:

- `hz` and `budgetMs` (one frame at the headset's refresh rate), `fps`, and `intervalMs`, the time between game frames
  as `ModBase` sees them.
- In VR, the compositor's timing of the same frames, read on the game thread about every half second:

  | Field | Meaning |
  |-------|---------|
  | `compositorFrames` | The frames counted |
  | `gpuMs` | The whole GPU frame |
  | `gameGpuMs` | The game's scene |
  | `compositorGpuMs` | The compositor's GPU time |
  | `lateStartMs` | How late the game asked for poses: the CPU-bound signal |
  | `headroomMs` | Time the compositor idled that the game could have used |
  | `reprojected` | Reprojected frames by the reason the runtime gives, `cpu` or `gpu` |
  | `dropped`, `misPresented` | Dropped and mispresented frames |

The sites time the CPU. The whole frame's GPU time shows only in `frame`.

**`gpu`** has the mod's GPU sites, once it has timed GPU work, as the framework's overlay drawing does while something
draws. They nest like a thread's sites and are read back from timestamps 1-3 frames late
([perf README](../perf/README.md#gpu-time)). The text table lists them last, under `gpu`. `flat` keys them with a `gpu:`
prefix, since a GPU site can share its function and label with a CPU one.

## ImGui and VR input actions

### `input`

VR only. It answers what the game and other mods don't see as it is, because the mod suppresses or inverts it:

- Each owner (a part of the mod that suppresses input, as `ImGuiPointer`) has its `left`/`right`
  `buttons`/`axes`/`invertedAxes`. `effective` is the union of all of them.
- Names are the input binding grammar's (`grip`, `trigger`, `menu`, `a`, `thumbstick`), and hands are physical.
- It covers only this mod's own: another mod's tool answers for its.

### `keyboard`

VR only. It reports the framework's [VR keyboard](../../../docs/tech/vr-keyboard.md):

- `open`, `page` (`letters`, `symbols`, `accents`, or `numeric` for a field that takes a number), `shift` and `caps`.
- The field's `text` and `cursor` as its line shows them, and the `width` and `height` of its canvas.
- Each hand on it, `primary` and `offhand`: `on`, `x`, `y`, `down`, and the `key` it holds.
- The `keys` of the page: `label`, `action`, `x`, `y`, `width`, `height`, and `enabled`, false for a dimmed key.

Places are in the canvas's pixels from its top left.

With `key`, it presses that key first, as a pull on it does. Name the key by its label as shown, or by its action
(`Backspace`, `Clear`, `Left`, `Right`, `Shift`, `Caps`, `Space`, `Enter`, `Done`). A dimmed key is refused. ImGui gets
what it types from the next frame, one stroke a frame.

### `snapshot`

It saves the texture the mod's [ImGui canvases](../imgui/README.md#a-dedicated-panel) are drawn into. A dedicated
panel's own texture is that panel. The atlas the canvases share has each canvas in its place.

- `path` defaults to a new `snapshots\snapshot-<date>-<time>.png` in the mod's folder of `Mods_Config`
  (`config::modsConfigPath()`).
- The answer has `path`, `width`, `height` and `dedicated`.
- It fails after 3 seconds while no canvas is shown.

The render thread copies the texture after the next frame that draws a canvas. It reads the copy back once the GPU has
made it, 1-3 frames later, so neither the game thread nor a frame waits.

### `theme`

It answers the [theme](../imgui/README.md#theme) the ImGui controls are drawn in: `fields`, each field by its name, and
`overridden`, the names of the fields set here. A color is `[r, g, b, a]` from 0 to 255 and a size is a number.

- **`set`** is an object of fields and values in those shapes, set over the mod's theme:
  `{ "accent": [255, 180, 60, 255], "space2": 6 }`. They stay over each theme the mod sets until a reset.
- **`reset: true`** drops them. It is done before `set`.
- **Errors:** a name that is no field, a value of another shape, or a number out of its range is an error, and nothing
  is set. A size can't be below 0, a control height or font size below 1, or an opacity above 1.
- **When it shows:** the controls, ImGui's style and the keyboard follow from the next frame. A panel's edge and
  background follow as the mod gives the panel its style again. The pointer does not follow.

### `targets`

It answers where the panel's [targets](../imgui/controls/README.md#targets) were, for a test that points the controllers
at them. The first call starts the recording and answers `recording: false` with none. Ask again after a frame.

`targets` has each target's `kind` and `key`, its `x`, `y`, `width` and `height`, and its `path` where it has one. The
place is the part of it shown, in the canvas's pixels from its top left. The controls record these kinds, and a mod
documents its own:

| Kind | Key |
|------|-----|
| `button` | Its label |
| `option` | The text of an option of the open list, or of its action entry |
| `search` | `Field` for a search field while it is not edited, `Clear` while it has a query |
| `crumb` | The text of a title bar's crumb |
| `titleButton` | The name of a title bar's button |
| `row` | The label of a labelled control's row |
| `grip` | `bottomRight` or `bottomLeft`: the grip of a bottom corner that resizes the canvas, as the square a press takes it in |

`scrolls` has each list drawn, with its `area`, `y` (how far it is scrolled) and `max` (how far it can be). The areas
are `list`, `tree` and `page`; the last two are a navigation pane's rows and the content's pane.

## Vendored client API

| File | Contents |
|------|----------|
| [`DevBenchAPI.h`](DevBenchAPI.h) | The cross-plugin interface: `IDevBenchInterface001` (register tools, emit events), the handler types, `GetDevBenchInterface001()`, and the main-thread service `DevBenchMainThreadApi` with `GetDevBenchMainThread()`. |
| [`DevBenchAPI.cpp`](DevBenchAPI.cpp) | `GetDevBenchInterface001()` and `GetDevBenchMainThread()`: the F4SE messaging handshake, with a `GetProcAddress` fallback on `devbench.dll`. |
| [`DevBenchAPI.LICENSE.txt`](DevBenchAPI.LICENSE.txt) | MIT license for these two files only; devbench itself is GPL-3.0. |

They are devbench's `include/` files, copied byte for byte from devbench **1.22.0**
([ArthurHub/devbench](https://github.com/ArthurHub/devbench) `cdf903e`). They stay unmodified so that an update is a
plain copy that can be diffed against upstream:

- Don't edit or reformat them. `.pre-commit-config.yaml` excludes them from every hook for that reason.
- To update, copy all three files from devbench's `include/` over these and note the new version and commit here.

**Compatibility.** The framework uses only `GetBuildNumber`, `RegisterTool` and `EmitEvent` of `IDevBenchInterface001`,
slots every devbench has, so a mod works with any devbench version. The ABI is append-only: a vtable slot added in a
later devbench exists only on hosts at least that new. Check `GetBuildNumber()` before calling one. Every slot says
which build introduced it. The main-thread service is looked up on its own.
