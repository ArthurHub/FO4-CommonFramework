# `core/config/` — TOML config with hot-reload

Namespace: `f4cf` (`ConfigBase`) and `f4cf::config` (the parts it is made of)

`ConfigBase` loads your mod's TOML file and loads it again whenever it changes on disk. It also:

- saves values without touching the file's comments or layout,
- moves a player's file to the version the mod ships,
- holds session overrides, which preview a value without writing it.

For the starter code (a `Config` class, a read, a subscriber), see the
[`src/` quick start](../../README.md#the-config-derive-from-configbase). This page holds the rules.

[Read a value](#reading-values) · [Save](#saving) · [React to a change](#loads-and-their-threads) ·
[Override for the session](#session-overrides) · [Change the shipped file](#version-migration) ·
[Move from INI](#ini-import) · [Source files](#files)

> Part of the [FO4 Common Framework](../../README.md) source tree.

## The file

**Location.** `ConfigBase(name, resourceId)` uses the default path,
`%USERPROFILE%\Documents\My Games\Fallout4VR\Mods_Config\{ModName}\{ModName}.toml`. A flat build uses
`My Games\Fallout4`. The other constructor takes a path of your own.

**First run.** The shipped default is embedded in the DLL as RCDATA (resource 101, `IDR_CONFIG`). The framework writes
it to disk on first run.

**Broken TOML.** A player in the middle of an edit, or a string without its quotes, can leave a file that is not TOML:

- The log names the line and what is wrong.
- The values loaded before stay. If none were loaded yet, the embedded default's apply.
- The file is never written over, and a save refuses it.
- The watcher doesn't parse it again until it changes.

**Another file at runtime.** `switchConfigFile(path)` moves the config to another file, as FRIK does for Fallout London
VR. It stops the watch, loads the new file as `load()` does (created, imported from its INI or updated as needed) and
watches it. The new file's values are not merged over the old file's. Session overrides stay.

**Paths in code.** `config::myGamesPath()` is the folder of the build's game in `My Games`, which `MY_GAMES_FOLDER`
names. `config::modsConfigPath()` is the `Mods_Config` folder in it. Both are looked up on their first call.

## Reading values

`config[SECTION]["key"].value_or(default)` gives the default for a key that is missing or of another type. toml++ reads
an integer as a float and as a bool.

In the shipped file, write a float with its decimal point and a string in quotes. Put a Windows path in single quotes,
which have no backslash escapes.

A key's type prefix names its form. These forms have a reader:

| Prefix | Form | Reader |
|--------|------|--------|
| `a` | An array. A list of names is an array of strings. | `getStringListValue` |
| `t` | A transform, `{ pos = [x, y, z], rot = [heading, roll, attitude], scale = s }`, rotation in degrees | `getTransformValue` |
| `c` | A color, `{ rgb = [r, g, b], alpha = a }` in 0..255 | `getColorValue` |
| `h` | A hand pose, `{ thumb = [prox, mid, dist, splay], index, middle, ring, pinky, palm = [pitch, yaw] }` | `getHandPoseValue` |
| `k` | A controller binding, `{ hand = "offhand", type = "tap", button = "grip" }` ([`docs/input-binding.md`](../../../docs/input-binding.md)) | `getInputBindingValue` |
| `s` | Flat: a keyboard shortcut the mod reads, `"Ctrl+Shift+45"` | `getKeyComboValue` |

- **Missing parts:** in a transform, a missing key is no move, no rotation or a scale of 1. In a color, it keeps the
  default's channels. In a hand pose, a missing finger is zeros.
- **Shortcuts** are in the form Mods Config's `keyBinding` row writes: the modifiers, the codes held, then the key's
  F4SE code. `""` is no key. The reader also takes a code alone, in an `i` key.
- **Nested values:** a section and a key are TOML dotted keys (`config::ConfigKey`).
  `saveConfigValue("Main", "hand.x", 1.5f)` saves `x` in `[Main.hand]` or in Main's inline table `hand`. Overrides,
  `getConfigValue`, the readers and devbench take them the same way. Put a name with a dot in it in quotes
  (`"\"my.key\""`).

The `[Debug]` section's keys are in [`docs/debug-config.md`](../../../docs/debug-config.md): log level and pattern, flow
flags, one-shot dumps and inventory requests, debug draw and scene depth.

## Saving

Save with `saveConfigValue` or `saveConfigValues`. Only the values change in the file: its comments and layout stay
(`common::TomlEditor` does the edit).

- **Save several values in one call.** Each save reads and writes the whole file. Override `save()` and make one
  `saveConfigValues` call there, rather than a `saveConfigValue` per value. It takes the keys of one section, or
  `config::ConfigEntry` values of any sections.
- **Unchanged values are skipped.** The framework doesn't write or log a value the file already holds. If the file holds
  them all, it isn't written.
- **Text takes the type in the file.** `"1.250"` over a float is saved as the float 1.25. Text that is not of the key's
  type is not written.
- **One-shot arrays** are cleared by saving their new TOML text: `saveConfigValue(section, key, "[]")`.
- **Your own save is not loaded back.** The watcher loads the file only when its content is not what the mod last loaded
  or saved. A write that doesn't go through `ConfigBase` therefore counts as someone else's, and is loaded.

`getConfigValue` and the DebugAdjuster's field mode load no values, so they read no disk. They use that kept content,
parsed once after each load or save.

## Loads and their threads

To react to a load, subscribe with `subscribeForConfigChangedEvent`. `ModBase` calls the subscribers on the game thread
at the start of the next frame, once for all the loads since the frame before.

- **What counts as a load:** a change on disk, an override, `reload()`, and the load when a game session starts.
- **Named keys:** a subscriber can name config keys, each a value or a whole section or table. It is then called only
  for a load that changed one of them, and gets the ones that did. Each load is compared with the one before. The first
  load changes nothing.

`loadConfigInternal()` can run off the game thread, so only read values in it. Where it runs depends on what caused the
load:

| Load | Where the values are applied |
|------|------------------------------|
| A change on disk, with the frame hook (`setupMainGameLoop`) | The game thread, at the start of the next frame |
| A change on disk, without the frame hook | The watcher's thread |
| A session override | The caller's thread |

The watcher's thread always reads and parses a changed file. With the frame hook, `ModBase` calls
`applyFileChangesOnFrame()` before the first load, and `notifySubscribersOfReload()` applies the change. The members
then never change while the game thread reads them.

Loads run one at a time: `_loadMutex` is held from the read of the file to the end of `loadConfigInternal()`. With the
frame hook, a change on disk takes it twice, once for the read and once to apply the values.

## Session overrides

`setConfigOverride(s)` puts a value in place of the file's until `clearConfigOverride(s)`. It is never written to the
file. Setting or clearing several in one call costs one reload.

- **Owners.** The first argument of each call names the override's owner, and an owner clears only its own. With two
  owners on one key, the one set last applies. When it is cleared, the other applies again.

  | Who sets it | Owner |
  |-------------|-------|
  | The devbench tool | `devbench` |
  | Mods Config FO4's live preview | Its F4SE plugin name, `modsConfigF4SEName()`: `ModsConfigFO4VR` in VR, `ModsConfigFO4` on flat |
  | A caller of a mod's API | The caller's name, passed on by the mod |

- **Types.** A set takes each value in the type the file has for its key and keeps it as it applies: `no` over a bool is
  `false` (see `config::appliedText`). `getConfigValue` and `getConfigOverrides` give that value back.
- **Refused values.** One bad value refuses the whole set, and the call's `std::expected` error says why. A value is bad
  when it is not of the type, its key is not a TOML key, or the key is under a value that is not a table.
- **Previews are cheap.** A set loads the kept content of the file and reads no disk, so it can run many times a second.
  A clear reads the file.
- **No reload:** `reload = false` on a set or a clear only records the change, and no subscriber is told. Use it when
  the members have the values already, as when a mod's own UI hands its edits to Mods Config FO4. It costs a few
  lookups, so it can run every frame.
- **Reading them:** `getConfigOverrides()` gives the override that applies for each key.
  `getConfigOverrides(section, key)` gives every owner's override of one key, the one that applies first, as Mods Config
  FO4 shows them.
- **One key, one override:** they are kept by `ConfigKey::canonical()`, so two spellings of one key's path are one
  override.
- **Logging:** only a key its owner did not override before is logged at info and is a `config.override`
  [devbench event](../devbench/README.md#events).

## Version migration

The `[Debug] iVersion` key versions the file. Bump `iVersion` whenever the shipped file changes. When the shipped value
is higher than the player's, `ConfigBase` updates the player's file:

1. It takes the shipped config and puts the player's values in it, for the keys it still has with a value of the same
   type (`config::migrateValues`).
2. It calls your `updateConfigToLatestVersionCustom`, for what changed type or name.
3. It keeps the old file as `{name}_backup_v{N}.toml`, where `N` is its version, and writes the new one.

## INI import

A mod that moved its config from INI to TOML keeps its players' values. When there is no `{name}.toml` but a
`{name}.ini` is beside it, the load does this:

1. It writes the INI as `{name}.toml` at version 0 (`config::iniToToml`, and `config::importIniFile` for the files).
2. It keeps the INI as `{name}_backup_v{N}.ini`, where `N` is the INI's own version.
3. The [version migration](#version-migration) takes the file to the default's version, and keeps the version 0 file as
   `{name}_backup_v0.toml`. In `updateConfigToLatestVersionCustom(0, ...)`, move what your TOML config changed from the
   INI.

How the values are read:

- **A key the default has** takes the default's type, read by SimpleIni's getter of that type. It is what the mod read
  from the INI: `"yes"` is a bool and `"0x10"` an integer.
- **Names** match regardless of case, as SimpleIni matched them.
- **A transform** is the table of the INI's `x,y,z;heading,roll,attitude;scale`.
- **A binding and a hand pose** are the tables of the INI's binding line and of a pose's 22 numbers
  (`input::inputBindingTomlText`, `config::handPoseTomlText`).
- **A changed prefix:** an INI key the default has only with another type prefix (`sOpenButton` for `kOpenButton`) is
  read as that key.
- **Any other value** is a string.

## Files

| File | Contents |
|------|----------|
| [`ConfigBase`](ConfigBase.h) | The base class a mod's config derives from: load, watch, save, overrides, subscribers, migration. |
| [`ConfigReaders`](ConfigReaders.h) | The readers of values that are text or tables, those [above](#reading-values) and `loadWandActivationConfig`. |
| [`OffsetsFiles`](OffsetsFiles.h) | Loading and saving the offsets JSON files (`loadOffsetsFromFilesystem`, `saveOffsetsToJsonFile`, ...). |
| [`DebugSection`](DebugSection.h) | The values of the `[Debug]` section, read as `config->debug`, and `DebugAdjustTarget`. |
| [`ConfigFile`](ConfigFile.h) | The file as the mod last loaded or saved it, which decides whether a change on disk is someone else's. |
| [`ConfigValue`](ConfigValue.h) | A typed value, and the type a value given as text takes. |
| [`Overrides`](Overrides.h) | The session overrides with their owners, under their own lock. |
| [`ReloadSubscribers`](ReloadSubscribers.h) | The subscribers to a reload, and which keys a load changed. |
| [`ConfigMigration`](ConfigMigration.h) | The move of a user's values into a newer config, and the INI import. |
| [`ValueParsers`](ValueParsers.h), [`OffsetsJson`](OffsetsJson.h) | The forms of a transform, hand pose, color and list of names, and the offsets JSON. |

`ConfigBase` derives from `ConfigReaders` and `OffsetsFiles`, so your config calls their functions by name.

`ConfigBase`, `ConfigReaders`, `OffsetsFiles` and `DebugSection` are tested in `tests/linked/`. The rest is plain std
and toml++, unit tested in `tests/`.

toml++ is compiled once, into the framework (`core/common/TomlImpl.cpp`). `TOML_HEADER_ONLY=0` is a PUBLIC define, so
your mod uses the framework's toml++ as it is.
