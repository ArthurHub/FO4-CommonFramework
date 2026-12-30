# VR keyboard — typing into an ImGui canvas

A focused `ImGui::InputText` in a canvas is typed into. While ImGui edits a text field, the framework shows its own
keyboard under the field's canvas, typed with the rays. The keys of the game's window reach ImGui too, so a physical
keyboard or a keyboard overlay that types into the window works as well. The content calls `ImGui::InputText` as on a
screen and has nothing else to call.

**To use it,** read [Text fields and the keyboard](../../src/core/imgui/README.md#text-fields-and-the-keyboard) in the
imgui README. This page is the current design, for whoever works on the keyboard: why it exists, what it is, how it
types and where it is placed.

| File | What is in it |
| --- | --- |
| [`ImGuiKeyboard.cpp`](../../src/vr/imgui/ImGuiKeyboard.cpp) | The keyboard. |
| [`ImGuiKeyboardLogic.h`](../../src/vr/imgui/ImGuiKeyboardLogic.h) | Its pages, the key a point hits, Shift, Caps, the repeat of a held key and the strokes ImGui is given. Unit tested. |
| [`ImGuiPointer.cpp`](../../src/vr/imgui/ImGuiPointer.cpp) | The pointer that is the canvas's mouse. |
| [`ImGuiLayer.cpp`](../../src/core/imgui/ImGuiLayer.cpp) | The ImGui frame it runs in. |

## Why the framework's own

VR has no keyboard, and Dear ImGui has none either: it raises `io.WantTextInput` while a text field is edited, for the
platform to show one. OpenVR has one, `IVROverlay::ShowKeyboardForOverlay`, and Fallout 4 VR names the character with
it. But it is:

- **Not on every runtime.** OpenComposite has none: `ShowKeyboardForOverlay` sends
  `VREvent_KeyboardDone` at once, and `GetKeyboardText` gives a fixed text (`Adventurer`). In xrizer
  `ShowKeyboardForOverlay` returns `VROverlayError_RequestFailed`, and `GetKeyboardText` panics.
- **Not where the field is.** SteamVR puts it where its dashboard was last opened, and
  `SetKeyboardTransformAbsolute` closes it or takes its handle away.
- **Not the field's text.** It sends only its whole text, with no event when its last character is
  deleted, so the field is brought to it by comparing the two texts.

The framework's keyboard is drawn and typed like any canvas, on every runtime, and types into the field
with ImGui's own key and character events.

## What it is

- **Shown** while ImGui edits a text field on an interactive canvas that is shown. The field is the active item, with an
  `InputTextState` that is not read-only. The keyboard is hidden when the field is left, which Done does, and when no
  interactive canvas is shown.
- **A canvas of its own context** (`Canvas::setOwnContext`, see the
  [imgui README](../../src/core/imgui/README.md#how-it-is-drawn)): an `imgui::UIImGuiPanel` drawn in a second ImGui
  context into its own texture. So it shows beside a dedicated canvas, and nothing done on it reaches the main context,
  where the field stays the active item.
- **Two panels** at the same scale, so their keys are as tall:

  | Panel | vrui units | Pixels |
  | --- | --- | --- |
  | The full keyboard, scaled to its width in the world | 24 by 10 | 1152 by 480 |
  | The numeric keyboard, for a field that takes a number | 12 by 8.5 | 576 by 408 |

- **Hidden by the world** in front of it, as a canvas is by default (`setOccluded`). The hands, which are near it as
  they type, are drawn over it.
- **Another field** pressed while the keyboard is shown shows its first page, with Shift and Caps off. A field of the
  other kind, a number's or a text's, shows the other panel in its place, at the same place from the canvas.
- **The line of the field's text** runs along its top, as a row of the keys, with Left and Right at its right. It shows
  the text, its selection and its caret, scrolled to keep the caret in view. The keyboard's own context doesn't have the
  field, so before each frame it reads these from the field's `InputTextState`, with its flags: whether it is multiline.

### The pages

- **The letters:** the rows of a US PC keyboard, as SteamVR's keyboard has them, with what a US keyboard types with
  Shift. Enter and both Shifts are where it has them; Clear is where Tab is.
- **The symbols** (`?123`), each a key of its own, with the marks and signs of Latin-1 such as ¿ « € °.
- **The accented letters** (`áé`) of Latin-1 and of the languages of Europe beside it, with their capitals.

Each page ends in two page keys, Space and Done, and has Backspace, Clear and Enter.

- **What the keys say:** Shift, Caps, Backspace, Enter, Left and Right are drawn as the symbols keyboards print in every
  language. Space, Clear and Done say the framework's texts (`f4cf.keyboard.*`), in the mod's language, drawn smaller
  where one is too wide for its key. Devbench presses them by their English names all the same.
- **Shift and Caps:** a key shows what it types: its shifted character while Shift is on. Shift shifts one character;
  Caps shifts the letters until pressed again.
- **Layout:** a key wider than one spans the gaps it covers, so the rows are staggered as on a keyboard. A row with
  fewer keys is centered.
- **Colors:** the keys that do not type a character are darker, as SteamVR's are. A one-line field has no use for Enter.
  It is dimmed whole there, its fill and its label at the style's `disabledOpacity` (the theme's, as a disabled row),
  and is not pressed.

### The numeric page

It is the only page of a field that takes a number. The digits are a phone keypad's, 1 2 3 on top, each two units wide
and the 0 four. Backspace, Clear, the minus and Done are in a column at their right, and the point is beside the 0. It
has no page key, as the field keeps nothing the other pages type.

- **Dimmed keys:** the point is dimmed, and not pressed, on a field that takes no decimals, and the minus on one whose
  range has no negative, as Enter is on a one-line field.
- **How a field says so:** with `imgui::setItemNumberField`, called right after its `ImGui::InputText` in every frame it
  is drawn, with whether it takes decimals and its range. The framework's text input does so for its `number`
  (`TextOptions`). The keyboard reads what was told in the frame before, for the field ImGui edits, by its id.
- **ImGui's number filters:** `CharsDecimal` and `CharsScientific` (`InputInt`, `InputFloat`) have the numeric page too,
  with the point and the minus lit. `CharsHexadecimal` keeps the letters.
- **The field's own filter** still decides what it keeps. The keyboard types a minus anywhere, and the field takes it
  where ImGui's filter or its own lets it.

## Typing with the rays

The keyboard's canvas is a pointer target (`PointerTarget::ownContext`). A ray that meets it is on it, even where
another canvas is nearer, as the keyboard is drawn over them. The pointer handles it as on any interactive canvas:

- The wand is hidden from the game.
- A pull that began on it stays on it until the trigger is released.
- A trigger already down when the ray arrives is the game's.

But it is not ImGui's mouse. The pointer keeps each hand on it apart (`Pointer::ownCanvasHand`), and draws both hands'
rays with their marks. So both hands type at once, and a hand on the keyboard leaves the other the mouse of the canvas
behind it.

- **A pull on a key** presses it, as the trigger is pulled. The key is held until the trigger is
  released, wherever the ray goes then. Backspace, Left and Right repeat while held: after 0.5 s, every
  50 ms. Each press is a tick on the hand. A key a ray is on is lighter, and a held key, and Shift or
  Caps while on, are in the accent color.
- **A pull on the line** puts the field's caret at the place of the text nearest to it
  (`InputTextState::SetSelection`), from where the text was drawn in the frame before.
- **What a key gives the field:** a character is typed (`io.AddInputCharactersUTF8`), so the field's filter takes it as
  a typed one: a number field drops a letter. Backspace, Left and Right are their keys. Clear is Ctrl+A, which selects
  the whole text, then Backspace.
- **Done** leaves the field with its text: Enter on a one-line field, and Ctrl+Enter on a multiline one, where Enter
  starts a new line (the other way round with `ImGuiInputTextFlags_CtrlEnterForNewLine`).
- **No undo of the edit:** nothing on the keyboard gives the field back the text it had, as no VR keyboard does. A
  physical keyboard's Escape still does.
- **One stroke a frame** (`KeyStrokeQueue`): the keys of a stroke are pressed in one frame and let go of in the next,
  and text is given in a frame of its own. The layer has ImGui take every event in the frame it is given in
  (`ConfigInputTrickleEventQueue` off), so a key pressed and let go of in one frame would not be seen as pressed. The
  field takes the strokes in the order they were typed.
- **The close binding** (`setCloseBinding`), on a hand whose ray is on the keyboard or on a canvas, leaves the field as
  Done does. A mod gives its Back binding, so Back closes the keyboard, and skips its own Back while `isOpen()`: Back
  would otherwise leave a page with a field still edited.

## Where it is

- **Under the canvas of the field** at first: the canvas whose window holds the field (by its window's name), or the
  first interactive canvas when a popup holds it.
  - It is as wide as `widthShare` of that canvas, and its top is over the canvas's bottom edge by 14% of the canvas's
    width.
  - It is tilted back by `tiltDegrees`, so it faces up toward the player.
  - The numeric keyboard is at the full one's scale, centered as it is.
  - The canvas is taken as the flat quad it is laid out as, also when it is curved. The keyboard is bent as that canvas
    is, around a cylinder of its radius: it is about as far from the player, so the two read as one surface.
- **A little nearer the player** than the canvas's plane, by 8% of the canvas's width. So it is in front of the canvas
  where they overlap, also moved over it. Much nearer, it comes down to the hands, which then point at its back from
  under it, and the pointer meets a canvas from its front only. Both shares, the 14% and the 8%, were tuned in the
  headset.
- **Below the canvas instead** for a field at the canvas's foot whose canvas shows what is typed, as a command line
  under its offers (`imgui::setItemKeyboardBelow`, the text input's `keyboardBelow`). Its top is then 2% of the canvas's
  width under the canvas's bottom edge, so it covers nothing of the canvas. The keyboard reads this for the field as it
  is shown, and for another field it moves to, until the player moves it.
- **Drawn after the mod's other canvases,** so where it overlaps one it is over it from any angle. Another mod's
  canvases are drawn by that mod and are not ordered against it.
- **Moved by the player** with the world-move binding (`vrui::UIManager::setWorldMoveBinding`): it is a
  root in the world (`attachPresetToWorldAtHMD`), and its panel reports the hands on it
  (`markPointedAt`), so vrui moves it as any panel in the world, level, smoothly, from the hand that
  holds it.
- **Kept beside the canvas:** each frame its place is set from the canvas's (`vrui::UIManager::setWorldPlace`), so it
  moves with the canvas. While a hand moves it, its place from the canvas is taken from where it is (`getWorldPlace`),
  and kept for the session. The next keyboard is shown there too, the numeric one as well, centered where the full one
  was. It is not saved.
- **Placed a frame ahead:** vrui gives a root its place in its frame update, before the ImGui frame, so a
  keyboard shown in one frame is drawn from the next, where it was put.

`KeyboardStyle` has its size, tilt and colors; Mods Config FO4 VR gives it the colors of its panel.

## The keys of the game's window

The framework subclasses the game's window procedure (`SetWindowLongPtr`) and hands its keyboard messages (`WM_KEYDOWN`,
`WM_KEYUP`, `WM_SYSKEYDOWN`, `WM_SYSKEYUP`, `WM_CHAR`) to Dear ImGui's Win32 backend, `ImGui_ImplWin32_WndProcHandler`.
That backend maps a Windows key to ImGui's key and character events, as it does for the flat game's ImGui menus
(F4SEMenuFramework, DearModdingUI). It needs the `win32-binding` feature of vcpkg's `imgui` and `ImGui_ImplWin32_Init`
with the window. Every message goes on to the game's procedure.

**The window** is found by its class, `Fallout4VR`, which `WinMain` registers (`0xD8DF37`, image-relative in
`Fallout4VR.exe` 1.2.72.0) and looks for to keep a second copy of the game from starting (`0xD80BA3`). On flat the
window is the one `Main::hwnd` names, and Escape is not given to ImGui, as it is the mod's Back there
(`core/imgui/ImGuiWindowKeys.cpp`).

**The thread:** the window is hooked when the ImGui context is created, so only once a canvas is shown, and only when
its messages come on the thread that builds the ImGui frame: ImGui's input queue is not thread-safe. The window is made
by the thread that runs the game's main loop, so they do. Were they not, the framework would log it and hand no keys on.

**When ImGui gets the keys:** only while a canvas takes input, that is, an interactive canvas is shown and no game menu
takes the controllers' input. ImGui keeps every key it is given until its next frame, which is not built while no canvas
is shown.

**Lost focus:** when the window loses focus (`WM_KILLFOCUS`), the keys ImGui holds down are let go, as the release of a
key then goes to another window: a Backspace that stayed down would repeat in the field. ImGui's own answer to a lost
focus is not used, as it lets go of the mouse button too, which is the pointer's.

**The mouse:** mouse messages are not handed on, and `ImGui_ImplWin32_NewFrame` is not called. The pointer stays the
canvas's mouse, and the canvas's display stays the layer's.

A physical keyboard types into a field this way. So does any keyboard overlay that sends Windows keys
to the focused window, such as Virtual Desktop's, XSOverlay's, OVR Toolkit's or Desktop+'s, on any
runtime, while the game's window has focus.

## To check in the headset

- That the keyboard opens under the field's canvas, facing up toward the player, and both hands type.
- That a number field opens the numeric keyboard where the full one would be, and that going from a text field to a
  number field with the keyboard shown swaps the panels in place.
- That a key typed with a ray does not also reach the game, and that a physical key typed into a field
  does not either: F4SEMenuFramework keeps the keys from the flat game by not passing the window's
  messages on while its menu is open.
