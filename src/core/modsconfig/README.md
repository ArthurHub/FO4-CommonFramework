# `core/modsconfig/` — Mods Config FO4 client

[Mods Config FO4](https://github.com/ArthurHub/FO4-Mods-Config) displays settings declared in your mod's
`spec.json`. Use the native client when the page needs to show live state, call mod functions or
preview settings. The [client header](ModsConfigFO4Api.h) detects `ModsConfigFO4VR.dll` in VR and
`ModsConfigFO4.dll` on flat.

**[Register the client](#one-client-per-mod)** · **[Expose functions, states and events](#client-api)** ·
**[Preview settings](#live-preview-of-the-config)** · **[Show overrides](#overrides-the-menu-shows)** ·
**[Validate the spec](../../../tools/config-spec-check/README.md)**

## One client per mod

At F4SE's `kPostLoad`, [`ModBase`](../ModBase.cpp) registers the client under the name passed to its
constructor. Match `modName` in the spec to that name (`Version::PROJECT` in the template).
The display name can contain spaces. If the menu is absent the mod continues with its own config.
Set `Settings::modsConfigClient` to `false` to opt out.

Start from the [template spec](../../../mod-template/data/mod/ModsConfigFO4/Config/MyMod/spec.json).
Run the [spec checker](../../../tools/config-spec-check/README.md) against your shipped TOML after changing
a key or default. For a dual-runtime mod, check both `--game vr` and `--game flat`.

The framework gives every spec these:

- **`modVersion`** is the version string passed to `ModBase` (`Version::NAME` in the template).
  Show it with `{clientState:modVersion}` or test it in a `clientState` condition.
- **`configFile`** is a client state with the absolute path of the config file the mod loaded
  (`ConfigBase::getConfigFilePath()`). Use it when the mod switches files at runtime, as FRIK loads `FRIK_FOLVR.toml`
  with Fallout London VR. The spec's file takes its path from the state, so the menu edits the file the mod loaded:

  ```json
  "main": { "format": "toml", "root": "myGames", "path": "Mods_Config/FRIK/FRIK.toml", "pathFromClientState": "configFile" }
  ```

- **`openDevLayoutFile`** is a VR-only function that opens the [VR UI dev layout](../../vr/vrui/README.md#development-layout)'s
  file on the desktop, in Windows' default editor for `.ini` files. The file exists once the dev layout is saved on and
  a VR UI was shown since. A press before that answers why. A spec's button enables it with the toggle:

  ```json
  {
    "type": "button",
    "text": "Dev layout file",
    "buttonText": "Open",
    "icon": "window",
    "action": { "type": "CallNativeFunction", "function": "openDevLayoutFile" },
    "enabledWhen": { "setting": "bVRUIDevLayout:Debug", "equals": true }
  }
  ```

- **The menu's language:** the mod's `common::Texts` load in the language of the menu's texts: the game's, or the one
  the player picked in the menu. It wins over the language the mod's own load gives. The texts load again when the
  player picks another, told by the menu's `LanguageChanged` event. This needs a menu of API version 3. With an older
  one, or none, the load's language stays.

Rules for the connection:

- **Menu version:** `Settings::modsConfigMinVersion` is the oldest menu API the mod works with, 1 by default. Before
  using something newer, check `ModsConfigFO4Client::get().apiVersion() >= 2`. Raise the setting only if the mod can't
  work at all with an older menu: it then isn't connected to one, and logs a warning.
- **One client per name:** if the mod connects a client of its own under its name first, the menu refuses the
  framework's, with a warning in the menu's log. The mod then gets none of the above.

## Client API

Add what the menu calls to `mods_config::api::ModsConfigFO4Client`, in C++, at any time. What you add before `kPostLoad`
is given to the menu as the client connects. When the menu is absent, the callbacks stay idle.

```cpp
#include "core/modsconfig/ModsConfigFO4Api.h"

using namespace mods_config::api;
auto& modsConfig = ModsConfigFO4Client::get();

// a function that a button of the config spec runs: { "type": "CallNativeFunction", "function": "calibrate",
// "params": { "samples": 30 } }. Its message is the result in the menu's help line
modsConfig.addFunction("calibrate", [](const Params& params) {
    const float height = measureHeight(params.getInt("samples", 10));
    return FunctionResult{ .done = true, .message = std::format("Done: {:.2f} m.", height) };
});

// a state that a condition of the config spec asks: { "clientState": "calibrating", "equals": false }
modsConfig.addState("calibrating", [] { return std::optional<Value>(isCalibrating()); });

// a state that a setting of the config spec is kept in: "storage": { "clientState": "pipboyType" }. The
// setter applies the value in the mod as the menu changes it
modsConfig.addState("pipboyType", [] { return std::optional<Value>(pipboyType()); },
    [](const Value& value) { setPipboyType(std::get<int>(value)); });

// the options of a choice with "listFromClientCallback": true, by the setting's id
modsConfig.addOptions("preset", [] { return std::vector<Option>{ { .value = std::string("default"), .text = "Default" } }; });

// an entry of the quick launch section and the function a press runs, by its name, which a button
// can run too. A function that opens the mod's own UI minimizes the menu, and the mod shows it again
// as the UI closes
modsConfig.addQuickLaunch("openPipboyConfig", { .text = "FRIK: Pip-Boy", .help = "Moves the Pip-Boy on your wrist.", .buttonText = "Place" },
    [&modsConfig](const Params&) {
        if (!isSkeletonReady()) {
            return FunctionResult{ .done = false, .message = "The body is not ready yet." };
        }
        openPipboyConfig([&modsConfig] { modsConfig.restoreMenu(); });
        modsConfig.minimizeMenu();
        return FunctionResult{ .done = true };
    });

// a quick action: a function that does its work, whose message the help line tells
modsConfig.addQuickLaunch("recalibrate", { .text = "Recalibrate", .help = "Measures your height again.", .buttonText = "Run" },
    [](const Params&) { return FunctionResult{ .done = true, .message = "Calibrated." }; });

// the menu's events, and the page of the config spec that is shown; LanguageChanged tells the menu's language(), "de"
modsConfig.subscribeToMenuEvents([](const MenuEventType event, std::string_view pageId) { /* ... */ });
const bool spheresShown = modsConfig.shownPage() == "spheres";

// what the ray is on: the id of its row, then of each section or activation sphere it is in, innermost first
modsConfig.subscribeToPointing([](const std::vector<std::string>& ids) { /* ... */ });
const bool zonePointed = modsConfig.isPointedAt("holsterZones");
// an activation sphere lights by itself while the ray is on its rows: see the game README's Activation spheres

// the mod's wrist button opens its settings in the menu, on a page by its id
modsConfig.openMenu("body");

// the mod's own UI hands an edit back to the menu as a pending value, by the setting's id, which
// the menu's Save writes
modsConfig.setPendingValue("fScale:Main", 1.5f);
```

Adding to it:

- **Names** of functions, states and options are registered once: the first stays. A quick launch
  entry adds its function, under its name.
- **A function returns at once.** Longer work goes on after it, and a state tells the rows that it runs.
- **A state's setter** applies what the menu gives it: each preview of a `live` setting, its Discard, and the value a
  Save wrote. It doesn't persist. A mod that keeps the value writes it from `subscribeToSaves`. A state with no setter
  is for a `readOnly` setting.
- **`subscribeToChanges` / `subscribeToSaves`** tell each change of a `live` setting and what each Save wrote. Use them
  for what the overrides don't cover ([live preview](#live-preview-of-the-config)).
- **Game thread:** everything runs on it. A callback that throws or faults cuts the mod's client off
  until the game restarts.

Controlling the menu:

- **`minimizeMenu` / `restoreMenu`** move the menu aside and back, from any flow of the mod.
  `restoreMenu` does nothing unless the menu is minimized.
- **`closeMenu`** closes the menu as the player's Exit does. With unsaved changes it asks first, and `closeMenu(true)`
  drops them. It needs a menu of API version 2, and does nothing on an older one.
- **`setPendingValue`** hands an edit of the mod's own UI to the menu as a setting's pending value, in its valueType, so
  the menu's Save writes it. Apply the value in the mod before you hand it over.
  - The menu takes it while it shows the mod, shown or minimized. It doesn't take it from a `subscribeToChanges` or
    `subscribeToSaves` handler.
  - A `live` value comes back during the call, marked `handedOver`. The live preview records that with no reload, so a
    mod can hand over a value every frame.
- **`api()`** is the menu's interface, for what the class doesn't wrap. It is null until connected.

The calls, what may pass between the DLLs and the versions are in the client header and the menu's
[Native API](https://github.com/ArthurHub/FO4-Mods-Config/blob/main/docs/design/architecture.md#native-api).

## Live preview of the config

A `live` setting kept in the mod's own config file is previewed without any code of yours, if the mod reads the value on
each load. A value read only at startup doesn't preview, so its setting says `restart`.

`ConfigPreviews`, which `ModBase` subscribes to the client, turns the menu's changes into
[session overrides](../config/README.md#session-overrides). Their owner is `modsConfigF4SEName()`: `ModsConfigFO4VR` in
VR and `ModsConfigFO4` on flat.

| In the menu | What happens to the override |
|-------------|------------------------------|
| A preview | It is set for the value's path (`Main` and `fScale` for `["Main", "fScale"]`), and the config reloads as for a change of the file. |
| A Discard | It is cleared, and the file's value applies again. |
| A Save | Those of what it wrote are cleared, with one reload that reads the file. |
| A change the mod handed over (`handedOver`, from its own `setPendingValue`) | It is set or cleared with no reload. The mod has the value already, and its values not handed over yet stay. |

The overrides of devbench and the mod's API callers stay. A setting of another file or of the game is the mod's to
handle, through `subscribeToChanges` and `subscribeToSaves`.

## Overrides the menu shows

Another caller can override a value for the session, as another mod does through the mod's API. A change of its setting
in the menu then does nothing until the override ends. The menu marks the row and names the owner and the value in
effect.

For settings kept in the mod's config file, `ConfigPreviews` tells the menu through the client's `addOverrides`. It
answers with every override of the setting (`getConfigOverrides(section, key)`), the one in effect first: the owner's
name, as the caller gave it, and the value in the setting's type. It leaves none out, and the menu drops its own
previews, under its name.

A mod with overrides of its own, outside the config, adds a source the same way:

```cpp
modsConfig.addOverrides([](const Setting& setting) {
    return setting.id == "fScale:Main" && g_scaleLocked ? std::vector<Override>{ { .owner = "Photo mode", .value = 1.0f } } : std::vector<Override>{};
});
```

## Vendored header

`ModsConfigFO4Api.h` is the menu's client header, copied verbatim from its `src/api/`: never edit or reformat it here.
It holds the interfaces between the DLLs and the C++ client over them, compiled into the mod. It has its own include
guard, so a mod with its own copy compiles with both.
