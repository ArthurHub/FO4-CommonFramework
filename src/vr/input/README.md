# `vr/input/` — VR Controller Framework

The framework updates VR controller state, haptics and input suppression each frame. A mod uses
`f4cf::input` to read the current state, play a haptic pattern or keep the game from receiving a button
or axis input. To block a game action while leaving its input available, use
[game actions](../../core/actions/README.md).

**[Read a button or stick](#reading-input)** · **[Read a configurable binding](#config-driven-bindings)** ·
**[Play haptics](#haptic-feedback)** · **[Suppress input](#suppressing-input)**

## Components

| Class | Global | Purpose |
|-------|--------|---------|
| [`VRControllersManager`](VRControllersManager.h) | `input::controllers()` | Per-frame snapshot of both controllers, debounced: buttons, triggers, grip, thumbsticks, heading. |
| [`VRControllersHaptic`](VRControllersHaptic.h) | `input::haptics()` | Haptic feedback: sustained buzzes, a library of named patterns (double-click, ramps, heartbeat, ...), custom sequences. |
| [`VRControllersSuppressor`](VRControllersSuppressor.h) | `input::suppressor()` | Hides physical buttons and axes from the game and other mods, while your DLL still reads the raw press. |

[`core/input/`](../../core/input/) has the parts that are plain values, which a mod reads and edits on both runtimes:

- `InputBinding.h` (with `DISABLED_BINDING`) and its parser, `InputBindingParser.h`.
- `HapticPatterns.h`.
- `KeyCombo.h`: flat's key bindings, in Mods Config's `keyBinding` text (`"Ctrl+45"`), which
  `game::GameInput::wasPressed(combo)` matches.

OpenVR is vcpkg's when installed, otherwise the vendored SDK in [`external/openvr/`](../../../external/openvr/).

## Hands and buttons

| `Hand` | Which controller |
| --- | --- |
| `Primary` / `Offhand` | the player's dominant / non-dominant hand; left-handed mode is respected automatically |
| `Right` / `Left` | the physical one |
| `Any` | either |

With `Any`, a button query (`isPressed`, `isPressHeldDown`, ...) is true on either hand, and a suppression is on both.
An axis or heading reads the right controller, since no one controller is meant.

Most methods also accept a raw `vr::ETrackedControllerRole`. Buttons are OpenVR `vr::EVRButtonId`.

## Reading input

```cpp
#include "vr/input/VRControllersManager.h"
using namespace f4cf::input;

// In onFrameUpdate():
if (input::controllers().isPressed(Hand::Primary, vr::k_EButton_SteamVR_Trigger)) { /* just pressed */ }
if (input::controllers().isLongPressed(Hand::Offhand, vr::k_EButton_Grip)) { /* held past threshold */ }
if (input::controllers().isDoublePressed(Hand::Primary, vr::k_EButton_A)) { /* two taps */ }

vr::VRControllerAxis_t axis = input::controllers().getThumbstickValue(Hand::Primary); // .x / .y in [-1, 1]
float yaw = input::controllers().getControllerRelativeHeading(Hand::Primary);         // wand-directional movement
```

Press-state helpers (all debounced):

| Method | Fires when |
|--------|-----------|
| `isPressed` | the frame the button goes down |
| `isPressHeldDown(…, minHold)` | held this frame (optionally past a minimum duration) |
| `isReleased(…, maxHold)` / `isTap` | the frame it goes up (`isTap` = only if held briefly, < 0.3s) |
| `isLongPressed(…, duration)` | held past a threshold (fires once) |
| `isDoublePressed(…, maxInterval)` | second of two presses within the interval |
| `isTouching` | capacitive touch without a press |

### Thumbstick steps

`isThumbstickPressed(hand, Direction)` and `getThumbstickPressedDirection` turn a push of the stick into up, down, left
or right steps. `isAxisPressed` and `getAxisPressedDirection` do it for any axis. The steps repeat while the stick is
held, and speed up:

- **First step:** a fresh push past `threshold` steps at once, whatever the cooldown, so quick flicks are never dropped.
- **Repeat:** the first comes after `max(cooldown, 0.35s)`, so a short flick is one step. Then one comes every
  `cooldown`, halved after 1s and quartered after 2.5s of holding. `accelerate = false` keeps it at `cooldown`.
- **End of the hold:** the stick falls below 0.7 × `threshold`, is pushed another way, or is not checked for 0.25s. The
  next push is a fresh one.
- **Direction:** a push is read along its dominant component, the same for every caller.

All callers of one controller axis share one repeat ([`AxisRepeat`](AxisRepeat.h)). A step that one caller takes starts
the wait for all of them. A step a caller doesn't accept (it asks for `Up`, the stick is pushed right) is left for one
that does. A check reports at most one step, so a mod that updates less often than the fastest rate steps at its own
rate.

### When another mod changes the controller state

The poll goes through the shared `IVRSystem` vtable. So a mod that rewrites the state for every reader, for example to
remap the trigger from one hand to the other, changes what you read too. If that mod has an API with the physical
values, restore them with `input::controllers().setControllerStateAdjuster(fn)`. It runs `fn(role, state)` on each
physical controller's polled state, before press tracking. There is one adjuster at a time. Pass an empty function to
clear it.

## Config-driven bindings

When the player should choose the hand, the button and the kind of press, don't hard-code an `isPressed` or
`isLongPressed` call. Describe the binding as data, an [`InputBinding`](../../core/input/InputBinding.h), and ask
`input::controllers().check(binding)`.

**1. Put it in the TOML** as an inline table, here the key `kOpenMenu` in `[Controls]`:
`{ hand = "offhand", type = "longpress", button = "grip" }`.

**2. Read it** with `ConfigBase`'s `getInputBindingValue(config, section, key, default)`. A missing key gives your
default. So does a malformed value, with a warning that names the wrong word (the same pattern as `getTransformValue`
and `getHandPoseValue`):

```cpp
// In your Config's loadConfigInternal(const toml::table& config):
openMenuBinding = getInputBindingValue(config, "Controls", "kOpenMenu",
    InputBinding{ Hand::Offhand, ActivationType::LongPress, vr::k_EButton_Grip });
```

**3. Check it** each frame. This example builds the binding in code, which shows its fields:

```cpp
#include "vr/input/VRControllersManager.h"
using namespace f4cf::input;

InputBinding openMenu;
openMenu.hand = Hand::Offhand;
openMenu.type = ActivationType::LongPress;   // Press / Tap / HoldDown / Release / DoublePress / Touch / AxisDirection / Disabled
openMenu.button = vr::k_EButton_Grip;
openMenu.duration = 0.6f;                     // meaning depends on `type`; 0 = per-type default
openMenu.modifier = InputModifier{ vr::k_EButton_SteamVR_Trigger };       // optional chord on the same hand
// openMenu.modifier = InputModifier{ vr::k_EButton_Grip, Hand::Offhand }; // ...or pin it to a specific hand

// In onFrameUpdate():
if (input::controllers().check(openMenu)) { /* binding triggered */ }
```

- **The method:** `check()` calls the read method above that matches `type`.
- **An axis binding** (`AxisDirection`) uses `axis`, `direction`, `threshold`, `cooldown` and `accelerate` instead of
  `button`. A `direction` of `Direction::Any`, `UpDown` or `RightLeft` accepts a push either way it names, and its
  prompt shows the stick moved, not pushed. The getters that report a pushed direction only ever return the four single
  ones.
- **The `modifier`** is optional and must be held down for the binding to fire. It is on the binding's own hand unless
  `InputModifier::hand` names another.

### Binding syntax

| Key | For |
| --- | --- |
| `hand`, `type` | every binding |
| `button` | a button type |
| `direction`, optional `axis` (the thumbstick when left out) | `type = "axis"` |
| `duration` or `threshold`, `suppress`, `modifier = { button = .., hand = .. }` | optional |

- `{ hand = "primary", type = "press", button = "trigger" }`
- `{ hand = "primary", type = "axis", direction = "up" }`
- `{ hand = "right", type = "axis", axis = "trigger", direction = "up", threshold = 0.7 }`

The [input-binding guide](../../../docs/input-binding.md#binding-fields) has every key and word.

**To disable a binding,** set it to `{ type = "none" }`. It reads as a `Disabled` binding whose `check()` always returns
`false`, and no warning is logged. A *missing* key is different: it falls back to the code default, while `none` is an
explicit "off".

### Bindings that match either hand

A binding of `Hand::Any` fires on either hand: `check(binding)` checks both. A modifier with no hand of its own is then
checked on the hand that fires.

For an action that belongs to one hand, such as the hand that points at a UI, ask `check(binding, hand)`: whether it
fires on that hand. A binding of the other controller never does.

```cpp
// Back: a tap of the grip of whichever hand points at the menu
InputBinding back{ .hand = Hand::Any, .type = ActivationType::Tap, .button = vr::k_EButton_Grip };
if (pointingHand && input::controllers().check(back, *pointingHand)) { /* back */ }
```

### Showing a binding

Don't write the button's name in a string literal: it goes stale as soon as someone edits the config.
`vrui::appendBindingPrompt(spans, binding)` ([`BindingPrompt.h`](../vrui/BindingPrompt.h)) turns an `InputBinding` into
a text-panel span with the icon of the button it resolves to. The system button has no icon, so it falls back to words.

### Parsing it yourself

[`InputBindingParser.h`](../../core/input/InputBindingParser.h) works without `ConfigBase`. Parsing is case-insensitive.

- `parseInputBindingTable` reads the inline table, and `inputBindingTomlText` writes it back, for a UI that rebinds and
  saves with `saveConfigValue`.
- `parseHand` / `parseActivationType` / `parseButton` / `parseAxis` / `parseDirection` read single words.
- `handName` / `activationTypeName` / `buttonName` / `axisName` / `directionName` / `buttonNames(mask)` give the
  config's words, for logs and messages that should read like the config.
- `parseInputBinding` reads the text form of a mod's INI config, `"offhand longpress grip 0.6 +trigger"`, which the INI
  import moves to the table.

## Haptic feedback

`input::haptics()` plays a buzz or a shaped pattern on either controller, so different operations feel different. The
pattern library is loosely modeled on the Apple Watch's.

```cpp
#include "vr/input/VRControllersHaptic.h"
using namespace f4cf::input;

// Simple: constant intensity (0..1) sustained for a duration.
input::haptics().trigger(Hand::Primary, 0.1f /*sec*/, 0.3f /*intensity*/);

// Named pattern from the library; optional scale softens/strengthens the whole pattern.
input::haptics().trigger(Hand::Primary, HapticPattern::Success);
input::haptics().trigger(Hand::Offhand, HapticPattern::Tick, 0.6f);

// Custom pattern: keyframed segments { duration sec, start intensity, end intensity }.
// Intensity is lerped across each segment; zero-intensity segments are silent gaps.
constexpr HapticSegment chargeUp[] = { { 0.4f, 0.1f, 1.0f }, { 0.1f, 0.0f, 0.0f }, { 0.05f, 1.0f, 1.0f } };
input::haptics().trigger(Hand::Primary, chargeUp);

input::haptics().stop(Hand::Primary);   // cut playback; stopAll() for both hands
input::haptics().isPlaying(Hand::Primary);
```

| Patterns | For |
| --- | --- |
| `Tick` / `Click` / `DoubleClick` / `TripleClick` | taps |
| `Success` / `Warning` / `Error` / `Notification` | outcome signals |
| `Start` / `Stop` / `RampUp` / `RampDown` | shaping a continuous operation |
| `Heartbeat1` / `Heartbeat2` / `Heartbeat3` | heartbeats |
| `Buzz` / `MidBuzz` / `LongBuzz` | plain buzzes |

[`HapticPatterns.h`](../../core/input/HapticPatterns.h) has the intended use of each. To tweak one, start from the
keyframes `getHapticPattern(p)` gives.

A new trigger on a hand replaces whatever was playing on it. Main thread only.

> **Why patterns need a per-frame engine:** the game's legacy `IVRSystem` has one haptic call,
> `TriggerHapticPulse(device, axis, microseconds)`. It is a one-shot pulse capped at ~4ms, with a 5ms re-trigger
> lockout. Its microseconds are effectively *intensity* (duty cycle within a frame), not duration. So `input::haptics()`
> fires a pulse every frame at the pattern's current intensity, which makes the duration, ramps and multi-taps. It
> scales the pulse to the measured frame delta, so an intensity feels the same at 70, 90 or 120fps.

## Suppressing input

This hides a button from the game and every other mod. Your DLL keeps reading the real hardware, so you can detect a
press and decide, per frame, whether to swallow it. To stop one thing the button does and leave its other uses, block
the [game action](../../core/actions/README.md) in its place.

```cpp
#include "vr/input/VRControllersSuppressor.h"
using namespace f4cf::input;

// Claim the primary trigger for your mod (game stops seeing it; you still do):
input::suppressor().suppress("MyMod", Hand::Primary, vr::k_EButton_SteamVR_Trigger);

// ... later, give it back:
input::suppressor().release("MyMod", Hand::Primary, vr::k_EButton_SteamVR_Trigger);
// or drop everything this owner suppressed:
input::suppressor().release("MyMod");
```

Suppression is **owner-keyed**: every call carries a `std::string_view key`. A key only undoes its own suppression, and
a button is hidden while any owner hides it (the *union* of all owners). So independent subsystems never fight over a
button.

| Call | What it does |
| --- | --- |
| `suppressAll` / `setAllSuppressed` / `setAllAxesSuppressed` | Several at once, per hand; the first two also for both hands. |
| `isSuppressed(hand, button)` | Whether anyone hides it. |
| `isSuppressedBy(key, …)` | Whether that owner does. |
| `reset()` | Wipes every owner. The framework uses it on save reload. |
| `setAxisInverted(key, hand, axis, true)` | Makes the game read the axis's `.x` and `.y` negated. |

Inverting is owner-keyed too, and `release(key)` and `reset()` drop it. An axis inverted by several owners is inverted
once, and a suppressed axis stays zero. [`game::WandMovement`](../game/WandMovement.h) uses it on the offhand stick.

### Suppression lifecycle and ownership

- **Main thread only** for `suppress` / `release` / `reset`. The hook runs on the OpenVR polling thread and reads only
  the atomic per-hand mask; all owner bookkeeping is main-thread.
- **Never call F4SE / FO4-CommonLib from the hook.** Decide on the main thread, flip a key.
- Suppression is **persistent** until released. It does not auto-clear per frame.
- Analog-backed buttons (trigger / grip / thumbstick-click) auto-suppress their backing `rAxis` too, so the game can't
  re-derive the press.

### How the hook works

`VRControllersSuppressor` hooks `IVRSystem::GetControllerState[WithPose]` (vtable slots 34/35). The game and other mods
see the filtered state.

- **Your own reads** are raw because `VRControllersManager` wraps its poll in a `SelfControllerReadScope`, a
  thread-local marker the hook recognizes. A return-address or caller-module check would break when another mod hooks
  the same slots outside yours: every call then arrives through that mod's trampoline, so the return address always
  points at *it*.
- **When it goes in:** at the frame start after an owner first suppresses or inverts something, not at game load. For
  example, the ImGui pointer does so as its ray first reaches a panel. Until then the game's polls do not pass through
  your DLL. Once in, the hook stays.
- **The patch** is one pointer store per slot, made on the game thread while the polling thread may be reading the slot.
  So a poll runs the original or the hook, never a half-written pointer.
- **The log line** is "IVRSystem vtable hook installed (slots 34/35)".

Deep dive: `knowledge-base/commonframework_vr_input_suppression.md` in the modding reference library.
