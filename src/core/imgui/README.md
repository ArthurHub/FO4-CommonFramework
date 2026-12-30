# `core/imgui/` — Dear ImGui panels for VR and flat Fallout 4

Use `f4cf::imgui` to show [Dear ImGui](https://github.com/ocornut/imgui) content in the game. A **canvas** is one ImGui
window: a quad in the world in VR, a rectangle of the screen on flat. Choose the surface according to who controls
placement and input.

| Goal | Start with |
| --- | --- |
| Share a movable, resizable panel between games | [`PanelSurface`](#a-mods-panel) |
| Embed a canvas in a VR fingertip UI | [`UIImGuiPanel`](#a-panel-in-a-vrui-layout) |
| Position a canvas in VR yourself | [A canvas placed by hand](#a-canvas-placed-by-hand) |
| Draw a flat HUD or a mouse-driven window | [Screen canvas](#a-canvas-on-the-flat-screen), [input](#input-on-flat) and [window](#a-window-on-flat) |

| Then | See |
| --- | --- |
| Fill it with buttons, sliders and lists | [Themed controls](controls/README.md) |
| Work it with a wand | [Interactive canvases](#interactive-canvases) and [how the pointer looks](#how-the-pointer-looks) |
| Take typed text | [Text fields and the keyboard](#text-fields-and-the-keyboard) |
| Change its look | [Theme](#theme), [font](#font), [sizes and legibility](#sizes-pixels-and-legibility) |
| Show a picture | [Images](#images) |
| Make a VR panel large, curved, movable or resizable | [Dedicated](#a-dedicated-panel), [curved](#a-curved-panel), [moved](#a-panel-the-player-moves), [resized](#a-panel-the-player-resizes) |
| Work on the subsystem or leave it out | [How it is drawn](#how-it-is-drawn), [files](#files), [building without it](#building-without-it) |

The [renderer](../render/README.md) handles draw order and the exchange of data between the game and render threads.

## A mod's panel

`imgui::PanelSurface` ([`PanelSurface.h`](PanelSurface.h)) is a mod's one ImGui panel in the game, with what stands in
for it while it is minimized. The mod decides when the panel opens, closes and is minimized. The surface does the game's
side of it, on the game thread.

| | VR | Flat |
| --- | --- | --- |
| The panel | A [dedicated panel](#a-dedicated-panel), put in front of the player and left in the world. The move binding moves it. | A window the mouse moves and resizes, at a scale of the screen's height |
| Minimized | Restore and Exit under a title, on the offhand wrist | A badge at the screen's top right |
| Back | The mod's `backBinding` | Esc or the gamepad's B |

```cpp
// in loadConfigInternal, which only reads values: the mod's defaults, the [Panel] keys over them
_panel = imgui::readPanelSettings(config, PANEL_DEFAULTS);
_panel.backBinding = getInputBindingValue(config, "Main", "kBackBinding", BACK_BINDING);

_surface.open({ .draw = [this] { _content.draw(); },
                  .wristTitle = "MY MOD",
                  .restorePressed = [this] { _restoreRequested = true; },
                  .exitPressed = [this] { _closeRequested = true; },
                  .drawBadge = [] { ImGui::TextUnformatted("MY MOD"); },
                  .windowChanged = [](const imgui::FlatPanelShares& shares) { imgui::savePanelWindow(g_config, shares); } },
    g_config.panel);
_surface.setPanelShown(false);       // minimized: the wrist buttons or the badge in its place
_surface.setMinimizedShown(true);
if (_surface.backPressed()) { stepBack(); }   // in the frame update
_surface.applyLook(g_config.panel);  // after the config changed, on the game thread
_surface.close();
```

- **Presses come mid-frame.** A wrist button's press comes while the UI manager goes over its elements, and the
  content's while its frame is built. Record the request, and act on it in the mod's frame update.
- **The look** is the [theme](#theme) that is set, so set the mod's theme first. In VR, `applyLook` gives the panel its
  edge, size, scale, place, curve and move binding, and gives the keyboard Back as its close binding. On flat it gives
  the window and the badge the theme's look.
- **Recenter:** the mod checks the recenter binding as it sees fit. `recenter()` puts the panel in front of the player.
- **Moving the player's view (VR):** a mod that does so takes the panel along with `carry(move)`. `move` is the
  transform of the world that the move was.
- **Element names** start with the mod's name (`<Mod>_Panel`, `<Mod>_RestoreButton`, ...). The wrist icons are the
  template's `f4cf\vrui\restore.DDS` and `exit.DDS`.

### The panel's config keys

`readPanelSettings` reads these keys of `[Panel]`. Each replaces the mod's default and is kept in its range. List in the
mod's TOML only those the player may tune.

| Keys | Game | What they set |
| --- | --- | --- |
| `fPanelWidth`, `fPanelHeight` | VR | The layout in vrui units, from `minWidth` by `minHeight` to `maxWidth` by `maxHeight` |
| `fScale`, `fDistance`, `fHeight`, `fTilt`, `fCurve` | VR | How large the panel is, where it stands and how it curves |
| `kMoveBinding`, `fMoveSmoothing` | VR | How the player moves it |
| `fRecenterDistance`, `kRecenterBinding` | VR | How far the player may walk away, and the recenter binding |
| `fScreenWidth`, `fScreenHeight`, `fScreenX`, `fScreenY` | Flat | The window's size and center, as shares of the screen |
| `fTextSize` | Flat | The text size |

Back is the mod's own key, which it gives in `backBinding`.

### Walking away from the panel

In VR, past `fRecenterDistance` the panel does what the mod's `PanelSettings::walkAway` says. It does so once, until the
player is near it again.

- `Recenter` (the default) puts the panel in front of the player.
- `Minimize` calls `minimizePressed`, and `Close` calls `exitPressed`. Both come mid-frame, as a press does. The mod
  minimizes or closes as it does for its own buttons. `setPanelShown(true)` puts the panel in front of the player again.

### Resizing the panel

- **VR:** give `panelResized`, and the trigger on the panel's bottom right corner
  [resizes it](#a-panel-the-player-resizes), from `minWidth` by `minHeight` to `maxWidth` by `maxHeight`. The surface
  keeps the new size. The mod writes it to `fPanelWidth` and `fPanelHeight`.
- **Flat:** the surface keeps the window as a drag left it and gives it to `windowChanged`, which writes it with
  `savePanelWindow`. The least window is `minWidth` by `minHeight`.
- **Text size on flat:** a text size of 1 draws the layout 1:1 on a 1080-pixel-high screen
  (`FLAT_TEXT_REFERENCE_SCREEN_HEIGHT`), and larger on a higher one. The panel's layout in VR doesn't change it.
- **While a row waits for a key,** return true from `keyAwaited`. No drag or resize starts then, and on flat the
  gamepad's B is a key and not Back.

### Another menu over the panel

On flat, the panel steps aside for another menu that takes its input: one that shows the cursor, is modal or pauses the
game. The surface calls `minimizePressed` as that menu takes the input, and `restorePressed` once it closes.

- **Give all three:** this works only for a mod that gives `minimizePressed`, `restorePressed` and `drawBadge`. The
  badge's placement is what watches the menu while the panel is hidden.
- **Which menus:** any such menu, at any depth. Examples are a message box, the console, DearModdingUI's menu, and the
  stub menu of Fusion, whose overlay draws over every menu. The pause menu and the main menu don't count, as a panel
  opens over them.
- **While the menu is open,** `setPanelShown(true)` keeps the panel hidden and calls `minimizePressed` again.
- **Another framework mod's panel is the exception.** There `setPanelShown(true)` works: the panel shown last takes the
  input, and the other minimizes. Their input menus are at the same depth and their draw order is fixed. If both stayed
  shown, the panel with the input could be under the other.
- The log names the menu.

## A panel in a vrui layout

`UIImGuiPanel` is a canvas that takes a slot in a [vrui](../../vr/vrui/README.md) layout, beside buttons.

```cpp
#include "vr/imgui/UIImGuiPanel.h"

auto readout = std::make_shared<imgui::UIImGuiPanel>("BeamReadout", 8.0f); // 8 vrui units wide
readout->setStyle(vrui::F4CF_PANEL_STYLE);
readout->setContent([this] {
    ImGui::Text("FOV: %.1f", beamFov());
    ImGui::ProgressBar(beamFade());
});
row->addElement(readout);
```

- **Sizing:** the constructors and `setMaxWidth` of a `vrui::UITextPanel`
  ([panel sizing](../../vr/vrui/README.md#panel-sizing)). Content is measured by drawing it, so its size reaches the
  layout one frame late.
- **Not pressed by a finger:** its content is pixels. The player works it with a wand's ray
  ([Interactive canvases](#interactive-canvases)). Buttons to touch go beside it, in vrui.
- **Resolution:** 48 pixels per unit (`CANVAS_PIXELS_PER_UNIT`) of the element's own size. The content is laid out at
  scale 1 and the quad is stretched with the layout, so in a container scaled 1.6 it is 1.6x softer. `setSupersample`
  buys that back, for memory.
- **Not a `vrui::UIPanel`:** it takes the same style and sizing, but ImGui draws its chrome.
- **Hidden by the depth test** (`setOccluded`), not by the scene's draw order.

It lives here, not in `vr/vrui/`, so vrui doesn't depend on ImGui and it goes away with `F4CF_WITH_IMGUI_UI`. A mod that
creates no panel doesn't link it.

## A canvas placed by hand

For a quad that isn't a vrui element: on a node, a billboard, any transform.

```cpp
#include "core/imgui/ImGuiCanvas.h"

_canvas = std::make_unique<imgui::Canvas>("BeamTuning", 512, 320); // pixels in the shared atlas
_canvas->setContent([this] { ImGui::SliderFloat("FOV", &_fov, 10.0f, 120.0f); });
_canvas->setPlacement([this](imgui::CanvasPlacement& out) {
    out.transform = _node->world; // +X right, +Z up, faces along +Y
    out.worldWidth = 16.0f;
    out.worldHeight = 10.0f;
    return isOpen();              // false skips it this frame
});
```

- **Both callbacks run on the game thread.** The placement may read nodes and game state (never read `node->world`
  render side).
- **Content calls widgets only.** It runs inside the framework's `Begin`/`End` for the canvas: no `Begin`/`End` of its
  own, no D3D.
- **Lifetime:** construct it and the framework pumps it. Destroy it and it's gone. A hidden canvas (`setVisible(false)`)
  costs nothing, and its content doesn't run.
- **`setPixelSize`** is cheap at any time, as the atlas is repacked every frame. A canvas that grows can keep its pixel
  density.
- **Padding and border** are the canvas's. A combo, popup or child window the content opens has ImGui's own.

## A canvas on the flat screen

On flat Fallout 4 a canvas is a rectangle of the screen. It is drawn in the game's UI pass
([render on flat](../render/README.md#on-flat)): over the HUD and the game's menus, under the cursor.

```cpp
_canvas = std::make_unique<imgui::Canvas>("BeamTuning", 600, 400); // also its size on the screen
_canvas->setContent([this] { ImGui::SliderFloat("FOV", &_fov, 10.0f, 120.0f); });
_canvas->setPlacement([this](imgui::CanvasPlacement& out) {
    const auto screen = render::screenSize();
    out.screenX = (static_cast<float>(screen.width) - 600.0f) * 0.5f; // its top-left corner, in screen pixels
    out.screenY = (static_cast<float>(screen.height) - 400.0f) * 0.5f;
    return isOpen();
});
```

- **Placement:** set `screenX`, `screenY` and `screenScale`. The world fields, occlusion and curving are VR-only.
- **Drawn 1:1** at a `screenScale` of 1, the default: one canvas pixel is one screen pixel. The corners are rounded to
  whole pixels, and `setSupersample` is 1 on flat, so the text is as sharp as the game's.
- **Its look:** `imgui::dressCanvas(*_canvas, theme)` gives it the theme's panel look. Its edge, corner and padding come
  from the theme's vrui units at `CANVAS_PIXELS_PER_UNIT`, as for a VR panel of the same theme.

**The same layout at any resolution:** set `screenScale` so the canvas takes a share of the screen. It is drawn at its
pixel size times the scale. Give `imgui::setSupersample` the same scale, so the canvas is rasterized at the screen's
pixels and its text stays sharp.

```cpp
const float scale = static_cast<float>(render::screenSize().height) * 0.66f / 768.0f; // 768: its pixel height
imgui::setSupersample(scale);
out.screenScale = scale; // in the placement
```

### Input on flat

An interactive canvas (`setInteractive(true)`) is used with the game's cursor, the mouse, the keys and the gamepad. The
content is written as on VR.

- **The mouse:** the cursor is on the canvas under it, the one drawn last where canvases overlap. ImGui gets the left,
  right and middle buttons and the wheel. A press stays on its canvas until the button is released, so a slider drags
  past its edge.
- **The keyboard:** ImGui gets the keys and typed text of the game's window.
- **The game loses its input** while a canvas takes it. Every button, typed character and thumbstick in the game's input
  queue is stopped: no movement, no shooting, no Pip-Boy or console. A key pressed then stays stopped until it is
  released, so the game never sees only its release. Mouse moves go on, as they move the cursor.
- **Esc is the mod's Back:** ImGui never gets the Escape key. Read Esc from [`game::GameInput`](../game/README.md) and
  call `controls::get().back()` first, as for VR's Back binding. It closes an open list, then ends a text edit, before
  the mod closes its panel. The gamepad's B is the mod's to read too: `GameInput::GAMEPAD_B`.
- **Another menu takes over:** while any other menu is open that shows the cursor, is modal or pauses, the canvases stay
  shown and take no input, and nothing is stopped. The pause menu, the main menu and the bar of button hints under a
  menu (`ButtonBarMenu`) don't count.
- **Two mods:** each framework mod opens its own input menu. With interactive canvases of two mods shown at once, the
  one whose input menu is on top takes the input.

The gamepad works the canvases too:

| Gamepad | What it does |
| --- | --- |
| Right stick | Moves the game's cursor, faster the further it is pushed |
| Left stick, up or down | Scrolls what the cursor is on, as VR's thumbstick does |
| Left stick, to a side | Steps the slider or choice under the cursor |
| A, RT | The left button |
| X | The right button |
| Y | Starts a [search field](controls/README.md#the-search-field)'s edit where its shortcut is on |

- **Speeds:** `imgui::setGamepadCursor({ cursorSpeed, scrollSpeed })` (`flat/imgui/GamepadCursor.h`) sets them at a full
  push. The defaults are 0.8 of the screen's height a second and 50 lines a second.
- **Its buttons in ImGui:** every button is ImGui's gamepad key as well (`ImGuiKey_GamepadFaceUp` is Y), so a control
  reads one with `ImGui::IsKeyPressed`. ImGui's gamepad navigation is off.
- **How the cursor moves:** the stick moves it as the mouse does, by the game's own `MenuCursor::SetCursorPos`. The game
  itself moves no cursor by a stick, as the queue's sticks are stopped.

**The input menu.** While an interactive canvas is shown, a menu of the framework's own is open,
`F4CF_<mod name>_Input`. With it the game shows its cursor and keeps the controls from the player, and runs on,
unpaused. It is at the main menu's depth, under a message box and the console. It opens after the main menu and the
pause menu, so a panel over either takes the input. It is not opened under a loading screen. The log says each time the
canvases take the input or give it up, and why.

### A window on flat

`imgui::setWindow(canvas, window)`, in [`flat/imgui/CanvasWindow.h`](../../flat/imgui/CanvasWindow.h), makes an
interactive canvas a window the player moves and resizes with the mouse. The placement still says where it is. The
canvas hands the mod the rectangle a drag leaves, and the mod keeps it. Called again, `setWindow` replaces the window.

```cpp
imgui::setWindow(*_canvas, { .minSize = { .width = 768.0f, .height = 480.0f },
    .onChanged = [this](const imgui::CanvasRect& rect) { keepWindowRect(rect); }, // screen pixels
    .dragsAllowed = [this] { return !isWaitingForKey(); } });
```

- **Move:** a left press on the canvas that no item takes moves it while the button is held: a gap between rows, a
  pane's background, the padding. A press on an item is the content's. So is any press with a popup or dialog open, or
  while `dragsAllowed` says no.
- **Resize:** a press on the grip of a bottom corner, in a square of `WINDOW_GRIP_HIT_PIXELS` (32). The left grip keeps
  the right edge in place. An item over a grip takes the press first.
- **The layout while resizing:** the canvas's pixel size follows at the placement's `screenScale`. A larger window has
  more room for its content at the same scale, laid out again each frame of the drag.
- **On the screen:** the canvas is drawn at least `minSize` (at the scale), at most the screen, and wholly on it. It is
  moved in from an edge it is past, also when its placement gives a place or size it can't take.
- **`onChanged`** runs on the game thread, as the next frame starts after the button is let go. It gets the rectangle
  the canvas was drawn at: its width and height are the pixel size times the scale. Until then the drag holds the
  canvas's place and size. After it the placement gives them again, so from the callback on the placement has to give
  the kept rectangle.
- **The grip's look:** it fills the corner inside the border, along its curve, as Dear ImGui draws a window's. It
  reaches `WINDOW_GRIP_PIXELS` (32) along each side, and past the curve by the border at least. It is in the theme's
  `rule` color, and in the `accent` while a press would take it or its drag lasts.

## Interactive canvases

In VR, `setInteractive(true)` makes a wand's ray the pointer. Where the ray meets the canvas is ImGui's mouse, the
trigger its left button, the thumbstick its wheel. The content is written as for a screen.

```cpp
panel->setInteractive(true); // Canvas::setInteractive for a canvas placed by hand
panel->setContent([this] {
    if (ImGui::Button("Reset")) {
        reset();
    }
    ImGui::SliderFloat("FOV", &_fov, 10.0f, 120.0f);
});
```

- **Which hand:** one hand owns the pointer. A hand whose ray is alone on a canvas owns it. With both on, it is the hand
  that pressed a canvas last, or the primary before either has. The owner keeps it while its trigger is held.
  `imgui::pointer().setHands` limits it to one hand.
- **What the ray meets:** the nearest interactive canvas, from the front only. The keyboard comes before any other, as
  it is drawn over them. The ray passes through the rest, and through the world.
- **The game loses the wand** while its ray is on an interactive canvas: every button and axis, for each hand by its own
  ray (owner `ImGuiPointer`). A trigger pull fires no weapon. The mod's own `input::controllers()` reads still see it.
- **A press is held** until the trigger is back near rest. It stays on its canvas while the ray slides off, up to a
  canvas's size past its edges, so a slider drags to its end. There it follows the ray on the canvas's plane (or
  [cylinder](#a-curved-panel)). The wand stays hidden until the release, even when the canvas hides mid-press.
- **A pull from outside is the game's:** a trigger already down when the ray arrives presses nothing, and the wand isn't
  hidden until it is released.
- **The thumbstick scrolls** what the pointer is on: a list, a child window or an open combo. It is faster the further
  it's pushed, up to `scrollSpeed` lines a second. A push more to the side scrolls nothing, so the content can take it.
  The player doesn't turn, as the wand is hidden.
- **Game menus take over:** while one takes the controllers' input (`game::isGameMenuTakingInput`), the pointer is on no
  canvas. The canvases stay shown, under the menu.
- **Cost:** none for a canvas that isn't interactive. With no interactive canvas shown and no press held, nothing is
  read from the game.

What a mod can ask:

| Call | What it tells |
| --- | --- |
| `imgui::pointer().state()` | The canvas, the position in its pixels, the hand, whether it presses, the ray, and whether ImGui uses the mouse (`io.WantCaptureMouse`) |
| `UIImGuiPanel::isPointedAt()` | Whether the pointer is on that panel |
| `imgui::pointer().operatesUI(primaryHand)` | Whether a hand is the UI's |
| `imgui::pointer().handRay(primaryHand)` | The same ray in the world, on a canvas or not, for what the hand points at ([`Pointing.h`](../game/README.md#pointing)) |

- **When it is updated:** `state()` is updated when the ImGui frame is built, after the mod's frame. The content reads
  this frame's, `onFrameUpdate` the last one's.
- **`operatesUI`** is for a mod that reads the controllers itself. It is true on any interactive canvas, the keyboard
  too, also for the hand that doesn't own the pointer. `state()` leaves that hand out.

### How the pointer looks

While the pointer is on a canvas, the owner's ray is drawn up to a length, fading at both ends. A disc marks where it
meets the canvas, the same size at any distance. The other hand's ray, if on a canvas, is drawn at 0.3 opacity with no
disc. Both are over the panels (`DRAW_ORDER_POINTERS`) and never hidden by the world. A drawn ray means its wand is the
UI's.

[`PointerStyle`](../../vr/imgui/ImGuiPointer.h) sets the look; lengths are in world units.

| Field | Default | What it is |
| ----- | ------- | ---------- |
| `rayOffset` | -2,3,-1; -18,0,-5 | The ray's place on the wand's UI node: position, then degrees around x, y, z |
| `drawn` | `true` | `false` draws nothing, for a mod that draws its own from `state()` |
| `rayColor` | 190,255,190,200 | The ray's color and opacity |
| `rayWidth` | 0.2 | |
| `rayMaxLength` | 25 | The ray ends there, or at the disc when the canvas is nearer |
| `rayFade` | 1 | The length it fades over at each end; 0 for none |
| `markColor` | 215,255,215,180 | The disc's color and opacity |
| `markSize` | 0.45 | The disc's radius, border included |
| `markBorderColor` | 215,255,215,100 | |
| `markBorderWidth` | 0.08 | The outer part of the radius; 0 for none |
| `scrollSpeed` | 30 | Lines a second at a full push; 0 for no scrolling |

```cpp
auto style = imgui::pointer().style();
style.rayColor = render::Color::rgba(10, 250, 120, 200);
imgui::pointer().setStyle(style);
```

- **Where the ray is:** it starts from the wand's UI node (`primaryUIAttachNode`, `secondaryUIOffsetNode`), whose +Y is
  how the hand aims a weapon. By default it starts a little in front of the wand and points 18° above that aim and 5°
  inward, where the hand points. `rayOffset` is that placement, for the right hand, mirrored for the left.
- **No config keys:** a mod that lets the player set the style reads its own keys (`getColorValue`, `getTransformValue`)
  and calls `setStyle`.

## Text fields and the keyboard

A focused `ImGui::InputText` on an interactive canvas is typed into, with nothing to call. In VR, the framework shows
its keyboard under the field's canvas while ImGui edits the field. The player types with the rays, both hands at once,
on every VR runtime. A physical keyboard types into the field too, and on flat only that. See
[VR keyboard](../../../docs/tech/vr-keyboard.md).

```cpp
imgui::keyboard().setCloseBinding(backBinding); // Back closes it, as its Done does
auto style = imgui::keyboard().style();
style.accent = render::Color::rgba(255, 180, 60);
imgui::keyboard().setStyle(style);
if (imgui::keyboard().isOpen()) { /* a field is edited: Back is the keyboard's */ }
```

- **Done** leaves the field with its text. **Enter** starts a new line of a multiline field.
- **The text line** along the keyboard's top shows the field's text. A press on it puts the caret there, and Left and
  Right at its right move the caret.
- **A ray on it is the keyboard's:** what is behind it is not pointed at, and the wand is hidden from the game.
- **Moved** with the world-move binding, as [a panel the player moves](#a-panel-the-player-moves). It keeps that place
  beside the canvas for the session, and follows the canvas.
- **`KeyboardStyle`** has its width as a share of the field's canvas, its tilt, and its colors. The [theme](#theme)
  gives it its colors; a mod that wants its own sets them after `setTheme`.

**Below the canvas.** By default the keyboard's top is over the canvas's bottom edge. A field at the canvas's foot,
whose canvas shows what is typed, can have it a little under that edge instead: a command line under its offers, for
example. Call `imgui::setItemKeyboardBelow` right after `ImGui::InputText`, in every frame the field is drawn. A
controls [text input](controls/README.md#the-text-input) with `keyboardBelow` does so itself. A place the player moved
the keyboard to wins over below.

**Numbers.** A field that takes a number gets the numeric keyboard: a smaller panel with the digits as a phone keypad's,
1 2 3 on top. Its point is dimmed where the field takes no decimals, and its minus where the range has no negative. Call
`imgui::setItemNumberField` right after `ImGui::InputText`, in every frame the field is drawn. A controls
[text input](controls/README.md#the-text-input) with a `number` does so itself.

```cpp
ImGui::InputText("##count", &_count, ImGuiInputTextFlags_CharsDecimal);
imgui::setItemNumberField({ .decimals = false, .min = 0.0, .max = 99.0 }); // no point, no minus
```

ImGui's own number fields (`InputInt`, `InputFloat`, a field with `CharsDecimal` or `CharsScientific`) get the numeric
keyboard too, with the point and the minus both lit. The field's own filter still decides what it keeps.

**Other languages.**

- **Chinese, Japanese and Korean** are typed through the player's Windows IME. A composition's text is read from the IME
  in UTF-16 as it ends, and on flat the IME's windows are put at the field. Untested in the game. Exclusive fullscreen
  likely hides the IME's windows.
- **The game's message loop reads in the system's code page.** A character outside it, typed with a plain keyboard
  layout (Hebrew or Cyrillic on a Western Windows), arrives as `?`. Pasting (Ctrl+V) takes any text.

## Theme

`imgui::Theme` ([`ImGuiTheme.h`](ImGuiTheme.h)) is a mod's look in one value: the colors by role, the sizes, the font
sizes, the spacing scale, and a panel's edge, corner and padding in vrui units.

```cpp
controls::get().setTheme(myDesignTheme()); // nothing to call for the default theme
panel->setStyle(imgui::panelStyle(controls::get().theme())); // vr/imgui/ImGuiThemeVR.h
```

A mod that sets no theme gets the defaults, the look of the framework's UI mods' panels: the green of
`vrui::F4CF_PANEL_STYLE`. The glass (alpha 217) and the edge (border 0.08, corner 0.5, padding 0.3 units) are heavier
than a vrui panel's. A mod with a design of its own sets every field from it, so a default that changes later does not
change that mod.

Call `setTheme` at any time, for example as the mod's config changes. The next frame is drawn in the new theme. What
takes its look from it:

| Part | How it gets the theme |
| --- | --- |
| [The controls](controls/README.md#theme) | They read it as they draw |
| ImGui's style | Set again before the next frame begins |
| The VR keyboard | Takes its colors in the `setTheme` call |
| A VR panel's edge | Only when the mod gives the panel `panelStyle(theme)` again |
| A canvas on the flat screen | Only when the mod calls `dressCanvas(canvas, theme)` ([on flat](#a-canvas-on-the-flat-screen)) |
| The pointer | Not from the theme: a ray is the player's to set, in `PointerStyle` |

- **ImGui's style** is that of the main context: every canvas but the keyboard's. `applyTo` sets it over ImGui's dark
  style. Its paddings and spacings are steps of the spacing scale, its colors the theme's roles, its font size the
  theme's `bodyFontSize`. A field a mod sets by hand outside those stays.
- **The keyboard's colors** (`keyboardStyle(theme, base)`): its background is the glass. Its edge, held keys and caret
  are the accent, and their text is the color on the accent. Its key grays, width and tilt stay.
- **A panel's look** (`panelStyle(theme)`): the content and edge are in the accent, the background is the glass. It and
  `keyboardStyle` are VR's, free functions of [`ImGuiThemeVR.h`](../../vr/imgui/ImGuiThemeVR.h).

**For tools and tuning:**

- **`themeFields()`** lists every field by its name and member, with a number's range, for code that reads or sets a
  theme field by field.
- **`themeJson(theme)`** is a theme as JSON, each field by its name: a color as `[r, g, b, a]` from 0 to 255, a size as
  a number.
- **`themeWithFields(theme, fields)`** sets such fields on a theme. Otherwise it names the first that is no field, not
  in its shape, or out of its range. It refuses what ImGui cannot draw with: a size below 0, a control height or font
  size below 1, an opacity above 1.
- **devbench's [`theme` action](../devbench/README.md)** tunes it live. The fields it sets are drawn over the mod's
  theme, and stay over each theme the mod sets until its `reset`. `theme()` is the theme drawn, with them.

## Images

A [`render::Texture`](../render/README.md#images) in a canvas, loaded through the engine or made from pixels:

```cpp
#include "core/imgui/ImGuiImage.h"

_icon = render::Texture::load("Data\\Textures\\MyMod\\icon.dds");
_picture = render::Texture::fromPixels("MyMod picture", width, height, rgba);

panel->setContent([this] {
    imgui::image(*_icon, ImVec2(64.0f, 64.0f));                       // as ImGui::Image
    imgui::addImage(ImGui::GetWindowDrawList(), *_picture, min, max); // as ImDrawList::AddImage
});
```

- **Use these, not `ImGui::Image`,** which takes a bare pointer nothing keeps alive for the render thread. The published
  frame holds the texture until drawn, so it can be dropped at any time.
- **Not ready yet, or missing:** draws nothing, and keeps its room.
- **Colors are the file's:** an sRGB view is encoded back, as the primitive renderer does.
- **Cost:** a draw per image; an sRGB one adds two pipeline state changes.

## A dedicated panel

The canvases share one 1024x1024 atlas, which is also ImGui's display. That is fine for several small panels. A mod
whose UI is one large panel makes it dedicated:

```cpp
panel->setDedicated(true); // Canvas::setDedicated for a canvas placed by hand
```

- **Its own texture,** of its size: 48 pixels per unit up to 4096 a side (~85 units, `MAX_DEDICATED_CANVAS_PIXEL_SIZE`).
  An atlas panel is scaled down past ~21 units.
- **It is ImGui's display,** so ImGui places what the content opens against it: a combo near its bottom opens upward, a
  modal (`ImGui::BeginPopupModal`) is centered on it. In the atlas they're placed against the atlas, and what falls
  outside the canvas isn't shown.
- **The only ImGui panel:** while it's shown, the mod's other canvases aren't drawn and their content doesn't run. Of
  two shown, the first created wins. vrui elements and other mods aren't affected.
- **Cost:** its pixels times the supersample, on each side: 38x30 units at 1.5 is 2736x2160, ~24 MB. It is made again
  when the size changes, so one sized to its content is remade as the content resizes. No atlas is made for a mod with
  only a dedicated panel.

## A curved panel

A wide flat panel's sides are further away and turned from the player. A curved one is bent toward them:

```cpp
panel->setCurveRadius(20.0f); // CanvasPlacement::curveRadius for a canvas placed by hand
```

- **The radius:** a panel as far from the player as its radius faces them everywhere. It is in vrui units and scales
  with the panel: one 120 units away at scale 6 takes 20.
- **The curve** is around a cylinder of that radius, its axis along the panel's height, in front of its middle.
- **What stays:** its middle, and its width along the curve, so the same pixels. Its sides come forward.
- **Range:** 0 is flat. A radius under the width over pi is taken as that: at most half a cylinder.
- **The pointer** meets it where it's drawn, and a press that slides off follows the cylinder.
- **Layout:** vrui lays it out flat, so it suits a panel that is a root alone. In a container its sides leave the row.
- **Tuning:** the [dev layout](../../vr/vrui/README.md#dev-layout)'s `Curve`.
- **Drawn** as flat strips, one per 2° (29 for a panel as wide as its radius), and laid out and rasterized flat.

## A panel the player moves

A panel in the world (`attachPresetToWorldAtHMD`) can be moved with the ray that works it. vrui moves it; the mod sets
the binding:

```cpp
panel->setInteractive(true);
vrui::uiManager().setWorldMoveBinding({ .hand = input::Hand::Any, .type = input::ActivationType::Press, .button = vr::k_EButton_Grip });
vrui::uiManager().attachPresetToWorldAtHMD(panel, 350.0f);
```

- **How:** point at the panel and work the binding on the hand that owns the pointer. The panel follows the hand around
  the point the ray met, level, until the button is released. The rest is in
  [vrui](../../vr/vrui/README.md#moving-a-world-ui).
- **What moves:** the panel's root, with everything in it. A root attached to a hand or the HMD isn't moved.
- **The panel's part:** an interactive panel tells vrui each frame that the pointer is on it, and where
  (`markPointedAt`). Only the owner's ray counts.

## A panel the player resizes

An interactive VR panel of a fixed size can be resized with the trigger. The player pulls it on the grip of the bottom
right corner, which the panel draws ([`UIImGuiPanel.h`](../../vr/imgui/UIImGuiPanel.h)):

```cpp
panel->setCornerResize({ .minWidth = 16.0f, .minHeight = 10.0f, .maxWidth = 55.0f, .maxHeight = 35.0f,
    .resizing = [this](float fromWidth, float fromHeight, float toWidth, float toHeight) { keepTopLeft(fromWidth, fromHeight, toWidth, toHeight); },
    .resized = [this](float width, float height) { keepSize(width, height); },  // vrui units
    .allowed = [this] { return !isWaitingForKey(); } });
```

- **The size** follows the drag each frame, in whole layout pixels, from `minWidth` by `minHeight` to `maxWidth` by
  `maxHeight`, and the content is laid out again in it. It is at most the whole units its canvas may have: 85 a side for
  a dedicated panel. A most of 0 is that.
- **The drag:** the corner follows the pointer, which follows the ray up to a canvas's size past the edges. So one drag
  at most doubles the panel.
- **`resized`** runs as the trigger is let go, with the size the drag left. The owner keeps it: a panel sized again
  later takes the owner's size.
- **`resizing`** runs in the ImGui frame each time the size changes, with the size before and after. Move a panel in the
  world there, so its top left corner stays. `PanelSurface` moves the place vrui keeps it at (`setWorldPlace`), its
  middle along its curve, so a later recenter brings it back in front of the player.
- **The grip** is drawn as flat's window's ([A window on flat](#a-window-on-flat)), larger: `PANEL_GRIP_PIXELS` (38)
  along each side. It is in the theme's `rule`, and in its `accent` while the pointer is on it or its drag lasts.
- **What takes the pull:** the grip does in a square of `PANEL_GRIP_HIT_PIXELS` (72), for the wand's shake, with the
  press's pulse. The pull is the content's when an item is over the square, a popup or the VR keyboard is open, or
  `allowed` says no.

## Sizes, pixels and legibility

| Knob | Scope | What it changes |
| ---- | ----- | --------------- |
| pixel size (`Canvas`) / vrui size (`UIImGuiPanel`) | per canvas | its pixels and its size in the world: how legible it is |
| the theme's `bodyFontSize` (21, 16 to 128) | process | how big text looks, not the layout; follows a new theme |
| `setSupersample` (1.5 in VR, 1 on flat; 0.5 to 4) | process | how finely it is rasterized; layout is always 1x |

- **Other text sizes:** `ImGui::PushFont(nullptr, size)`. ImGui rasterizes each size at the supersample, so every size
  is sharp.
- **The supersample is a setting,** not for every frame. It is read as each frame begins, and a change makes the
  textures and bakes the glyphs again at the next frame.
- **Memory:** the atlas is 1024 times the supersample on each side, ~9 MB at 1.5, 16 MB at 2, made when the first canvas
  draws. Past the headset's resolution a larger factor shows nothing.

## Font

The framework's text font is the mod's `Data\Interface\<ModName>\<ModName>.ttf` when it ships a usable one, and Roboto
Medium otherwise. `render::TextFont` draws from the same bytes. ImGui's own font is the last resort, with a warning.

`imgui::canvasFont(FontStyle)` gives the bold and italic faces, to push or draw with at any size:

```cpp
ImGui::PushFont(imgui::canvasFont(imgui::FontStyle::Bold), 0.0f); // 0 keeps the current size
ImGui::TextUnformatted("Warning");
ImGui::PopFont();
```

A mod's faces are `<ModName>-Bold.ttf` and `<ModName>-Italic.ttf` beside its font
([`TextFont.h`](../render/TextFont.h)). One it doesn't ship is Roboto Black or Roboto Medium Italic. Faces share a
baseline only when their vertical metrics match, as one family's do.

**CJK** comes from Windows' fonts, as the overlay text's does ([render README](../render/README.md#text)).

- **Which fonts:** after its own font each face takes Yu Gothic, Microsoft YaHei, Microsoft JhengHei and Malgun Gothic,
  scaled to its em. The language of the mod's texts gives their order. The bold face takes their bold files. The italic
  face takes the regular ones, upright, as CJK has no italics.
- **When they load:** nothing of them loads for text with no CJK. The first CJK character drawn loads them on Windows'
  thread pool, and is a blank one em wide meanwhile. Once in, they are merged into the faces between frames, which draws
  the faces' glyphs again once. Where the language is CJK, they load as the canvas font does.
- **Limit:** a character above U+FFFF, as a rare Extension B ideograph, doesn't draw. ImGui is built with 16-bit
  characters.

## How it is drawn

```
game thread (frame end)                         render side (the player-space pass)
──────────────────────────────────              ─────────────────────────────────
imgui::internal::onFrameEnd()                   draw callback (DRAW_ORDER_PANELS)
  ├─ resolve placements → world quads             ├─ write the glyphs ImGui added
  ├─ the pointer: a wand's ray on the quads       ├─ rasterize the frame into the atlas
  │    of the interactive canvases → ImGui's      ├─ group quads by occluded / on-top
  │    mouse, its ray and mark → their own        └─ composite each canvas's atlas slice
  │    layer over the panels, and the wand             as a world quad, back to front
  │    hidden from the game
  ├─ one ImGui frame, every visible canvas
  │    as its own window packed into the atlas
  ├─ measure each canvas's content
  ├─ ImGui's texture requests: the font
  │    texture created, new glyphs copied
  └─ clone the draw data + publish  ────────────►
```

- **One frame, one atlas:** each canvas is a window in its own sub-rect, drawn as one quad. The quads are sorted by
  occlusion group, so all canvases take two draws at most. A dedicated canvas is a frame of its own, into its own
  texture.
- **On flat,** the quads are rectangles in screen pixels, converted to the target's coordinates as they are drawn: one
  draw with no depth test and the same premultiplied blend.
- **Rasterized flat first,** because ImGui clips with 2D scissor rectangles (scrolling, child windows, tables), which
  have no meaning on a turned 3D quad.
- **The draw data is cloned** (`ImDrawList::CloneOutput`): the next `NewFrame` reuses ImGui's buffers, so reading them
  render side would be a use-after-free. A few KB a frame.
- **The font texture is made on the game thread** (`ImGuiTextures.cpp`). ImGui's DX11 backend would write it while
  drawing, on the render thread, while ImGui writes the same pixels for the next frame.
- **No depth writes:** canvases don't hide each other and are drawn back to front. They are hidden by the world by
  default ([occlusion](../render/README.md#occlusion-by-the-world)), except where the engine's depth can't be captured,
  so it is a preference, not a promise.
- **A snapshot** of the texture serves devbench's [`snapshot`](../devbench/README.md) action (`ImGuiSnapshot.cpp`). The
  render thread copies the texture after it draws a frame into it, and reads the copy once the GPU has made it, without
  waiting for the GPU. The caller waits on its own thread, and writes the PNG through WIC.
- **Nothing is registered until the first canvas exists,** so a mod with none pays nothing.

**The keyboard's own canvas** (`Canvas::setOwnContext`, internal) is drawn in a second ImGui context, in a second frame
after the first, into a texture of its own. It therefore shows beside a dedicated canvas, and nothing it does reaches
the first context: a text field there stays edited.

- **Its input:** a ray on it is not ImGui's mouse, and each hand on it is told apart.
- **What it shares:** the first context's font atlas, which the first updates as its frame begins. The second is
  therefore drawn only in a frame the first drew. It also shares the first's DX11 backend data, so the render thread
  draws either frame with either context current.
- **Order:** where the first frame's canvases overlap, the farther one is drawn first. The keyboard is drawn after them
  all, so no canvas of the mod covers it from any angle.

## Building without it

`F4CF_WITH_IMGUI_UI` defaults to `ON`. The [template manifest](../../../mod-template/vcpkg.json) provides Dear ImGui
1.92.9 with `dx11-binding` and `win32-binding`. vcpkg reads the top-level project's manifest, so include those
dependencies in the mod.

If the mod uses no ImGui APIs, configure with `-DF4CF_WITH_IMGUI_UI=OFF`. This excludes the framework's ImGui sources.
Remove the `imgui` dependency from the mod's manifest as well to skip installing the port. The overlay text renderer
uses the vendored `stb_truetype` and remains available.

## Files

What a mod includes:

| File | What it is |
| ---- | ---------- |
| [`PanelSurface.h`](PanelSurface.h) | `PanelSurface`, a mod's panel and its minimized stand-in, and `PanelSettings` from the [Panel] keys. One side per runtime (`PanelSurfaceVR.cpp`, `PanelSurfaceFlat.cpp`). |
| [`UIImGuiPanel.h`](../../vr/imgui/UIImGuiPanel.h) | VR: the vrui element a `Canvas` fills. Takes `vrui::UIPanelStyle` and the vrui sizing modes, in vrui units. |
| [`ImGuiCanvas.h`](ImGuiCanvas.h) | `Canvas`: one ImGui window, placed by a provider you write. Content, placement, curve, chrome, sizing, occlusion, dedicated. |
| [`CanvasWindow.h`](../../flat/imgui/CanvasWindow.h) | Flat: `setWindow`, a canvas the mouse moves and resizes. |
| [`controls/`](controls/README.md) | The controls of a panel, in one look. |
| [`ImGuiTheme.h`](ImGuiTheme.h) | `Theme`: the look of the controls, ImGui's style, the keyboard and a panel's edge. |
| [`ImGuiPointer.h`](../../vr/imgui/ImGuiPointer.h) | VR: `imgui::pointer()`, a wand's ray as ImGui's mouse, its state and its `PointerStyle`. |
| [`ImGuiKeyboard.h`](../../vr/imgui/ImGuiKeyboard.h) | VR: `imgui::keyboard()`, shown while a text field is edited ([VR keyboard](../../../docs/tech/vr-keyboard.md)). |
| [`NumberField.h`](NumberField.h) | `imgui::setItemNumberField`: a field takes a number. Both runtimes, nothing on flat. |
| [`KeyboardPlace.h`](KeyboardPlace.h) | `imgui::setItemKeyboardBelow`: the keyboard opens below the field's canvas. Both runtimes, nothing on flat. |
| [`ImGuiImage.h`](ImGuiImage.h) | `imgui::image` and `imgui::addImage`: a `render::Texture` in a canvas, kept alive until drawn. |
| [`ImGuiSettings.h`](ImGuiSettings.h) | `setSupersample`, process-wide, and the range of the body font size. |
| [`ImGuiFonts.h`](ImGuiFonts.h) | `imgui::canvasFont`: the framework's font in ImGui, with its bold and italic faces. |

Internal parts. The logic files are unit tested:

| File | What it is |
| ---- | ---------- |
| [`ImGuiLayer.h`](ImGuiLayer.h) | Game thread: one ImGui frame for every visible canvas, cloned and published with their quads. |
| [`ImGuiRenderer.h`](ImGuiRenderer.h) | Render thread: rasterizes the frame into the atlas, then draws each canvas's slice as a world quad. |
| [`ImGuiTextures.h`](ImGuiTextures.h) | ImGui's font texture, created on the game thread, its new glyphs copied for the render thread. |
| [`InputSource.h`](InputSource.h) | What the canvases are used with: the pointer, thumbstick and VR keyboard (`InputSourceVR.cpp`), or the game's cursor, mouse and keys (`InputSourceFlat.cpp`). |
| [`ImGuiWindowKeys.h`](ImGuiWindowKeys.h) | The game window's key messages to ImGui, while a canvas takes input, on both runtimes. |
| [`CanvasGrip.h`](CanvasGrip.h), [`CanvasGripLogic.h`](CanvasGripLogic.h) | The grips that resize flat's window and VR's panel, drawn and hit alike, and their hit test. |
| [`FlatPlacement.h`](FlatPlacement.h) | Logic, plain std: a panel's window and badge on the flat screen from its config's shares. |
| [`CanvasWindowLogic.h`](../../flat/imgui/CanvasWindowLogic.h) | Logic, flat: a window canvas's drag and place on the screen. |
| [`ImGuiCursorLogic.h`](../../flat/imgui/ImGuiCursorLogic.h) | Logic, flat: the canvas under the cursor. |
| [`PanelResizeLogic.h`](../../vr/imgui/PanelResizeLogic.h) | Logic, VR: a panel's size from a drag of its corner, and how its middle moves so its top left corner stays (`UIImGuiPanel::setCornerResize`). |
| [`ImGuiPointerLogic.h`](../../vr/imgui/ImGuiPointerLogic.h) | Logic, VR: ray and quad, the curved quad, which hand owns the pointer, scrolling. |
| [`ImGuiKeyboardLogic.h`](../../vr/imgui/ImGuiKeyboardLogic.h) | Logic, VR: the keyboard's pages, the key a point hits, Shift, Caps, a held key's repeat, the strokes ImGui is given. |
