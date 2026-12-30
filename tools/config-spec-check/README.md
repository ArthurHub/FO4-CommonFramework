# `tools/config-spec-check/` — the config spec checker

Run `ModsConfigSpecCheck.exe` after editing a mod's `spec.json`, a config key or a default. It loads the
spec as the [Mods Config FO4](https://github.com/ArthurHub/FO4-Mods-Config) menu would and checks it
against the files the mod ships. It runs without the game.

## Run the checker

From the mod's repository root, point the checker at the folder containing `spec.json`. This example
uses the mod template's paths.

```text
external/FO4-CommonFramework/tools/config-spec-check/ModsConfigSpecCheck.exe data/mod/ModsConfigFO4/Config/MyMod --data data/mod --file config=data/config/MyMod.toml
```

Exit code `1` means the checker printed diagnostics. It reports menu validation errors, keys missing
from the shipped config and defaults that differ from the shipped values.

| Argument | What to pass |
| --- | --- |
| First argument | The folder containing `spec.json`. |
| `--data <folder>` | The game's `Data` tree as shipped by the mod. This is used for spec paths and file dropdowns. |
| `--file <name>=<path>` | The shipped copy of a `My Games` file declared under the spec's `files`. The checker skips names you omit. |
| `--game vr` or `--game flat` | The game whose spec conditions and text to use. |

For a shared VR and flat spec, run once for each game. When you omit `--game`, the checker treats
every game condition as true and selects VR text.

## Run it in hooks and CI

The template runs it as the `config-spec-check` pre-commit hook and in the Windows build workflow.
The Linux maintenance job skips it. See [the mod tutorial](../../docs/creating-a-new-mod.md) and the
[Mods Config author guide](https://github.com/ArthurHub/FO4-Mods-Config/blob/main/docs/for-mod-authors/README.md#checking-it-before-a-commit).

## Where it comes from

Mods Config FO4 builds the checker from its own spec parser. When its validation changes, run this
target from the Mods Config FO4 checkout to refresh the framework's copy.

```sh
cmake --build build --config Release --target update_framework_spec_check
```

Commit the executable and the adjacent `ModsConfigFO4_en.txt` together. The checker uses that file
for its diagnostic text.
