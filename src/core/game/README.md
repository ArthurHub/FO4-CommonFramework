# `core/game/` — game utilities

Use this module to read game state, change the world and respond to events. Everything here is in the `f4cf::game`
namespace and runs on both games, unless its header lives under [`vr/game/`](../../vr/game/) or
[`flat/game/`](../../flat/game/). Most functions are for the game thread, where `onFrameUpdate()` runs.

| I want to | Go to |
| --- | --- |
| Check the player's state or move a node | [Quick reference](#quick-reference), [common mistakes](#traps) |
| Find an item or another form by plugin and ID | [Forms](#forms) |
| List every weapon, NPC or quest | [Reading the load order](#reading-the-load-order) |
| Read or change an inventory | [Inventories](#inventories), [changing an inventory](#changing-an-inventory) |
| Know what an actor holds or wears | [What is equipped](#what-is-equipped), [power armor](#power-armor) |
| Make an NPC an enemy or an ally | [Enemies and allies](#enemies-and-allies) |
| Set health, radiation, SPECIAL or carry weight | [Actor values](#actor-values) |
| Cast a spell, play an idle or a sound, set a perk | [Spells, idles, sounds and perks](#spells-idles-sounds-and-perks) |
| Place something, or move the player | [Placing things](#placing-things), [moving the player](#moving-the-player) |
| Find what is nearby, in the way or pointed at | [What is around](#what-is-around), [ray casts](#ray-casts), [pointing](#pointing), [collision](#collision) |
| Work with the map, a settlement, the clock or the sky | [Map markers](#map-markers), [settlements](#settlements), [time](#time), [weather](#weather) |
| Change something without leaving it in a save | [Changes for a while](#changes-for-a-while) |
| Make, load or list saves | [Saves](#saves) |
| Keep my mod's data with each save | [Co-save](#co-save) |
| Reach the game thread from another thread | [Game thread](#game-thread) |
| React to a hit, damage, a death or another event | [Hits](#hits), [health loss](#health-loss), [game events](#game-events) |
| Change what perks give | [Perk entry points](#perk-entry-points) |
| Call a script or run a console command | [Papyrus](#papyrus), [console](#console) |
| Read a form's conditions, or what starts a quest | [Conditions and quest starts](#conditions-and-quest-starts) |
| Follow menus, add a pause menu entry, translate text | [Menus and texts](#menus-and-texts) |
| Read keys, mouse or gamepad on flat | [Keyboard, mouse and gamepad](#keyboard-mouse-and-gamepad) |
| Track VR hands, turn the player or detect a gesture | [VR player](#vr-player), [activation spheres](#activation-spheres) |
| Load, check or tint a model | [Models and shaders](#models-and-shaders) |
| Look up a header | [Files](#files) |

[FO4-CommonLib](../../../external/FO4-CommonLib/README.md#what-works-on-vr) supplies the engine types, functions and
addresses. See the [migration table](../../../docs/tech/f4vr-to-commonlib-migration.md) for helpers that moved there.

## Quick reference

Use these checks inside [`onFrameUpdate()`](../../README.md#frame-order). The game can allocate the
player before loading the player's 3D. Recheck each frame before accessing nodes.

```cpp
#include "core/game/GameUtils.h"
#include "core/game/PlayerNodes.h"

// Inside the mod's update, with the template's using namespace f4cf.
if (!game::isPlayerLoaded() || game::isGameMenuTakingInput()) {
    return;
}

if (game::isInPowerArmor() || game::isWeaponDrawn()) {
    // Apply the feature while the player is ready.
}
```

For a VR-only operation, include the [VR node accessors](../../vr/game/VRPlayerNodes.h).
For example, after the player check above, hide the wand's laser when the feature activates.

```cpp
#ifdef ENABLE_FALLOUT_VR
if (auto* root = game::getRootNode()) {
    if (auto* laser = RE::NiNodeUtils::FindNode(root, "PrimaryWandLaserPointer")) {
        RE::NiNodeUtils::SetVisible(laser, false);
        RE::NiNodeUtils::UpdateTransformFromParent(laser);
    }
}
#endif
```

Use `game::getVRPlayerNodes()->hmdNode` for the headset and `game::getPrimaryWandNode()` for
the primary controller. Drop cached node pointers [before a new session](../../README.md#plugin-lifecycle).

[`PlayerNodes.h`](PlayerNodes.h) has the player and its nodes on both games:

- `getPlayer()`, and `getLoadedPlayer()`, which is null until a game is loaded.
- `getRootNode()`, `getFirstPersonSkeleton()`, `getWeaponNode()` and more. Those that read the player's 3D without a
  check are only for while `isPlayerLoaded()` is true.

[`GameUtils.h`](GameUtils.h) has the everyday helpers:

- **Player and weapon:** `isWeaponDrawn`, `isInPowerArmor`, `getEquippedWeaponName`, `isMovementSafe`, `isSurvivalMode`
  and more.
- **Other actors:** `isDead`, and `startCombat` by one of three engine entry points.
- **Settings:** `getIniSetting`, and `findSetting` for a game or an INI setting.
- **UI:** `showNotification`, `showMessagebox`, `isGameMenuTakingInput`.
- **Models:** `getClonedNiNodeForNifFile` loads a `.nif` as a UI node.
- **Papyrus:** `callPapyrusGlobalFunction`, `callPapyrusMethod`, `callPapyrusScriptMethod` ([Papyrus](#papyrus)).

## Traps

- **Update after a move.** After moving or re-parenting nodes, call `RE::NiNodeUtils::UpdateWorldDataDown` /
  `UpdateTransformFromParent`. Otherwise the engine keeps the old world transforms: "the node moved, but nothing
  changed".
- **`startCombat` on an actor already fighting the target does nothing.** That is not a failure.
- **Menu input.** `isGameMenuTakingInput()` checks for a game menu that pauses, uses the cursor or menu
  context, or is modal. Pass `true` to include menus with an active input context such as workshop mode.
  Both checks ignore the framework's own `F4CF_` menus.
- **The framework has no addresses of its own.** A game function, setting or hook site it needs goes in
  FO4-CommonLib, with a `// VR:` marker its address check reads.

## Forms

A form ID changes with the load order. In a config, a list or a file, keep a form as its plugin's file name and its ID
within that plugin:

```cpp
#include "core/game/Forms.h"

if (const auto kept = game::getPluginForm(*weapon)) { // none for a form made as the game runs
    save(kept->plugin, kept->localId);                // "Fallout4.esm", 0x4822, the 10mm pistol
}
// another session, another load order: null where the plugin is not enabled or the form is gone
const auto form = game::findForm("Fallout4.esm", 0x4822);
const auto name = form ? game::getFormName(*form) : std::string();
```

- **When:** once the game's data is loaded, from `onGameLoaded` on. Before that, plugins have no index. After it, any
  thread may ask, such as a `common::BackgroundRead` over the load order.
- **Only enabled plugins count.** The game also lists the plugins of its Data folder that are not enabled, with no
  index. `findPlugin` and `findForm` skip those.
- **Light plugins** (FE, a 12-bit index) work on flat, and on VR where FalloutVRESL or Daytripper adds them.
- **The plugin that defines a form** comes from the form ID's index (`findPluginOf`). `TESForm::GetFile(0)` is not the
  same: for a placed reference it can be a plugin that edits it. A record that a plugin adds under its master's index
  belongs to the master.
- **Game text is often not UTF-8.** An English plugin's texts are Windows-1252, a translated one's often UTF-8. ImGui
  and JSON take only UTF-8. Get a name with `getFormName`, and pass any other text of the game's data through
  `gameTextToUtf8`.

`getKeywordEditorIds` has the editor IDs of a form's keywords. To take a form ID apart or put one together, use
[`FormIds.h`](FormIds.h): `isRuntimeFormId` (FF), `isLightFormId` (FE), `pluginIndexOf`, `localFormId`, `fullFormId` and
`lightFormId`.

## Reading the load order

A list of every weapon, NPC or quest reads thousands of records, which is too slow for a frame. Read them once on a
worker with a [`common::BackgroundRead`](../common/README.md#reading-in-the-background). It starts at the first ask
after `onGameLoaded`:

```cpp
#include "core/common/BackgroundRead.h"
#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"

common::BackgroundRead<std::vector<Weapon>> g_weapons([] {
    return [forms = game::FormArrays::copy({ RE::ENUM_FORM_ID::kWEAP })] { // game thread: the copy
        const auto ranks = game::getPluginRanks();                         // a worker from here on
        std::vector<Weapon> weapons;
        for (const auto* weapon : forms.of<RE::TESObjectWEAP>()) {
            if (const auto kept = game::getPluginForm(*weapon)) {
                weapons.push_back({ game::getFormName(*weapon), *kept, ranks.at(kept->plugin) });
            }
        }
        return weapons;
    };
});
```

- **Never walk a live form array on a worker.** The game adds to some as it runs, such as the NPCs' when it makes
  leveled actors. `FormArrays::copy` copies them on the game thread. It leaves out the forms made as the game runs (FF),
  which the game may delete.
- **A plugin's place** (`getPluginRanks`) is its place in the game's file list, with full and light plugins in one
  order. A form ID's index does not give that order: light plugins have indexes of their own, all under FE.
- **The plugins themselves** (`getPlugins`) are those of the Data folder, loaded or not, with their masters and the
  missing ones.
- **Every form by editor ID** (`readEditorIds`) reads the game's map of editor IDs. The map has some types, such as
  cells, and lacks others, such as NPCs. Some of its entries point to no form, and a call on one crashes, so
  `readEditorIds` checks each against the form-by-ID map.
- **One form by its editor ID** is `RE::TESForm::GetFormByEditorID`.

## Inventories

An inventory is a list of items, each with a chain of stacks. A stack holds the copies that are alike: a plain 10mm
pistol and one with a scope are two stacks of one item. `getInventoryStacks` returns all the stacks, or one item's, from
the player, an actor or a container:

```cpp
#include "core/game/Inventory.h"

// destroy the worn-out fusion cores: the last stack first, so the places of those left hold
const auto stacks = game::getInventoryStacks(container, fusionCore);
for (auto it = stacks.rbegin(); it != stacks.rend(); ++it) {
    if (it->getHealth().value_or(1.0f) < 0.1f) { // none is full
        game::removeStack(container, *it);
    }
}
```

Each `InventoryStack` has its place, count and flags, and reads its name, instance data, mods, health and extra data on
demand.

- **Use stacks at once.** The fields are from the time the stacks were taken. `getName()`, `getMods()` and the like read
  the stack as it is now, each under the lock. Don't keep stacks over frames. Never keep a raw pointer to a stack's
  extra data: the game frees and replaces it.
- **Remove from the last stack to the first.** The game's calls find a stack by its place (`index`), and a removal moves
  the item's later stacks up.
- **Take the stacks again after any other change.** An add, an equip or a mod can split, merge or reorder them.
  `isSameStack` finds a stack again across two reads, for example to tell which one an add made or grew.
- **Instance data** is null for a stack with none of its own. The item is then as its record, whose data is
  `object->GetBaseInstanceData()`. That is a part of the record, so never put it in a `BSTSmartPointer`.
- **Not every entry of `getMods()` is attached.** One may be `disabled`, or dead (`isLiveMod` false), as a plugin no
  longer loaded leaves it.
- **The lock is not held** once the stacks are returned, so you may do anything with them. If you walk `inventoryList`
  yourself, hold its `rwLock` for the walk and do not add, remove or equip under it. The game takes the same lock to
  write, and would wait forever for the read to end.

### What is equipped

`getHeldWeapon` has the weapon in an actor's hand, and `getWornArmor` the armor in a slot:

```cpp
#include "core/game/Equipping.h"
#include "core/game/GameUtils.h"
#include "core/game/ItemFacts.h"

if (const auto held = game::getHeldWeapon(*player)) {
    // two magazines of what the weapon takes as it is built, its receiver's caliber
    const auto ammo = game::getWeaponAmmo(*held->weapon, held->instance.get());
    if (ammo.ammo) {
        game::addToInventory(*player, *ammo.ammo, 2 * ammo.perMagazine);
    }
}
const auto hat = game::getWornArmor(*player, 30); // slot 30, where hats and helmets are
const bool hasLamp = game::hasKeyword(hat, 0xB34A6); // the keyword of headgear with a lamp; false for no hat
```

There are several ways to ask for the held weapon:

| For | Use |
|-----|-----|
| Any actor's weapon as it is built: instance data, ammo, aim model, muzzle flash | `getHeldWeapon(actor)` |
| Grenades and mines too | `getEquippedWeapons(actor)` |
| Only the player's weapon record or its name | `getEquippedWeapon()`, `getEquippedWeaponName()` ([`GameUtils.h`](GameUtils.h)) |
| The moment it changes, on VR, for example to load a weapon's offsets | [`EquippedWeaponHandler`](../../vr/game/EquippedWeaponHandler.h) ([VR player](#vr-player)) |

Don't use `getEquippedWeaponData()` ([`PlayerNodes.h`](PlayerNodes.h)) in new code. It returns the first equipped item's
data, which is a grenade's where that is first.

- **`getData()` is the record's** where the weapon has no instance. A change to it changes every copy of the weapon, so
  keep the old value and put it back.
- **A slot is a place on the body, not an item.** One armor can fill several slots, and each of them answers it: an
  outfit fills the body and the hands. [`BipedSlots.h`](BipedSlots.h) lists the slots by the Creation Kit's numbers, 30
  to 61, with `bipedSlotsOf(mask)` and `bipedSlotBit(slot)`.
- **`getWornArmor` reads the actor's 3D.** A change shows once the game has built it, and an actor that is not loaded
  wears nothing. Its equipped stacks (`isEquipped()`) are in the inventory all the same.
- **A magazine of a fusion core's weapon** is one core, whose shots are the weapon's capacity. Give `perMagazine` of the
  ammo, not `capacity`.

[`ItemFacts.h`](ItemFacts.h) also has `getDefaultMods`, the mods an item comes with, and `isNonPlayable`.

### Changing an inventory

| To | Use | On |
|----|-----|----|
| Add, remove or rename | `addToInventory`, `removeStack`, `emptyInventory`, `renameStack` ([`Inventory.h`](Inventory.h)) | Any reference |
| Put a mod on or take one off, as the workbench does | `attachMod`, `removeMod` ([`ObjectMods.h`](ObjectMods.h)) | Any reference |
| Equip a stack | `equipStack` ([`Equipping.h`](Equipping.h)) | An actor |
| Have the game build an equipped item anew | `reequipItem`, `reequipHeldWeapon` | An actor |
| Update the resistances and weight after a change of item data | `refreshItemValues` | An actor |
| Draw the weapon again after a re-equip | `WeaponRedraw` | The player only |

Call all of them on the game thread. Give them a freshly taken stack, and take the stacks again after the change.

A mod on the player's held weapon takes some frames, as the game equips the weapon again to build it anew:

```cpp
#include "core/game/Equipping.h"
#include "core/game/ObjectMods.h"

// the press: whether the weapon is drawn is read before the change
const bool drawn = player->GetWeaponMagicDrawn();
if (game::attachMod(*player, stack, *scope) && drawn) {
    _redraw.emplace(); // std::optional<game::WeaponRedraw>
    _redrawUntil = std::chrono::steady_clock::now() + 5s;
}

// onFrameUpdate: once the weapon is equipped again, until it is drawn
if (_redraw) {
    const auto stacks = game::getInventoryStacks(*player, *weapon);
    const bool equipped = std::ranges::any_of(stacks, &game::InventoryStack::isEquipped);
    if ((equipped && _redraw->poll()) || std::chrono::steady_clock::now() > _redrawUntil) {
        _redraw.reset();
    }
}
```

- **At once or later:** an add, a removal, a name and a mod are in the inventory on return. An equip is done on a later
  frame: take the stacks again until the item's `isEquipped()`, with a time limit.
- **One copy changes.** A mod or a name on a stack of more than one splits a copy off it. On an equipped stack, a mod
  goes on the equipped copy, or on another with `StackCopy::Spare`. A name goes on another copy.
- **An equipped stack may not be the held one.** When the engine splits a copy off an equipped stack, it gives the copy
  the equipped mark too. `StackCopy::Spare` and `renameStack` take that mark off, but the game's own rename does not.
  Two stacks are then `isEquipped()` with one copy held. Ask `getHeldWeapon`, which reads the game's own list.
- **A newly added item joins an equipped stack** of the same build. To change that item alone, change a spare.
- **Holstered on VR:** a re-equip, the game's own too, at times leaves the weapon holstered and the hand empty until the
  trigger draws it. The engine ignores a draw asked too soon, so `WeaponRedraw` asks until it takes.
- **After a change of item data,** some values are stale. The game works out things such as a weapon's cone of fire only
  as it equips the item: call `reequipHeldWeapon` or `reequipItem`. It also keeps the resistances of worn armor and the
  weight carried: after changing an item's rating, resistances or weight, call `refreshItemValues(actor)`.
- **Dead mods:** the engine removes the wrong mod of a stack where a dead one comes before it. `attachMod` and
  `removeMod` move the dead ones to the end first. If you call the engine yourself, you must too.

### Power armor

There are two ways to ask whether the player is in power armor. They differ for a short time as the player enters and
leaves:

| For | Use |
|-----|-----|
| Rules: what any actor can do, wears or carries | `RE::PowerArmor::ActorInPowerArmor(actor)`, the engine's own state, which the game swaps at once |
| What goes by the body shown, such as a hand's size or a UI offset | `isInPowerArmor()` ([`GameUtils.h`](GameUtils.h)), the player's 3D, which the game builds anew after the swap |

`isInPowerArmor()` is false while the player has no 3D. Neither is true during the walk-in, before the swap.

[`PowerArmor.h`](PowerArmor.h) reads and changes the armor itself:

- **Worn by the player or any actor:** the frame (`getWornPowerArmorFrame`) and the pieces by slot
  (`getWornPowerArmor`).
- **Condition and charge:** `repairPowerArmor`, `getPowerArmorCharge`, `refillPowerArmorCharge`.
- **Standing in a cell:** `findPowerArmorFrames`. `placePowerArmor` places a frame with the contents you give it.

Placing a frame ready to enter takes some frames of the game:

```cpp
#include "core/game/Placing.h"
#include "core/game/PowerArmor.h"

// the press: the pieces and a fusion core, two meters ahead of the player
const auto core = RE::TESForm::GetFormByID<RE::TESBoundObject>(game::FUSION_CORE_FORM_ID);
_frame = game::placePowerArmor(position, heading, { helmet, torso, leftArm, rightArm, leftLeg, rightLeg, core });
_show.emplace(_frame); // std::optional<game::DelayedEnable>
_showUntil = std::chrono::steady_clock::now() + 5s;

// onFrameUpdate, until the frame is there
if (_show && (_show->poll() || std::chrono::steady_clock::now() > _showUntil)) {
    _show.reset();
}
```

- **A frame never shown is still there,** disabled. It is persistent, so the save keeps it. After the time limit, call
  `deleteReference` on it.
- **A piece's condition is kept twice** while it is worn. The stack's `getHealth()`, 0 to 1, stays with the piece. The
  actor value (`getPowerArmorConditionValue`) is a percent. Changing one does not change the other, and
  `repairPowerArmor` sets both.
- **A broken piece is not worn.** The game takes it off at health 0 and leaves it in the inventory.
- **The charge of a worn frame** is an actor value (`getPowerArmorCharge`). The core's health is written as the player
  steps out. For a frame standing in the world, the charge is the core's `getHealth()`, none for a full one.
- **An actor in power armor wears the frame too,** as an armor with the pieces' keyword (`isPowerArmorPiece`) and no
  slot.
- **A worn frame's reference is disabled.** A check for a reference that is gone must spare `getWornPowerArmorFrame`.

[`PowerArmorSlots.h`](PowerArmorSlots.h) has the six slots, and tells a piece's slot and family by its keywords:
`powerArmorSlotOfKeyword`, and `powerArmorKeywordToken`, which reads `dn_PowerArmor_T45` as `T45`.

## Actors

### Enemies and allies

An NPC placed as the player's enemy attacks some frames later, once the game gave it its AI process:

```cpp
#include "core/game/Hostility.h"
#include "core/game/Placing.h"

// the press: keep the handle, to take the NPC away again
_spawned = game::placeInWorld(*raider, position, heading);
const auto reference = _spawned.get();
if (const auto actor = reference ? reference->As<RE::Actor>() : nullptr) {
    _attack = game::makePlayerEnemy(*actor); // std::optional<game::DelayedAttack>
    _attackUntil = std::chrono::steady_clock::now() + 10s;
}

// onFrameUpdate, until it attacks
if (_attack && (_attack->poll() || std::chrono::steady_clock::now() > _attackUntil)) {
    _attack.reset();
}

// later
if (const auto spawned = _spawned.get(); spawned && !spawned->IsDeleted()) {
    game::deleteReference(*spawned);
}
```

| To | Use |
|----|-----|
| Ask whether an actor is the player's enemy now | `isHostileToPlayer` ([`Hostility.h`](Hostility.h)) |
| Make it an enemy or an ally | `makePlayerEnemy`, with the `DelayedAttack` that starts its attack, or `makePlayerAlly` |
| End its anger after the player hit it | `makePeaceWithPlayer` |
| Have it attack nobody | `pacify` |
| Put an actor in one faction alone | `joinOnlyFaction` ([`Factions.h`](Factions.h)) |
| Read or set how a faction treats the player | `getReactionToPlayer`, `setReactionToPlayer` |
| Find the companion and Dogmeat | `getCompanions()` ([`Companions.h`](Companions.h)), also for a mod that does not use the game's quest |

- **Keep a placed reference by its handle, not its form ID.** The game gives the ID to another reference once the first
  is deleted. The handle finds only the one placed.
- **A Unique NPC** (`TESNPC::IsUnique`) has its factions on its record, which every reference of it shares and the save
  keeps. `makePlayerEnemy`, `makePlayerAlly` and `joinOnlyFaction` leave such an NPC as it is, and their return value
  says so.
- **Joining a faction is not enough.** The game goes by the friendliest relation of two actors' factions, so an actor
  made an enemy must leave its own. `getNpcFactions` finds them through the templates of a leveled NPC.
- **An actor the player hit stays hostile** after its combat is stopped. Its anger keeps it so, and so does its crime
  faction, which a companion has of its own. `makePeaceWithPlayer` undoes all three. Then ask `isHostileToPlayer` for
  some frames.
- **An enemy by its factions** is still one after peace is made. `pacify` makes it Unaggressive too, so it attacks
  nobody until attacked. The game saves that. `isPacified` tells whether it holds.
- **A faction's reaction is not all.** A faction that holds the player an enemy, or expelled them, treats them as an
  enemy whatever its reaction. `getReactionToPlayer` and `setReactionToPlayer` take those marks into account.

[`NpcTemplates.h`](NpcTemplates.h) reads what an NPC's record takes from its templates, and is safe on a worker.
`getNpcTemplateFacts` tells whether the NPC is leveled and the race it will have. `getNpcFactions` has the factions it
may have. Each part comes from its own template where the record has one (`templateForms`), else from the record's
template.

### Actor values

A value is its base with three modifiers added: permanent, temporary (what effects such as chems add while they last)
and damage. `GetActorValue` is all of it, the value now. `getMaxActorValue` leaves out the damage: it is the most that
health or action points fill to. The game saves all of it.

| To | Use |
|----|-----|
| Know the most health or action points fill to now, a chem's bonus included | `getMaxActorValue(actor, value)` ([`ActorValues.h`](ActorValues.h)) |
| Set health, action points, radiation or a limb's condition to a number | `setCurrentActorValue(actor, value, target)`, no higher than `getMaxActorValue` |
| Set what the player's level-up sets, such as a SPECIAL, or a value's maximum | `actor.SetBaseActorValue(value, number)`, the engine's own, as the console's `setav` |
| Have a value be a number now whatever perks and chems add, such as movement speed | `setActorValueThroughBase(actor, value, target)` |
| Give a lasting bonus, such as 50 more carry weight | `setPermanentModifier(actor, value, 50.0f)`: it sets and does not add, so calling it at every load is safe |
| Have a changed game setting count, such as carry weight's `fAVDCarryWeightBase` | `refreshDerivedActorValue(actor, value)` |
| Heal all, the limbs too | Radiation to 0 first, as it lowers how far health goes, then `actor.RestoreFullHealthAndConditions()` |

```cpp
#include "core/game/ActorValues.h"

const auto& values = *RE::ActorValue::GetSingleton();
game::setCurrentActorValue(*player, *values.rads, 0.0f);
game::setCurrentActorValue(*player, *values.health, game::getMaxActorValue(*player, *values.health) * 0.5f);
```

- **`GetPermanentActorValue` is no maximum.** It leaves out the temporary modifier, so a value filled to it loses a
  chem's bonus: action points of 105 with Buffjet would be set to 70.
- **`SetActorValue` sets the base,** as Papyrus `SetValue` does. On health it changes the maximum, not the health.
- **Radiation counts up** as damage from a maximum of 0. `RestoreActorValue` does not raise it, `setCurrentActorValue`
  does.
- **A worn power armor piece's condition** has its maximum lowered by a hit. Use `repairPowerArmor` for that.

### Spells, idles, sounds and perks

- **Spells** ([`Spells.h`](Spells.h)): `castSpellOnSelf` casts a spell of an actor on itself at once, as Papyrus
  `Spell.Cast`. `getActiveEffects` has the effects an actor is under, and `getEffectPlace` tells apart those the game
  has not numbered. `hasOwnSpell` tells whether a spell is the actor's own or its record's.
- **Idles** ([`Idles.h`](Idles.h)): `playIdle` plays an idle animation on an actor near the player once its conditions
  hold, and `stopIdle` leaves it. The game keeps no record of which one it plays.
- **Sounds** ([`Sounds.h`](Sounds.h)): `playSound` plays a sound descriptor where a reference is, and follows it. It
  returns a handle for `stopSound`.
- **Perks** ([`Perks.h`](Perks.h)): `getPerkRank` and `setPerkRank` read and set the player's rank of a perk, by its
  first rank's record. `getPerkRanks` has the records of its ranks. A rank taken away is gone on a later frame.

## The world

### Placing things

- `placeInWorld` ([`Placing.h`](Placing.h)) places one of any object, an NPC too, where the player is, as the console's
  `placeatme`. `deleteReference` takes it away for good.
- `DelayedEnable` shows a reference that was disabled, such as one filled out of sight, and tells when its 3D is there.

The examples under [power armor](#power-armor) and [enemies and allies](#enemies-and-allies) use them. A heading is in
radians: [`Headings.h`](Headings.h) converts to and from degrees, 0 to under 360, to show or keep (`headingDegrees`,
`headingRadians`).

### Moving the player

| To | Use |
|----|-----|
| Go anywhere in the game, through a loading screen where it must | `movePlayerTo(place, position, heading)`, `movePlayerTo(reference)`, `movePlayerToCell(cell)`, `movePlayerToSquare(world, x, y)` ([`PlayerTravel.h`](PlayerTravel.h)) |
| Know whether that works now, and why not | `getPlayerMoveBlock()` |
| Know whether a step in the loaded world runs into something, such as a dash or a teleport in sight | `isMovementSafe(player, from, to)` ([`GameUtils.h`](GameUtils.h)), a ray and no more |
| Bring an actor or any reference to the player | `moveToPlayer(reference, position, heading)` |

```cpp
#include "core/game/Forms.h"
#include "core/game/GameUtils.h"
#include "core/game/PlayerTravel.h"

if (game::getPlayerMoveBlock() == game::PlayerMoveBlock::GameMenu) {
    game::showNotification("Close the menu first.");
} else if (const auto place = game::findForm("Fallout4.esm", 0x3C)) { // the Commonwealth
    game::movePlayerTo(*place, position, heading);
}
```

- **The game makes the move on a later frame.** `player->queuedTargetLoc.isValid` is true until then. After it, wait for
  the `LoadingMenu` to close before reading the new place.
- **Two states spoil a move,** so the functions return false in them. Behind a game menu, the game drops the move
  without a word. From furniture (a chair, a terminal or a vertibird) it loads without end. The console's `moveto` does
  the same.
- **A place in an exterior is its worldspace,** not the exterior cell. `isPlayerDestination` tells whether a form is
  one.

### What is around

`findReferencesNear(origin, radius)` goes through every cell the game has loaded around the player. In an exterior, a
reference's own cell is only one of many. It returns disabled and deleted references too:

```cpp
#include "core/game/Places.h"
#include "core/game/PowerArmor.h"

// the power armor frames within 10 meters, in the next cell too
for (const auto& [reference, distance] : game::findReferencesNear(player->GetPosition(), 700.0f)) {
    const auto base = reference->GetObjectReference();
    if (base && game::isPowerArmorFrame(*base) && !reference->IsDisabled() && !reference->IsDeleted()) { /* ... */ }
}
```

- **One cell** is `findPowerArmorFrames(cell)` for frames. For anything else, walk the cell's `references` between
  `CellRefLockEnter()` and `CellRefLockLeave()`, as another thread changes them.
- **`getCellsAroundPlayer`** has the loaded cells themselves.
- **Names:** `getPlaceName` and `getCellName` tell what the place a reference is at is called.
- **`cell->worldSpace` is a pointer for an exterior cell only.** Use `getWorldspace(cell)`, which is null for an
  interior.
- **A persistent reference has no parent cell while its cell is not loaded,** such as a companion far away.
  `getReferenceCell` finds the one it is saved in.

### Ray casts

`castRay` tells what is between two points: whether one is seen from the other, or what a wand points at.

```cpp
#include "core/game/RayCast.h"

// Can the player see the actor? Neither bodies nor glass block the view here
namespace Layers = RE::CollisionLayers;
const game::RaySettings sight{ .passThrough = Layers::INVISIBLE_LAYERS | Layers::TRANSPARENT_LAYERS | Layers::ACTOR_LAYERS, .endMargin = 15.0f };
const bool seen = !game::castRay(eye, chest, sight).hit;

// What is the wand pointing at?
if (const auto hit = game::castRay(wand, wand + forward * 2000.0f).hit) {
    const auto reference = RE::TESObjectREFR::FindReferenceFor3D(hit->object.get()); // null for the land and for merged statics
}
```

- **The layers decide.** A ray stops on the first thing whose layer is not in `passThrough`. By default it passes only
  the invisible volumes, which fill the air of most cells. When you give a mask of your own, add
  `RE::CollisionLayers::INVISIBLE_LAYERS` to it.
- **It meets the body it starts in,** such as the player's from the HMD. Pass through `ACTOR_LAYERS`, or start outside
  it.
- **`endMargin` is for a point on a thing,** such as a hit's impact. The ray ends that far before the point, so the
  thing itself is not in the way.
- **No hit is not always clear.** Check `end`, as a test that only asks for a `hit` takes `NoWorld` and
  `CastLimit` for clear:
  - `Clear`: nothing is in the way.
  - `NoWorld`: there is no physics world to cast in, as while a cell loads.
  - `CastLimit`: the ray used its 6 casts. Each thing passed through takes one more.
- **To find why a ray ended where it did,** give a vector as `passed` and read what the ray passed through.
  `RE::CollisionLayers::GetName(hit.filter)` names a layer.

### Collision

`findCollisionBodies` returns the bodies of the physics world near a place: what things collide with. Use it to find a
missing or misplaced one, which shows nowhere in the game.

```cpp
#include "core/game/Collision.h"

// now and then: it walks every body of the world
auto bodies = game::findCollisionBodies(player->data.location, 700.0f); // nearest first, in game units

// each frame
game::updateCollisionBodies(bodies);       // where they are now, those gone dropped
meshes.build(bodies, 1500us);              // game::CollisionMeshes meshes; a few shapes a frame, until it answers 0
for (const auto& body : bodies) {
    if (body.capsule) {
        // a capsule or a ball, in the body's space
    } else if (const auto* mesh = meshes.find(body)) {
        // mesh->points in the body's space, mesh->edges between them; no edges: a shape Havok makes no mesh of
    }
}
```

- **A body is not a reference.** An actor has one for each limb. The land and the statics a cell merged have no
  reference of theirs, and `reference` is null.
- **The layer** is `RE::CollisionLayers::GetLayer(body.filter)`, its name `GetName(body.filter)`.
- **Never read `shape`.** It only tells one shape from another, and the body may be gone.
- **Call from `onFrameUpdate`, on the game thread.** Each function takes the world's read lock, which a physics step's
  own callbacks must not wait for.
- **The mesh is Havok's own.** Every shape class can make one: a hull's faces moved out by its radius, a building's
  triangles, a compound's parts where they are. So a new kind of shape needs no code here.

[`MeshEdges.h`](MeshEdges.h) turns a triangle mesh into the lines that show its shape. `makeEdgeMesh` leaves out those
inside a flat face, and `edgesNear` has the edges near a place.

### Pointing

`getThingsOnRay` is `castRay` for a player who points. It returns the first thing on a ray with its reference, or
several, one behind another, past the player's own body. The ray is a wand's on VR and the mouse's on flat:

```cpp
#include "core/game/Pointing.h"

#ifdef ENABLE_FALLOUT_VR
const auto ray = imgui::pointer().handRay(true);          // the primary hand's, as it points at a panel
#else
const auto ray = game::getScreenRay({ .x = mouse.x, .y = mouse.y });  // flat/game/ScreenRay.h
#endif
if (const auto things = ray ? game::getThingsOnRay(*ray, 8192.0f) : std::vector<game::PointedThing>(); !things.empty()) {
    const auto& [position, distance, reference] = things.front();
}
```

- **No reference** means the land, or statics the game merged into the cell's mesh. The ray ends there.
- **A ray meets nothing that has no collision,** such as a marker or a trigger volume.
- **`getGroundUnder`** is the floor under a point, through bodies. Give a point above the surface.
- **Game thread only.**

On flat, [`ScreenRay.h`](../../flat/game/ScreenRay.h) also has `getScreenPixel(position)`, where a point of the world is
on the screen.

### Map markers

`getMapMarkers` returns every map marker of the load order with its name, its worldspace and whether it is discovered.
`revealMapMarker` shows one on the map, for fast travel too if you ask for it:

```cpp
#include "core/game/MapMarkers.h"

// show every marker of the Commonwealth on the map, without fast travel to it
for (const auto& marker : game::getMapMarkers()) {
    if (marker.worldspace->formID == 0x3C) {
        game::revealMapMarker(*marker.reference, false);
    }
}
```

- **Read the markers on the game thread, and again after a load.** A marker is a reference, not a record, so an index on
  a worker can't read it. The game changes its flags and enables it as it runs, and a save has its own.
- **One marker's flags now** are `reference->GetMapMarkerData()->flags`: `kVisible` is discovered, `kCanTravelTo` a fast
  travel target. To reveal it, use the function. Flags set alone are not saved, and the map is not told.
- **Go to one** with `movePlayerTo(*marker.reference)`.

### Settlements

A settlement is its workshop, the workbench reference its things are linked to. `getSettlementWorkshop` returns the one
of the settlement the player is in:

```cpp
#include "core/game/Placing.h"
#include "core/game/Settlements.h"

if (const auto workshop = game::getSettlementWorkshop()) {
    game::repairSettlement(*workshop);

    auto limit = game::getBuildLimitInForce(*workshop);
    limit.triangles *= 2.0f;
    limit.draws *= 2.0f;
    game::setBuildLimit(*workshop, limit);

    // a settler, the game's WorkshopNPC (Fallout4.esm 0x20593), who finds work there
    const auto placed = game::placeInWorld(*settler, position, heading).get();
    if (const auto actor = placed ? placed->As<RE::Actor>() : nullptr) {
        game::addSettler(*workshop, *actor, true);
    }
}
```

- **Placing is not enough.** The settlement counts what its workshop is linked to and its script was told of. Follow
  `placeInWorld` with `addSettler`, or with `addBuiltObject` for a workbench or a turret, which is an actor but no
  settler. Before `deleteReference`, take it out again with `removeSettler` or `removeBuiltObject`.
- **The script does it later.** Those four queue a call to `WorkshopParentScript`, so the population does not change in
  the frame of the call.
- **A build limit of 0** is the game's default, not none, and twice it is still the default. `getBuildLimit` is the
  settlement's own, 0 and all. `getBuildLimitInForce` has the default in its place: that is the limit to scale.
- **Its stock** is the workshop's own inventory: `addToInventory(*workshop, item, count)`.
- **What an object gives,** such as food or beds, is its base of each of `getSettlementResources()`. The settlement's
  own numbers are actor values of the workshop, Fallout4.esm's `WorkshopRating...` records, such as
  `WorkshopRatingPopulation`.

[`Settlements.h`](Settlements.h) also has the settlement's name and happiness, and `getSettlementObjects`: what it has,
and what of it is damaged.

### Time

`getGameTime` and `setGameTime` read and set the date and time:

```cpp
#include "core/game/GameTime.h"

// half past one in the afternoon of the same day
if (auto time = game::getGameTime()) {
    time->hour = 13.5f;
    game::setGameTime(*time);
}
```

- **To freeze the time of day,** keep a `GameTime` and `setGameTime` it every frame. The timescale alone does not do it,
  as waiting, sleeping and fast travel move the time too.
- **`setGameSpeed`** is slow motion for the whole game, not the clock's timescale. The game neither saves it nor resets
  it at a load, so put 1 back in `onGameSessionLoaded`.
- **For what moves or fades with the game,** use `getFrameGameTime()`, the seconds of game time the frame took. It is
  slower in slow motion and 0 while `isGamePaused()`. The engine's own `BSTimer::delta` runs on in the pause menu.
- **To show an hour,** `clockText(13.5f)` ([`GameCalendar.h`](GameCalendar.h)) is "13:30". That header also has the days
  of a month in the game's calendar.

**`daysPassed` is what the game's timers count.** The game works it out each frame from the hour and the whole days it
counts itself. What you set changes it in different ways:

| You set | The timers |
| --- | --- |
| The hour, forward | That time passes for them |
| The hour, back | That time is taken away |
| The date | Nothing changes |
| `daysPassed`, or the `GameDaysPassed` global | Nothing: the value is gone in the next frame |

Where the time you set is over a midnight, call `stepDaysPassed(1)`, or `-1` when going back, to move the count with it.

### Weather

`setWeather` sets the weather once, at once or blended in. `holdWeather` keeps one:

```cpp
#include "core/game/Weather.h"

game::setWeather(*storm, true); // blends in, and the climate goes on from it

// or, to keep it: every onFrameUpdate while it is wanted
game::holdWeather(*storm);
```

- **No engine call keeps a weather.** The game clears the override of `Sky::ForceWeather`, the console's `fw` with
  override, in a few hours. `holdWeather` takes each change back before it shows. Stop calling it and the climate goes
  on.
- **A weather set to blend in during a blend waits** for that one. `getSkyWeather()->next` has it.
- **`getSkyWeather`** has the weather the sky shows, and `getWeatherKind` tells what kind a weather is.

## Changes for a while

A mod may change a global, a keyword on an actor or a weapon's data while something is on. The next save would keep that
change. A hold is such a change that no save has: a save made at any time has the values from before it. After a crash,
or with the mod removed, there is nothing to clean up.

- **`saveHolds()`** ([`SaveHolds.h`](SaveHolds.h)) is for what the game saves. [`HeldGlobals.h`](HeldGlobals.h) and
  [`HeldKeyword.h`](HeldKeyword.h) have the steps for globals and for a keyword on an actor.
- **`heldSettings()`** ([`HeldSettings.h`](HeldSettings.h)) is for game and INI settings, which are in no save.

```cpp
#include "core/game/Forms.h"
#include "core/game/HeldGlobals.h"
#include "core/game/HeldKeyword.h"
#include "core/game/HeldSettings.h"
#include "core/game/SaveHolds.h"

// on: ChanceLegendary at 100, for more legendary enemies, and a higher jump
const auto form = game::findForm("Fallout4.esm", 0x16556E);
const auto chance = form ? form->As<RE::TESGlobal>() : nullptr;
game::saveHolds().hold("legendary", game::HeldGlobals({ { chance, 100.0f } }).steps());
game::heldSettings().hold("fJumpHeightMin", 300.0f);

// off
game::saveHolds().release("legendary");
game::heldSettings().putBack("fJumpHeightMin");

// a keyword on the player, one they had already left on them
game::saveHolds().hold("noDamage", game::heldKeywordSteps([] { return game::getPlayer(); }, keyword));

// any other change: how it is made and taken back, as a weapon's damage
game::saveHolds().hold("damage", {
    .apply = [weapon, damage] {
        *damage = std::exchange(weapon->weaponData.attackDamage, 500);
        return true; // false where nothing was changed, and so nothing is to be taken back
    },
    .putBack = [weapon, damage] {
        weapon->weaponData.attackDamage = *damage;
    } });
```

For `saveHolds()`:

- **It needs the frame hook** (`Settings::setupMainGameLoop`). `ModBase` takes each change back at F4SE's pre-save
  message, before the game writes, and makes it again in the frame after the save. Without the hook, a change is gone
  after the first save.
- **A save is as clean as `putBack`.** What it leaves, the save has.
- **A load ends every hold** once `onGameSessionLoaded` returns, as the game has the save's values then. If your change
  is to last, make the hold again in that callback.
- **What a load does not set back,** `putBack` takes off. One case is a keyword on the player, whose reference stays in
  memory. Where a load needs another rule, give `afterLoad`.
- **Use one hold for one thing.** Two on the same global put back each other's value.
- **The value put back is the one from before,** over what a script or the console wrote to a held global meanwhile.

For `heldSettings()`:

- **The value's kind must match the setting's:** a float, a `bool`, an `std::int32_t`, an `std::uint32_t` or a text.
  `hold` refuses another kind. A color or a character can't be held.
- **A load does not put settings back.** If your change ends with the session, call `putBackAll()` in
  `onGameSessionLoaded`.
- **A held setting is kept against other mods.** Script mods such as Game Configuration Menu write their own values at
  every load. The framework checks a held setting every half second and writes it again if it changed.
- **`onPutBack`** is for what the game computed from a setting, such as `refreshDerivedActorValue` for carry weight
  ([Actor values](#actor-values)).

To read a setting's value now, use `game::readSetting`, `getFloatSetting` or `getIntSetting`
([`GameSettings.h`](GameSettings.h)).

## Saves

`saveGame` makes a save by a name, `loadGame` loads one, and `getSaveFiles` lists every save in the folder:

```cpp
#include "core/game/SavedGames.h"

// the press; the save is made on a later frame
_save = game::saveGame("Before the fight"); // std::optional<game::NamedSave>
_saveUntil = std::chrono::steady_clock::now() + 30s;

// MyMod.cpp: ModBase calls it in the frame after each save, the player's and the game's too
void MyMod::onGameSaved(const std::string_view saveName)
{
    if (_save && saveName == _save->file) {
        game::showNotification("Saved as " + _save->name);
        _save.reset();
    }
}

// this character's saves
const auto character = game::getPlayerId();
for (const auto& file : game::getSaveFiles()) {
    if (game::playerIdOf(file) == character) { /* game::loadGame(file) */ }
}
```

- **A save may never come.** The game drops one behind a message box without a word, so wait with a time limit.
- **A load** is the game's, on a later frame. After `loadGame`, the session ends as at any load.
- **A file's name carries the character.** The game reads the player ID after the name's first `-` or `_`. `saveGame`
  therefore makes those characters spaces and adds the ID: "Before the fight (_8B197FC5)". A save made with the
  console's `save` and a name alone has none.
- **Ask `getSaveFiles`, don't look in `Saves`.** The folder is the game's own answer,
  `RE::BGSSaveLoadManager::GetSaveDirectoryPath`. A store's edition has its own folder of My Games, and Mod Organizer
  sets another for a profile with its own saves.
- **To delete one,** call `RE::BGSSaveLoadManager::DeleteSaveFile(common::utf8ToAnsi(file).c_str())`, which takes F4SE's
  co-save too. Don't do it with a game menu open, as the Load menu's list would keep it.
- **A name is UTF-8 here, and the game's is ANSI.** These functions convert. A call of the game's own takes the game's
  code page, and a name F4SE gives is in it. Use `common::utf8ToAnsi` / `ansiToUtf8` at that call.

[`SaveNames.h`](SaveNames.h) has the rules of the names: `cleanSaveName`, `saveFileName`, `saveNameOf` and `playerIdOf`.

## Game thread

A hook the game calls on another thread, a render callback or a file watcher must not touch nodes, forms or the player
itself. Hand that work to the game thread:

```cpp
#include "core/game/GameThread.h"

void onHitOnWorkerThread(const std::uint32_t formID, const float damage)
{
    // copies of plain values: the task runs later, after this call returned
    game::runOnGameThread([formID, damage] { applyHit(formID, damage); });
}
```

- **When:** a task runs at the start of the mod's next frame, before `onFrameUpdate` and after the controllers' state of
  the frame, in the order handed. A task handed from a task runs in the frame after.
- **Refused** (false, the task dropped) while no frame takes it. That is a mod without the frame hook
  (`Settings::setupMainGameLoop`), or one whose frame is stopped after it threw, which also drops the tasks waiting.
- **A task that throws** stops the mod's frame, as any exception from its frame does.
- **F4SE's task interface is no substitute.** On Fallout 4 VR, `AddTask` runs tasks on worker threads, not the game
  thread.
- devbench's game-thread actions go through the same queue.

## Hits

`subscribeToHits` hands your mod the game's hits on the game thread, once a frame. The game raises each hit on a worker
thread. The framework copies it there, so you need no sink of your own:

```cpp
#include "core/game/Hits.h"

// game thread, from onGameLoaded on; the same key replaces, unsubscribeFromHits(key) stops it
game::subscribeToHits("MyMod.hits", game::HitFilter::Player, [](const std::span<const game::Hit> hits) {
    for (const auto& hit : hits) {
        if (!hit.targetIsActor || !hit.usesHitData) {
            continue; // a car or a sign; an explosion's copy for an actor it already reported
        }
        const auto at = hit.impact.value_or(hit.targetPosition); // an explosion strikes at no point
        showDamage(hit.healthDamage * hit.difficultyMult, at, hit.flags.all(RE::HitData::Flag::kCritical));
    }
});
```

**When the callback runs**

- Once a frame, before the mod's `onFrameUpdate`, with the hits since the frame before that pass the filter, in the
  order raised. It does not run in a frame with none.
- `Player` passes the hits the player dealt or took, `All` every hit.
- The span is only for the call: copy what you keep.
- A callback may subscribe or unsubscribe. One it adds is called from the next frame.

**What the numbers mean**

| Field | What it is |
| --- | --- |
| `healthDamage` | The damage to health before the difficulty, with the body part's multiplier in it |
| `difficultyMult` | What the game multiplies `healthDamage` by as it takes the health |
| `totalDamage` | Physical damage before resistance plus typed damage after it, without the body part's multiplier |
| `physicalDamage` | Physical damage after resistance. Add `resistedPhysicalDamage` for the damage before it |
| `damageTypes` | The weapon's damage types and their amounts, before resistance. None for plain physical damage |
| `targetHealth` | The health before the hit, read on the worker as the event came |

- **Difficulty:** the game multiplies the damage the player deals (`fDiffMultHPByPC*`) and takes (`fDiffMultHPToPC*`),
  and no one else's. On Very Hard the target of the player's hit loses half of `healthDamage`.
- **Body part:** a race gives each body part a damage multiplier, such as 2 for a human's head and 0.33 for an
  Assaultron's. `getBodyPartDamageMult(actor, hit.damageLimb)` ([`BodyParts.h`](BodyParts.h)) reads it. A head shot has
  `healthDamage` past `totalDamage`. The total times the multiplier is the damage the part took.
- **An example of `totalDamage`:** a Cryolator's hit has 20 cryo in `damageTypes`, 0.2 resisted and a total of 19.8.
- **Kind of damage:** `getDamageKind(*damage.type, hit.weapon)` ([`DamageTypes.h`](DamageTypes.h)) tells a type's kind,
  such as `DamageKind::Fire`, by the resistance that stops it. It works for a mod's own type too. Pass the weapon: the
  game's data has the Cryolator's, the Flamer's, the Shishkebab's and the Tesla Rifle's damage as energy.

**Where it struck**

- **On the body:** `damageLimb` is a place in the actor's body parts, and each race has its own parts there. It is -1
  for none, such as for an explosion.
- **The limb:** `getLimb(actor, hit.damageLimb)` is one such as `Limb::LeftLeg`, by the condition the hit lowers. A foot
  is its leg.
- **The name:** `getBodyPartName(actor, hit.damageLimb)` is the part's name as VATS shows it, in the game's language:
  "Left Leg". A part that is no limb, such as the camera's, has neither limb nor name.
- **More of the part:** `getBodyPart` has the record, and `getOppositeBodyPart` the same part on the other side.
- **An explosion strikes at no point.** The game gives it (0,0,0), and `impact` is empty. `targetPosition` is where the
  target stood.

**Who was hit**

- **Not every hit is an actor's.** A hit on a car or a sign has no hit-data target, and `targetIsActor` is false.
- **`usesHitData`** is false for those, and for the copy an explosion raises for an actor it already reported.
- **`target` and `attacker` are the hit data's.** The game raises the event before it fills the event's own `target` and
  `cause`. Those are used only where the hit data's are empty, and they may not be set yet.
- **Keeping them:** references are handles (`target.get()`), resolved on the game thread. Hits raised before a save
  loads come after it, with handles that resolve to nothing. Records (the weapon's, the damage types', the effects) are
  pointers, as load-order records live as long as the game.

**Limits and cost**

- **At most 512 wait** for a frame, as in a mod without the frame hook or a stopped one. Past that the oldest are
  dropped and logged, sampled. The last unsubscribe drops those waiting.
- **To act on the worker, inside the event,** you need a sink of your own. The delivery comes later on another thread.
- **You pay for what you ask.** The first subscription registers the framework's one `TESHitEvent` sink, which is never
  removed. While no mod subscribes, it returns after two atomic loads. A `Player`-only subscription copies no hit
  between others.

### Health loss

Fire, poison and bleeding raise no hit event. `subscribeToHealthLoss` hands you every loss of health, with who dealt it:

```cpp
game::subscribeToHealthLoss("MyMod.losses", game::HitFilter::All, [](const std::span<const game::HealthLoss> losses) {
    for (const auto& loss : losses) {
        if (loss.hitId == 0 && loss.byPlayer) {
            addBurn(loss.targetId, loss.amount); // the player's fire, poison or bleed: a little of it, this frame's
        }
    }
});
```

- **It works as `subscribeToHits`** in when it calls, its filters, what is kept and how many wait. A frame's hits come
  before its losses. A mod subscribed to both can find a loss's `Hit` by its `hitId`.
- **An effect over time is one loss a frame,** of a fraction of a point, and one for each effect: a Molotov's fire is
  two. To show it, add the losses up.
- **`amount` is what Health dropped by,** the difficulty in it. A killing hit's is less than its damage: the game stops
  a dead actor's health at -30. Healing is no loss.
- **The attacker is the game's:** a spell's caster, a Molotov's thrower, none for the console.
- **`hitId` is matched by the target and the amount** on the hit's worker thread, where the game takes the health right
  after the event. A loss the game changed by much is still its hit's.
- **Inside:** the game calls `Actor::HandleHealthDamage` for each loss. The first subscription hooks it in the vtables
  of `Actor` and `PlayerCharacter`, chained onto another plugin's hook there, and never removes it. With no subscriber
  it costs a loss one atomic load.

## Game events

`watchGameEvents` hands you what the game tells its own scripts of, in the order it does. There are 26 kinds:
activations, deaths, doors, cells attached and loaded, quest stages, scenes, AI packages, menus and more.

```cpp
#include "core/game/GameEvents.h"

// game thread, from onGameLoaded on; another watch replaces it, stopWatchingGameEvents() ends it
game::watchGameEvents({ game::GameEventKind::Death, game::GameEventKind::CellAttach }, [](const std::span<const game::GameEvent> events) {
    for (const auto& event : events) {
        if (event.kind == game::GameEventKind::Death && event.flag) {
            onDeath(event.subject, event.object); // form IDs: who died, and their killer
        }
    }
});
```

- **An event is plain values:** form IDs (0 for none), a number, a flag. `GameEventKind`
  ([`GameEventQueue.h`](GameEventQueue.h)) says what each kind has in them. The form may be gone by the time the
  callback runs, such as an effect put off or a reference deleted.
- **One watch at a time,** for the DLL. For the numbers of a hit, subscribe to [Hits](#hits) instead.
- **At most 2048 wait for a frame.** Past that the newest are dropped, with a warning in the log. AI packages and
  effects come many times a second in a full cell.
- **Cost:** a kind's sink is registered the first time it is watched and never removed, as the game may be inside it on
  a worker. A kind not watched costs an event one atomic load.

## Perk entry points

A handler of a perk entry point changes what the perks give, such as a weapon's spread or a chem's duration, without a
perk of its own. Every perk entry point goes through `BGSEntryPoint::HandleEntryPoint`, for the player and any actor.

```cpp
#include "core/game/PerkEntryPoints.h"

// onGameLoaded: finds the function, and installs the hook now where only the game's load is safe for it
game::preparePerkEntryPointHook();

// a feature turned on, on the game thread: the hook goes in at its first use where it can
if (!game::installPerkEntryPointHook()) {
    logger::warn("No perk entry points: {}", game::getPerkEntryPointHookState().failure);
    return;
}
game::setPerkEntryPointHandler("MyMod.noSpread", RE::BGSEntryPoint::ENTRY_POINT::kModConeOfFireMult, [](game::PerkEntryPointCall& call) {
    if (call.result && call.owner == RE::PlayerCharacter::GetSingleton()) {
        *call.result = 0.0f;
    }
});
// turned off
game::removePerkEntryPointHandler("MyMod.noSpread", RE::BGSEntryPoint::ENTRY_POINT::kModConeOfFireMult);
```

**Writing a handler**

- **Be quick and thread-safe.** Handlers run on the thread that calls the function, the game thread or a worker
  (detection, AI), many times a frame. Read only what is safe there, keep your own state in atomics, and change only the
  call's result.
- **Order:** handlers run after the perks gave their results, those of one entry point in the order first set. A key
  replaces the same key's handler. A handler may set or remove handlers.
- **A handler that throws** is logged, sampled, and the call goes on.
- **A result the game keeps:** the game reads some entry points at a moment and keeps the result. It reads the aim
  model's cone of fire when a weapon is equipped, and the stored VATS criticals when the player's perk entries change. A
  changed result shows at the next such moment.

**What the call has**

| Field | What it is |
| --- | --- |
| `owner` | The perk owner. May be null |
| `arguments` | The 6 past the owner, as the caller passed them: its other filter arguments, then its results |
| `result` | The first result where the entry point's is one float, null otherwise |
| `resultBefore` | The result's value before the perks ran |
| `readResult()` | The result's value now, read guarded |
| `caller` | The address the call returns to, in the code that reads the result |

A filter argument points to a pointer to its form. `getPerkEntryPointForm(argument)` returns the form, null where it is
none.

**When the hook goes in**

1. Call `preparePerkEntryPointHook` in `onGameLoaded`. Every supported game has room for a hot patch, so the hook
   usually waits.
2. The first `installPerkEntryPointHook` puts it in while the game runs, as a hot patch or a chain onto one.
3. Where another plugin's jump or bytes leave no safe write, the hook goes in at step 1, while no other thread runs the
   function. `installPerkEntryPointHook` then only returns whether it did.

`getPerkEntryPointHookState()` tells why the hook cannot go in now (`whyNot`, for a row's check), why the last try
failed and the DLL it chained onto. Its `place` tells whether the jump is still there, covered by a hook written after
it, or gone.

**Looking entry points up**

- **`getPerkEntryPointInfo(entryPoint)`** has an entry point's name, filter arguments (the owner first), value type and
  results. It also has the first result's place in `arguments`, -1 where none fits. It returns none until the install or
  a state's check has found the engine's table and checked a name in it.
- **`getPerkEntryConditions(perk)`** has the conditions of a perk's own entry points, a list for each argument that has
  some. Each list has the entry point's and the argument's name ("Mod Attack Damage", "Weapon"), and the `TESCondition`
  for [`checkConditions`](#conditions-and-quest-starts). The game checks each list on its argument, with no target. The
  perk owner's list, place 0, is checked on the actor.

**Inside:** there is one hook for the DLL, on the function's start
([`common::writeFunctionStartHook`](../common/README.md#hooking-a-functions-start)). It chains with other plugins' hooks
of the function, and a second framework mod's chains onto the first's. It is never removed. An entry point with no
handler costs it one flag. The room for the hot patch is right before the function (VR, flat 1.10.163) or in filler 0x69
bytes back (1.10.984, 1.11.240).

## Co-save

Keep per-save data in F4SE's co-save, the `.f4se` file beside each save, as records under your mod's ID. Set
`Settings::coSaveId`, and `ModBase` registers it and calls your mod inside the game's save and a save's load:

```cpp
// MyMod.h
MyMod()
    : ModBase(Version::PROJECT, Version::NAME, &g_config, { .coSaveId = game::coSaveTag("MYMD") })
{}

void onGameSessionUnloading() override { _favorites.clear(); } // a save without the mod's records keeps this
void onCoSaveWrite(const game::CoSaveWriter& writer) override;
void onCoSaveRead(const game::CoSaveReader& reader) override;

// MyMod.cpp
constexpr auto FAVORITES = game::coSaveTag("FAVS");

void MyMod::onCoSaveWrite(const game::CoSaveWriter& writer)
{
    for (const auto& favorite : _favorites) {
        writer.writeValue(FAVORITES, 1, favorite); // struct Favorite { std::uint32_t formID; std::int32_t slot; }
    }
}

void MyMod::onCoSaveRead(const game::CoSaveReader& reader)
{
    while (const auto record = reader.next()) {
        if (record->type != FAVORITES || record->version != 1) {
            continue; // a record of another version: read it, or leave it
        }
        auto favorite = record->value<Favorite>();
        if (!favorite) {
            continue;
        }
        if (const auto formID = reader.resolveFormID(favorite->formID)) { // its plugin may be elsewhere, or gone
            favorite->formID = *formID;
            _favorites.push_back(*favorite);
        }
    }
}
```

- **Order at a save's load:** `onGameSessionUnloading` resets the mod, then `onCoSaveRead` reads the records, then
  `onGameSessionLoaded` runs.
- **Reset in `onGameSessionUnloading`.** `onCoSaveRead` is not called for a save without the mod's records, such as one
  made before the mod was installed, and a new game has none. The reset is what a session starts from.
- **What goes in:** plain values and text, never a pointer. Write a form by its form ID and resolve it on load, as the
  saved session's load order may differ from this one's.
- **The ID** is four characters no other plugin uses. Two plugins with one ID read each other's records.
- **The version** is the record's format. When you change the format, read the old version too or skip it, rather than
  throw.
- **Reading:** each record is read whole, in the order written, with the type and version it was written with. A record
  cut short, as in a damaged co-save, ends the reading.
- **An exception** from either hook is logged and stops the mod's frame for the session, as from any of its hooks.

[`CoSave.h`](CoSave.h) has the writer's `write`, `writeText` and `writeValue`, and the reader's `next` and
`resolveFormID`.

## Console

Give the game a console command, and read what the console prints:

```cpp
#include "core/game/Console.h"

game::console::startCapture();                       // game thread, once; false where it could not install
const auto after = game::console::executeCommand("player.getpos x");  // its lines come after this number
for (const auto& line : game::console::lines().since(after)) { ... }  // a frame later: "player.getpos x", "GetPos: X >> 2048.00"
```

| To | Use |
| --- | --- |
| Run a command as if typed into the console, on a later frame | `executeCommand(command)` |
| Run a command at once, against a reference you give | `runCommand(command, target)` |
| Read what the console prints | `startCapture()`, then `lines()` |

- **`executeCommand` runs later.** It is `RE::Console::ExecuteCommand`: the game prints the command at once and queues
  it. It runs it on a later frame against the console's selected reference.
- **Its output comes then,** in `lines()`, after the number `executeCommand` returned, with whatever else was printed
  meanwhile.
- **For a command that leaves the world** (`load`, `coc`, `qqq`), use `executeCommand`. The game runs it from its own
  queue, so it is safe from anywhere on the game thread. Never give one to `runCommand`: run in place, it hangs the
  game.
- **`runCommand` ignores the console's selection.** It compiles and runs the command in place (`Script::CompileAndRun`),
  against the reference given or none. With a selection, the console applies a toggle such as `tai` to the selected
  actor alone.
- **On flat there is no capture yet.** `startCapture` logs it and returns false, and `executeCommand` still gives the
  command.
- **Threads:** a print can come from any thread, so `lines()` is safe from any thread. `startCapture` and
  `executeCommand` are game thread calls.
- **Text** comes in the game's ANSI code page and is kept in UTF-8. Give a command in UTF-8.
- **`lines()`** (`ConsoleLines`) numbers the lines in order and keeps the last 4000. `since(n)` has those after a
  number.

**What came before:** `startCapture` first takes the lines waiting in the console's buffer. The Console menu empties
that buffer as it takes lines. Before the menu is first made, the buffer holds everything printed since the game
started, up to 64 KB, past which `AddString` drops prints. After it, it holds little or nothing.

**Inside:** `startCapture` redirects the call in `ConsoleLog::Print` that hands each line to `AddString`
(`RE::VRHookSites::ConsolePrintAddString`), through the trampoline `ModBase` allocates for the framework's hooks. It is
installed on the first call, not at load, so a game that never asks pays nothing. A failed install is logged once and
not tried again. Another plugin's hook of the same call, another framework mod's too, is called through, and the log
names it.

## Papyrus

Papyrus goes through FO4-CommonLib's VM, `RE::GameVM::GetSingleton()->GetVM()`, both ways. To port the F4SE VR SDK's
`F4SEVR` Papyrus calls, use the
[migration table](../../../docs/tech/f4sevr-to-commonlib-migration.md#papyrus).

**Natives a script calls** are bound with `BindNativeMethod(script, function, fn)`. Bind them in `onGameLoaded`, or in
the callback that `registerPapyrusNativeFunctions` takes in `onModLoaded`, which gets the VM. A global native's first
parameter is `std::monostate`. The others are:

- `bool`, integers, `float`, or a string (`std::string`, `RE::BSFixedString`)
- a `std::vector<T>` for an array
- a form pointer
- a `ScriptObject`, as `RE::BSTSmartPointer<RE::BSScript::Object>`

```cpp
// Papyrus: int Function RegisterThing(float radius, string name, float[] pos, ScriptObject akObj) global native
std::uint32_t registerThing(std::monostate, float radius, std::string name, std::vector<float> pos,
    RE::BSTSmartPointer<RE::BSScript::Object> obj);

RE::GameVM::GetSingleton()->GetVM()->BindNativeMethod("MyMod:MyScript", "RegisterThing", registerThing);
```

**Calling a script** queues the call and does not wait for it. The arguments must match the Papyrus
declaration:

```cpp
// a global function
callPapyrusGlobalFunction("Game", "TurnPlayerRadioOn", true);

// a method on a form, its script object of its own type: the player as an Actor, which has ObjectReference's methods
callPapyrusMethod(static_cast<RE::Actor*>(player), "AttachModToInventoryItem", weapon, mod);

// a method of a script attached to a form, a function its own type does not have
callPapyrusScriptMethod(turret, "workshopObjectActorScript", "HandleRepair");

// a function on a script object, by the handle and name a native got from it
// (obj->GetHandle(), obj->GetTypeInfo()->GetName())
RE::GameVM::GetSingleton()->GetVM()->DispatchMethodCall(handle, scriptName, "OnMyEvent", nullptr, 1, 2.0f);
```

Use only the variadic calls: `DispatchStaticCall` / `DispatchMethodCall` with the arguments listed. They build the
argument callable Fallout 4 VR expects. The overloads that take a callable themselves (`SendEvent`,
`ForEachBoundObject`, a dispatch given a lambda) don't compile on VR. Its callable has an older layout than
`std::function`, which a C++ lambda can't be made into. For the scripts bound to a form, use `readAttachedScripts`.

**An argument list built at runtime** goes packed. `PackVariable` each value into a
`RE::BSScrapArray<RE::BSScript::Variable>`, and pass it to `DispatchStaticCallPacked` or
`DispatchMethodCallPacked` (by handle and script name, or on a script object).

**A script's `CustomEvent`** is sent with `SendCustomEvent(sender, "MyMod:Sender_OnThing", args...)`. Use the name the
Papyrus compiler gives it, the declaring script and the event joined by `_`, not the bare event name.

**A script that registers itself:** [`PapyrusGatewayBase`](PapyrusGatewayBase.h) wraps the call on a script object. A
script calls the gateway's native to register, and the mod then calls functions on it with
`executePapyrusScript("Fn", args...)`.

**Reading what a form's scripts hold,** such as a quest's, is [`readAttachedScripts(form)`](Scripts.h). It returns every
script attached to the form with its state, its variables and its properties as they are now. A value is a
`ScriptValue`:

- a number or a text
- an object, with the form or the alias it is of
- a struct, with its members
- an array, with its size and first elements

Call it on the game thread only, and not each frame: a script may have hundreds of values.

## Conditions and quest starts

[`Conditions.h`](Conditions.h) reads the conditions a form carries:

- **`readConditions(condition)`** returns them line by line. Each line has its function by the game's name, its
  parameters, comparison and value, and what it is asked of. `conditionText` ([`ConditionLines.h`](ConditionLines.h))
  makes it text.
- **`checkConditions(condition, scope)`** evaluates them now, each line and the whole. A line is true, false, or not
  evaluated with what it needs. The scope is what the game asks them of: `getPackageScope`, `getEffectScope`, or the
  actor alone for a perk's.
- **`uncheckedConditions`** has the lines alone, for when what they are asked of is not at hand.

[`StoryManager.h`](StoryManager.h) tells what starts a quest. `getStoryStarts` returns the Story Manager's nodes that
hold the quest, up to their event's, with their conditions. `getStoryEventName` is an event's name.

## Menus and texts

- **Menus opened and closed** ([`GameMenusHandler.h`](GameMenusHandler.h)): the events, and `isVatsActive`,
  `isInScopeMenu` and `isFavoritesMenuOpen`.
- **A pause menu entry** ([`PauseMenuEntry.h`](PauseMenuEntry.h)): `PauseMenuEntry::get().add(text, onPress)` puts your
  mod in the pause menu's Settings, after the game's categories. Call it once the UI is there (`onGameLoaded`). A press
  calls `onPress` on the game thread at the start of the next frame. The entry is put in while missing and never moved,
  beside MCM's, DearModdingUI's and other framework mods' entries. Its `index` is from the mod's name.
- **GFx menus and the HUD** ([`ScaleformUtils.h`](ScaleformUtils.h)): read values, show and hide, drive list menus and
  dispatch events. `addScaleformEventListener` adds a native function as an AS3 event listener. `findScaleformListEntry`
  finds an entry of a list by its `index`, and `spliceScaleformListEntry` splices one in, such as a row added to the
  pause menu.
- **The game's translations** ([`GameTranslations.h`](GameTranslations.h)): `loadGameTranslations()` copies the game's
  translation table as a [`common::Translations`](../common/Translations.h). It has the game's texts and every enabled
  plugin's translation file in the game's language, which the menus translate a `$` token with. `gameLanguage()` is the
  game's `sLanguage` in lower case, for a mod's [`common::Texts`](../common/README.md#a-mods-texts).
- **When to load translations:** in the first `onFrameUpdate` after `onGameLoaded`, not in `onGameLoaded` itself. A mod
  without a plugin can add its own translation file on F4SE's kGameLoaded, which reaches the plugins in their load
  order.
- **A hidden menu, flat only** ([`HiddenMenu.h`](../../flat/game/HiddenMenu.h)): a menu of the framework's own with the
  game's `CursorMenu.swf` loaded, never shown and taking no button event. It is the base of the draw host's menu and the
  ImGui input menu. A subclass can load another menu's movie by its name with the game's `LoadMovie` instead. F4SE's
  plugins' Scaleform callbacks then run on it, as MCM adds `root.mcm` to a hidden `MainMenu.swf`.

## Keyboard, mouse and gamepad

Flat only. [`GameInput`](../../flat/game/GameInput.h) reads the game's input queue before anything stops it, so a mod's
key is seen while an ImGui canvas takes the input.

| To | Use |
| --- | --- |
| Know whether a key or button was pressed since the frame before | `GameInput::get().wasPressed(code)` |
| Know whether it is down now, for a chord of a gamepad's buttons | `isHeld(code)` |
| Check a key a mod reads from its config with `getKeyComboValue`, such as `"Ctrl+45"` | `wasPressed(combo)`, an `input::KeyCombo` |
| Let the player bind a key | `pressedKeys()`, each press of the frame with the modifiers held as it went down |
| Read where a stick is pushed now, which is not a button | `thumbstick(left)`, the left or the right one |

- **Codes are F4SE's:** a key's virtual-key code, the mouse from 256, the wheel 264 and 265, and a gamepad button from
  266 to 281 in F4SE's order.
- **Modifiers are MCM's bits:** `MODIFIER_SHIFT` 1, `MODIFIER_CONTROL` 2, `MODIFIER_ALT` 4.
- **A combo matches** its key with exactly its modifiers, and with its held codes held.

## VR player

VR only.

- **Nodes** ([`VRPlayerNodes.h`](../../vr/game/VRPlayerNodes.h)): `getVRPlayerNodes()` is CommonLibF4's
  `RE::VRPlayerNodes` (wands, HMD, Pip-Boy, scope and more), with accessors such as `getPrimaryWandNode()`.
- **Bones** ([`Skelly.h`](../../vr/game/Skelly.h)): `Skelly` has a bone's world transform by name, from the player's
  `RE::BSFlattenedBoneTree`, and a hand's index fingertip. The bone names are `RE::SkeletonBones`.
- **Hands** ([`Hands.h`](../../vr/game/Hands.h)): `isPrimaryHand(hand)` by the player's handedness, and
  `setWandsVisibility`.
- **Weapon changes** ([`EquippedWeaponHandler.h`](../../vr/game/EquippedWeaponHandler.h)): call `detectChange()` each
  frame. It detects a change of the equipped weapon or of power armor. Then read `weaponName()`, `isMelee()` and the
  like, or `weaponNameExtended()`, which adds a "Rifle" suffix for a weapon that is both. `detectThrowableChange()` does
  the same for the throwable, which exists only mid-throw. It only detects: what a change does is up to you.
- **Turning** ([`PlayerRotation.h`](../../vr/game/PlayerRotation.h)): turns the player the way their comfort settings
  say, also where the game won't (dialogue, menus). Call `turnByThumbstick(axisX)` each frame, or `snapTurn` /
  `smoothTurn`. It rotates the VR room, not the actor ([design](../../../docs/tech/vr-player-rotation.md)).
- **Movement off and on** ([`ThumbstickControls.h`](../../vr/game/ThumbstickControls.h)): the player's thumbstick
  movement, through the controls' deadzone settings.
- **Movement with a reversed offhand controller** ([`WandMovement.h`](../../vr/game/WandMovement.h)): call
  `alignTo(key, worldForward)` each frame. It keeps controller-direction movement right by inverting the offhand stick
  the game reads while the controller points more than 90° away from that forward. A call lasts through the next frame,
  so stopping the calls ends it.

## Activation spheres

An activation sphere is a VR gesture: a zone around a node (a wand, the HMD, a prop on the body) that a
hand reaches into and presses a binding in. For the player's side, with every config key and preset, see
[`docs/activation-spheres.md`](../../../docs/activation-spheres.md).

- **`WandActivationConfig`** ([`ActivationSphereConfig.h`](ActivationSphereConfig.h), on both games) is one config
  section. It has the zone and its power-armor variant, two bindings, and the entry and per-binding haptics. It also has
  when the sphere, the icon and the binding icon show, and their styles. Load it with
  `ConfigBase::loadWandActivationConfig(config, "Section", defaults)`.
- **`WandActivationSphere`** ([`WandActivationSphere.h`](../../vr/game/WandActivationSphere.h), VR only) is the zone at
  runtime, one per gesture, constructed with an owner key. `mod-template/` drives one, a head gesture.

Each frame, call `onFrameUpdate(node, config, onActivated)`. It runs the proximity test, plays the haptics, applies a
cooldown and draws the visuals. While a hand is inside, it suppresses each `suppress` binding under the owner key.
`onActivated(binding)` gets the binding that fired and returns whether you handled it. The first one handled wins the
frame.

The rules:

- **Gating:** when a binding has no action in the current state (no weapon drawn), pass it as disabled for that frame
  through the `Frame` overload. `whenavailable` visuals then show only what will work.
- **Handedness:** the caller mirrors the zone transform for left-handed mode.
- **`isSuppressing(binding)`** tells whether a hand is in the zone for a `suppress` binding this frame.
- **Never attach the sphere inside the player's 3D.** Character creation rebuilds that tree, and a sphere inside it
  crashes the game. The zone is measured from `node`, but a raw tracking node (HMD, wand) doesn't render children. So
  the sphere hangs under `sphereAttachNode` (the primary-hand UI node by default) and is moved to the zone each frame.
- **`Frame::showZone`** draws the sphere at the zone's true size whatever the config says, for a tuning
  mode that shows every zone.
- **Lit from the menu:** while the ray of [Mods Config FO4 VR](../modsconfig/README.md)'s menu is on a row of the
  sphere's section, the sphere is drawn as `showZone` draws it. Your mod adds nothing for this.
  `loadWandActivationConfig` keeps the section in `WandActivationConfig::section`. `Frame::config` names the config the
  frame is built from, and the config overload sets it. A zone's row lights it only while that zone is the one in use
  (`tZonePA` in power armor, when the config has one).

**The visuals**

- **The icon** (`ActivationIconStyle`: texture, tint, size) faces the HMD and fades in and out. It is drawn on one
  `render` layer shared by every sphere, so it needs no mesh.
- **The binding icon** (`ActivationBindingIconStyle`) is drawn the same way: the `vrui::bindingIconPaths` icons of the
  bindings it selects, in a row that its transform places in the plane facing the HMD. It is fed from the frame's
  bindings, the first being the primary and the second the secondary. A binding of any hand shows the hand inside the
  zone. The selection and the row are `WandActivationSphere::selectIconBindings` and `layoutIconRow`.
- **The sphere** is a mesh restyled at runtime by a [`SphereStyle`](SphereStyle.h). A style change reloads a freshly
  styled clone.

**The files to ship.** Because the sphere's texture is set by code, its mesh names no mod. Every mod ships the same
files from `mod-template`, under its own folder:

- `Meshes\<ModName>\f4cf\activation-sphere.nif`, the one mesh every preset draws on
- `Textures\<ModName>\f4cf\activation-sphere.dds` and `debug-sphere.dds`
- `Textures\<ModName>\f4cf\activation-icon-hand.dds` (the default icon), `activation-icon-ring.dds` and
  `activation-icon-circle.dds`
- `Textures\<ModName>\f4cf\bindings\`, the binding icons, which the binding icon draws

## Models and shaders

- **What a thing is drawn from** ([`ModelFiles.h`](ModelFiles.h)): a record's model (`getModelPath`) and a loaded
  model's textures (`getTexturePaths`), each by its path from the Data folder. `dataFileExists` and `textureExists` tell
  whether the game has a file, loose or in an archive. Use them to find a missing model or a purple texture.
- **Paths** ([`DataPaths.h`](DataPaths.h)): `dataPath(folder, path)` turns a path as a record or a mesh writes it into
  one from the Data folder. `dataPath("Meshes", "Props/Chair.nif")` is `Meshes\Props\Chair.nif`.
- **Tint or fade a cloned mesh** ([`EffectShaderMaterials.h`](EffectShaderMaterials.h)), such as a glow, a beam or a
  sphere. Call `makeEffectShaderMaterialsPrivate` on a fresh clone, before it is attached. Then
  `forEachEffectShaderMaterial` changes the live values of its effect shaders in place.
- **Sphere looks** ([`SphereStyle.h`](SphereStyle.h)), for activation spheres and the vrui fingertip marker: a mesh, and
  the color, glow, falloff and texture set on its shader at runtime. `findSphereStylePreset` has the presets.

## Files

The headers of the module, by area.

| Player and actors | What it has |
|------|-------------|
| [`GameUtils.h`](GameUtils.h) | The everyday helpers: player, weapon, settings, UI, `.nif` loading, Papyrus calls ([quick reference](#quick-reference)). |
| [`PlayerNodes.h`](PlayerNodes.h) | The player and its nodes on both games. |
| [`Hostility.h`](Hostility.h), [`Factions.h`](Factions.h) | [Enemies and allies](#enemies-and-allies). |
| [`Companions.h`](Companions.h) | The companion and Dogmeat with the player. |
| [`NpcTemplates.h`](NpcTemplates.h) | What an NPC's record takes from its templates. |
| [`ActorValues.h`](ActorValues.h) | Health, radiation, speed and bonuses ([actor values](#actor-values)). |
| [`Spells.h`](Spells.h), [`Idles.h`](Idles.h), [`Sounds.h`](Sounds.h) | [Spells, idles, sounds and perks](#spells-idles-sounds-and-perks). |
| [`Perks.h`](Perks.h), [`PerkRanks.h`](PerkRanks.h) | The player's rank of a perk, and its rules. |
| [`PerkEntryPoints.h`](PerkEntryPoints.h) | Handlers of [perk entry points](#perk-entry-points), and the engine's table of them. |
| [`BodyParts.h`](BodyParts.h) | An actor's body parts, by the place a hit names ([hits](#hits)). |

| Forms and items | What it has |
|------|-------------|
| [`Forms.h`](Forms.h) | A form by plugin and ID, both ways, an enabled plugin, a form's name and keywords ([forms](#forms)). |
| [`FormIds.h`](FormIds.h) | A form ID taken apart and put together. |
| [`GameText.h`](GameText.h) | `gameTextToUtf8(text)`: the game's text as UTF-8, as it is or from Windows-1252. |
| [`LoadOrder.h`](LoadOrder.h), [`Plugins.h`](Plugins.h) | [Reading the load order](#reading-the-load-order) on a worker, and the plugins of the Data folder. |
| [`Inventory.h`](Inventory.h) | The stacks of any reference's [inventory](#inventories), and changing it. |
| [`ObjectMods.h`](ObjectMods.h) | Attaching and removing object mods ([changing an inventory](#changing-an-inventory)). |
| [`Equipping.h`](Equipping.h) | [What is equipped](#what-is-equipped), equipping, re-equipping and drawing again. |
| [`BipedSlots.h`](BipedSlots.h) | An armor's biped slots by the Creation Kit's numbers. |
| [`ItemFacts.h`](ItemFacts.h) | A weapon's ammo and magazine, an item's default mods, whether it is playable. |
| [`PowerArmor.h`](PowerArmor.h), [`PowerArmorSlots.h`](PowerArmorSlots.h) | [Power armor](#power-armor) worn, standing or placed, and its slots and families. |
| [`Conditions.h`](Conditions.h), [`ConditionLines.h`](ConditionLines.h) | A form's [conditions](#conditions-and-quest-starts), read and evaluated. |
| [`StoryManager.h`](StoryManager.h) | What starts a quest. |

| World | What it has |
|------|-------------|
| [`Placing.h`](Placing.h) | [Placing things](#placing-things), showing and deleting them. |
| [`PlayerTravel.h`](PlayerTravel.h) | [Moving the player](#moving-the-player), or a reference to the player. |
| [`Places.h`](Places.h) | Names of places, a reference's cell and worldspace, and [what is around](#what-is-around). |
| [`RayCast.h`](RayCast.h), [`RayWalk.h`](RayWalk.h) | What is between two points ([ray casts](#ray-casts)), and the walk past what a ray passes through. |
| [`Pointing.h`](Pointing.h) | What the player [points at](#pointing), and the ground under a point. |
| [`ScreenRay.h`](../../flat/game/ScreenRay.h) | Flat only. `getScreenRay(pixel)`, the ray through a pixel, and `getScreenPixel(position)`. |
| [`Collision.h`](Collision.h), [`MeshEdges.h`](MeshEdges.h) | The physics world's bodies near a place ([collision](#collision)), and their shapes as lines. |
| [`MapMarkers.h`](MapMarkers.h) | Every [map marker](#map-markers), and revealing one. |
| [`Headings.h`](Headings.h) | A heading between radians and degrees. |
| [`Settlements.h`](Settlements.h) | The [settlement](#settlements) the player is in, its limits, objects and settlers. |
| [`GameTime.h`](GameTime.h), [`GameCalendar.h`](GameCalendar.h) | The date, [time](#time), timescale and game speed, and the calendar. |
| [`Weather.h`](Weather.h), [`WeatherKinds.h`](WeatherKinds.h) | The [weather](#weather), and its kinds. |

| Saves, events and scripts | What it has |
|------|-------------|
| [`SaveHolds.h`](SaveHolds.h), [`HeldGlobals.h`](HeldGlobals.h), [`HeldKeyword.h`](HeldKeyword.h) | [Changes for a while](#changes-for-a-while) that no save keeps. A held keyword the actor had already stays. |
| [`HeldSettings.h`](HeldSettings.h) | Game and INI settings changed for a while. |
| [`GameSettings.h`](GameSettings.h) | A game or INI setting's value by name. |
| [`SavedGames.h`](SavedGames.h), [`SaveNames.h`](SaveNames.h) | Making, loading and listing [saves](#saves), the character's ID (`getPlayerId`), and the rules of save names. |
| [`CoSave.h`](CoSave.h) | The mod's records in F4SE's [co-save](#co-save). |
| [`GameThread.h`](GameThread.h) | `runOnGameThread(task)`: work from any thread on the [game thread](#game-thread). |
| [`Hits.h`](Hits.h) | [Hits](#hits) and [health loss](#health-loss). |
| [`HitDelivery.h`](HitDelivery.h), [`PendingHits.h`](PendingHits.h) | The hits' queue and filters, and the matching of a loss to its hit. |
| [`DamageTypes.h`](DamageTypes.h), [`DamageKinds.h`](DamageKinds.h) | What kind of damage a type is: energy, fire, cryo and more, and the kinds with their IDs. |
| [`GameEvents.h`](GameEvents.h), [`GameEventQueue.h`](GameEventQueue.h) | The game's own [events](#game-events), what each kind has, and the queue. |
| [`Console.h`](Console.h) | The [console](#console)'s output and commands. |
| [`Scripts.h`](Scripts.h), [`ScriptValues.h`](ScriptValues.h) | The scripts attached to a form ([Papyrus](#papyrus)), and their values and the rules of names and handles. |
| [`PapyrusGatewayBase.h`](PapyrusGatewayBase.h) | Calls Papyrus through a script that registers itself. |

| Menus, input and visuals | What it has |
|------|-------------|
| [`GameMenusHandler.h`](GameMenusHandler.h) | Menu open and close events ([menus and texts](#menus-and-texts)). |
| [`PauseMenuEntry.h`](PauseMenuEntry.h) | The mod's entry in the pause menu's Settings. |
| [`ScaleformUtils.h`](ScaleformUtils.h) | GFx menus and the HUD. |
| [`GameTranslations.h`](GameTranslations.h) | The game's translation table and language. |
| [`HiddenMenu.h`](../../flat/game/HiddenMenu.h) | Flat only. A menu never shown, the base of the framework's own. |
| [`GameInput.h`](../../flat/game/GameInput.h) | Flat only. [Keyboard, mouse and gamepad](#keyboard-mouse-and-gamepad). |
| [`ModelFiles.h`](ModelFiles.h), [`DataPaths.h`](DataPaths.h) | The files a thing is drawn from, and their paths ([models and shaders](#models-and-shaders)). |
| [`EffectShaderMaterials.h`](EffectShaderMaterials.h) | Live values on a cloned mesh's effect shaders. |
| [`SphereStyle.h`](SphereStyle.h) | How a sphere visual looks, and its presets. |
| [`ActivationSphereConfig.h`](ActivationSphereConfig.h) | An [activation sphere](#activation-spheres)'s config section as values, on both games. |
| [`DebugDump.h`](DebugDump.h), [`DebugInventory.h`](DebugInventory.h) | `aDumpDataOnce` and `aAddItemsOnce` ([debug settings](../../../docs/debug-config.md)). `DebugInventory` also has a typed API (`ItemFilter` with a code `predicate`, `iterateObjects`). |

| VR only ([VR player](#vr-player)) | What it has |
|------|-------------|
| [`VRPlayerNodes.h`](../../vr/game/VRPlayerNodes.h) | The wands', HMD's, Pip-Boy's and scope's nodes. |
| [`Hands.h`](../../vr/game/Hands.h) | The primary hand, and the wands' visibility. |
| [`Skelly.h`](../../vr/game/Skelly.h) | A bone's world transform, and an index fingertip. |
| [`EquippedWeaponHandler.h`](../../vr/game/EquippedWeaponHandler.h) | Detects a change of the equipped weapon or of power armor. |
| [`PlayerRotation.h`](../../vr/game/PlayerRotation.h) | Turns the player by their comfort settings. |
| [`ThumbstickControls.h`](../../vr/game/ThumbstickControls.h), [`WandMovement.h`](../../vr/game/WandMovement.h) | Thumbstick movement off and on, and with a reversed offhand controller. |
| [`WandActivationSphere.h`](../../vr/game/WandActivationSphere.h) | A gesture zone around a node ([activation spheres](#activation-spheres)). |

These headers are plain std, with no game types, and the framework's unit tests cover them: `FormIds.h`, `GameText.h`,
`BipedSlots.h`, `PowerArmorSlots.h`, `ConditionLines.h`, `ScriptValues.h`, `PerkRanks.h`, `RayWalk.h`, `Headings.h`,
`GameCalendar.h`, `WeatherKinds.h`, `DataPaths.h`, `HitDelivery.h`, `PendingHits.h`, `GameEventQueue.h`,
`DamageKinds.h`, `SaveHolds.h`, `HeldSettings.h` and `SaveNames.h`. `GameThread.h` and `MeshEdges.h` are plain std too.
