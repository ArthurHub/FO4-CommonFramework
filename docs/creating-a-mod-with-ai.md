# Creating a mod with AI

Open an **empty folder for your mod** in Claude Code or another coding agent that can edit files and
run commands. Use one of the prompts below. The agent will bring in the framework as a submodule
and leave a `CLAUDE.md` in your mod's root for future sessions.

The [build prerequisites](creating-a-new-mod.md#prerequisites) are the same as for the manual tutorial.
You can build and run unit tests without launching the game. These prompts target **Fallout 4 VR**.
For flat Fallout 4, change the game in the prompt and have the agent read
`docs/building-for-flat.md` too. [That guide](building-for-flat.md) replaces the template's VR gesture
and has the flat build commands.

## Try a small mod

Paste this as written, or replace the first paragraph with your own idea. A useful description says
what triggers the feature, what the player sees and when it should happen again.

```text
Create a Fallout 4 VR mod called Welcome Back VR (WelcomeBackVR). Show
"Welcome back!" once on the first playable frame after a new game or save
load. Returning from the pause menu must not repeat it. Make the message
editable in TOML and in Mods Config FO4 VR.

Work in this empty folder. Initialize Git and add
https://github.com/ArthurHub/FO4-CommonFramework.git as a submodule at
external/FO4-CommonFramework. Initialize its nested submodules. Read its
CLAUDE.md and docs/creating-a-new-mod.md. Follow the guide to copy and
rename mod-template here. Replace the sample feature with mine, including
its settings, tests and devbench state. Keep the framework unchanged.

Write the player README and the mod's CLAUDE.md. Skip the deployment
preset. Build Release with -DPOST_BUILD_COPY_PLUGIN=OFF and run the repo
checks and CTest. Report what passed, what was blocked and how to check
the result in game.
Leave my game and mod manager untouched.
```

For this example, a useful test feeds the mod a load event, several frames without a player, then
two playable frames. Expect exactly one greeting. Load the same save again and expect one more.

## Start from your own design

Replace the bracketed fields. For a controller feature, specify which hand, what a tap or hold does
and whether the game should still receive the button press.

```text
Build a C++ F4SE plugin for Fallout 4 VR in this empty folder.

Name and DLL stem: [display name] ([PascalCaseName])
Player behavior: [when this happens, do this]
Exceptions and reset: [menus, loading, repeated input, new session]
Settings: [names, defaults and allowed values, or none]
Acceptance checks: [one case that triggers it and one that must not]

Ask about missing details only if they change the player experience.
Summarize the intended behavior, then implement it.

1. Initialize Git here. Run
   git submodule add https://github.com/ArthurHub/FO4-CommonFramework.git external/FO4-CommonFramework
   git submodule update --init --recursive
   Read CLAUDE.md and docs/creating-a-new-mod.md in that checkout. Use
   its headers and subsystem READMEs to check every API you rely on.

2. Copy the contents of mod-template into this folder, including dotfiles
   and .github. Rename src/PCH.h.template to src/PCH.h. Replace MyMod,
   My Mod, my_mod and myMod case-sensitively in the copied text and paths.
   Rename f4vr-my-mod in vcpkg.json. Check the assets, config spec,
   tests, hooks and CI for missed names.
   Keep external/ unchanged after setup.

3. Implement the feature using the framework. Remove unrelated sample
   behavior, including the head gesture and its input suppression. Keep
   the shared f4cf assets. Match defaults in C++, the shipped TOML and
   the Mods Config spec. Update the devbench description and expose plain
   values that show whether the feature fired and why.

4. Replace the template examples with tests for the acceptance checks and
   config defaults. Document installation, controls and settings in README.md.
   In the mod's CLAUDE.md, record where the behavior lives, what resets on
   load and how to verify it. Remove unused placeholders and example links.

5. Use the installed Visual Studio version. Configure locally with
   -DPOST_BUILD_COPY_PLUGIN=OFF. Run pre-commit on the mod's changed files,
   including new files, build Release and run CTest with failure output.
   Fix failures you can reproduce. Report the DLL path, test results,
   remaining blockers and a short in-game checklist. Leave deployment,
   launching the game and publishing to me.
```

## Follow up in the mod's folder

Start a new session with the mod's own `CLAUDE.md`. The first two prompts continue the Welcome Back VR
example. The last two work with any mod that uses the corresponding framework features.

**Add a setting**

```text
Read CLAUDE.md. Add a default-on switch for the greeting. Turning it off
must cancel any pending greeting. Turning it on takes effect on the next
load. Keep TOML, the Mods Config page and existing users' settings in sync.
Test both transitions and run the config spec check.
```

**Debug a repeated greeting**

```text
Read CLAUDE.md. The greeting repeats after closing the pause menu. Trace
which callback arms it and which frame consumes it. Reproduce that sequence
in a game-free test, fix it and verify a second save load still greets me.
```

**Check a running game with [devbench](../src/core/devbench/README.md)**

```text
Find this mod's devbench tool. Check health, then compare state before
and after I reproduce the problem. Verify liveness.frame advances and
check ageMs and frameStopped before trusting the snapshot. Tell me which
action to perform and what changed. Leave config and saves untouched.
If the tool is unavailable, give me the equivalent manual check.
```

**Upgrade the framework**

```text
Read CLAUDE.md. Compare our pinned framework revision with [target tag or
commit]. Read the intervening Upgrading notes in docs/CHANGELOG.md. Update
the pin and nested dependencies, apply required migrations and refresh the
shared assets listed there. Preserve mod-specific files. Rebuild locally,
run the checks and list the in-game behavior that needs retesting.
```
