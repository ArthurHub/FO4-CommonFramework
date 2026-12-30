# Controller bindings

A VR controller binding tells a mod which hand and button to listen for and how to interpret the press.
Edit bindings in `Documents\My Games\Fallout4VR\Mods_Config\<ModName>\<ModName>.toml` and save the
file to apply changes while the game runs. The mod chooses which bindings it offers and their defaults.

An invalid binding falls back to the mod's default and writes a diagnostic to the [log](debug-config.md).
Invalid TOML syntax keeps all settings at their last valid values until you fix the reported line.

**[Change a binding](#quick-start)** · **[Binding keys](#binding-fields)** · **[Combine buttons](#chords)** ·
**[Keep the game from seeing a press](#suppressing-the-game-input)**

If your control also requires reaching into a zone, see [activation spheres](activation-spheres.md).

## Quick start

```toml
kOpenMenu = { hand = "offhand", type = "longpress", button = "grip" }
```

- **Change the hand:** `primary` (your weapon hand), `offhand` (the other one), or `any`.
- **Change the press:** `tap`, `press` (the moment it goes down), `longpress` (held 0.6 s), or `double`.
- **Change the button:** `trigger`, `grip`, `a` (A / X), `b` (B / Y), or `thumbstick` (pressed in).
- **Hold it longer:** add `duration = 1.2`.
- **Turn it off:** `kOpenMenu = { type = "none" }`. Deleting the line brings back the mod's default
  instead.

Upper or lower case doesn't matter in these words. `primary` and `offhand` follow the game's left-handed mode.

<a name="the-binding"></a>

## Binding fields

| Key          | What it is                                                                                    |
| ------------ | --------------------------------------------------------------------------------------------- |
| `hand`       | Which controller, see [Hand](#hand). Every type but `none` needs it                           |
| `type`       | How it is pressed, see [Type](#type)                                                          |
| `button`     | Which button, see [Button](#button). Every type but `axis` and `none` needs it                |
| `duration`   | Seconds. What it means depends on the type                                                    |
| `direction`  | For `axis`: which way the stick is pushed, see [Thumbstick](#thumbstick)                      |
| `axis`       | For `axis`: `thumbstick` when left out, or `trigger` / `grip`                                 |
| `threshold`  | For `axis`: how far it is pushed, 0 to 1, `0.85` when left out                                |
| `accelerate` | For `axis`: `false` keeps a held push repeating at one pace                                   |
| `modifier`   | A button held down at the same time, see [Chords](#chords)                                    |
| `suppress`   | `true` hides the button from the game, see [Suppressing the game input](#suppressing-the-game-input) |

A misspelled key or word, a key the type doesn't take, or a value of the wrong kind makes the binding
invalid. The log says which, and what fits there: `'thumbstik' is not a button, one of trigger, grip, a,
b, thumbstick, menu, system`.

### Hand

| Word             | Controller                                |
| ---------------- | ----------------------------------------- |
| `primary`        | Your weapon hand                          |
| `offhand`        | The other hand                            |
| `left` / `right` | That controller, whichever hand you use   |
| `any`            | Either: the hand that presses it fires it |

Prefer `primary` and `offhand` to `left` and `right`, so the binding follows left-handed mode. With `any`,
a mod can still accept only the hand that matters. A menu's Back takes the hand that points at the menu,
and a gesture takes the hand in its zone.

### Type

`duration` is in seconds. The number in brackets is used when you leave it out.

| Word        | Fires                                  | `duration`                                       |
| ----------- | -------------------------------------- | ------------------------------------------------ |
| `tap`       | On a quick press and release (< 0.3 s) |                                                  |
| `press`     | The moment the button goes down        |                                                  |
| `release`   | The moment it comes up                 | The longest hold that still counts (any)         |
| `longpress` | Once, when held long enough            | How long to hold (`0.6`)                         |
| `double`    | On the second of two quick presses     | The longest gap between them (`0.4`)             |
| `hold`      | Every frame while held                 | How long it is held before it starts (`0`)       |
| `touch`     | While your finger touches the button, pressed or not |                                    |
| `axis`      | When the stick is pushed               | Not used, see [Thumbstick](#thumbstick)          |
| `none`      | Never: the binding is off              |                                                  |

`click` also means `press`, and `holddown` means `hold`.

### Button

| Word         | Button                               |
| ------------ | ------------------------------------ |
| `trigger`    | Trigger                              |
| `grip`       | Grip                                 |
| `a`          | A / X, the lower face button         |
| `b`          | B / Y, the upper face button (`menu`) |
| `thumbstick` | The thumbstick, pressed in           |
| `system`     | System button                        |

### Thumbstick

```toml
kScrollUp = { hand = "primary", type = "axis", direction = "up" }
kAdjust = { hand = "primary", type = "axis", direction = "updown" }
```

- **Direction:** `up`, `down`, `left` or `right`. For an action that takes more than one way, use `any`,
  `updown` or `rightleft`. Its prompt in the game shows the stick with arrows around it.
- **Threshold:** how far the stick has to go, 0 to 1. `0.85` when left out.
- **Held, it repeats:** the second step comes after about a third of a second. The steps are twice as fast
  after 1 s, and four times as fast after 2.5 s. Letting go, or pushing another way, starts over.
- **One pace:** `accelerate = false` stops the steps from getting faster, for an action that must not run
  away, such as switching tabs.
- **Trigger or grip as an axis:** `axis = "trigger"` reads how far the trigger is squeezed, not the button:
  `{ hand = "right", type = "axis", axis = "trigger", direction = "up", threshold = 0.7 }`.

### Chords

A `modifier` is a second button that you have to hold down for the binding to fire. It is on the binding's
own hand, unless it names a `hand`:

```toml
kFastTravel = { hand = "primary", type = "press", button = "trigger", modifier = { hand = "offhand", button = "grip" } }
```

`modifier = { button = "grip" }` holds the grip of the same hand.

### Suppressing the game input

`suppress = true` hides the button from the game while the mod uses the binding, so the button doesn't
also do its normal action. The trigger that grabs a flashlight then doesn't also fire your weapon.

It is off by default, and works only where the mod applies it. Today that is an
[activation sphere](activation-spheres.md), while your hand is in its zone.

### Legacy INI syntax

Some mods moved their config from an INI file. The first time such a mod starts, it turns your old line
(`sOpenMenu = offhand longpress grip`) into the new form, so a binding you changed is kept.

## For mod authors

A binding is `input::InputBinding`, read from the config with `getInputBindingValue` and checked each
frame with `input::controllers().check(binding)`: [`src/vr/input/README.md`](../src/vr/input/README.md#config-driven-bindings).
Show it to the player with `vrui::appendBindingPrompt`, never a hard-coded button name:
[`src/vr/vrui/README.md`](../src/vr/vrui/README.md).
