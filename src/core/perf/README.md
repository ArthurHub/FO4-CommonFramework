# `core/perf/` — Hot-Path Timing

Namespace: `f4cf::perf`

Cheap timing of the code a mod runs every frame, read on demand. Use it to see what your mod costs a frame, and which
part of it is slow. The framework already times its own work and your mod's whole frame. Add one macro for each place of
your own.

| I want to | Section |
|-----------|---------|
| Time a function or a block | [Usage](#usage) |
| Read the numbers | [Reading the timings](#reading-the-timings) |
| Know what a framework site in the table is | [What the framework times](#what-the-framework-times) |
| Time GPU work my mod issues | [GPU time](#gpu-time) |
| Look at a single slow frame | [Tracy](#tracy) |

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Usage

A measured place is a **site**. One macro declares it and times the rest of the block, on any thread.

```cpp
#include "core/perf/Perf.h"

void Skeleton::onFrameUpdate()
{
    F4CF_PERF_FUNCTION();              // the whole function, labelled "Skeleton::onFrameUpdate"
    {
        F4CF_PERF_SCOPE("arms");       // a block; it nests under Skeleton::onFrameUpdate
        {
            F4CF_PERF_SCOPE("solveArms");
            // ...
        }
    }
}

// A label only known at runtime, such as a callback's tag: look the site up once, keep it, and time with a Scope.
perf::Site& site = perf::dynamicSite(__FUNCTION__, tag);
{
    const perf::Scope scope(site);
    callback();
}

// Read every site. The window is whatever lies between two resets.
perf::setEnabled(true);
// ... later, after holding the condition being measured ...
for (const auto* site : perf::sites()) {
    const auto stats = site->read();
    const auto s = stats.durations.summary();
    logger::info("{}/{}: n={} p95={:.3f}ms self={:.3f}ms", site->shortFunction(), site->label(), s.count, s.p95Ms,
        static_cast<double>(stats.selfNs()) / 1e6);
}
perf::reset();
```

A site keeps three things: a histogram of its durations, the time spent in the sites it opened (so self time is total
minus children), and its caller. By their callers the sites nest into a tree per thread.

**Labels.** Name the code, not the path. A label only has to be unique within its function (`"arms"`, not
`"Skeleton::arms"`): the function tells blocks apart, and the caller links supply the nesting. `F4CF_PERF_FUNCTION()`
names the site after the function it is in, so it can't drift from the code.

## Reading the timings

Recording is off until it is switched on (`perf::setEnabled(true)`). An off site costs one atomic load and no timestamp.
You rarely call it yourself:

- **From devbench:** the mod's [devbench tool](../devbench/README.md) switches recording on when it arms, which is when
  devbench is installed, a Tracy viewer connects, or `perf_reset` asks. Its `perf` action reads every site as a JSON
  tree, a flat map or a text table.
- **From the config:** put `perf` in `[Debug] aDumpDataOnce` to write the table to the log. `perf_reset` does too, then
  starts a new window. While recording is off, `perf_reset` switches it on instead
  ([debug settings](../../../docs/debug-config.md)).
- **Frame by frame:** the **`Tracy` configuration** makes every site a [Tracy](https://github.com/wolfpld/tracy) zone on
  a per-thread timeline ([Tracy](#tracy)).

A report also has:

- **The frame context,** recorded over the same window: the game's frame interval, the budget at the headset's refresh
  rate, and the compositor's timing (the whole frame's GPU time, late starts, reprojected frames). A site's `%budget` is
  its time per frame over the budget.
- **GPU sites,** the GPU time of work the mod issues itself ([GPU time](#gpu-time)), such as the framework's overlay
  drawing.

How to read the tree:

- **Nesting is per site, not per call path.** A site records the first site it ran inside as its caller. One called from
  several places keeps one set of stats and that first caller, and `hasMultipleCallers()` says so. Self time is still
  right, since each call charges its own caller.
- **Order:** a report lists the sites under a caller in the order they run in a frame (`Site::runOrder`), not the order
  they were constructed.
- **Threads:** each thread has its own roots, so a site on another thread never nests under a game-thread one. A site
  remembers the thread it first ran on, and a report groups the outermost sites by it.
- **Frames:** `ModBase` times its whole frame with the frame site (`declareFrameSite`, around `onFrameUpdateSafe`). Its
  thread is the game thread, and its call count is the frame count that `callsPerFrame` divides by.
- **Per DLL:** the framework is a static library, so `setEnabled()`, `reset()` and `sites()` cover the calling mod's
  sites only, never another mod's.

## What the framework times

Every mod gets these sites without code of its own. The root of the game thread's tree is the mod's whole frame:

| Site | What it says |
|------|--------------|
| `ModBase::onFrameUpdateSafe` | The mod's whole frame. Its call count is the frame count. |

These show under the frame:

| Site | What it says |
|------|--------------|
| `internal::sampleFrame` | What measuring costs the frame, when it does work |
| `Tool::publishState` | What the devbench tool costs the frame, when it does work |
| `gameThreadTasks` | The tasks handed to the game thread (`game::runOnGameThread`, devbench's actions among them), when there are any |
| `VRControllersManager::update`, `VRControllersSuppressor::update`, `VRControllersHaptic::update` | The framework's controller input work |
| `DebugDraw::onFrameStart` / `onFrameEnd` | Debug draw, only once something has drawn |
| `DebugAdjuster::onFrameUpdate`, `frameEndCallbacks` | The framework's other per-frame work |
| `vruiPanels` | Under `frameEndCallbacks`, once a panel was built: collecting the drawn vrui panels into this frame's layers |
| `imguiCanvases` | Under `frameEndCallbacks`, once a canvas was created: the ImGui canvases' frame ([its parts](#the-parts-of-imguicanvases)) |

These show elsewhere on the CPU:

| Site | Where it shows | What it says |
|------|----------------|--------------|
| `GetControllerState`, `GetControllerStateWithPose` | Under the site that polls | The mod's own controller-state polls. `/frame` is how often the mod reads. |
| `UIManager::onFrameUpdate` | Where the mod calls it | vrui, while a UI is attached |
| `render::drawToSubmittedTexture`, and each draw callback under it by its registered name | A root on the game thread, after the frame | The CPU time of overlay drawing. Absent while nothing draws. |
| `render::sceneDepth::onGraphicsStateCommitted` | A root on the game thread, inside the engine's frame | The scene depth capture's scan of each committed graphics state while an occluded layer draws, dozens a frame |

And these in the `gpu` tree, read back 1-3 frames late:

| Site | What it says |
|------|--------------|
| `render::drawToSubmittedTexture`, and under it `setup` and each draw callback by its registered name | The overlay drawing: the shared setup, then each layer (vrui panels, ImGui canvases, debug draw, activation-sphere icons) |
| `render::sceneDepth::resampleWorldDepth`, and under it `draw` | The scene depth copy under an upscaler, once a frame inside the engine's frame, while an occluded layer draws |

- **Controller polls:** only the mod's own are timed (`SelfControllerReadScope`), through the suppressor's vtable hooks.
  Every mod's hook sees the same polls of everyone else, so timing them would show the whole game's in each mod's table.
- **Overlay drawing** happens in the game's player-space pass and at Submit, and both are recorded. Both run on the game
  thread after the mod's frame. During a load, Submit runs on the loading screen's own thread.
- **Scene depth:** each framework mod that captures runs its own scan. The mods share one copy, so only the mod that
  drew it records it.

### The parts of `imguiCanvases`

While no canvas is visible, only `imguiCanvases` itself shows.

| Site | What it says |
|------|--------------|
| `place` | Placing and packing the canvases |
| `pointer` | The pointer's ray and the keyboard |
| `build`, with each canvas's `content` | The ImGui frame with the mod's content in it |
| `textures` | The font atlas's new glyphs |
| `drawData` | The copy of the draw data |
| `quads` | The quads |

## GPU time

A **GPU site** (`SiteKind::Gpu`) holds the GPU time of work the mod issues itself on the D3D11 immediate context.
Measure it with a `GpuTimer`:

```cpp
static perf::Site gpuSite("MyLayer::draw", nullptr, __FILE__, __LINE__, perf::SiteKind::Gpu);
static perf::Site blurSite("MyLayer::draw", "blur", __FILE__, __LINE__, perf::SiteKind::Gpu);
static perf::GpuTimer gpuTimer(gpuSite, "gpu.myLayerMs");

auto gpuFrame = gpuTimer.begin(context);   // on the thread that issues the work
drawBlur(context);
gpuFrame.mark(blurSite, "gpu.myLayer.blurMs");
// the frame ends with gpuFrame's scope
```

Each whole frame goes into the timer's root site, and each span into its own site under it. A report lists the GPU sites
last, as a tree of their own (`gpu`), since they run on no thread.

- **Overlay layers are timed for you.** The Submit host times the whole draw as `render::drawToSubmittedTexture`, and
  under it the shared `setup` and each draw callback by its registered name. Every layer then has a GPU time next to its
  CPU time.
- **Up to two draws a frame.** The draw in the game's player-space pass and the one at Submit are both recorded there,
  as their CPU time is (`gpu.drawInFrameMs` and `gpu.drawMs` in Tracy).
- **Only while measured:** nothing is issued unless perf is recording or a Tracy viewer is connected.
- **What a span means:** the GPU time between two points in the command stream, with idle time and overlap at its edges.
  A very short span is mostly its edges. A lightly loaded GPU also clocks down, which inflates short times.
- **Only the mod's own work.** What the engine renders because of the mod (a body, a light and its shadow map, a mesh it
  attaches) is part of the frame context's GPU time and can't be timed from here.

**How it measures.** The timer puts a timestamp where the work starts and one after each span, so N spans take N+1
timestamps. They are inside a disjoint query that says whether the GPU clock held. Results are read 1-3 frames late,
without waiting or flushing. Four frames can be in flight, and a frame is not timed while all four are. A frame the GPU
clock was disjoint over is dropped, as are the frames still in flight at a reset.

## Tracy

The tables above add frames up. The Tracy viewer shows which frame was slow, what ran in it, and on which thread. The
`Tracy` build configuration is a Release build with the Tracy profiler client v0.14.1 compiled in, and every site is
then also a Tracy zone. The mod needs no code of its own for it, and the other configurations never compile Tracy in.

1. Build it with the mod's `tracy` build preset (`cmake --build --preset tracy`) or
   `cmake --build build --config Tracy`. The DLL is copied to the mod folder like any other build's, over the Release
   one. A later Release build copies back only when it relinks.
2. Start the game, then the Tracy viewer (`tracy-profiler.exe`) of the same release, v0.14.1.
3. Connect to the mod in the viewer's list of local clients. To record to a file instead, run
   `tracy-capture.exe -a 127.0.0.1 -o <file>.tracy`.

The client only listens on localhost. It costs next to nothing until a viewer connects, since nothing is buffered
before.

### What a capture holds

- **Zones:** every site, named by its label, with the function, file and line.
- **Frames:** one per call of `ModBase::onFrameUpdateSafe`. Skip the first frame of a capture, which spans from the
  plugin loading to the connection.
- **Threads:** the game thread shows as *Main thread*, since Tracy names the thread that started it so, whatever it is
  called later. The overlay drawing is on it too during play, after the mod's frame. During a loading screen it comes
  from the loading screen's own thread.
- **Plots,** whether perf recording is on or not:
  - `frame.intervalMs` every frame.
  - One point per compositor frame for the frame context's numbers: `vr.gpuMs`, `vr.gameGpuMs`, `vr.lateStartMs`,
    `vr.headroomMs`, `vr.reprojectedCpu`, `vr.reprojectedGpu` and `vr.dropped`.
  - Each GPU site timed, 1-3 frames after the frame it times. For the overlay drawing these are `gpu.drawMs`,
    `gpu.draw.setupMs` and `gpu.draw.<callback>Ms`.
- **Messages:** every [devbench event](../devbench/README.md#events), with its topic and payload, even without devbench.
  A viewer connecting arms the devbench tool, so events that come from the mod's state capture (a flag changing) show
  from then on too.

To send more, include [`Tracy.h`](Tracy.h) and call `tracyPlot()` or `tracyMessage()`. Check `isTracyConnected()` to
skip building what only a viewer would see. All three compile to nothing in the other configurations.

### Setup and limits

- **In the mod's `CMakeLists.txt`,** the `Tracy` configuration gets what Release gets. Write `$<CONFIG:Release,Tracy>`
  where a setting is for Release only, and repeat the `/Ob2` to `/Ob3` fix for `CMAKE_CXX_FLAGS_TRACY`, as the mod
  template does. The framework adds the configuration itself, with Release's flags and the Release build of imported
  libraries.
- **Configuring downloads Tracy's source** once, pinned by hash. `-DF4CF_WITH_TRACY=OFF` drops the configuration and the
  download.
- **One client per mod.** The framework is a static library, so each mod built this way runs its own client (port 8086,
  then 8087, ...) and makes its own capture. The viewer lists them by mod name, but a saved capture is named after the
  game's executable whatever the mod.
- **Started by `ModBase`** when the plugin loads (`startTracy`), not from a static initializer inside the loader lock. A
  site that runs before that is not a zone.
- **Left out on purpose:** call stacks (Tracy would call `SymInitialize` on the game, which crash loggers rely on),
  sampling and system tracing (both need the game elevated), and frame images. Tracy's crash handler is out too, so a
  crash still goes to the game's crash logger.

## Notes

- **Safe on any thread.** Recording is lock-free atomics, and reading a site (`read()`) only loads them. A reader on
  another thread never stalls the frame. A sample recorded during a read or a drain can land partly in it.
- **SEH-safe.** A `Scope` keeps the site it replaced by value rather than pointing at the enclosing `Scope`. A fault
  recovery that skips destructors therefore leaves nothing dangling: the next outer `Scope` to close puts the thread
  back in order.
- **Memory.** A site is about 1.4 KB and lives as long as the DLL. Dynamic sites are never freed. Nothing allocates per
  call.

## Files

| File | Contents |
|------|----------|
| [`Perf.h`](Perf.h) / [`Perf.cpp`](Perf.cpp) | The `F4CF_PERF_SCOPE` / `F4CF_PERF_FUNCTION` macros, `Site` (a measured place, its stats and its caller), `Scope` (the RAII timer behind the macros) and `dynamicSite()`. The switch: `setEnabled()`, `reset()`, `windowStart()`, `sites()`. |
| [`Report.h`](Report.h) / [`Report.cpp`](Report.cpp) | `readReport()`: one read of every site, nested by caller and grouped by thread, the game thread first, with the window and the frame count. `formatReport()`: the same as an indented text table. The devbench `perf` action and the `perf` debug dump show them. |
| [`FrameContext.h`](FrameContext.h) / [`FrameContext.cpp`](FrameContext.cpp) | `FrameContext`: the whole frame over the window. Plain std; `CompositorFrame` carries the OpenVR fields it keeps. |
| [`FrameSampler.h`](FrameSampler.h) / [`FrameSampler.cpp`](FrameSampler.cpp) | `internal::sampleFrame()`, which `ModBase` calls every frame to fill the frame context. |
| [`GpuTimer.h`](GpuTimer.h) / [`GpuTimer.cpp`](GpuTimer.cpp) | `GpuTimer`: GPU time of the work a mod issues, split into spans by timestamps, into GPU sites. |
| [`Tracy.h`](Tracy.h) / [`Tracy.cpp`](Tracy.cpp) | The Tracy client's side of perf: `startTracy()`, `isTracyConnected()`, `tracyFrameMark()`, `tracyThreadName()`, `tracyMessage()`, `tracyPlot()`, and `TRACY_BUILT` for `if constexpr`. Inline no-ops outside the `Tracy` configuration. |
| [`Histogram.h`](Histogram.h) | `Histogram`: the lock-free duration histogram behind every site. Log-linear buckets over nanoseconds, percentiles within ~3%, exact count/sum/min/max, and `Snapshot`s that merge by addition. Plain std, so it can be unit tested. |

**The frame sampler** records the interval every frame. Every half second it reads the compositor's frames since the
last read: GPU time, late starts, reprojected and dropped frames. It makes one `IVRCompositor::GetFrameTiming` call for
each, never `GetFrameTimings`, which overran its array. While a Tracy viewer is connected it reads every frame and plots
them. The compositor's part is VR's ([`CompositorSampler.cpp`](../../vr/perf/CompositorSampler.cpp)), the one place perf
calls OpenVR, on the game thread. Flat has none.
