# `core/imgui/controls/` — the small controls of an ImGui panel

Namespace: `f4cf::imgui::controls`

The buttons, sliders, lists and text fields of a panel, in one look, so two mods' panels read as one UI. They draw into
the current ImGui window, inside the content of a [canvas](../README.md).

> Part of the [FO4 Common Framework](../../../README.md) source tree.

**For a plain page,** use the [controls with their label](#controls-with-their-label): one call adds the row, edits the
value and draws it. Use the calls in the last column for a row with a look of its own.

| Control | In a row with its label | On its own |
| --- | --- | --- |
| On/off switcher | [`labelledSwitcher`](#controls-with-their-label) | [`drawSwitcher`](#buttons-and-dialogs) |
| Slider | [`labelledSlider`](#slider-rows) | [`sliderEdit`, `drawSlider`](#the-slider) |
| Stepper: one option between two arrows | [`labelledStepper`](#controls-with-their-label) | [`stepperEdit`, `drawStepper`](#the-stepper-and-the-dropdown) |
| Dropdown and its list | [`labelledDropdown`](#dropdown-rows) | [`drawDropdown`, `drawList`](#the-stepper-and-the-dropdown) |
| Text input | [`labelledText`](#controls-with-their-label) | [`textEdit`, `drawTextInput`](#the-text-input) |
| Button | [`labelledButton`](#controls-with-their-label), [`labelledAction`](#action-rows) | [`button`, `iconButton`](#buttons-and-dialogs) |
| A value that is only shown | [`labelledValue`](#controls-with-their-label) | [`drawTextIn`](#drawing) |
| Search field | | [`searchField`](#the-search-field), [`matches`](#matching-the-query) |
| Dialog, or a popup on a row | | [`beginDialog`, `beginRowPopup`](#buttons-and-dialogs) |
| Section heading, folding heading, long list | | [`sectionHeading`, `addFoldingRow`, `clippedRows`](#rows-and-headings) |
| Tree | | [`treeRow`, `treeGroupRow`](#the-trees-rows) |
| The panel's parts | | [`titleBar`](#the-title-bar), [`footer`](#the-footer), [panes](#panes) |
| A row's label alone | | [`drawRowLabel`](#controls-with-their-label) |
| Text, marks, icons | | [Drawing](#drawing), [icons](#icons) |

Colors and sizes are the [theme](#theme)'s. For the press haptics see [the press pulse](#the-press-pulse), and for tests
[targets](#targets).

This page says *ray* and *trigger*. On flat they are the game's cursor and the left mouse button. Sizes are in the
canvas's pixels, and `space1` to `space6` are steps of the theme's spacing scale.

## Theme

The controls draw in the [`imgui::Theme`](../README.md#theme) that is set. Its defaults are the look of the framework's
UI mods' panels, in the green of `vrui::F4CF_PANEL_STYLE`.

```cpp
#include "core/imgui/controls/Controls.h"

namespace controls = imgui::controls;

auto theme = controls::get().theme();
theme.accent = render::Color::rgba(255, 180, 60);
controls::get().setTheme(theme);
```

- **`setTheme`** replaces all of it, and the next frame is drawn in it. A slider's drag or an open list is kept. It
  packs the colors once, gives the keyboard its colors, and has ImGui's style set as the next frame begins.
- **`colors()`** has the theme's colors as ImGui's `ImU32`.
- **A `Tone`** picks a value's colors: `Normal` the accent, `Warning` and `Error` their own. `tone(t)` gives the color
  and the color of a text on its fill. A frame of the `Error` tone has an outline in the error color.

What the theme sets:

- **Colors by role:** accent, muted, track, hover, pressed, glow, rule, frame border, and the warning and error tones
  with the text on each. Also the popup, the scrim behind a dialog, the glass, the plate of a navigation pane, and an
  important button.
- **Sizes:** the control's height, the frame's rounding and border, the popup's rounding, the detail font size, and a
  slider's grab. The grab is `grabWidth` wide with `grabRounding`, as high as `controlHeight` less `space2`.
- **Gaps** inside a control and between its parts, as steps of the spacing scale (`space1` to `space6`). A list is
  padded `space2` with `space1` between its options, a dialog is padded `space6`, and a tree's level is set in `space4`.
  The four a caller lines up with are functions: `headingTextInset()`, `sliderValuePadding()`, `textInputPadding()` and
  `treeIndent()`.

What stays a constant is the size of a drawn part or of one control's design: the marks, arrows and icons (`MARK_WIDTH`,
`ARROW_SIZE`, ...), a switcher's cell, a dialog's width, a tag's line, the tree's arrow column, and the timings. The
marks, icons and arrows have the color of their role: the icons and arrows the accent, Undo the warning, each mark its
own. A function that takes a color draws in it.

For tests: a test's own ImGui context gets the theme's style with `applyImGuiStyle()`, before its first frame.
devbench's `theme` action sets fields over the mod's theme (`overrideTheme`, internal). They stay over each `setTheme`
until its `reset` (`clearThemeOverride`). `theme()` is the theme drawn, with those fields.

## Drawing

The parts a custom control is made of: boxes, frames, text and marks.

```cpp
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Text.h"

const auto box = controls::controlBox(left, top, width);
controls::drawFrame(box, invalid ? controls::Tone::Error : controls::Tone::Normal);
controls::drawTextIn(box, "Medium", controls::get().colors().accent, 0.5f);
```

- **Current font:** text is drawn in ImGui's current font and size. A `TextPiece` may name its own face and size.
- **Disabled:** inside `ImGui::BeginDisabled`, the frames, marks and `drawText` are faded. A `TextPiece` is drawn in its
  color as given, so pass `ImGui::GetColorU32(color)` for a faded piece.
- **Popups:** `popupTop` places a popup under its box, over it, or at the bottom of its window, never above its top.

**Wrapped text.** Use these calls, not ImGui's own `PushTextWrapPos`, which doesn't know the rules for Chinese, Japanese
and Korean.

| Call | What it does |
| --- | --- |
| `paragraph(text)` | A wrapped text as an item at the cursor, like ImGui's `TextWrapped` |
| `drawWrappedText` | A paragraph of pieces in a width, set by its align |
| `countTextLines`, `drawTextPieces` | Pieces a line of the current size apart, the last line cut with an ellipsis |

- A `TextPiece` with a `mark` is that mark, with the room of a space after it.
- Lines break after spaces and between Chinese and Japanese characters. Kinsoku, the Japanese line-break rule, keeps `。`
  or `」` off a line's start (`common::nextLineBreak`).
- A CJK word too long for a line, as Korean's, is cut between its letters. A longer word of other scripts is a line by
  itself.

**A row's last result.** `ResultMark`, from `Marks.h`, keeps it as the mark after the row's label.

1. `set` it as a run returns: Info for done, Warning for refused, Error for failed.
2. `follow` the ray over the row each frame.
3. Give `mark()` to the row.

The info mark goes once the ray leaves the row after being on it. A warning or an error stays until the next result.

## Icons

```cpp
#include "core/imgui/controls/Icons.h"

controls::drawIcon(controls::Icon::Cross, box.GetCenter(), controls::get().colors().accent);
controls::drawIcon(controls::Icon::Gear, ImVec2(left + 10.0f, middle), color, 20.0f);
```

- **The panel's icons:** Search, Cross (Close, Clear), Minimize and Vibrate (a haptic's Play: a dot with arcs going
  out).
- **A button's icons:** Play, Stop, Bolt, Target, Check, Window, External, Link, Gear, Import, Export, Copy, Eye, Hand,
  Sound, Pin, Refresh, Trash, Bookmark (a thing kept in a list), Star and StarFilled (a favorite's, off and on).
- **Elsewhere:** `Marks.h` has the marks, the arrows, Reset and Undo.
- **`size`** is the box the icon is drawn in, `ICON_SIZE` (24) unless given. Each icon is scaled from the box it is
  designed in (`iconDesignBox`), strokes too. The panel's icons are designed in 24, with `ICON_THICKNESS` strokes. A
  button's are designed in 20, with strokes of 2 and round ends, so they are as designed at 20 and a fifth larger at 24.
  A sharp join, as the eye's tips, reaches a little past the box.
- **Disabled:** inside `ImGui::BeginDisabled` an icon is faded. An opaque stroke of a button's icon has round ends, a
  faded one square.

## Buttons and dialogs

```cpp
#include "core/imgui/controls/Dialogs.h"

if (controls::button("Save", box, controls::ButtonLook::Primary)) { save(); }

if (controls::beginDialog("##delete", asked, controls::Tone::Error)) {
    controls::dialogTitle("Delete the preset?", controls::Tone::Error);
    controls::dialogText("This deletes the preset:");
    controls::dialogHighlight("Night vision", controls::Tone::Error);
    const std::array buttons{ controls::DialogButton{ .label = "Delete", .look = controls::ButtonLook::Danger },
        controls::DialogButton{ .label = "Cancel" } };
    std::array<ImRect, 2> boxes;
    const int pressed = controls::dialogButtons(buttons, boxes);
    if (pressed >= 0) { ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
}
```

**Buttons.** `button` returns `true` as the trigger is released on it, and never inside `BeginDisabled`. The caller
gives the press its pulse.

| `ButtonLook` | For | Looks like |
| --- | --- | --- |
| `Primary` | The main action, as Save | A solid accent fill |
| `Secondary` | Another action, as Discard | An outline |
| `Quiet` | A way out, as Cancel | No outline until the ray is on it |
| `Danger` | Only the verb of a dangerous confirmation | A solid error fill |
| `Destructive` | An action that cannot be undone and asks first | An outline in the error color |

A `Destructive` button has the look under the ray while the ray is on it. While pressed it is a solid error fill with
the text on it, as the error's text on the pressed fill is too faint. A row's button (`labelledAction`,
`labelledButton`) looks the same in the `Error` tone.

**Dialogs.** `beginDialog` opens a modal dialog in the middle of the display.

- **Open or closed:** it is open while `asked` is true and closes as it turns false, as after Back.
- **The look:** its border is in its tone's color. It draws its own popup background, rounding and scrim, so it looks
  the same in a panel of any ImGui style.
- **A warning dialog** has the `Error` tone (or `Warning`), and `dialogTitle` puts the tone's mark before the title. Its
  confirming button is `ButtonLook::Danger`, and Cancel is quiet.
- **`dialogHighlight`** sets what the dialog warns of on a line of its own, set in, in a tone's color. `Warning`, amber
  beside the red of `Error`, keeps it apart from the warning itself.
- **Boxes:** a button on its own is given its box. `dialogButtons` fills `boxes`, so the caller can record where each
  one is (for devbench).

**A row's popup,** as an editor that opens on a row. Open it with `ImGui::OpenPopupEx(id)`, then call
`beginRowPopup(id, row, width, height)`, and end it with `ImGui::EndPopup()` when that returns true. The popup is
centered on the row as far as the window lets it, under or over the row as `popupTop` places it. It is padded `space4`
and outlined in the accent.

**The switcher** only draws: an off and an on cell, with the one of its value marked in its tone. The row it is in takes
the press.

## The slider

A track between two step arrows, with the box of its value. The player drags it with the trigger, presses an arrow,
pushes the thumbstick, or types a value in the box. For a plain row use [`labelledSlider`](#slider-rows).

```cpp
#include "core/imgui/controls/Sliders.h"

const controls::SliderRange range{ .min = 0.0f, .max = 100.0f, .step = 1.0f };
const auto id = ImGui::GetID("Volume");
const controls::SliderRow row{ .pointed = ImGui::IsItemHovered(), .started = ImGui::IsItemActivated(), .held = ImGui::IsItemActive(),
    .pressed = ImGui::IsItemDeactivated() && ImGui::IsItemHovered() };
const auto edit = controls::sliderEdit(id, right, top, row, _volume, range, {}, { .number = { .decimals = false } });
if (edit.write) { _volume = edit.value; }
const auto text = controls::fitValueText(std::format("{:.0f} %", edit.value), std::format("{:.0f}", edit.value));
controls::drawSlider(id, right, top, row, edit.value, range, controls::Tone::Normal, text);
```

1. **Add the row.** The caller's item, often its whole row, takes the trigger. The slider reads from the pointer's place
   whether a pull is on its track or an arrow.
2. **Call `sliderEdit`,** and write the value when `edit.write` is true.
3. **Call `drawSlider`** with the value that gave.

How each part works:

- **A drag** follows the ray until the trigger is let go, also beside the track. `edit.write` is true only then, so a
  store writes once. A pull on the grab itself does not move it.
- **A step arrow** steps as it is pulled, again after 0.4 s, and then faster while it is held on the arrow. From a value
  between two steps, as a typed one, the first step goes to the step on its side.
- **The thumbstick** of the pointing hand steps the slider whose row the ray is on, once the ray is there 0.3 s. A push
  that began with the ray elsewhere steps nothing until it is let go. On flat the gamepad's left stick does the same for
  the cursor. The framework's layer reads it each frame: the mod passes nothing.
- **`edit.pulse`** says the hand gets its feedback: a pull took hold of the slider, a step changed it, or a press
  started typing. The caller plays it, with its own other press feedback.
- **Back:** `controls::get().back()` ends a drag or a typed value with nothing written. It returns whether it did, so
  the caller's Back does nothing else. `controls::get().reset()` forgets what the controls hold as a panel shows another
  page.
- **The value's text:** `fitValueText` gives the text with its unit in the current size, else in the detail size, else
  the number alone. For the number alone `withUnit` is false, so the caller can say the unit elsewhere.
- **State** is kept by the `ImGuiID` given, in `controls::get()`, from one frame to the next. The framework's layer
  begins and ends the controls' frame around every canvas's content.

**Typing a value.** A press that starts and ends on the value's box (`row.pressed`) edits the number on a
[text input](#the-text-input) in the box, all of it selected. Enter, Done or a press beside it writes the value, put in
the range. Back or Escape writes nothing. While the ray is on the box, the box has a button's look under the ray and
`edit.valuePointed` is true, for a help line.

`SliderTyping` sets how:

| Field | What it does |
| --- | --- |
| `enabled` | On by default; off turns typing off |
| `snap` | Puts a typed value on its nearest step; else it stays between two |
| `range` | Lets a typed value go past the slider's range |
| `number` | What the box takes, an `imgui::NumberField`: with decimals or not, and with no range of its own the slider's |
| `text` | The number the edit starts with |
| `value` | The value a typed text is, or none to refuse it |

`text` and `value` are the plain number by default. Give them when the slider shows the value in other units than it
keeps, as a percentage, and give the range typed in as `number`'s.

## The stepper and the dropdown

A **stepper** shows one option between a button to the option before and one to the option after. A **dropdown** shows
the chosen option in a box, and opens the list of them.

```cpp
#include "core/imgui/controls/Choices.h"

const controls::ChoiceRow row{ .pointed = ImGui::IsItemHovered(), .held = ImGui::IsItemActive(), .pressed = ImGui::IsItemDeactivated() && ImGui::IsItemHovered() };
if (const auto picked = controls::stepperEdit(right, top, row, _quality, QUALITIES.size())) { _quality = *picked; }
controls::drawStepper(right, top, row, QUALITIES[*_quality], controls::Tone::Normal, _quality, QUALITIES.size());

const auto listId = ImGui::GetID("list");
if (row.pressed) { ImGui::OpenPopupEx(listId); }
controls::drawDropdown(box, QUALITIES[*_quality], {}, controls::Tone::Normal, controls::get().isListOpen());
const auto drawn = controls::drawList(listId, box, QUALITIES, _quality);
if (drawn.picked) { _quality = *drawn.picked; }
```

**A stepper's press:**

- Its buttons go to the option before and after, and stop at the ends.
- A press elsewhere on its row goes to the option after, from the last to the first.
- The thumbstick of the pointing hand steps the stepper whose row the ray is on, once for each push.
- With no option chosen, the one after is the first. The one before is the last where `noneStepsBackToLast`.

**A dropdown** only draws its box. The caller opens its list with `ImGui::OpenPopupEx` on a press of its row. The box
takes a `detail`, muted at its right before the arrow, as the chosen option's count.

**The list** is a popup at the box, under it or over it as `popupTop` places it. It shows at most `LIST_MAX_OPTIONS`
before it scrolls, from the chosen option as it opens. A press on an option picks it and closes it. `ListExtras` adds to
it:

| Field | What it adds |
| --- | --- |
| `suffixes` | A muted text after each option |
| `details` | A muted text at each option's right, as a count |
| `leads` | A text in the room of each option's mark, as a load-order index; a list with leads has no check |
| `ruleAfter` | A rule after an option, that sets the ones before it apart |
| `headerLeft`, `headerRight` | A line over the options that stays as they scroll |
| `action` | An entry under a rule; picking it gives the place after the options |

A decoration draws more of each option.

- **What it gives back:** `ListDrawn` has the option picked and the one under the ray, each option's box with the
  action's last, and the scroll of the options. The caller can record them (for devbench).
- **Back:** `controls::get().back()` closes the open list as the next frame begins, with nothing picked. A drag comes
  before it in Back's order. It closes the list and what opened over it, and not a popup the list is in, as an editor.
- **Another page:** `controls::get().reset()` forgets what the controls hold and closes an open list. `closePopups()`
  closes every popup but a modal one.

## The text input

ImGui's field in a control's box. In VR it is typed on the framework's
[keyboard](../README.md#text-fields-and-the-keyboard), which is shown for it.

```cpp
#include "core/imgui/controls/TextInputs.h"

const auto id = ImGui::GetID("Name");
const auto box = controls::controlBox(right - 392.0f, top, 392.0f);
const auto edit = controls::textEdit(id, box, rowPressed, _name, { .maxLength = 32 });
if (edit.write) { _name = *edit.write; }
if (!controls::get().isTextEdited(id)) { controls::drawTextInput(box, _name, controls::Tone::Normal); }
```

- **Call `textEdit` in every frame,** also while its box is scrolled out of sight. A frame that does not draw it ends
  the edit with nothing written.
- **A press starts the edit.** ImGui's field takes it from the next frame, with the caret at the end.
- **It writes as the field is left** by the keyboard's Done, Enter or a press beside it, with a text other than the one
  it started with.
- **A physical keyboard's Escape writes nothing.** ImGui gives its field back the text it started with. A `live` input
  does not write that, so the typed text stays.
- **`edit.pulse`** is for the press that starts it. The keyboard ticks each key itself.

`TextOptions`, a literal type, so it can be `constexpr`:

| Field | What it does |
| --- | --- |
| `number` | Keeps only the characters of a number, an `imgui::NumberField`: the digits, a point where it takes decimals, a minus where its range takes a negative. The VR keyboard shows its [numeric page](../README.md#text-fields-and-the-keyboard). |
| `maxLength` | Cuts the text at that many UTF-8 characters as it is typed or pasted, with the count at the right of the box (`12 / 32`) |
| `live` | Writes each change as it is typed, as a search's query |
| `selectAll` | Starts with all the text selected, so the first key replaces it |
| `keyboardBelow` | Opens the VR keyboard below the canvas, clear of it, and not over its bottom edge. For a field at the canvas's foot whose canvas shows what is typed, as a command line under its offers. |

- **The look:** a framed input is a control's frame with an accent outline while edited, and `drawTextInput` draws it
  idle in a tone. A bare one (`TextLook{ .framed = false, .padding = 0.0f }`) is only the field, in a box whose look its
  caller draws, as a search field's.
- **Back:** `controls::get().back()` ends the edit with nothing more written as the next frame begins, after a drag and
  a list in its order. `endTextEdit()` does so for a text set by other means.
- **Another page:** `reset()` keeps the edit, as a search in a header outlives the page. A field that is not drawn any
  more ends it.

### A command line

**Offers pressed while typing.** ImGui's field leaves on any click outside it, which closes the VR keyboard. For a list
of offers over a command line, `pressBesideTextEdit(box)` takes a press in the box from the field, as the trigger is
pulled, so the edit goes on. The box is in the current window or its children.

- **Call it early:** before the field is drawn in the frame, and before a child window in the box begins (its scrollbar
  is an item).
- **No ImGui item in the box:** an item would take the active id from the field. Find which row of the box was pressed
  by where the mouse is, and draw a row's hover with `ImGuiHoveredFlags_AllowWhenBlockedByActiveItem`.
- **It answers false** while no text input is edited.
- **`replaceEditedText(id, text)`** then puts a text in the field, the caret at its end, as if typed.

**Tab, Up and Down.** `textEdit`'s last argument, `TextKeys`, takes these from a physical keyboard while the field is
edited (`TextKey::Tab`, `Up`, `Down`, `CtrlUp`, `CtrlDown`), with the field's text. A text it gives back replaces the
field's, the caret at its end, and none leaves it. Tab then moves to no other item, so the edit goes on. The VR keyboard
has none of these keys.

## The search field

```cpp
#include "core/imgui/controls/SearchFields.h"

const auto drawn = controls::searchField("search", pos, width, _query, { .placeholder = "Search 11 mods", .count = _matches });
if (drawn.write) { _query = *drawn.write; }
if (drawn.cleared) { _query.clear(); }
```

- **The caller keeps the query.** `write` is the query as it is typed. `cleared` is Clear, which ends an edit: the
  caller then empties the query.
- **The look:** `SEARCH_FIELD_HEIGHT` high, a control's track and outline, and the magnifier. Then comes the query, or
  the `placeholder` in the detail size while the query is empty and not edited. While there is a query, the `count` in
  the detail size and Clear with its cross are after it.
- **Under the ray** it has a row's hover, and its magnifier and placeholder are in the accent. While edited, its outline
  is the accent.
- **The edit** is a live, bare [text input](#the-text-input), whose id is `ImGui::GetID(id)`. So
  `get().isTextEdited(ImGui::GetID(id))` says it is edited. Back ends the edit and keeps the query, as does a physical
  keyboard's Escape.
- **`shortcut`** makes Ctrl+F, or the gamepad's Y (ImGui's `ImGuiKey_GamepadFaceUp`), start the edit as a press does,
  with no `pulse`. It is for flat, where a physical keyboard types. It is passed over while a text input takes the
  typing, a popup or a list is open, or a slider is dragged. Turn it off while the caller's own state takes the keys, as
  a row that waits for a key.
- **`pointed`** and **`clearPointed`** say where the ray is, for a help line. **`pulse`** is for a press that started
  the edit or cleared.

### Matching the query

```cpp
#include "core/imgui/controls/TextSearch.h"

const controls::SearchQuery query(_query);
const std::vector context{ controls::FoldedName(mod.name), controls::FoldedName(page.name) };
if (controls::matches(query, controls::FoldedName(row.name), context)) {
    found = controls::matchRanges(query, row.name);   // the row's label underlines them
}
```

Plain std, so game-free code that searches has it without ImGui.

- **A query** is its words, split at spaces and punctuation. They are folded to lower case without accents, for Latin,
  Greek and Cyrillic. A query with no word matches nothing. `text()` is the text as typed, for a page that hands the
  search on to an action.
- **A word matches** the start of a word of a name. A word of Chinese, Japanese or Korean, which write no space between
  words, matches anywhere in it.
- **`matches`** is true when every word of the query matches the name or a name of its `context`, the names it is under.
  At least one has to match the name itself.
- **`matchRanges`** gives the name's own bytes each word matched, in their order. They are the `found` ranges a row's
  label, a heading or a tree's row underlines. A word that matches only the context has none.
- **`FoldedName`** is a name folded once, for a long list that is matched again as the query changes. `match` gives
  where a word of the query is in it. Two compare by their folded text alone (`==`, `<=>`). So a list finds the names a
  search can't tell apart ("Café" and "cafe") and sorts as it folds, by code point.

## Rows and headings

```cpp
#include "core/imgui/controls/Rows.h"

controls::sectionHeading("Display", ImGui::GetCursorScreenPos().x + controls::rowWidth());

const auto pos = ImGui::GetCursorScreenPos();
const auto row = controls::addRow(true);
if (row.shown) { controls::drawText(pos.x + controls::headingTextInset(), pos.x + controls::rowWidth(), pos.y, 48.0f, color, "Quality"); }

const auto at = ImGui::GetCursorScreenPos();
const auto heading = controls::addFoldingRow("Advanced", _advancedFolded);
const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::Error, .text = "1 invalid", .color = controls::get().colors().error } };
if (heading.shown) { controls::drawFoldingHeading("Advanced", at, controls::rowWidth(), _advancedFolded, counts); }

controls::clippedRows(items.size(), [&](const std::size_t index) {
    controls::labelledValue(items[index].name, items[index].formId);
}, _editedItem);
```

- **A row:** `addRow` adds it at the cursor and gives `Row{shown, pointed, started, held, pressed}`. A pressable one has
  the look of a row under the ray. A row that is not `shown` is scrolled out of the list: draw nothing of it.
- **A row's size:** as high as a control and as wide as `rowWidth()`. That is the window's width without the room of its
  scroll bar, so it does not change as the scroll bar shows, and without the indent of a section it is in.
- **Text** in a row and a heading starts `headingTextInset()` in, so the headings and the rows' texts line up. The
  ranges `found` of a heading's text are underlined, as a search's matches.
- **A section's heading:** `sectionHeading` is its muted text and a rule that ends at the edge given: where the rows
  end, not in the room of the scroll bar. It is ImGui's separator text in the controls' look, in any ImGui style. It is
  its text with 8 px above and below, or as high as the `height` given, as a row's height for a heading in a row's
  place.

**A folding heading** takes two calls:

1. `addFoldingRow(id, folded)` adds a pressable row whose press flips `folded`. The caller keeps `folded`, so it can
   fold or open a section by other means too.
2. `drawFoldingHeading` draws the heading in it: the arrow, the text, and a rule to the right edge. The text is in the
   muted color, or in a mark's color after the error or warning mark.

The rule ends with the heading's `MarkedCount`s in the detail size, as what a folded section hides. `CountMark::None` is
a count alone, as how many rows it holds.

**A long list.** A page adds every row, also one scrolled out, which draws nothing. That is fine for a mod's settings,
but not for every item of the game. `clippedRows(count, drawRow, keep)` calls `drawRow` only for the rows the window
shows.

- Each call adds exactly one row, as `addRow` or a labelled control does.
- `keep` is a row drawn in its place while scrolled out too, as one whose text is edited, which `textEdit` needs.
- It uses ImGui's list clipper over rows of a control's height and the spacing between them, so the scroll bar is that
  of all of them.

## Controls with their label

One call adds a row, edits its value and draws it with its label, for a plain page.

```cpp
#include "core/imgui/controls/Labelled.h"

controls::labelledSwitcher("Enabled", _enabled);  // Off and On are the framework's texts; a mod's own: labelledSwitcher(label, on, row, "No", "Yes")
if (controls::labelledSlider("Distance", _distance, { .min = 0.0f, .max = 10.0f, .step = 0.5f }, { .decimals = 1, .unit = " m" })) { save(); }
controls::labelledDropdown("Quality", _quality, qualityNames, { .mark = controls::Mark::Warning, .tone = controls::Tone::Warning });
if (ImGui::IsItemHovered()) { helpLine = "How fine the shadows are."; }
if (controls::labelledButton("Cache", "Clear", {}, controls::Icon::Trash)) { clearCache(); }
// an amount over round stops, its button in the value's place saying it ("Add 25"); a long press types an exact one
const auto add = controls::labelledAction("Stimpak", _stop, { .stops = STOPS, .buttonText = addText, .exact = true });
if (add.amount) { addItem(*add.amount); }
controls::labelledValue("Version", version);
```

| Call | The control at the row's right | Returns true, with the value written |
| --- | --- | --- |
| `labelledSwitcher` | An off and an on cell | As the row is pressed |
| `labelledSlider` | A track, its arrows and the box of its value ([more](#slider-rows)) | As its drag is let go, a step moves it or a value is typed |
| `labelledStepper` | One option between two buttons | As it is pressed or the thumbstick steps it |
| `labelledDropdown` | The chosen option, whose list opens on a press ([more](#dropdown-rows)) | As an option is picked |
| `labelledText` | A text input | As its edit ends, or as it is typed (`live`) |
| `labelledButton` | A button, with an icon where given | As the row is pressed: the whole row presses it |
| `labelledAction` | A button, with an amount to pick where it has one | It returns [what was pressed](#action-rows) |
| `labelledValue` | The value's text, only shown | Nothing |

- **The row** is `addRow(true)`: the label `headingTextInset()` in, cut with an ellipsis before its `mark`, and the
  control at the right. A slider, a stepper, a dropdown and a text input each fill `CONTROL_COLUMN_WIDTH`. A switcher, a
  button and a value are as wide as they are.
- **A help line:** the row is the last item, so `ImGui::IsItemHovered()` says the ray is on it.
- **Two rows of one label** need a `key` or `ImGui::PushID`. The ID is the `key`'s, or the label's without one, in
  ImGui's ID stack.
- **Scrolled out:** call `labelledText` for a row scrolled out too, as `textEdit` needs. A dropdown's list is drawn
  while it is open, also with its row scrolled out.
- **`drawRowLabel`** is the label alone, for a mod's own row. It returns the width it drew.
- **A row with a look of its own** between the edit and the draw, as a pending value, is built from the controls
  themselves instead.

`Labelled` sets how a row looks:

| Field | What it does |
| --- | --- |
| `mark` | A mark after the label |
| `tone` | The tone of its value |
| `disabled` | The row is faded and not pressed |
| `found` | The ranges of its label a search found, underlined |
| `dot` | The amber dot after its label, while its value is changed |
| `tag` | A short word after them, as "Not discovered". The label is cut so it shows. |
| `slot` | Room at the row's right for a mod's own control, as a reset or a favorite's star |
| `key` | Its ID and its target's key, as a setting's id, where the label alone would not do |

With a `slot`, the row's control stands before it. A press that starts in it is not the row's, and the ray on it does
not point the control. The mod presses and draws what is in it.

### Slider rows

`labelledSlider`'s text is the value with `SliderText`'s `decimals` and its `unit`. It is written each frame from the
value shown, so a drag shows it before it is let go. It goes to the detail size where it is too wide.

- **`format`** writes the whole text instead, as a time "21:14" or a stop's value for a slider over a list's places.
- **Typing:** a press on its box types a value, rounded to its `decimals` (whole for none) and put in the slider's
  range. `typedRange` is a wider range for it. `typedDecimals` keeps more decimals than the row shows. `typed` off, or a
  `format`, turns typing off.

### Dropdown rows

`labelledDropdown` takes the list's [`ListExtras`](#the-stepper-and-the-dropdown): each option's count in `details`,
`leads`, a rule. Its closed box shows the chosen option's detail, and its text without the leading spaces that indent it
in the list. Where `pointed` is given, it writes the option the ray is on in the open list to it, for a help line.

### Action rows

`labelledAction` is an action's row, as "Add 25". A press on its button returns the amount.

- **With `stops`,** a slider over them fills the column, with the action's button in its value's place. The slider's
  place among the stops is the caller's.
- **With none, or one,** the button stands alone in the value's place, and a press anywhere on the row is its.

| `ActionAmount` | What it does |
| --- | --- |
| `stops` | The amounts the slider moves over |
| `buttonText` | The button's text for an amount |
| `exact` | A press held `LONG_PRESS_SECONDS` on the button types an exact amount instead |
| `detail` | A short text before the buttons, or the slider, as when a save was made ("6 Dec 09:41") beside its Load |
| `wholeRow` | A button without a slider: on by default; off, only a press on the button counts |
| `secondText` | A button without a slider: a second one, as wide, before the first, as Discover before Go |
| `secondWhileDisabled` | The second button stays enabled and undimmed on a disabled row, as Remove on a bookmark whose Go cannot run |
| `mainDisabled` | Only the main button is disabled, as Attach on the mod attached now beside its Add loose |
| `secondDisabled` | Only the second button is disabled, as Stop beside Start on a quest that does not run |

- **The look:** the button's frame and text are in the row's tone. Use the `Error` tone for a destructive action, as the
  `Destructive` look. The text is in the detail size where the body size does not fit. The `detail` is muted in the
  detail size, and the label is cut before it so it always shows.
- **An exact amount:** the button is a whole-number field until Done returns it. While it is typed, `typing` is true and
  the caller draws the row also scrolled out, as for `labelledText`.
- **The second button's press** starts and ends on it, and is its own (`second`), not the row's. `onSecond` says the ray
  is on it, for a help line. It is a `button` target, `<the row's key>/<its text>`.
- **One button disabled:** it is dimmed and pressed by nothing. With `mainDisabled`, a press on the row runs nothing
  either. The label, the other button and the slot stay enabled.

### The press pulse

A labelled control returns only its change, so it asks `controls::get().pulse()` for its press's pulse itself. The layer
plays it on the pointing hand after the frame, once however often it was asked. So the controls call no game, and a test
reads `pulsed()`.

- **`setPressPulse(pattern)`** sets it: `Tick`, the lightest, until a mod sets another, or none.
- **A mod's own presses** call `pulse()` too.
- **When a row asks:** where the control under it reports a pulse. A disabled row is not pressed.
- **The controls that report `pulse` to their caller** play nothing themselves. Which press gets a pulse there stays the
  caller's rule.

## The tree's rows

```cpp
#include "core/imgui/controls/Tree.h"

ImGui::PushID(index);
const auto drawn = controls::treeRow({ .name = node.name, .level = level, .arrow = node.children.empty() ? controls::TreeArrow::None
    : open ? controls::TreeArrow::Open : controls::TreeArrow::Closed, .selected = index == _selected }, width);
if (drawn.pressed) { _selected = index; }
ImGui::PopID();

if (controls::treeGroupRow("Weapons", weapons.size(), _weaponsOpen, false, width).pressed) { _weaponsOpen = !_weaponsOpen; }
```

- **Only the row:** the caller walks its nodes, keeps which are open and selected, and gives each row its level and
  arrow. A row is the last item, so the caller takes its rect (for devbench). Each row needs its own ID, as
  `ImGui::PushID` of its node gives.
- **The name** is set in `treeIndent()` for each level, up to `TREE_MAX_INDENT_LEVEL`. It comes after an arrow column
  every row keeps, so the names of a level line up. The ranges `found` of the name are underlined.
- **After the name:** the `dot` follows it. A `tag` is a small outlined word at the row's right, with a `count` in the
  detail size before it. The name ends in an ellipsis before all of them.
- **The selected row** is the selected bar, any other a row under the ray. `show` scrolls a selected row into view where
  it is not whole in the shown rows, as after it is selected by other means.
- **A disabled row** is faded, with its arrow right, and is never pressed. It has the look of a row under the ray, so a
  help shown for it is seen to be its.
- **A group row** is muted: its arrow, its name, a rule, and the count of its nodes. A press is the caller's to open or
  close it.

## The title bar

```cpp
#include "core/imgui/controls/TitleBars.h"

const std::array crumbs{ controls::Crumb{ .text = "Menu" }, controls::Crumb{ .text = mod.name },
    controls::Crumb{ .text = page.name, .look = controls::CrumbLook::Current } };
const std::array buttons{ controls::TitleButton{ .name = "Close", .icon = controls::Icon::Cross },
    controls::TitleButton{ .name = "Help", .text = "?", .highlightText = firstRun ? "Help" : "" } };
const auto drawn = controls::titleBar({ .crumbs = crumbs, .buttons = buttons });
if (drawn.pressedCrumb) { goTo(*drawn.pressedCrumb); }
```

It returns the places of a pressed crumb, a pressed button and the button the ray is on.

- **The buttons** are from the bar's right edge, each an icon button as high as a control with its `icon` or its `text`.
  One with a `highlightText` stands out, as a Help a new player has to find: wider, with both texts in the important
  color, outlined, with a ring while pressed.
- **The crumbs** are in the theme's `titleFontSize`, with `»` between them. A `Link` is pressed, the `Current` one is
  not, and a `Selected` one is a solid accent fill. The `suffix` is said after the last crumb, dimmer, as " (filtered)".
- **The bar** takes its `height` and ends with a rule in the theme's `rule`.
- **Targets:** crumbs are `crumb` by their text, and buttons `titleButton` by their name.

The crumbs shorten to fit before the buttons, in this order:

1. With more than one crumb after the second, the ones between the second and the last become one `…`, which is not
   pressed.
2. The second shortens, down to two control heights. It keeps its width if `shortens` is false and others follow it.
3. The last ends in an ellipsis. The first is never shortened.

## The footer

```cpp
#include "core/imgui/controls/Footers.h"

const std::array buttons{ controls::FooterButton{ .label = "Discard", .disabled = !dirty },
    controls::FooterButton{ .label = "Save", .look = controls::ButtonLook::Primary, .disabled = !dirty || invalid } };
const auto drawn = controls::footer(pos, buttons);
if (drawn.pressed == 1) { save(); }
const std::array help{ controls::TextPiece{ .text = "Beam width: ", .color = colors.accent },
    controls::TextPiece{ .text = row.help, .color = colors.muted } };
controls::drawHelpText(help, drawn.left);
```

- **It returns** the place of the pressed button, -1 for none. It also gives `left`, the room for the caller's help
  line: from `space4` in to `space3` before the first button, as high as the footer.
- **The buttons** are `button`s at the footer's right in their order. The last is `space2` inside the right edge. They
  are `space3` apart, `buttonWidth` wide and in the middle of its `height`. A disabled one is drawn so and is not
  pressed.
- **The footer** is as wide as the room left and takes its `height` from `pos`, with a rule in the theme's `rule` over
  it.
- **`drawHelpText`** draws a help line's [pieces](#drawing) in a room, as `left`, in the middle of its height. The text
  is wrapped to the room's width in up to two lines of the current size, the body's. A text that needs more gets up to
  three in the theme's `detailFontSize`, the last cut with an ellipsis. What the line says, its marks and colors, is the
  caller's. It returns the box the text takes, empty for no words.

## Panes

A panel's body: a navigation pane with a header that stays and rows that scroll, a gap or splitter, and the content's
pane beside it.

```cpp
#include "core/imgui/controls/Panes.h"

if (controls::beginNavPane("Nav", NAV_WIDTH, height)) {
    const auto pos = ImGui::GetCursorScreenPos();
    controls::searchField("search", pos, controls::navRowWidth(NAV_WIDTH), _query);
    ImGui::Dummy(ImVec2(controls::navRowWidth(NAV_WIDTH), controls::SEARCH_FIELD_HEIGHT));
    if (controls::beginNavRows("NavRows", NAV_WIDTH, _showTop)) { drawRows(controls::navRowWidth(NAV_WIDTH)); }
    controls::endNavRows();
}
controls::endNavPane();
// the gap between the panes; draggable, it drags the navigation pane's width
const auto split = controls::paneSplitter("Split", _navWidth, MIN_NAV_WIDTH, MAX_NAV_WIDTH, height, onFlat);
_navWidth = split.width;
if (split.released) { keepNavWidth(_navWidth); }
if (controls::beginContentPane("Content", height, pageChanged ? std::optional(0.0f) : std::nullopt)) { drawPage(); }
controls::endContentPane();
```

- **Call each `end` whether or not its `begin` returned true,** as ImGui's `EndChild`. `endNavRows` and `endContentPane`
  record the scroll as a target's area: `target::TREE_AREA` and `target::PAGE_AREA` unless given another.
- **A navigation pane** is a child of the theme's `plate`, padded `space2`, its rows `space1` apart. The caller draws
  its header at the cursor and gives it its room with `ImGui::Dummy`.
- **Its rows** scroll under the header in `beginNavRows`. A row is `navRowWidth(paneWidth)` whether or not the scroll
  bar shows, as the pane is wider by the room of the selected bar's tip and the scroll bar. `showTop` scrolls them to
  their top.
- **The content's pane** fills the width left on its line. `scrollTo` sets its scroll in that frame: 0 as its page is
  another, or a place kept for a page.
- **The gap** is `paneSplitter`, `space4` wide and as high as the panes. Call it after the navigation pane and before
  the content's pane. One that is not `draggable` is only the gap, and returns the width it is given.
- **A `draggable` gap is a splitter.** A press on it drags the navigation pane's width by the cursor's travel, between
  the least and the most. A line in the `accent` is in its middle while the cursor is on it or the drag lasts. Give the
  width it returns to the navigation pane each frame, and keep it in the frame `released` is true, when the drag is let
  go.

## Targets

Where a panel's buttons, rows and options were in its last frame. devbench's
[`targets` action](../../devbench/README.md) tells them, so a test with the controllers asks for one by a key it knows
and points at it.

```cpp
#include "core/imgui/controls/Targets.h"

controls::targets().add("setting", setting.id, rowBox);
controls::targets().add("tree", mod.name, rowBox, pagePath);
controls::targets().addScroll("page");
```

- **A target** is a `kind` and a `key`, both texts, and a `path` where its key alone does not tell it, with its rect.
  The rect is the part its window shows, in the canvas's pixels from its top left, the space `pointer().state()` is in.
  A target its window does not show, as a row scrolled away, is not kept.
- **A scroll** is an `area`, how far its list is scrolled and how far it can be. `addScroll(area)` takes them from the
  window drawn. Give the two for a list in its own window.
- **A mod records** a row whose key is its own, by kinds it names and documents: a setting's row by its id, a tree's row
  by its node and path, a section by its text.
- **Recording** is off until devbench's first `targets` call, so a game with no test pays one check a target.
- **Each frame** drops the last one's, as the controls' frame begins. The layer gives each canvas its top left before
  its content. With two panels at once, a target does not say which canvas it is in.

The controls record themselves:

| Control | Recorded as |
| --- | --- |
| `button`, each of `dialogButtons` | `target::BUTTON` by its label |
| `drawList` | Its options as `target::OPTION` by their text, its action entry by its own, its scroll as `target::LIST_AREA` |
| `searchField` | `target::SEARCH`: `Field` while it is not edited, `Clear` while there is a query |
| `titleBar` | Its crumbs as `target::CRUMB` by their text, its buttons as `target::TITLE_BUTTON` by their name |
| [Controls with their label](#controls-with-their-label) | Each row that is shown as `target::ROW` by its label, or its `key` |
| [Panes](#panes) | Their scrolls as `target::TREE_AREA` and `target::PAGE_AREA`, or the areas they are given |

## Files

| File | What it has |
| ---- | ---------- |
| [`Controls.h`](Controls.h) | `controls::get()`: the theme, its packed colors, `Tone`, the thumbstick, Back, the press pulse, and what a control holds from frame to frame |
| [`Labelled.h`](Labelled.h) | The controls with their label, and the label alone |
| [`Text.h`](Text.h) | A line cut with an ellipsis, a text with a suffix, underlined ranges, and wrapped `TextPiece`s |
| [`TextRange.h`](TextRange.h) | `TextRange` and `TextAlign`, plain std, for game-free code without ImGui |
| [`Marks.h`](Marks.h) | The warning, error and info marks, the dot, the check, Reset and Undo, the arrows |
| [`Icons.h`](Icons.h) | `drawIcon` |
| [`Frames.h`](Frames.h) | A control's box and frame, outlines, a button's frame and ring, the step button, the selected bar, a row's look under the ray, a section's line, a tag, and where a popup opens |
| [`Buttons.h`](Buttons.h) | `button`, `iconButton` and the switcher |
| [`Dialogs.h`](Dialogs.h) | `beginDialog`, `dialogTitle`, `dialogText`, `dialogHighlight`, `dialogButtons`, and `beginRowPopup` |
| [`Sliders.h`](Sliders.h) | The slider |
| [`Choices.h`](Choices.h) | The stepper, the dropdown's box, and the list |
| [`TextInputs.h`](TextInputs.h) | The text input |
| [`SearchFields.h`](SearchFields.h) | The search field |
| [`TextSearch.h`](TextSearch.h) | `SearchQuery`, `FoldedName`, `matches` and `matchRanges`, plain std |
| [`Rows.h`](Rows.h) | Rows, headings, and a long list's rows |
| [`Tree.h`](Tree.h) | A tree's row, and the row of a group of its nodes |
| [`TitleBars.h`](TitleBars.h) | The title bar |
| [`Footers.h`](Footers.h) | The footer, and `drawHelpText` |
| [`Panes.h`](Panes.h) | The panes and the splitter |
| [`Targets.h`](Targets.h) | `controls::targets()`, for devbench |
