# Making a mod translatable

Follow these steps to show a mod's texts in the player's language. A translator writes a file, the mod ships it, and the
code doesn't change. It is optional: a mod that writes its texts in the code keeps working, and the template has none. The
API and its rules are in the [common README](../src/core/common/README.md#a-mods-texts).

What a mod gets:

- One English file and a translation file per language, the same for the VR and the flat build.
- Its texts in the game's language, or in the one picked in Mods Config FO4 VR's menu. The mod follows that menu with no
  code ([modsconfig README](../src/core/modsconfig/README.md)).
- Its page in Mods Config translated by the same files.
- Unit tests that catch a key missing from a translation, a lost `{}` or tag, and a key the code shows that the English
  doesn't have.

## 1. Write the English file

Create `data/strings/<Name>_en.txt` in UTF-8. `<Name>` is the mod's name, the one the build's target has. Each text is
one line: a `$` token, a tab, the text. Any other line is skipped, such as a `;` comment.

```text
; MyMod's texts. A key is <area>.<name>: notify. for the HUD messages, config. for its Mods Config page
$notify.greeting	Hello from MyMod
$notify.found.one	Found one item
$notify.found.other	Found {} items
$notify.saved	Saved to {}, version {1}
$notify.greeting.flat	Hello from MyMod on flat
```

- **Keys** are `<area>.<name>`. The texts test finds a key in the code by its area, the first part (`notify`). So every
  key has one, and each area is a word of its own.
- **Values** are `std::format`'s: `{}` is the next value, and `{0}` `{1}` go by place, so a translation may reorder them.
- **A line break** is `\n`. Trap: a path with a folder that starts with `n`, such as `Data\new`, breaks there.
- **A plural** is two keys, `<key>.one` and `<key>.other` ([step 3](#3-load-the-texts-and-show-them)).
- **Flat wording** is a second key, `<key>.flat`, which the flat build reads first. A translation without it still
  shows its language.
- **If the mod has a game plugin of the same name,** prefix its keys with the mod's name (`mymod.notify.greeting`). F4SE
  loads that plugin's translation files into one table shared by every mod, MCM and the game itself.

## 2. Write the files into the game

The build writes the files as `Interface\Translations\<target>_<language>.txt`, where the mod and Mods Config read
them. The English file gets the framework's English after the mod's. In `CMakeLists.txt`:

```cmake
f4cf_copy_to_game(${PROJECT_NAME} DATA_DIRS "${ROOT_DIR}/data/mod" STRINGS "${ROOT_DIR}/data/strings/MyMod_en.txt")
```

and in the packaging, `cmake/package.cmake`:

```cmake
include("${FRAMEWORK_DIR}/cmake/strings.cmake")
f4cf_write_strings("${ROOT_DIR}/data/strings/MyMod_en.txt" "${PACKAGE_STAGE_DIR}/Interface/Translations" ${PROJECT_NAME})
```

A mod with a VR and a flat build keeps one `data/strings/` and gets each build's files under that build's name
(`MyModVR_de.txt`, `MyMod_de.txt`).

## 3. Load the texts and show them

Load them once, in `onGameLoaded`, and show each by its key:

```cpp
#include "core/common/Texts.h"
#include "core/game/GameTranslations.h"

void MyMod::onGameLoaded()
{
    common::Texts::get().load(Version::PROJECT, game::gameLanguage());
}

game::showNotification(common::text("notify.greeting"));
game::showNotification(common::pluralText("notify.found", count, count));
game::showNotification(common::formatText("notify.saved", path, version));
```

- **Write the key whole** in the call, as a string literal. The texts test finds the keys the code shows by these
  literals. It can't see a missing key when the code puts the key together at run time
  ([built keys](mod-tests.md#a-mods-texts)).
- **Plurals:** `pluralText(key, count, args...)` picks `<key>.one` for 1 and `<key>.other` for any other count. If the
  text shows the count, pass it again as one of the values.
- **A missing text** shows as its token, `$notify.greeting`, so you see it in the game.
- **Language changes:** with Mods Config FO4 VR installed, the framework loads the texts again in the menu's language
  when the player picks another.

## 4. Translate the Mods Config page

In the config spec, write `$` tokens of the same file as the texts. The English file and its translations then cover
the mod's Mods Config page too.

```json
{ "text": "$config.greeting", "help": "$config.greeting.help" }
```

Mods Config reads them from `<modName>_<language>.txt`. A CommonFramework mod's `modName` is its framework name, the
build's target, so these are the files of step 2.

## 5. Test the texts

In the mod's linked tests ([unit tests in a mod](mod-tests.md#a-mods-texts)), link `F4CF::test_texts` and add two checks:

- every translation against the English
- the keys the code and the config spec show against the English, both ways

```cmake
target_link_libraries(${PROJECT_NAME}_linked_tests PRIVATE ... F4CF::test_texts)
target_compile_definitions(${PROJECT_NAME}_linked_tests PRIVATE
  MY_MOD_STRINGS_EN="${ROOT_DIR}/data/strings/MyMod_en.txt" MY_MOD_SOURCE_DIR="${SOURCE_DIR}"
  MY_MOD_DATA_DIR="${ROOT_DIR}/data/mod")
```

```cpp
#include "TextsChecks.h"

TEST_CASE("Texts: each translation has the English's keys, values and tags")
{
    for (const auto& problem : f4cf::test::translationProblems(MY_MOD_STRINGS_EN)) {
        FAIL_CHECK(problem);
    }
}

TEST_CASE("Texts: the keys the code and the config spec show and the English's are the same")
{
    auto files = f4cf::test::filesUnder(MY_MOD_SOURCE_DIR, { ".cpp", ".h" });
    for (auto& spec : f4cf::test::filesUnder(MY_MOD_DATA_DIR, { "spec.json" })) {
        files.push_back(std::move(spec));
    }
    for (const auto& problem : f4cf::test::codeKeyProblems(MY_MOD_STRINGS_EN, files)) {
        FAIL_CHECK(problem);
    }
}
```

## 6. Tell translators how

Add a page for the mod's players, like `docs/translating.md` of Mods Config FO4 VR and Immersive Flashlight VR. It says:

- Copy `<target>_en.txt`, which the mod installs in `Data\Interface\Translations`, to `<target>_<language>.txt`. Use the
  game's code for the language, as in its own `Fallout4_<language>.txt` (`de`, `fr`, `ru`).
- Change the text after each tab. Keep the key, `{}`, `\n` and any tags. Save it as UTF-8.
- Put it in `Data\Interface\Translations`, or in a mod of its own loaded after this one.
- Translate the keys starting with `f4cf.` too. They are the framework's words, such as the VR keyboard's.
- A text the file lacks shows in English, and the log names the keys it misses at the debug level.

## Traps

- **An older release's `<target>_en.txt`** left in `Data` shows a newer DLL's new keys as their tokens. The English is
  only on disk, and the release's file replaces it.
- **A language shows only where the font has its letters.** A character the overlay's text font lacks draws as `?`.
  Chinese, Japanese and Korean are the exception: they come from Windows' fonts
  ([render README](../src/core/render/README.md)).
