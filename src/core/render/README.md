# `core/render/` — Overlay rendering (primitives, text, images)

Namespace: `f4cf::render`

Draws lines, filled triangles, textured quads and text **over** the game's view, without adding anything to the scene
graph. In VR the shapes are in world space and go through the engine's own per-eye camera, so they land where the game
drew the world.

Mods rarely call it directly. It is the engine under [`vr/vrui/`](../../vr/vrui/README.md)'s panels,
[`core/imgui/`](../imgui/README.md)'s canvases, [`vr/debug/`](../../vr/debug/README.md)'s overlay and the
activation-sphere icons. Read this page to write a layer of your own, or to find out why something drew where it did.

| I want to | Section |
| --- | --- |
| Draw lines, fills, images or text | [Drawing a frame](#drawing-a-frame), [Text](#text), [Images](#images) |
| Choose what is on top | [Layers and draw order](#layers-and-draw-order), [Under the game's menus](#under-the-games-menus) |
| Hide a layer behind walls | [Occlusion by the world](#occlusion-by-the-world) |
| Write a draw callback | [The render-thread contract](#the-render-thread-contract) |
| Know what differs on flat | [On flat](#on-flat) |
| Find a file | [Files](#files) |

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Drawing a frame

In VR, fill a `PrimitiveDraw` on the **game thread** and publish it to your layer, a `PrimitiveDrawRenderer`. Keep the
layer as a static: draw callbacks are never unregistered, so it has to live as long as the process.

```cpp
#include "vr/render/PrimitiveDrawRenderer.h"

render::PrimitiveDrawRenderer& myLayer()
{
    static render::PrimitiveDrawRenderer instance("MyMod", render::DRAW_ORDER_DEFAULT, /*occluded*/ false);
    return instance;
}

void MyMod::onFrameUpdate()
{
    render::PrimitiveDraw frame;
    frame.addLine(from, to, render::colors::Cyan);
    frame.addQuad(a, b, c, d, render::Color::rgba(15, 15, 15, 166));
    frame.addBillboardText("142", hitPos, render::colors::Yellow);
    frame.viewerPosition = headPosition; // billboards turn toward this

    myLayer().ensureInstalled();         // idempotent; retries until D3D and OpenVR are up
    myLayer().publish(std::move(frame)); // an empty frame goes dormant
}
```

- **Paint order:** a layer has no depth test within itself. It paints **lines, then fills, then images, then text**,
  and the last one wins. So a panel's background goes under its image, and the image under its labels. Other content
  of one layer isn't meant to overlap.
- **Draw calls:** color is per vertex, so consecutive content of one texture is one draw, whatever its colors. Each
  texture costs a draw.
- **Gradients:** a fill takes a color per corner, so a fade is one shape:
  `frame.addQuad(a, b, c, d, color, color, clear, clear)`.
- **Budgets per frame:** `MAX_LINE_VERTICES` (64k), `TEXT_VERTEX_CAPACITY` (128k), `MAX_FILL_TRIANGLES` (8k) and
  `MAX_IMAGE_QUADS` (4k). The `add*` helpers return `false` when a budget is full, so a runaway producer drops shapes
  instead of growing the buffers. The lists are public, for a producer with rules of its own.

## Text

The font is Roboto Medium, or the mod's own `Data\Interface\<ModName>\<ModName>.ttf` (`CUSTOM_TEXT_FONT_PATH`). It is
drawn from a distance-field atlas, so it is sharp at any size, distance or angle.

**Sizes are a capital letter's height.** `measureText(text, textHeight)` gives a width in the same unit, and
`textDescent` the room needed below the baseline.

| `TextPlacement` | Where | What `size` means |
| --------------- | ----- | ----------------- |
| `Screen` | 2D on the headset view, in both eye halves | capital height in steps of `TEXT_PIXELS_PER_SIZE` (7 px) |
| `WorldAnchored` | 2D, at a world point's projected spot, screen-upright | the same steps |
| `Billboard` | a world quad at the anchor, facing the viewer | an apparent scale, sized by distance |
| `Oriented` | a world quad in a plane the caller gives (`right`, `up`) | a capital's world height |

`TextAlign` places a row about its anchor. `TextDecoration::Underline` spans the run's ink, in its color and draw.

> **Screen text is cropped in VR:** the lens eats the corners, so a corner HUD isn't visible in the headset. Anchor
> what has to be read in the world, as the debug watch table does.

- **Any character the font has** can be drawn, in any script. One it lacks draws as `?`, except for CJK (below).
- **A new glyph can be a frame or two late.** Until it is drawn, it is skipped. Text that was measured on the game
  thread beforehand, as the VR UI's is, is usually ready.
- **Replacing the font file takes a restart:** it is mapped once, the first time text needs it.
- **The ImGui canvases use the same font,** plus its bold and italic faces (`<ModName>-Bold.ttf`,
  `<ModName>-Italic.ttf`).

### Chinese, Japanese and Korean

A CJK character the font lacks comes from Windows' own fonts: Yu Gothic, Microsoft YaHei, Microsoft JhengHei or Malgun
Gothic. The first that has it is used. The language of the mod's texts sets the order, so its own Han shapes win
(`CjkFonts.h`).

- **Loading:** the fonts are mapped from Windows' Fonts folder, on its thread pool. That happens the first time such a
  character is measured, or as the main font loads when the language is CJK. Text with no CJK loads none of them.
- **Until they are loaded** the character is a blank one em wide. If you keep a layout across frames, redo it when
  `textFontVersion()` changes, as `vrui::UITextPanel` does.
- **Look:** scaled to the main font's em, with no kerning.

### How glyphs are made

- **Metrics** are read the first time a character is measured or laid out. A worker thread then draws its distance
  field, and the render thread uploads it before a frame.
- **The atlas** is 2048x2048 and kept on the GPU alone. It holds about 1100 Latin or 850 CJK glyphs. A full one starts
  over with the glyphs drawn from then on.
- **Nothing is built ahead.** The font loads in a few milliseconds when text is first measured or laid out, and its
  worker thread and atlas are made then. A mod that draws no overlay text has neither. The render pipeline is built on
  the first frame that draws, in under a millisecond.
- **A large font costs little:** only the pages of the file that its glyphs touch are read.

## Images

`render::Texture` loads through the engine, so a path resolves like a NIF's texture path (loose files, BA2s,
overrides), in any DDS format the game uses:

```cpp
auto icon = render::Texture::load("Data\\Textures\\MyMod\\icon.dds"); // game thread
frame.addImage(icon->view(), icon->isSRGB(), topLeft, topRight, bottomRight, bottomLeft, tint);
```

- **Partial paths:** the path is tried as given, then under `Data\`, `Data\Textures\` and
  `Data\Textures\<ModName>\`. Only loose files are probed, so a texture in a BA2 needs its full path.
- **`view()` is game thread only.** Call it each frame, as the engine may swap the view while streaming mips. The
  `TextureView` a frame carries keeps the GPU texture alive across threads.
- **Shared per path:** `load()` returns the same `Texture` while anyone holds it, so a path is one loader call. The
  texture goes with its last holder.
- **`error()`** says why a texture has no view, for a mod to show its player.
- **Missing files:** the engine returns a 1x1 placeholder. The framework takes that as missing, logs it once and draws
  nothing.
- **Bad headers** are skipped with a log: zero or huge sizes, truncated files, block-compressed sizes that aren't a
  multiple of 4. The check reads at most 148 bytes before loading. Archive textures aren't checked.
- **sRGB is the engine cache's:** whoever loaded a path first settles it, and `isSRGB()` says what came back. The
  overlay's target isn't sRGB, so the renderer encodes such an image back. A color byte in is that byte out.

### From pixels

For an image the mod makes itself, give the pixels:

```cpp
// rows from the top, 4 bytes a pixel: red, green, blue, alpha
auto picture = render::Texture::fromPixels("MyMod picture", width, height, rgba);
```

- **Copied, and drawn as given:** alpha isn't premultiplied. The name is for the log.
- **Any thread:** `fromPixels` may run before the renderer is up. The first `view()` makes the texture on the GPU.
- **Not shared:** it has one mip and lives as long as its holders. Dropping it while it is shown is safe.
- **Too few pixels for the size** is logged, and the image draws nothing.

## Layers and draw order

Each `PrimitiveDrawRenderer` is a layer with its own callback. Layers aren't depth tested against each other, so each
one **declares** its order. A lower number draws first, underneath.

| Constant | Value | For |
| -------- | ----- | --- |
| `DRAW_ORDER_HINTS` | 50 | world hints (activation-sphere icons), under the panels |
| `DRAW_ORDER_DEBUG_UNDER_PANELS` | 60 | the debug draw's layer under the panels (`debug::Layer::UnderPanels`) |
| `DRAW_ORDER_PANELS` | 100 | `vrui::UIPanel` and the ImGui canvases |
| `DRAW_ORDER_POINTERS` | 150 | the ImGui pointer's ray and mark, over the panels |
| `DRAW_ORDER_DEFAULT` | 500 | no opinion |
| `DRAW_ORDER_DEBUG` | 900 | on top of everything, the game's menus too |

Registration order isn't used because registration is lazy: it would depend on what the player triggered first.

## Under the game's menus

In VR, layers below `DRAW_ORDER_DEBUG` are drawn under the game's menus. A layer at `DRAW_ORDER_DEBUG`
goes over them.

FO4VR draws its menus as quads in the world: the pause menu, message boxes, dialogue, notifications, lockpicking, the
workshop, other mods' menus. The game's player-space pass draws them after the world, with the Pip-Boy and the wands.
It tests the world's depth and writes none.

- **Below `DRAW_ORDER_DEBUG`,** a layer draws inside that pass, before the menus. The Pip-Boy and the wand models are
  drawn after the layers too, so they are also on top.
- **At `DRAW_ORDER_DEBUG`,** it draws at `IVRCompositor::Submit`, over the finished frame. A layer drawn there covers
  every menu.
- **A loading screen** doesn't run the pass, so the layers drawn in it are missing. The game draws that screen from its
  own thread and submits it with no world.
- **Several framework mods** each draw in the pass, from their own copy of the framework hooking the same call. The mod
  installed last draws first, so where two mods' layers overlap, the first installed is on top.

**When everything draws at Submit.** Every layer then goes over the menus:

- The call isn't the expected one (another build), or the trampoline has no room. The log says why.
- `sOverlayDrawPass = "submit"` in `[Debug]` asks for it, live
  ([debug settings](../../../docs/debug-config.md#soverlaydrawpass)).
- For one frame: the pass draws into a target that isn't the eye texture's size. That is logged once.

**The hook** is on the call that draws the pass's first scene (`Main::DrawWorld_And_UI` → `0x14284e370`, called at
`0x14284e68c`). The layers draw once a frame into the pass's target, with the depth captured this frame. A call another
plugin hooked first is chained onto, and the log names that plugin.

## Occlusion by the world

In VR, a layer made with `occluded = true` is hidden behind scene geometry. With `false` it always draws on top, as
diagnostics want. When no depth could be captured, an occluded layer draws on top too.

In a draw callback of your own:

- **Compare with `DrawFrame::sceneDepthComparison`,** never a guess. The opposite sense hides exactly what should show.
- **Never write the depth.** The buffer is the engine's, so it is **read-only**.
- **Say so if you don't read it,** with `setDrawCallbackActive`'s `readsSceneDepth`. An active callback counts as
  reading it otherwise.

The `[Debug]` switches are in [debug settings](../../../docs/debug-config.md#scene-depth-occlusion), and the design and
measurements in [`docs/tech/scene-depth-occlusion.md`](../../../docs/tech/scene-depth-occlusion.md).

### How the depth is captured

By Submit the engine has unbound its depth buffer, so the framework takes it earlier, where it is bound. It hooks a
call site in the engine's graphics-state commit, runs after the commit and reads what is bound. It needs no struct
offsets.

- **Size:** only a depth buffer the size of the submitted texture is kept, as D3D requires.
- **Upscalers:** DLSS or FSR draws the world into a smaller viewport of a full-size buffer, upscales only the color, and
  clears the depth before Submit. The capture counts the viewports the passes use. When the chosen one doesn't cover the
  buffer, the depth is copied during the frame and resampled
  ([`SceneDepthResample.h`](../../vr/render/SceneDepthResample.h)).
- **Only while read:** under an upscaler the copy costs a full-screen draw and an eye-sized buffer (80 MB at 6144x3264).
  It runs only while an active layer is occluded. Activation icons, pointers or debug lines alone capture nothing.

**One copy for every framework mod.** The copy lives in a struct that the process's mods find by name
([`SceneDepthShared.h`](../../vr/render/SceneDepthShared.h)).

- The first mod to reach the copy pass makes the copy, and the rest use it. Each mod's capture, viewport choice and
  `[Debug]` keys stay its own.
- The outermost Submit hook ends the frame. A copy unwritten for 8 frames is freed.
- A mod built before the struct existed copies for itself.
- The struct is a frozen ABI (`SharedSceneDepthV1`): fields are only appended.

## The render-thread contract

A draw callback runs in the middle of the game's rendering, and not always on the game thread. In VR:

| Host | When it draws | Thread |
| --- | --- | --- |
| The player-space pass | during play, after the mods' frame updates; not under a loading screen | the game thread |
| The Submit hook: debug layers, or all where the pass isn't hooked | during play, after the mods' frame updates | the game thread |
| The Submit hook | while a loading screen is up | the thread that draws the loading screen |

- **Never touch game state:** nodes, forms, config. Take a snapshot on the game thread and hand it over. On another
  thread, reading `node->world` would race the skeleton update.
- **Never call OpenVR.** Two overlays that query it every frame double-drive vrclient. The engine's matrices are in
  `DrawFrame::camera`.
- **Restore what you bind** beyond `ScopedPipelineState`, which the host saves and restores around all the callbacks.
  You draw in the middle of the game's pipeline, and of other mods' on the same hook. A state left changed shows up as
  *their* bug.

`PrimitiveDrawRenderer` hands its frames from the game thread to the render thread, so a layer is correct on both. The
hook logs each thread it is called on once.

## Timing and capture tools

- **CPU time:** the host times its draw as `render::drawToSubmittedTexture`, with each callback under it by name.
- **GPU time:** the same names are in the perf report's `gpu` tree, with the shared `setup`
  ([perf](../perf/README.md#gpu-time)). GPU queries run only while perf records or Tracy is connected.
- **RenderDoc or PIX:** the draw is an event named `<mod> overlays`, with one per callback. The events are made only
  while a capture tool is attached.

## Zero cost until used, never removed

- **Nothing is installed until a layer has something to draw.** `ensureInstalled()` then creates the shaders, builds the
  pipeline and patches the compositor vtable. A missing dependency logs once and is retried next frame.
- **With no callback active,** the hook is one atomic read and a tail call to `Submit`.
- **The patch is never removed,** and the original `Submit` is always chained.
- **Keep calling `ensureInstalled()` while a layer is active:** it also checks that the hook wasn't orphaned.
- **Two mods may install on the same frame,** so a process-wide named mutex serializes the slot swap. Losing that race
  would orphan the first writer for good.

This is VR's host. Flat Fallout 4 has no compositor: see [on flat](#on-flat).

**Shaders are compiled at build time.** The Windows SDK's `fxc` compiles each `shaders/*.hlsl` into bytecode, the same
on every machine, which is embedded in the library ([`cmake/shaders.cmake`](../../../cmake/shaders.cmake)). The game
compiles no HLSL: only the driver's own step runs as a shader is created. A shader includes a framework header by its
path under `src/`, as the pixel shader does with the distance-field encoding in `core/render/SdfEncoding.h`. A new
shader needs an `f4cf_compile_shader` call in `CMakeLists.txt`.

## On flat

Flat's host (`FlatDrawHost.cpp`) draws every callback, the debug ones too, in the game's screen-space UI pass, into the
target the pass has bound. Nothing hooks the swapchain. So an upscaler, frame generation, ENB or ReShade treats the
overlays as the game's own menus, and screenshots have them.

- **Under the cursor:** while the game's cursor shows, the overlays are over every menu and the cursor is over them.
- **Loading screens:** the pass doesn't run, so nothing draws.

**The hidden menu.** `ensureInstalled()` registers a menu of the framework's own, `F4CF_<mod name>`, and opens it:

- It stays open at the HUD's depth. Loading a save closes every menu, so it reopens.
- It loads the game's `CursorMenu.swf` and never shows it. When the pass asks the menu whether it renders, it draws the
  callbacks and answers no.
- While the cursor shows, `CursorMenu`'s own answer draws the callbacks instead, swapped in its vtable. Each framework
  mod chains its swap onto the last.
- It takes no input event. The game's `IMenu` takes every button event that isn't stopped, and a menu like the main menu
  stops taking input while another menu is above it. That is why this one sits low.

## Addresses

The addresses are in FO4-CommonLib:

- **The VR render camera globals** (`0x6235AC8` on 1.2.72), read through `RE::VRRenderCamera`: the one address of the
  overlay itself. If overlay geometry reads as garbage after a runtime change, suspect it first.
- **The scene-depth capture's two,** `RE::VRHookSites::SceneDepthCommitGraphicsState`, used by
  [`SceneDepthCapture.cpp`](../../vr/render/SceneDepthCapture.cpp). The capture checks for the instructions expected
  there, so a bad address disables occlusion and misplaces nothing.

The scene-depth technique was studied from PrismaUI's FO4VR port, whose license permits study but not redistribution.
This is an independent implementation, and the addresses are facts about `Fallout4VR.exe` 1.2.72, verified against it.

## Files

| File | What it is |
| ---- | ---------- |
| [`Color.h`](Color.h) | `Color`: 0..1 floats, from 0..255 bytes with `rgba`, back with `bytes`, and `colors::`. Plain std, so the config parsers use it. |
| [`PrimitiveDraw.h`](PrimitiveDraw.h) | The frame a producer fills: `lines`, `triangles`, `images`, `texts`, the `add*` helpers, the budgets, the text enums. |
| [`PrimitiveDrawRenderer.h`](../../vr/render/PrimitiveDrawRenderer.h) | VR only. One **layer**: takes frames on the game thread and replays them on the render thread, in its draw order. |
| [`DrawHost.h`](DrawHost.h) | The draw-callback API, on both runtimes: `DrawFrame`, the draw order, registering a callback and turning it on. |
| `DrawCallbacks.h` | Internal: the callback table both hosts draw, in draw order. A callback that throws is dropped. |
| [`SubmitHook.h`](../../vr/render/SubmitHook.h) | VR only. The host: the Submit hook and the player-space pass hook, the eye texture's RTV, the camera constants, the pipeline save and restore. |
| [`RenderUtils.h`](RenderUtils.h) | The game's D3D11 device and context, and `ScopedPipelineState`. |
| [`StereoCamera.h`](../../vr/render/StereoCamera.h) | VR only. The per-eye `StereoCameraConstants` a draw callback is handed. |
| [`ScreenSize.h`](../../flat/render/ScreenSize.h) | Flat only. `screenSize()`, the size of the screen the UI pass draws. |
| [`TextFont.h`](TextFont.h) | The font's atlas and text measuring (`measureText`, `fitText`, `textDescent`, `measureTextRun`). |
| [`Texture.h`](Texture.h) | Images through the engine's own loader, shared per path (loose and BA2), and images from pixels. |
| [`SceneDepthCapture.h`](../../vr/render/SceneDepthCapture.h) | Takes the engine's scene depth for the frame, read-only, for occlusion. |
| [`SceneDepthResample.h`](../../vr/render/SceneDepthResample.h) | The copy made under an upscaler (DLSS, FSR). |
| [`SceneDepthShared.h`](../../vr/render/SceneDepthShared.h) | The one copy every framework mod in the process shares, and its frame count. |
| [`SceneDepthDiagnostics.h`](../../vr/render/SceneDepthDiagnostics.h) | `sSceneDepthStrategy`, `bSceneDepthDiagnostics`, the watch rows, the A/B that chose the policy. |
| [`fonts/`](fonts/) | Roboto 2.137: Medium (the default), and for the ImGui canvases Black (as their bold, since Bold is too close to Medium) and Medium Italic. |
