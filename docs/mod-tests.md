# Unit tests in a mod

Test a mod's logic on the build machine, with no game, using [Catch2](https://github.com/catchorg/Catch2) and CTest. A
mod made from [`mod-template/`](../mod-template/) has this set up, with an example test of each kind. The framework's
own tests are built of the same pieces.

To add tests to an older mod, copy from the template:

- the `tests/` folder
- `catch2` in `vcpkg.json`. Without it, the pieces below are not defined
- the `MOD_BUILD_TESTS` block at the end of its `CMakeLists.txt`

**[Add a test](#a-mods-tests)** · **[Check translations](#a-mods-texts)** · **[Draw a panel](#a-panel-with-no-game)** ·
**[VS Code](#the-vs-code-testing-panel)** · **[The CMake pieces](#the-pieces)**

There are two kinds of test executable:

| Kind | Tests | Limits |
| --- | --- | --- |
| **plain** | The mod's game-independent `.cpp` files, compiled with the tests | No PCH, F4SE or CommonLibF4 |
| **linked** | The mod's `.cpp` files that need the framework and CommonLibF4, linked with them | No game in the process |

Choose plain first: keep the mod's pure logic in plain-std files of its own, so it is tested this way. In a linked test,
a game address resolves into a range that cannot be used, so a test that calls the game fails with an access violation.
Nodes, forms, the player and OpenVR stay out of reach.

## The pieces

The framework defines these for any project that adds it with `add_subdirectory`, whether or not the framework's own
tests are built ([`cmake/tests.cmake`](../cmake/tests.cmake)).

| Piece | What it is |
| --- | --- |
| `F4CF::test_main` | The executable's `main`: Catch2's, which prints a crash with no dialog |
| `F4CF::test_no_game` | Sets `REL::NO_GAME` and a console logger, for a linked executable |
| `F4CF::test_imgui` | With the ImGui UI: the headers that draw a [panel with no game](#a-panel-with-no-game) |
| `F4CF::test_texts` | The checks of a [mod's texts](#a-mods-texts) files, for a linked executable |
| `f4cf_discover_tests_by_folder(<target> [PREFIX <name>])` | Registers the target's tests with CTest, named by folder |

**Test names.** Put test files in a folder per area of the mod, under `tests/` and `tests/linked/`.
`f4cf_discover_tests_by_folder` starts each test's CTest name with the prefix and the folder: `MyMod: linked: config:
Config: ...`. A file directly in `tests/` or `tests/linked/` has no area folder in its name.

- **Files:** the function reads the target's sources named `*Tests.cpp`, relative to the `CMakeLists.txt` that calls it.
- **Unique names:** `test_main` tags every test with its file's name (`[#ConfigTests]`), and the function picks a
  folder's tests by that tag. So the target has to link `test_main`, and a test file's name has to be unique across the
  folders.
- **`PREFIX`** puts a node before the folders. The template passes the mod's name. The framework passes `framework` for
  its own tests, so in a mod that also builds those (`F4CF_BUILD_TESTS`) the two are separate trees in one list.

## A mod's tests

Add a new test file to the template's [`tests/CMakeLists.txt`](../mod-template/tests/CMakeLists.txt), with the mod's
sources it covers. That file is the working example.

- **plain** (`${PROJECT_NAME}_tests`): the test file and the mod's plain-std `.cpp` files, linked with
  `F4CF::test_main`. If they include a plain-std header of the framework's, add the framework's `src/` to the target's
  include folders.
- **linked** (`${PROJECT_NAME}_linked_tests`): the test file and the mod's `.cpp` files, compiled with the mod's PCH and
  linked with `F4CF::framework`, `test_main` and `test_no_game`.
  - The mod's `resources.rc` is among its sources, so `ConfigBase` reads the mod's default config from the executable as
    it does from the DLL.
  - `openvr_api.dll` is delay-loaded, because it is in the game's folder. No test calls it.
- **No link-time optimization** in either. The template turns it on for the mod, but the framework's test pieces are not
  compiled for it.

The template's linked example, [`ConfigTests.cpp`](../mod-template/tests/linked/ConfigTests.cpp), loads the shipped
config with `loadEmbeddedDefaultOnly()`, which reads and writes no file in the user's Documents.

Build and run with `cmake --build build --config Release` and `ctest --test-dir build -C Release`. The template's CI
runs them after its build. `-DMOD_BUILD_TESTS=OFF` leaves them out.

## A mod's texts

A mod with [translatable texts](translations.md) (`data/strings/<Name>_en.txt`) checks them in its linked tests, which
link `F4CF::test_texts`. The rules of the files are in the
[common README](../src/core/common/README.md#a-mods-texts). The checks are in `TextsChecks.h`, namespace `f4cf::test`,
and each returns its problems, a line each:

```cpp
#include "TextsChecks.h"

TEST_CASE("Texts: each translation has the English's keys, values and tags")
{
    for (const auto& problem : f4cf::test::translationProblems(MY_MOD_STRINGS_EN)) {
        FAIL_CHECK(problem);
    }
}

TEST_CASE("Texts: the keys the code shows and the English's are the same")
{
    const auto files = f4cf::test::filesUnder(MY_MOD_SOURCE_DIR, { ".cpp", ".h" });
    for (const auto& problem : f4cf::test::codeKeyProblems(MY_MOD_STRINGS_EN, files)) {
        FAIL_CHECK(problem);
    }
}
```

The test target defines the paths, as `target_compile_definitions(...
MY_MOD_STRINGS_EN="${ROOT_DIR}/data/strings/MyMod_en.txt")`.

**`translationProblems(english)`** checks each `<Name>_<language>.txt` beside the English (`translationFiles`) against
the mod's English and the framework's:

- It has every key, each with a text, and no other key.
- Each text keeps the values of the English one: `{}` by its place, so `{1} {0}` reorders them, and `{clientState:...}`.
- Each text keeps the English one's HTML tags.

A file is read as the game reads it (`common::readTextsFile`), UTF-8 or UTF-16.

**`codeKeyProblems(english, files, options)`** checks the keys the files show against the mod's English, both ways. It
finds a key written whole in a file:

- as a string literal of an area the English has. The area is the key's first part, `footer` of `footer.save`
- as its `$` token, so a config spec's `spec.json` can be one of the files

An English `<key>.flat` counts as shown where its key is. `options.pluralFunctions` names the functions whose key has
`.one` and `.other`. The default is `pluralText`, the framework's `common::pluralText`.

**A key built at run time** is shown by the literal it starts from, so a mod need not write each key whole:

| Literal | Shows | Example |
| --- | --- | --- |
| Ends with a dot, or has `{}` places | Each English key it fills to | `"action." + id` shows every `action.*`, `std::format("world.month.{}", n)` every month |
| Any other | Also the English keys that start with it and a dot | `"panel.close"` shows `panel.close.help`, which the code reads as `key + ".help"` |

A literal that fills a pattern's place to make an English key is an id, not a key. For example, the action id
`"player.godMode"` beside `"action."` and `action.player.godMode`.

Traps:

- An English key under a key the code shows is never reported unused, and a built key the English lacks is not seen. A
  mod that builds keys from ids checks those ids' texts in a test of its own.
- A literal shaped like a key that is neither, such as a row's id, is reported. Name it so it doesn't look like one, as
  `"items.addAmmo:held"`.

## A panel with no game

A linked executable that links `F4CF::test_imgui` can draw a mod's ImGui panel in frames and press it with a pointer.
It needs no game and no renderer. The framework's tests draw its controls this way. The headers are in
[`tests/support/`](../tests/support/), namespace `f4cf::test`:

```cpp
#include "ImGuiTestContext.h"
#include "ImGuiTestRender.h"

test::ImGuiTestContext context(ImVec2(1152.0f, 720.0f), myTheme(), 1.5f);
test::drawCanvasFrame([&] { panel.draw(); }, ImVec2(300.0f, 200.0f), /*pressed*/ true);
CHECK(context.errors.empty());
test::saveBmp(outputFolder / "panel.bmp", test::rasterize(*ImGui::GetDrawData()));
```

- **`ImGuiTestContext`** is an ImGui context set up as the framework's layer sets up its own.
  - It takes a display size, a theme (or keeps the one set) and a supersample, which the glyphs are rasterized at.
  - The controls start with nothing held from another test. Its end sets the framework's default theme back.
  - ImGui's errors are kept in `errors`.
- **`drawCanvasFrame(content, pointer, pressed, chrome)`** draws one frame, of 1/90 s, of a canvas as large as the
  display.
  - The canvas is dressed in the theme as the layer does it: glass, border and padding, with the content in a child
    inside. The targets count from its top left.
  - `pointer` is where the ray is, and `pressed` is true while the trigger is held.
  - `chrome`, if given, draws over the content in the canvas's window, as the layer draws a corner's grip there.
  - After the frame it calls `answerTextureRequests()`, which marks ImGui's texture requests done, as there is no
    renderer.
- **`rasterize(drawData, sampler)`** draws a frame into an image as a renderer does, and `saveBmp` saves it. A render
  test is looked at, not checked. A texture that is not ImGui's own, such as a mod's image, is read by its id through the
  `TextureSampler` the test gives.

## The VS Code Testing panel

With the CMake Tools extension, the panel lists CTest's tests as a tree. The template's `.vscode/settings.json` splits
the names at `": "`, for up to four levels: the mod's name, `linked`, the area folder, and the `"Prefix: "` a test's name
starts with.

```json
{
  "cmake.ctest.testSuiteDelimiter": ": ",
  "cmake.ctest.testSuiteDelimiterMaxOccurrence": 4
}
```
