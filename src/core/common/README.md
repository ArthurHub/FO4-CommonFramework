# `core/common/` — math & shared utilities

`f4cf::common` provides shared helpers for 3D math, strings, files, translations, game hooks and
background reads. These helpers do not depend on the rest of the framework.

| Task | Reference |
| --- | --- |
| Compare floats, build a transform or blend rotations | [Math and utility examples](#quick-reference) |
| Update a TOML file while preserving comments | [TOML editing](#editing-a-toml-file) |
| Load translations or format a message | [Localized strings](#a-mods-texts) |
| Hook a call or function | [Call hooks](#hooking-a-game-call), [virtual function hooks](#hooking-a-virtual-function) and [function-start hooks](#hooking-a-functions-start) |
| Move reads off the frame loop | [Background reads](#reading-in-the-background) |
| Find a header | [Files](#files) |

## Quick reference

```cpp
#include "core/common/CommonUtils.h"
#include "core/common/MatrixUtils.h"
#include "core/common/Quaternion.h"

using namespace f4cf::common;

// Float-safe comparison (avoid == on floats)
if (fEqual(a, b)) { /* ... */ }

// Build a transform from position + Euler degrees
RE::NiTransform t = MatrixUtils::getTransform(x, y, z, heading, roll, attitude, /*scale*/ 1.0f);

// Smoothly blend two rotations
Quaternion q; q.fromMatrix(node->world.rotate);
q.slerp(0.25f, targetQ);              // 25% toward target
node->local.rotate = q.getMatrix();

// Resolve a path under the user's Documents folder
const auto cfgDir = getRelativePathInDocuments(R"(\My Games\Fallout4VR\Mods_Config)");
```

## Editing a TOML file

`TomlEditor` changes single values in the text of a TOML file and leaves the rest of the text alone. Use it for a file
that people edit by hand. toml++ alone can't write such a file back: its writer drops comments and blank lines and
sorts the keys. The editor uses toml++ to find where a value is, then replaces only that text.

```cpp
#include "core/common/TomlEditor.h"

common::TomlEditor editor(fileText, "MyMod.toml");
if (!editor.ok()) {
    logger::warn("Not TOML: {}", editor.error());   // what is wrong, at which line and column
}
editor.set({ "Main", "fScale" }, 1.25f);             // the old value's text replaced, nothing else
editor.set({ "Main", "sButton" }, "primary tap a");
editor.set({ "Main", "colors" }, toml::array{ 255, 128, 0 });
if (!editor.set({ "New", "key" }, true)) {           // a missing section is added at the end
    logger::warn("Not saved: {}", editor.error());
}

// several values: the same result as a set of each, in about the time of one
editor.set({ { { "Main", "fScale" }, 1.25f }, { { "Main", "bFlag" }, true } });

editor.remove({ "Main", "sOld" });                   // its lines taken out; one it does not have stays so
editor.remove({ "Main", "color" });                  // a table: its values and [header] lines too
writeFile(path, editor.text());
```

**What a set writes:**

- An **existing value** is replaced in place. When the file already holds the value, its text stays as written (`71.000`
  for 71.0f, `0x10` for 16). A save of unchanged values changes nothing, so the caller can skip writing the file.
- A **missing key** goes on a new line after the last value of its section. In a table of dotted keys it is written as a
  dotted key. In an inline table it goes before the closing brace.
- A **missing section** goes at the end of the file with a `[header]`.
- A **float** is written as its own shortest text (`8.7`, not `8.6999998`). A whole one gets `.0`, so it stays a float.
- A **literal string** (`'C:\path'`) stays literal when the new string can be one.
- **Other formatting** of a rewritten value is lost: a multi-line string becomes one line, and `0x1F` becomes `31`.
- A **table on lines of its own** (a `[header]` section or a table of dotted keys) keeps its form, comments and key order
  when it is set to a table. Each key of the new table is set in it, and the keys the new table lacks are removed. An
  empty table is refused.

**What a remove takes out:**

- A **key:** the lines its value is written on, with a comment at the end of them. Comments and blank lines elsewhere
  stay.
- A **table:** all of its lines, which are its values, its `[header]` and those of the sections under it.
- **What it leaves empty:** a section or a table of dotted keys left with no keys goes too, with its `[header]`. The same
  then applies to its parent, up to the root.
- **Refused:** a key that shares its line with another, as in an inline table, and a table that holds an array of tables.

**When an edit fails:** the editor parses every edit back. It keeps the edit only when the document holds the new value
and nothing else changed. Otherwise `set` returns false, the text stays as it was and `error()` says why. A set fails on:

- a section given a value that is not a table
- a path that goes through a value
- an array of tables (`[[name]]`)
- a value TOML can't hold

In a `set(edits)` that returns false, the edits that could be made are kept, and `error()` names each one that failed.

**Errors are for a log.** A parse error says what is wrong, gives the line and column, and quotes the line
(`... at line 12, column 15 of 'MyMod.toml': sButton = offhand tap grip`). The editor logs nothing itself: log `error()`.

**Cost:** each set parses the whole text back, about 0.4 ms for a 370-line file. To set several values, use one
`set(edits)`: it replaces the existing ones in one pass and parses once. For 31 values that takes 0.43 ms, against 6.7 ms
for a set of each. The parse and both sets are perf sites.

## A mod's texts

The mod's code names each text by a key, and the English is in a file of the mod. A translation is one more file, with
no change to the code. This is optional. The steps are in
[making a mod translatable](../../../docs/translations.md).

```cpp
#include "core/common/Texts.h"
#include "core/game/GameTranslations.h"

common::Texts::get().load(Version::PROJECT, game::gameLanguage());   // once, as the mod loads

controls::text(common::text("footer.save"));               // "Save", or the language's text
common::formatText("changes.saved", path);                  // "Saved to {}": std::format placeholders, {0} {1} to reorder
common::pluralText("changes.count", count, count);          // changes.count.one for 1, changes.count.other else
```

`Texts` is loaded and read on the game thread. Before a load it has only the framework's English.

### The files

- **Where the mod keeps them:** `data/strings/<Name>_en.txt`, with each translation beside it as
  `<Name>_<language>.txt`. One set serves both games.
- **Where the build writes them:** `Interface\Translations\<target>_<language>.txt`. On each build
  `f4cf_copy_to_game(... STRINGS <the English file>)` does it ([copy-to-game.cmake](../../../cmake/copy-to-game.cmake)),
  and in the packaging `f4cf_write_strings` ([strings.cmake](../../../cmake/strings.cmake)).
- **Format:** the game's own translation format. A line is a `$` token, a tab and the text (`$footer.save`, a tab,
  `Save`). Any other line is skipped, such as a `;` comment.
- **Encoding:** UTF-8, or UTF-16 with its byte order mark, as the game's own files are. Keep the mod's English in UTF-8,
  for a readable diff.
- **Line break:** each text is one line of the file, so write a break as `\n`: `$notify.noWeapon`, a tab, `No weapon in
  hand,\nthe beam shows from your hand`. Any other backslash is kept. Trap: a path with a folder that starts with `n`,
  such as `Data\new`, breaks the line there.
- **Plural:** two keys, `<key>.one` and `<key>.other`. `pluralText(key, count, args...)` picks one by the count.
- **Flat wording:** for a text worded differently on flat, add a second key, `<key>.flat`, to the same file. The flat
  build asks each file for `<key>.flat` before `<key>`, so a translation without the flat wording still shows its
  language.

### Key lookup and fallback

`Texts` looks a key up in these files, in order:

1. `Data\Interface\Translations\<name>_<language>.txt`. A regional language with no file of its own, such as the game's
   `esmx`, uses the file of its first two letters, `es`.
2. `<name>_en.txt` in the same folder. The mod's English is only here, on disk, and not in the DLL.
3. The framework's English (`data/strings/f4cf_en.txt`, keys `f4cf.`), which is embedded in the library.

A key that no file has shows as its token (`$footer.none`), so a missing text is easy to see. Trap: an older release's
`<name>_en.txt` left in Data shows a newer DLL's new keys as tokens.

**The framework's texts** are the words its controls show when a mod gives none:

- a switcher's `f4cf.switcher.off` and `on`
- the VR keyboard's Space, Clear and Done, `f4cf.keyboard.*`
- the words under the VR wrist buttons of a minimized panel, `f4cf.wrist.restore` and `f4cf.wrist.exit`

To reword one, give its key in the mod's own file. A framework test checks that the code's keys and the file's are the
same.

**A game plugin of the same name:** prefix the mod's keys with its name (`mymod.footer.save`), or give its texts files
another name. F4SE loads `<plugin>_<language>.txt` of each enabled plugin into the game's translations. That is one table
for every mod, MCM menus and the game's own texts, where one mod's key can take the place of another's. The mod's own
lookup reads its files, so this doesn't affect it.

### Language selection

- **Which one:** pass `game::gameLanguage()`, the game's `sLanguage` in lower case. Or pass one from the mod's config,
  such as a language the game has no translation of (`uk`).
- **Changing it:** a load replaces the loaded texts, so load again.
- **With Mods Config FO4 VR installed,** the language of its menu wins over the one a load gives. When the player picks
  another, the framework's client of it loads the texts again (`reload`)
  ([modsconfig README](../modsconfig/README.md#one-client-per-mod)). Mods Config also reads a config spec's tokens from
  the same files.

### Validate translations

- **A translator** finds every key, the mod's and the framework's, in `<name>_en.txt`. At the debug level, the log names
  the keys a file misses.
- **Unit tests** with `F4CF::test_texts` check the mod's translations, and the keys its code shows, against its English
  ([mod tests](../../../docs/mod-tests.md#test-translations)).

## Hooking a game call

`writeCallHook` redirects one 5-byte `call` in the game to your hook, through the mod's trampoline. It stores what your
hook calls on to in `original` first, so the hook can go in while the game runs. It returns whether the hook is written.

```cpp
#include "core/common/CallSiteHook.h"

using UpdateFn = void (*)(void*);
UpdateFn s_original = nullptr;
// the called function's first bytes in this runtime, which prove the build and the address
constexpr std::array<std::uint8_t, 8> UPDATE_PROLOGUE{ /* ... */ };

void hookedUpdate(void* self)
{
    // ... the mod's work, which never throws into the game
    s_original(self);
}

// in onModLoaded; the site's function and call from FO4-CommonLib's VRHookSites or FlatHookSites
const auto& site = RE::VRHookSites::MainUpdateSwap;
if (!common::writeCallHook(site.address(), site.callee(), &hookedUpdate, s_original, "Swap hook", UPDATE_PROLOGUE)) {
    // not installed, and logged why: the feature stays off, the game runs on
}
```

- **Checked first:** the function has to start with the given prologue (an empty span skips this check). The call has to
  land on the function, or on executable code outside the game's image, which can only be another plugin's hook of this
  call. Anything else is not the expected call, as in another runtime, and nothing is written.
- **Chained:** when another plugin already hooked the call, your hook is written over it and calls on to that plugin's
  hook, which calls the function in turn. The log names that plugin's DLL.
- **Room:** each hook takes 14 bytes of the trampoline, set by the mod's `trampolineAllocationSize`. With too little
  room the hook is not written, because F4SE's write to a full trampoline is fatal.
- **While the game runs:** another thread running the call reaches the old target or your hook. The one exception is a
  call whose 4-byte offset lies across a cache line, which the processor may read half written: hook that one at game
  load. Don't use F4SE's `write_call` while the game runs: you get the original only once the hook is live, and a
  thread that reaches the hook before that calls a null one.

## Hooking a virtual function

`writeVtableHook` puts your hook in one slot of a class's vtable, so it runs for every object of that class.

```cpp
#include "core/common/VtableHook.h"

using HandleFn = void (*)(RE::Actor*, RE::Actor*, float);
HandleFn s_original = nullptr;

void hookedHandle(RE::Actor* self, RE::Actor* attacker, float change)
{
    // ... the mod's work, which never throws into the game
    s_original(self, attacker, change);
}

const REL::Relocation<std::uintptr_t> vtable{ RE::Actor::VTABLE[0] };
if (!common::writeVtableHook(vtable.address(), RE::Actor::HandleHealthDamageSlot(), &hookedHandle, s_original, "Health hook")) {
    // not installed, and logged why: the feature stays off
}
```

- **An object's vtable:** `vtableOf(object)` gives it, for a class whose vtable has no ID. Where the class has several
  bases, cast to the base whose function you hook first.
- **Any time:** `original` is set before the slot is written, and the slot is one store.
- **Chained:** the hook calls on to whatever the slot held. The log names the other plugin's DLL.
- **Derived classes** have vtables of their own: hook each one you need.
- **Again:** a second call with the same hook and `original` writes nothing and returns true.

## Hooking a function's start

`writeFunctionStartHook` detours a function at its first bytes. Use it for a function the game calls from many places.
It sets `original`, what the hook calls on to, before any thread can reach the hook. It returns a `FunctionStartHook`.

```cpp
#include "core/common/FunctionStartHook.h"

using HandleFn = void (*)(std::uint32_t, RE::Actor*, void*);
std::uintptr_t s_original = 0;

void hookedHandle(std::uint32_t id, RE::Actor* actor, void* data)
{
    // ... the mod's work, which never throws into the game
    reinterpret_cast<HandleFn>(s_original)(id, actor, data);
}

// game thread; the site from FO4-CommonLib's VRHookSites or FlatHookSites: its expected bytes are the function's first
// whole instructions, at least 5 bytes, none RIP-relative, which a thunk runs where the hook goes over them
const auto& site = RE::VRHookSites::HandleEntryPointStart;
const auto hook = common::writeFunctionStartHook(site.address(), site.expected, reinterpret_cast<std::uintptr_t>(&hookedHandle),
    s_original, "Handle hook", common::HookMoment::WhileRunning);
if (!hook.written()) {
    // not installed, and logged why (hook.failure()): the feature stays off
}
```

- **Pass every argument on.** A hook in the chain calls on with every argument it was given. For a variadic function,
  each passes more slots than any caller uses.
- **Pick the moment.** `HookMoment::WhileRunning` works for a hot patch and for some chains. Anything else is refused then
  and needs `HookMoment::AtLoad`, at game load.
- **Ask beforehand.** `inspectFunctionStart(function, prologue, moment, paddingBack)` says whether the hook can go in,
  without writing. It is cheap enough for a row's check. The [perk entry-point hook](../game/README.md#perk-entry-points)
  uses it to wait for its first use where it can, and otherwise goes in at load.
- **Hook on the game thread.** All hooks here are written on it.

### What is written

| The start holds | What the hook does |
| --- | --- |
| The expected bytes, with 5 int3 bytes before a 2-aligned start | Hot patch: a long jump in the padding, then a short jump over the start back to it (`EB F9`) |
| The expected bytes, without that padding | A long jump over the start (`E9 rel32`) |
| Another plugin's jump | Chains onto it: only the jump's 4-byte offset is rewritten, to this hook |
| Anything else | Refused: nothing is written, and the bytes are logged |

- **Untouched start:** a thunk runs the copied instructions, then jumps on past them. Where the padding is not right
  before the start, `paddingBack` says how far back alignment filler left by another function begins, at most 126 bytes.
  A hook site's `PaddingAddress()` gives it.
- **Jumps it chains onto:**
  - a long jump (`E9`, F4SE's `write_branch<5>`)
  - an indirect jump (`FF 25`, through an address in place or elsewhere)
  - a short jump to a long jump in the padding: a hot patch, as this hook or another framework mod's copy of it leaves
- **How a chain behaves:** the hook calls on to where the found jump lands. The jump keeps its form and length, so the
  bytes past it, which the other plugin's thunk jumps back to, never change. A hook written after this one chains the
  same way. The log names the DLL chained onto.
- **Also refused:** a found jump that lands in the game's own code or in no code, a jump to this very hook, and too little
  trampoline.
- **Room:** over an untouched start, the thunk (the copied bytes and 14) and a 14-byte jump to the hook. A chain takes
  only the jump, or for an indirect jump the hook's 8-byte address.

### While the game runs

With `HookMoment::WhileRunning`, the framework makes only writes that no thread can see half of:

- **A hot patch:** the long jump goes into padding that no thread runs. Then the short jump is one atomic 2-byte store.
- **A chain onto a hot patch** whose offset in the padding is 4-aligned, as right before a 16-aligned function. It
  rewrites only that offset, as one aligned 4-byte locked store, and leaves the opcode and the start's short jump as
  they are. A thread fetching that jump, even one already through the short jump, takes the old target or the new, never
  a mix. The old target is a hook that stays valid. JIT compilers patch live call offsets by the same rule.

A long jump over the start is written only at game load (`HookMoment::AtLoad`), when no other thread runs the function.
So is any chain whose offset is not aligned, as with a long or indirect jump at the start. Asked for while the game runs,
both are refused, and the failure says so.

### Checking it later

`hook.place()` tells where the hook's jump stands now:

| Place | Meaning |
| --- | --- |
| `InPlace` | The jump is as written. |
| `Covered` | Another hook's jump went over it, in a form that chains. This hook runs if that one calls on, as a framework hook does. |
| `Gone` | The start is the game's bytes again, or something no hook chains with. This hook no longer runs. |

A plugin that patches the start after this hook can still collide with it:

- **It checks the start against the game's bytes:** it refuses, and says so in its log. This hook stays `InPlace`.
- **It copies the start's instructions into its own trampoline,** as MinHook and Detours do. It finds this hook's jump,
  then the tail of the instruction the jump covers: the third byte of a 3-byte instruction after a hot patch, or part of
  the next instruction after a long jump.
  - If it relocates the jump, it keeps calling this hook.
  - If it copies the bytes as they are, or puts the game's bytes it knows in its thunk, it skips this hook or crashes.
  - `place()` says `Covered` in each case, as the bytes alone don't show whether a hook calls on. A feature that must know
    watches its hook being called.
- **It writes at the start with no aligned store while the game runs, or from another thread at the same moment:** this
  hook can't guard against those writes.

The byte logic (`planFunctionStartHook`, `functionStartWrites`, `placeOfHook`) is in `HookBytes.h`.

## Reading in the background

`BackgroundRead<T>` runs a read that is too slow for a frame on a worker thread, such as an index of the load order's
records. You give it a start function, which runs on the thread that asks first (the game thread). The start copies what
only that thread may read, and returns the work, which runs on a thread of its own.

```cpp
#include "core/common/BackgroundRead.h"

common::BackgroundRead<ItemIndex> g_items([] {
    // game thread: the form arrays, which the game may add to as it runs
    auto forms = game::FormArrays::copy({ RE::ENUM_FORM_ID::kWEAP, RE::ENUM_FORM_ID::kARMO });
    // a worker: the records, their names, the index built and sorted
    return [forms = std::move(forms)] {
        return buildItemIndex(forms);
    };
});

if (const auto* index = g_items.get()) { /* draw it */ } else { /* "Reading the items…" */ }
const auto& index = g_items.wait();   // a press that needs it now
```

| Ask with | When |
| --- | --- |
| `get()` | In a view. It never waits: it returns null until the work is done, so draw "reading" and ask again next frame. |
| `wait()` | When a run can't go on without the value, such as a player's press before the read is done. At worst it takes as long as the read would on the game thread. |
| `get(Await)` | In a function that serves both. It takes its caller's `Await::No` or `Await::Yes` and passes it on. |

- **Views that count once:** a list counted once, such as a search's matches, asks again when `backgroundReadsFinished()`
  moves.
- **One owner thread:** call `get()`, `wait()` and `reading()` only from the thread that owns the value. That thread may
  change the value once it is taken.
- **Exceptions:** an exception thrown by the work is thrown again by every `get()` and `wait()`.
- **What a worker may read:** the load order's records, which stay as they are once the game's data is loaded: their
  fields, names and keywords.
- **What it may not read:** references, actors, cells or anything else the game changes as it runs. A form array is also
  off limits, because the game adds to some (the NPCs' as it makes leveled actors). Copy it in the start with
  [`game::FormArrays`](../game/README.md#reading-the-load-order).
- **At exit:** the worker thread is detached, so nothing waits for it.

## Files

| File | Contents |
|------|----------|
| [`Quaternion.h`](Quaternion.h) | `Quaternion`: normalize, conjugate, slerp, angle-axis, vector-to-vector, matrix conversion and operators. Header-only. |
| [`MatrixUtils.h`](MatrixUtils.h) | `MatrixUtils`: vector math (`vec3Norm`/`vec3Dot`/`vec3Cross`), Euler↔matrix conversion, `NiTransform` builders, relocation/delta/target transforms. |
| [`CommonUtils.h`](CommonUtils.h) | Free functions: float compare, string trim/lower, the game's ANSI text to UTF-8 and back, embedded resources, files, time (`nowMillis`/`nowNanosec`) and `Documents\My Games` paths. |
| [`AsciiText.h`](AsciiText.h) | `equalIgnoringCase`, `lowered`, `toLower` and `trimmed`, on `std::string_view`. Header-only. Case is ASCII letters alone, so UTF-8 text stays whole. |
| [`TomlEditor.h`](TomlEditor.h) | `TomlEditor`: sets and removes values in a TOML file's text and keeps every other byte. |
| [`Texts.h`](Texts.h) | `Texts`: the mod's and the framework's texts in the loaded language, one set for the DLL. `common::text(key)`, `common::formatText(key, args...)`. |
| [`Strings.h`](Strings.h) | `Strings`: what `Texts` looks keys up in, a layer for each translation file. `format(key, args...)`, and `decodeTextFile` for a text file's bytes as UTF-8. |
| [`Translations.h`](Translations.h) | `Translations`: a language's texts by their `$` tokens, as in the game's translation files. |
| [`LineBreaks.h`](LineBreaks.h) | `nextLineBreak(text, start)`: where a line of UTF-8 text may break. `isCjk`: whether a character is Chinese, Japanese or Korean. |
| [`CallSiteHook.h`](CallSiteHook.h) | `writeCallHook`: redirects a game call to a hook. `inspectCallSite` and `describeHookOwner` are its checks. |
| [`VtableHook.h`](VtableHook.h) | `writeVtableHook`: puts a hook in one slot of a vtable. `vtableOf` gives an object's. |
| [`FunctionStartHook.h`](FunctionStartHook.h) | `writeFunctionStartHook`: detours a function at its start. `inspectFunctionStart` says beforehand what it would do. |
| [`HookBytes.h`](HookBytes.h) | The bytes a function-start hook reads and writes. |
| [`BackgroundRead.h`](BackgroundRead.h) | `BackgroundRead<T>`: a value read once on a worker thread. |

`AsciiText`, `TomlEditor` (with toml++), `Translations`, `Strings`, `LineBreaks`, `HookBytes` and `BackgroundRead` are
plain std and unit tested.

- **`Translations`:** `translate(text, fallback)` gives a token's text, or the fallback when the language has none. A
  text that is not a token comes back as it is. `game::loadGameTranslations()` gives the game's own table.
- **`nextLineBreak`** breaks after spaces, and between Chinese and Japanese characters, which are written without spaces.
  The kinsoku rules keep a closing mark (`。`, `」`, small kana) off a line's start and an opening one off its end.
  Korean breaks at spaces.
- **`isCjk`** covers the scripts that the search matches inside a word.

## Notes

- `Quaternion` and `MatrixUtils` work on FO4-CommonLib's `RE::NiPoint3` / `RE::NiMatrix3` / `RE::NiTransform`. Include
  `RE/Fallout.h` before them (the [PCH](../../PCH.h) already does).
- Angle helpers come in radians and `...Degrees` variants. Pick the matching pair to avoid unit bugs. Config transforms
  (`ConfigBase`) store rotations in **degrees**.
- `slerp` math is adapted from VRIK (credit: prog).
