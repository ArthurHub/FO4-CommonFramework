# `tools/config-spec-check/` — the config spec checker

`ModsConfigSpecCheck.exe` checks a mod's config spec against the files the mod ships, without the game. The config spec
is the `spec.json` of the mod's page in [Mods Config FO4](https://github.com/ArthurHub/FO4-Mods-Config). Run it after
changing the spec, a config key or a default.

```text
ModsConfigSpecCheck.exe data/mod/ModsConfigFO4/Config/MyMod --data data/mod --file config=data/config/MyMod.toml
```

It reads the spec as the menu does, and exits with 1 when it prints anything. It prints:

- what the menu would report,
- a key the shipped config doesn't have,
- a setting whose default isn't the value the config ships.

| Argument | What it gives |
|----------|---------------|
| The folder | The folder of the mod's `spec.json`. |
| `--data <folder>` | The mod's tree of the game's `Data` folder, for the spec's files in `Data` and dropdowns of files. |
| `--file <name>=<path>` | The file the mod ships for the `My Games` file of that name in the spec's `files`. One not given isn't checked. |
| `--game vr` or `--game flat` | Reads the spec as that game does. |

A spec shared by a VR and a flat build has conditions on the game or texts by game: run it once with each `--game`.
Without `--game`, every condition on the game holds and a text by game is the VR one.

The template already runs it. Its `.pre-commit-config.yaml` has it as the hook `config-spec-check`. Its build workflow
runs it on Windows, as the Linux maintenance job skips it ([creating a new mod](../../docs/creating-a-new-mod.md)). The
[author guide](https://github.com/ArthurHub/FO4-Mods-Config/blob/main/docs/for-mod-authors/README.md#checking-it-before-a-commit)
has the details.

## Where it comes from

This is a copy, never edited here. Mods Config FO4 builds the checker from its own config spec code, in its
`tools/config-spec-check/`. `ModsConfigFO4_en.txt` beside it is the menu's English, which its errors are written in:
keep the two together.

When Mods Config FO4 changes what it reports of a config spec, it copies a new build and its English here, and both are
committed in the framework. Its command is `cmake --build build --config Release --target update_framework_spec_check`.
