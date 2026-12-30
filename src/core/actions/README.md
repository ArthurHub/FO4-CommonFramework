# `core/actions/` — Game Actions

Namespace: `f4cf::actions`

Blocks what the game's own buttons start (a jump, a reload, VATS, the pause menu) and starts it without a button, in
Fallout 4 VR and on flat. It works below the input: a blocked action is refused where the game would act on the button,
and a performed one is started by the engine's own call. No input is hidden or faked, so the button's other uses and the
other mods go on. To hide a button of a VR controller from the game altogether, use the
[input suppressor](../../vr/input/README.md#suppressing-input).

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Usage

[`GameActions.h`](GameActions.h) is the one header a mod includes. The mod needs the frame hook
(`ModBase::Settings::setupMainGameLoop`).

```cpp
#include "core/actions/GameActions.h"
using namespace f4cf::actions;

// a member of the mod: the block ends with it
ActionBlock _jumpBlock;

void MyMod::onGameLoaded()
{
    _jumpBlock = gameActions().block(GameAction::Jump); // the game's own button no longer jumps
    if (!_jumpBlock) {
        logger::warn("Can't block the jump: {}", _jumpBlock.problem());
    }
}

void MyMod::onFrameUpdate()
{
    // on VR: any button, hand, hold or combination of the mod's config
    if (input::controllers().check(g_config.jumpBinding)) {
        if (const auto why = gameActions().perform(GameAction::Jump)) {
            logger::info("No jump: {}", *why);
        }
    }
}
```

| Call | What it does |
|------|--------------|
| `block(action)` | Refuses the game's own trigger until the `ActionBlock` it gives is destroyed, assigned over, or `release()`d. Drop the result and the block is over at once. An empty one says why in `problem()`. |
| `perform(action, arguments)` | Starts it once; for a held one (attack, aim, throw, grab) a short press. A throw's is long enough to throw. |
| `hold(action, arguments)` | Keeps attack, aim, throw, grab, move or turn up until `release(action)`. Asked again it changes the arguments, as where a stick is. |
| `sendToMenu("Accept")` | Gives the open menus a user event: `Accept`, `Cancel`, `LShoulder`, `RShoulder`, `XButton`, `YButton`, `Up`, `Down`, `Left`, `Right`. |
| `canBlock`, `canPerform`, `canHold` | Whether the build's game allows it at all. |
| `lastProblem()` | Why the last `perform` or `hold` came to nothing after it was taken. |

`perform`, `hold`, `release` and `sendToMenu` answer why they can't, and nothing when the order was taken.

```cpp
gameActions().hold(GameAction::Move, { .x = 0.0f, .y = 1.0f });  // walks forward until release()
gameActions().perform(GameAction::Pipboy, { .page = 3 });        // on the map; performed again it closes
gameActions().perform(GameAction::Activate, { .hand = 0 });      // VR: what the left hand points at
```

**Threads:** every call is for the game thread, and so is the end of an `ActionBlock`. Only `canBlock`, `canPerform` and
`canHold` may be asked on any. From another thread go through [`game::runOnGameThread`](../game/README.md).

**When:** from `onGameLoaded` on. Before, the game hasn't made what is hooked and called, and the answer says so.

## What to count on

- Nothing in the game is touched before the first call that needs it. A hook then stays for the session, and passes
  everything on while nothing is blocked.
- A press is blocked whole or not at all. One that began before the block goes on to its release, and one that began
  under it stays refused until the button is let go of.
- A block stops the button, never the game: a quest, a script or an animation that starts the action still does. The
  events the game makes itself, as to end an attack, go through.
- An open Pip-Boy, favorites menu or console can still be closed by its blocked button.
- A start asks the game's own switches first: what a quest, a scene or a menu has switched off isn't started. An action
  is started while it is blocked too, which is what a rebinding needs.
- The player's actions happen in the game's own input for him, right after its handlers. One that finds none within half
  a second, as in a menu, is dropped, and `lastProblem()` says so. The menus but VATS and the
  workshop, the light and the system's actions happen at the end of the frame.
- A hold is dropped the same way when it can't begin.
- A hold always ends with a release: by `release()`, when the game switches the controls off, or in the first input after
  it took none for a quarter of a second, as after a menu. It doesn't go on by itself: call `hold` again. Asked for before the last
  press has ended, which takes a frame, it answers so.
- When the mod throws and `ModBase` stops its frame, its holds end and its blocks don't count until the frame runs again.

## The actions

What a block stops besides is in brackets.

| Action | Block | Start |
|--------|-------|-------|
| `Jump`, `Sneak`, `Sprint`, `RunToggle`, `Reload`, `Vats`, `Pause`, `Favorites`, `Workshop`, `Console`, `QuickSave`, `QuickLoad`, `Screenshot` | yes | once |
| `AutoMove` | flat | once |
| `Move`, `Turn` | yes | hold, with `x` and `y` |
| `Teleport`, `Swim` | VR | no |
| `Activate` | yes (grabbing, leaving power armor) | once, on VR with `hand` |
| `Grab` | with `Activate` | perform or hold, on VR with `hand` |
| `ExitPowerArmor` | with `Activate` | once |
| `Attack` | yes (power attacks) | perform or hold |
| `Aim` | flat (blocking with a melee weapon) | flat: perform or hold |
| `Throw` | yes (flat: `Bash`) | perform or hold |
| `Bash` | flat: with `Throw` | flat: once |
| `Weapon`, drawn or put away | yes (`Reload`; VR: holding the breath) | once |
| `PointOfView` | flat | flat: once |
| `PipboyLight` | VR; flat: with `Pipboy` | once |
| `Pipboy` | yes (flat: `PipboyLight`) | once, with `page` |
| `Wait` | no | once |

Performed again, `Sneak`, `Sprint`, `RunToggle`, `AutoMove`, `Weapon`, `PointOfView`, `PipboyLight`, `Pipboy`, `Pause` and
`Console` go back.

## What can't be done

- **Starting teleporting or swimming** (VR): only the handler's own aiming and strokes do it.
- **Blocking grabbing or leaving power armor alone**: they are the activate button, held. The same for flat's light, which
  is the Pip-Boy's key.
- **Aim, bash and point of view on VR**: it has no button for them. The bash is the swing.
- **Changing the button hints** of the game's menus to a mod's binding.
- **Stopping what a movie or an animation starts**: map clicks, perks, a quest's camera.
- **Blocking a single user event inside an open menu**, as `Accept` in one menu.

## Several mods

Each mod's DLL has its own copy of the framework, and they get along without knowing of each other:

- A hook hands on to the one it found there, another mod's too, and its log line names that mod's DLL. A "no" from
  anyone is no, so the order doesn't matter.
- An action stays blocked while anyone blocks it, and nobody can lift another's block. Inside one mod each `ActionBlock`
  counts, so two of its features can block one action.
- Two mods that both rebind the jump both work: the game's button is blocked, and either mod's button jumps. For a
  player's rebinding as such one mod should own it.
- A button a mod uses for something new still does what the game has on it: block that action too.

## Files

| File | What it is |
|------|------------|
| [`GameActions.h`](GameActions.h) / [`.cpp`](GameActions.cpp) | The API above. |
| [`ActionTable.h`](ActionTable.h) / [`.cpp`](ActionTable.cpp) | `GameAction`, `StartArguments`, and what can be done with each action in the build's game. Plain std. |
| [`BlockList.h`](BlockList.h) / [`.cpp`](BlockList.cpp) | `ActionBlock`, and who blocks what. Plain std. |
| [`PressGate.h`](PressGate.h) / [`.cpp`](PressGate.cpp), [`HeldPress.h`](HeldPress.h) / [`.cpp`](HeldPress.cpp) | Whole presses for a block, and a held press for a start. Plain std. |
| [`ActionHooks.h`](ActionHooks.h) / [`.cpp`](ActionHooks.cpp) | Internal: the hooks, at each handler's `ShouldHandleEvent` or at the one call that acts. |
| [`ActionStarter.h`](ActionStarter.h) / [`.cpp`](ActionStarter.cpp) | Internal: the starts, in the player's input pass, the frame, or the menus' input. |

What each button leads to in the engine is in the RE bench's
[game actions](https://github.com/ArthurHub/FO4-RE-Bench/blob/main/docs/engine/game-actions.md).
