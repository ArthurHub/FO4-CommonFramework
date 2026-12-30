# `vr/vrui/` — VR UI widget system

Namespace: `f4cf::vrui`

An in-world UI for VR: panels and buttons attached to a wand, the wrist, the HMD or a place in the world, pressed with a
fingertip. One `UIManager`, `vrui::uiManager()`, owns the tree and runs its input and drawing each frame.

Panels need no mesh. Text, images and chrome (background and border) are composed at runtime and drawn by
[`core/render/`](../../core/render/README.md). A panel can size to its content and change its text every frame.

| I want to | Section |
| --- | --- |
| Show a panel with buttons | [Quick start](#quick-start), [Classes](#classes) |
| Size a panel, write text, show a button's icon | [Panel sizing](#panel-sizing), [Text](#text), [Binding prompts](#binding-prompts) |
| Attach it to a hand, the head or the world | [Placing](#placing) |
| Let the player move it | [Moving a world UI](#moving-a-world-ui) |
| Know when a press counts | [Pressing](#pressing) |
| Tune positions live | [Dev layout](#dev-layout) |

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Quick start

Build the UI in `onGameLoaded()` or later: `vrui::uiManager()` does nothing until a player is loaded. A `UIContainer`
lays its children out, so you position nothing by hand. Keep the elements you update as `shared_ptr` members.

```cpp
void MyMod::openPanel()
{
    using namespace vrui;

    _modeTgl = std::make_shared<UIToggleButtonPanel>("Mode");
    _modeTgl->setTopText("MODE");
    _modeTgl->setBottomText("FAST");
    _modeTgl->setOnToggleHandler([this](UIToggleButtonPanel*, bool on) { setMode(on); });

    auto saveBtn = std::make_shared<UIButtonPanel>("Save");
    saveBtn->setImage("f4cf\\vrui\\save.DDS");
    saveBtn->setBottomText("SAVE");
    saveBtn->setOnPressHandler([this](UIButtonPanel*) { save(); });

    auto exitBtn = std::make_shared<UIButtonPanel>("Exit");
    exitBtn->setImage("f4cf\\vrui\\exit.DDS");
    exitBtn->setBottomText("EXIT");
    exitBtn->setOnPressHandler([this](UIButtonPanel*) { closePanel(); });

    // a centered row, 0.3 between the buttons
    auto row = std::make_shared<UIContainer>("Row", UIContainerLayout::HorizontalCenter, 0.3f);
    row->addElement(_modeTgl);
    row->addElement(saveBtn);
    row->addElement(exitBtn);

    // the root stacks rows upward, at 0.4 scale
    _panel = std::make_shared<UIContainer>("Panel", UIContainerLayout::VerticalUp, 0.4f);
    _panel->addElement(row);

    vrui::uiManager().attachPresetToPrimaryWandTop(_panel, { 0, 0, 0 });
}

void MyMod::closePanel()
{
    if (_panel) {
        vrui::uiManager().detachElement(_panel, /*releaseSafe*/ true); // released next frame
        _panel.reset();
        _modeTgl.reset();
    }
}
```

An image path is under the mod's `Textures\<ModName>\` ([Assets](#assets)).

- **Detaching** mid-frame can be unsafe. `detachElement(element, true)` releases the element next frame.
- **Radio buttons:** put the toggles in a `UIToggleGroupContainer`. A toggle that is on draws a ring 0.1 units outside
  its border (`setToggleFrame(color, thickness, gap)`), so leave that much padding.
- **Each frame,** the framework updates the UI after the mod's `onFrameUpdate()` returns, while the player is loaded. So
  a press handler runs after the mod's frame, and the mod sees its effect in the next one.
- **To update it earlier in your frame,** call `vrui::uiManager().onFrameUpdate()` there. The framework then skips it
  that frame.

## Classes

**Tree and layout**

| Class | Extends | What it is |
|-------|---------|------------|
| [`UIElement`](UIElement.h) | | The base: position, rotation, scale, visibility, size, children, layout and frame hooks. Also [`UIPadding`](UIElement.h). |
| [`UIContainer`](UIContainer.h) | `UIElement` | Lays its children out in a row or column, centered or one way. `setBoxStyle` draws a box around them. |
| [`UIToggleGroupContainer`](UIToggleGroupContainer.h) | `UIContainer` | Radio buttons: one `UIToggleButtonPanel` on at a time. |
| [`UIManager`](UIManager.h) | | `vrui::uiManager()`: attach and detach, the placement presets, input, drawing. |
| [`UISkeletonHandler`](UISkeletonHandler.h) | | Reads the skeleton: the index fingertips that press, and the wrist preset's place. |
| [`setFRIKHandPointing`](UIHandPointing.h) | | Points the pressing hand through FRIK's API. |

**Panels**

| Class | Extends | What it is |
|-------|---------|------------|
| [`UIPanel`](UIPanel.h) | `UIElement` | The base: background, border, rounding, padding and [sizing](#panel-sizing). A subclass gives the content. Hidden behind the world by default. |
| [`UITextPanel`](UITextPanel.h) | `UIPanel` | Rows of wrapping [text](#text), with colors, underline, tab stops and images inside a line. |
| [`UIImagePanel`](UIImagePanel.h) | `UIPanel` | One image (loose or BA2), tinted, contained or stretched. |
| [`UIButtonPanel`](UIButtonPanel.h) | `UIPanel` | A button of up to three lines of text and/or an image: `setOnPressHandler`, `setDisabled`. |
| [`UIToggleButtonPanel`](UIToggleButtonPanel.h) | `UIButtonPanel` | On and off, with a ring outside its border while on. |
| [`UIMultiStateToggleButtonPanel<State>`](UIMultiStateToggleButtonPanel.h) | `UIButtonPanel` | Cycles a `std::map<State, UIButtonPanelContent>` in key order. |
| [`UIPanelStyle`](UIPanelStyle.h) | | The look in one value: content color, background, border, rounding, padding. |

`F4CF_PANEL_STYLE` and `F4CF_BUTTON_STYLE` are the house looks. `imgui::UIImGuiPanel` takes a `UIPanelStyle` too.

**Shared:** [`BindingPrompt`](BindingPrompt.h) (a controller binding as a text span), and the helpers in
[`UIUtils.h`](UIUtils.h).

## Panel sizing

The constructor picks how a panel is sized ([`UIPanelSizing`](UIPanel.h)):

```cpp
auto fit   = std::make_shared<vrui::UITextPanel>("Status");             // width and height fit the text
auto wrap  = std::make_shared<vrui::UITextPanel>("Help", 8.0f);         // fixed width, height fits the wrapped text
auto fixed = std::make_shared<vrui::UITextPanel>("Readout", 8.0f, 4.0f); // fixed; lines past the bottom are dropped
fit->setMaxWidth(10.0f);                                                // fit-content wraps past this width

auto icon  = std::make_shared<vrui::UIImagePanel>("Icon", 3.0f);        // fixed width, height from the image
auto photo = std::make_shared<vrui::UIImagePanel>("Photo");             // the image's size, 100 px per unit
photo->setMaxWidth(4.0f);                                               // ...scaled down past this width

auto btn = std::make_shared<vrui::UIButtonPanel>("Tuning");             // buttons and toggles too:
btn->setFitWidth(true);                                                 // width fits the label, never narrower than tall
btn->setMaxWidth(6.0f);                                                 // ...past this the label shrinks

auto gui = std::make_shared<imgui::UIImGuiPanel>("Readout", 8.0f);      // ImGui panels take the same constructors
```

**ImGui panels are one frame late.** An `imgui::UIImGuiPanel` can measure its content only by drawing it, which happens
after layout. So it is laid out at the size of the frame before, and its first frame is measured without being shown. A
dimension that follows the content is laid out in all the room it may grow to: the max width, or the ~21-unit atlas.

## Text

`UITextPanel::setContent` takes a callback that fills in the rows each frame. A row can set its own `textHeight`, color
and underline. For several colors or an image inside a line, give it `spans` instead of one `text`:

```cpp
rows.push_back({ .spans = { { "PRESS " }, { .image = "f4cf\\bindings\\right-trigger.dds", .tintWithText = true }, { " TO FIRE" } } });
```

- **Wrapping:** text wraps at spaces, to the width it has. A word too long for a line is broken. `'\n'` starts a line.
- **Columns:** `'\t'` moves to the next tab stop from the line start (`setTabWidth`).
- **A value on the right:** `'\v'` (`TEXT_PANEL_RIGHT_TAB`) moves the rest of the row to the right edge, whatever the
  panel's alignment. It leaves at least a space after the label.
- **Images in a line:** a [`TextSpan`](UITextPanel.h) can be an image, centered on the capitals and wrapping like a
  word. Its size is a multiple of the text height (`imageHeight`, 1.5x by default). The panel's `setImageScale` scales
  every image on top of that.
- **Tint:** a span's `color` tints its image. `tintWithText` uses the row's text color.
- **Re-layout:** the text is laid out again only when something it depends on changes: a row's text, spans or height,
  the width, the text height, the tab width, the image scale, or an image that has loaded.

### Binding prompts

Never write a button's name into the UI: it is wrong once the player rebinds it.
[`appendBindingPrompt`](BindingPrompt.h) turns an `InputBinding` into a span:

```cpp
rows.push_back({ .spans = { { "TURN ON/OFF BY " } } });
appendBindingPrompt(rows.back().spans, config.headActivation.primary);
```

- **The controller:** primary and offhand become left or right by the player's handedness. Buttons are named as that
  controller prints them, so the runtime's `A` is `X` on the left.
- **The icon** comes from `Textures\<ModName>\f4cf\bindings\`. Only the system button has none: it is written in words
  (`bindingLabel`).
- **`samePrompt(a, b)`** tells whether two bindings read the same, for a list of several.

| Binding | Icon |
| --- | --- |
| Press or tap | the button alone |
| Other button types | the button with a mark: a clock (long press), an arrow down (hold), 2x (double press), an arrow up (release), ripples (touch) |
| Thumbstick push | the stick with its arrow |
| Thumbstick moved (`any`, `updown`, `rightleft`) | arrowheads around the stick's rim |
| Chord | two icons with " + " |

## One box around several panels

For content of more than one panel, such as a two-line label with a binding's icon beside it, give the container a box
style. It draws one box around them:

```cpp
auto label = std::make_shared<vrui::UITextPanel>("Label"); // bare: no box of its own
label->setStyle(vrui::UIPanelStyle{ .color = vrui::F4CF_PANEL_STYLE.color, .padding = vrui::UIPadding::all(0) });
label->setContent([](auto& rows) { rows.emplace_back("TOGGLE"); rows.emplace_back("SELFIE"); });

auto button = std::make_shared<vrui::UITextPanel>("Button");
button->setStyle(vrui::UIPanelStyle{ .color = vrui::F4CF_PANEL_STYLE.color, .padding = vrui::UIPadding::all(0) });
button->setContent([](auto& rows) { rows.push_back({}); vrui::appendBindingPrompt(rows.back().spans, binding); });

auto box = std::make_shared<vrui::UIContainer>("Selfie", vrui::UIContainerLayout::HorizontalCenter, 0.3f);
box->setBoxStyle(vrui::F4CF_PANEL_STYLE);
box->addElement(label);
box->addElement(button);
```

- The box is the style's background, border and rounding. Its content color is not used.
- The style's padding is between the elements and the box's edge. The container grows by the padding and the border.
- A layout that places its elements each frame shifts them by half the difference of opposite paddings, so the box stays
  where the layout anchors it. A manual layout's elements stay put and are boxed where they are.
- An empty box is not drawn. A box is drawn under every panel in it, and an outer box under an inner one.

## Assets

A panel needs a texture only if it shows an image. `setImage` takes a full path,
`setImage("Data\\Textures\\MyMod\\icon.dds")`, or a path under the mod's `Textures\<ModName>\`.

- **Shipped icons:** `mod-template` has save, reset, exit, restore, config, wiki and debug spheres in
  `Textures\<ModName>\f4cf\vrui\`. The binding prompts' icons are in `f4cf\bindings\`, drawn by
  [`tools/gen_binding_icons.py`](../../../tools/gen_binding_icons.py).
- **Font:** the framework's, or the mod's TTF at `Data\Interface\<ModName>\<ModName>.ttf`
  ([`core/render/`](../../core/render/README.md#text)).

### Making a texture

Match what the framework ships: **uncompressed 32-bit BGRA**, both sides a multiple of 4. The UI icons are 140x100, the
activation icons 256x256.

- **No compression for loose icons.** An icon is mostly its alpha edge, which block compression is worst at. The gain is
  small: all the loose UI textures of the framework and a mod come to ~3 MB, against 0.7 MB as BC3.
- **Mipmaps by use, not size.** Give a texture mips if it is seen from across a room, as minifying one without them
  shimmers. The activation icons have a full chain. A panel icon, read at about one size near the hand, has none.

## Pressing

The tip of an index finger presses, read from the skeleton by [`UISkeletonHandler`](UISkeletonHandler.h).

- **Either hand can press.** A button is tested against the nearer finger, and that hand points and gets the haptic.
  While a finger is close, the button stays with it.
- **A UI on a hand** is pressed only by the other hand, as its own finger can't reach it.
- **While a game menu takes the controllers' input,** nothing is pressed and no hand points. The UI stays shown, under
  the menu. That is `game::isGameMenuTakingInput`: pause, a message box, the Pip-Boy, lockpicking, other mods' menus,
  and not workshop build mode.
- **With no hand drawn** (no FRIK, or the hand away from the controller), the controller presses, and a small gold
  sphere marks the point. `bVRUIShowFingerTip` in `[Debug]` shows it on the fingertip too.

### When a press counts

| The finger | Needs |
| --- | --- |
| Starts to interact | to be in front of the button's face, within 15 units, while the player looks at it |
| Keeps interacting | to be less than 20 units away and less than 12 behind the face, while the player looks at it |
| Pushes | to cross the face from the front, on the button |

- **Looking at it** means the head is in front of the face, and the button within 50° of where the head faces: 55° to
  keep interacting.
- The hand starts to point only for a finger that interacts, and only such a finger can push. The limits for keeping on
  are wider, so a press can go through the button and back.
- After a press, or after going in beside the button, the finger has to come back out in front first. So a finger
  coming up from behind moves nothing, not even the button next to the one it pressed.
- A hand that comes out in front from behind the UI doesn't point at once. It points once the finger turns back toward
  a button by 0.7 units, or after it moved 15 units away and came back.

The values are in [`UIElement.cpp`](UIElement.cpp).

### The pointing hand

The hand points while its finger is near any button, so it doesn't let go between presses. The framework asks
[FRIK](https://github.com/rollingrock/Fallout-4-VR-Body) for the pose through its API, under the tag `<mod name>_UI`.
The priority is a little above FRIK's default, so it wins over the mod's own pose on that hand. Without FRIK nothing is
posed. A mod that poses hands itself takes over with `vrui::uiManager().setHandPointingHandler(...)`.

## Placing

Attach the root with a preset:

| Preset | Where |
| --- | --- |
| `attachPresetToPrimaryWandTop` / `Left` | The primary wand. |
| `attachPresetToOffhandWandTop` / `Right` | The offhand wand, for the primary hand to press. Right is the side toward the other hand, mirrored in left-handed mode. |
| `attachPresetToOffhandWrist(root, offset)` | The [inner wrist](#on-the-wrist) of the offhand. |
| `attachPresetToHMDBottom` | The HMD. It follows the HUD's `world_HMD_info.nif` with that node's own scale, so a HUD mod that scales the node to 0 hides it too. |
| `attachPresetToWorldAtHMD(root)` | [The world](#in-the-world), where the HMD is now. |

- **Coordinates:** `setPosition(x, y, z)` is relative to the parent: x right, y forward, z up.
- **Turning:** a UI faces the way its attach node does. To turn it, give the root a rotation, in degrees around x, y and
  z: `root->setRotation(MatrixUtils::getMatrixFromEulerAnglesDegrees(heading, roll, attitude))`. The tree turns around
  the root's position, and a button is still pressed along its own depth.
- **Turning a child:** it turns around its own position, on top of its parent. Containers lay out children as if
  unturned.

### On the wrist

The UI lies on the inner wrist, along the forearm, and stays there as the elbow moves. Bending the wrist doesn't move
it. It needs an arm drawn at the controller (FRIK). Without one, the UI sits at a fixed place by the controller.

The offset is a transform applied from that base, as are the dev layout's `Pos` and `Rot`. Power armor and left-handed
mode have placements of their own, and a replaced skeleton needs nothing from the mod.

### In the world

`attachPresetToWorldAtHMD(root)` puts the UI where the HMD is and leaves it there, level, facing where the head faced.

| To | Call |
| --- | --- |
| Bring it back in front of the player | `recenterWorldElement(root)` |
| Bring it back by itself, once the player walks further than a distance from it | `attachPresetToWorldAtHMD(root, 350)` |
| Leave it and be told once instead | `attachPresetToWorldAtHMD(root, 350, onWalkedAway)` |
| Read the transform it is placed from, and whether a hand holds it | `getWorldPlace(root)` |
| Put it at another transform, from the next frame update, as the framework's keyboard does to stay beside a canvas | `setWorldPlace(root, world)` |

- **Scale:** the root is placed at a fixed scale of 0.5, the HUD's own. So `root->setPosition(0, 120, -20)` is 60 game
  units ahead and 10 below.
- **`onWalkedAway`** is called again only after the player was back within the distance. It runs while the roots are
  iterated, so don't attach or detach one in it. A hidden root is left where it is.
- **HUD mods don't affect it:** the root is attached to `UprightHmdNode`. The HUD's nodes, which a mod may scale or
  hide, are not read.
- **No usable transform:** a root is not drawn when its attach node or its place has a scale of 0 or a value that is not
  finite. The log says so, a few seconds apart.

### Moving a world UI

`setWorldMoveBinding(binding)` lets the player move a world root: point at it, work the binding on the pointing hand,
and it follows that hand until the button is released. Off by default.

- **One binding** serves every world root. `Hand::Any` is whichever hand points. Read it from config as any binding
  (`input::parseInputBindingTable`).
- **It takes hold when the binding fires:** a press at once, a long press after its duration. A shorter press moves
  nothing, so a tap of the same button can be the mod's own, such as Back (`input::controllers().check(back, hand)`).
- **Types that never move anything:** tap, double, release and axis.
- **It moves like a thing at the end of a stick,** with the wand, around the point the ray met it. It turns and tilts
  with the hand but stays level: it doesn't roll.
- **Smoothing:** `setWorldMoveSmoothing(seconds)` is the time to cover about two thirds of the way, 0.05 by default. 0
  follows at once. Held from a distance the hand's shake is large: at 0.05 about a third of a fast shake gets through,
  at 0.15 about an eighth, and the root trails more.
- **The wand is taken from the game** from press to release (owner `UIWorldMove`). A button already down when the ray
  reaches the root moves nothing until released.
- **Letting go** leaves the root where it is, and recentering works as before. One hand moves a root at a time, and a
  hidden root is let go.
- **The ray is not vrui's.** An element marks that a hand's ray is on it, and where
  (`UIFrameUpdateContext::markPointedAt`), as an interactive
  [`imgui::UIImGuiPanel`](../../core/imgui/README.md#a-panel-the-player-moves) does.
- **The log** says when a hand takes hold and lets go, and why. At debug level it also says why a press moved nothing.

## Dev layout

Tunes placement through a file while the game runs, with nothing for the mod to call. Set `bVRUIDevLayout = true` in
`[Debug]` (it is not in the shipped config). [`UIDevLayout`](UIDevLayout.h) then keeps `<mod>_DevLayout.ini` beside the
config. Edit a line and save: the edit reaches the game in a fraction of a second.

- **Sections:** one per attached root, named after it, so a mod's roots need different names. It has a line for the root
  and one per element, keyed by its path below the root (`Row1.SaveButton`).
- **The file wins:** its lines are applied every frame, over a value the code sets each frame.
- **Kept:** a detached root's lines stay, and apply again when a root of that name is attached. Moving between screens
  keeps what was tuned.
- **Added:** a missing line is added with the element's current values, and a new screen's section at the end of the
  file. A removed line, section or file comes back the same way.
- **Back to the code's values:** remove a section while its root is detached.
- **Comments** written by hand stay, with the line or section below them.
- **Fresh each time:** the file starts empty when the mode turns on, and is removed when it turns off.

| Field | On |
| --- | --- |
| `Pos`, `Rot` (degrees around x, y, z), `Scale` | every line |
| `Size` | every element but a container |
| `Padding`, `Layout` | a container |
| `Pad` | a container's box; a panel, as `Pad:(t,r,b,l)` |
| `MaxW` | a panel, while its width follows the content |
| `Text` | text and button panels: their text sizes |
| `Img` | text panels: their image scale |
| `Curve` | ImGui panels: the curve radius, 0 when flat |

A field deleted from a line is no longer applied.
