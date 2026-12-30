# `vr/debug/` — In-World Debug Draw Overlay

Namespace: `f4cf::debug`

Draws debug shapes in the VR world, to see your colliders, zones, rays and values in the headset. It has boxes, spheres,
lines, arrows, axes, cones, capsules, grids, polylines and meshes, HUD text, world labels, and a "name: value" watch
table.

Shapes are drawn on top of everything, the mod's UI and walls included. The drawing goes through a
[`core/render/`](../../core/render/README.md) layer at `DRAW_ORDER_DEBUG`, **not** occluded.
Design: [`docs/tech/debug-draw-overlay.md`](../../../docs/tech/debug-draw-overlay.md).

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Usage

```cpp
#include "vr/debug/DebugDraw.h"
using f4cf::debug::dd;
namespace colors = f4cf::debug::colors;

void MyMod::onFrameUpdate()
{
    // call every frame you want it shown: stop calling and it's gone
    dd().nodeAxes(game::getVRPlayerNodes()->primaryWandNode);                   // RGB orientation tripod
    dd().sphere(zoneCenter, zoneRadius, /*distanceScaled*/ false, colors::Cyan); // its true radius
    dd().sphere(markerPos, 12.0f, /*distanceScaled*/ true, colors::Red);         // the same size on screen
    dd().cone(lightPos, beamDir, range, fovDegrees, colors::Yellow);
    dd().line(from, to, colors::Green);

    if (justHit) {
        dd().point(hitPos, 4.0f, /*distanceScaled*/ true, colors::Red, 2.0f); // stays 2 seconds
    }

    dd().watch("grip angle", angleDeg);      // any std::format-able value
    dd().watch("grip", "lost", colors::Red); // a color tints the value
    dd().label("event", eventPos, colors::White);
    // dd().watchAnchorNode(game::getOffhandWandNode()); // the table on the offhand, as a wrist display
}
```

- **Immediate mode:** the list clears every frame, so call each draw again while you want it shown. There are no handles
  and no `remove()`.
- **`sec > 0` keeps** a shape that long, for a one-shot event such as where a hit landed.
- **Game thread only,** from `onFrameUpdate`. The framework drives the frame.
- **Game-world coordinates:** convert physics positions first with `DebugDraw::havokToGame(p)`.
- **`distanceScaled`** (`point`, `sphere`, `box`): `false` is the true world size, `true` a size that stays the same on
  screen at any range. A `capsule` or `cone` has no single anchor, so it is always its true size.
- **Budget:** lines past 64k vertices a frame are dropped, per layer, with a rate-limited log.
- **Zero cost until used:** until the first draw of the session there is no hook, and one atomic read a frame.

### Drawing under the panels

Draws go on top by default, at Submit, over the game's menus and the panels. For a world view that a panel works with,
use `layerScope(Layer::UnderPanels)` (RAII). Draws made while it lives, and their `sec > 0` re-emits, go to a layer
under the panels (`DRAW_ORDER_DEBUG_UNDER_PANELS`), drawn in the game's player-space pass. They are still over the world
and through walls, but under the panels and the game's menus. The watch table is always on top.

### The watch table and labels

- **Where:** a short way in front of the HMD, a little below the look axis. `watchAnchorNode(node)` or
  `watchAnchor(pos)` moves it, for that frame.
- **Why not a corner:** the lens crops the screen's corners, so `text()` in one is rarely seen. The table is
  world-anchored instead.
- **Layout:** a dim name column, right-aligned against the values. Rows are grouped under an underlined header per
  [channel](#channels), untagged rows first. A value that changes width never shifts the table.
- **`label()`** is a world billboard at its point. It tilts with the world, so it doesn't seem to turn with the head,
  and keeps about the same apparent size at any distance. Its `sec > 0` keeps it that long from one call, as a shape's
  does.
- **Cost of labels:** each is laid out again every frame, about 20 microseconds of the overlay's time at Submit in VR.
  So 200 at once take some 4.5 ms of a 90 Hz frame's 11.

## Channels

Tag draws so systems can be toggled apart:

```cpp
{
    const auto scope = dd().channelScope("npc-detection"); // RAII; restores the previous tag
    dd().cone(...);
}
dd().setChannelEnabled("npc-detection", false);            // runtime switch
```

- **In the table,** each channel drawn this frame gets a header with its rows under it, so row names need no prefix. A
  channel with only shapes gets a bare header.
- **A muted channel** shows as a grey `physics (off)`, so you see what draws and what a config switch mutes.
- **`SCENE-DEPTH`** is the framework's scene-depth readout, off unless asked for
  ([`bSceneDepthDiagnostics`](../../../docs/debug-config.md#scene-depth-occlusion)).

## `[Debug]` config keys

Every mod has them, reloaded live. A missing key takes the default here, which is the code's.

| Key | Default | What it is |
| --- | ------- | ---------- |
| `bDebugDrawEnabled` | `true` | The master switch. `setEnabled()` and the toggle binding win until it changes. |
| `aDebugDrawDisabledChannels` | `[]` | Channels whose draws are skipped, as `["physics"]`. |
| `kDebugDrawToggleBinding` | none | A [binding](../../../docs/input-binding.md#the-binding) that flips the overlay in the headset. |
| `sDebugDrawHudPlacement` | `center` | The watch table: `center`, `center-left`, `center-right`, `center-top`, `center-top-left` or `center-top-right`. |

## Files

`DebugDraw.h/.cpp` has the API and the game-thread producer: primitives into lines, the watch table, channels, timed
shapes, and the publish of a `render::PrimitiveDraw`. The drawing itself is
[`core/render/`](../../core/render/README.md)'s, and so is its one address, the VR camera globals
([addresses](../../core/render/README.md#addresses)).
