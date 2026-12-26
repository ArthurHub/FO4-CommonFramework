# `core/game/` — game utilities

Namespace: `f4cf::game`

The framework's game-facing conveniences: player, weapon and menu state, the VR player nodes, Scaleform,
activation spheres and player turning. The engine facts they stand on, the game's functions, settings, scene
graph helpers and every address, are in [FO4-CommonLib](../../../external/FO4-CommonLib/README.md#what-works-on-vr)
([where each old name went](../../../docs/tech/f4vr-to-commonlib-migration.md)). Each header's doc comments are the
detail; this page is the map and the traps.

VR's own files are in [`vr/game/`](../../vr/game/) and flat's in [`flat/game/`](../../flat/game/); the table below
names each one's runtime.

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Files

| File | What it has |
|------|-------------|
| [`GameUtils.h`](GameUtils.h) | The workhorse. Load a `.nif` as a UI node (`getClonedNiNodeForNifFile`). Player and weapon: `isWeaponDrawn`, `isInPowerArmor`, `getEquippedWeaponName`, `isMovementSafe`, `isSurvivalMode`... Other actors: `isDead`, and `startCombat`, by one of three engine entry points. Settings: `getIniSetting`, and `findSetting` for a game or an INI setting. UI: `showNotification`, `showMessagebox`, `isGameMenuTakingInput`. Papyrus: `callPapyrusGlobalFunction`, `callPapyrusMethod`, `callPapyrusScriptMethod` ([Papyrus](#papyrus)). |
| [`EquippedWeaponHandler.h`](../../vr/game/EquippedWeaponHandler.h) | Detects a change of the equipped weapon or of power armor: `detectChange()` each frame, then read `weaponName()`, `weaponNameExtended()` (a "Rifle" suffix for a weapon that is both), `isMelee()`... Also the throwable, which exists only mid-throw (`detectThrowableChange()`). Detection only: the caller decides what a change does. |
| [`Forms.h`](Forms.h) | A form by its plugin and its ID within it, both ways (`getPluginForm`, `findForm`), an enabled plugin by file name or by a form ID (`findPlugin`, `findPluginOf`), a form's name in UTF-8 (`getFormName`), its keywords' editor IDs ([Forms](#forms)). |
| [`FormIds.h`](FormIds.h) | A form ID taken apart and put together: `isRuntimeFormId` (FF), `isLightFormId` (FE), `pluginIndexOf`, `localFormId`, `fullFormId`, `lightFormId`. Plain std, unit tested. |
| [`Scripts.h`](Scripts.h) | `readAttachedScripts(form)`: every Papyrus script attached to a form, with its variables and properties as they are now ([Papyrus](#papyrus)). The values and the rules of names and handles are in [`ScriptValues.h`](ScriptValues.h), plain std, unit tested. |
| [`Conditions.h`](Conditions.h) | `readConditions(condition)`: a form's conditions line by line, each its function by the game's name, its parameters, comparison and value, and what it is asked of. As text, `conditionText`, in [`ConditionLines.h`](ConditionLines.h), plain std, unit tested. `checkConditions(condition, scope)` evaluates them now, each line true, false or not evaluated with what it needs, and the whole; the scope is what the game asks them of (`getPackageScope`, `getEffectScope`; a perk's is the actor alone). `uncheckedConditions` has the lines alone, where what they are asked of is not at hand. |
| [`StoryManager.h`](StoryManager.h) | What starts a quest: the Story Manager's nodes that hold it, up to their event's, with their conditions (`getStoryStarts`), and an event's name (`getStoryEventName`). |
| [`GameText.h`](GameText.h) | `gameTextToUtf8(text)`: any text of the game's data as UTF-8, as it is or from Windows-1252. Plain std, unit tested. |
| [`LoadOrder.h`](LoadOrder.h) | What an index of the load order's records reads, on a worker: the form arrays copied for it (`FormArrays`), each plugin's place (`getPluginRanks`), the plugins of the Data folder, loaded or not, with their masters and the missing ones (`getPlugins`, [`Plugins.h`](Plugins.h)), the forms by editor ID (`readEditorIds`) ([Reading the load order](#reading-the-load-order)). |
| [`Inventory.h`](Inventory.h) | The stacks of any reference's inventory: `getInventoryStacks(reference)`, or of one item, each an `InventoryStack` with its name, instance data, mods, health and extra data read on demand ([Inventories](#inventories)). Changing it: `addToInventory`, `removeStack`, `emptyInventory`, `renameStack` ([Changing an inventory](#changing-an-inventory)). |
| [`ObjectMods.h`](ObjectMods.h) | `attachMod` and `removeMod`: an object mod on a stack of any inventory, as the workbench does ([Changing an inventory](#changing-an-inventory)). |
| [`Equipping.h`](Equipping.h) | What an actor holds and wears: `getHeldWeapon`, `getEquippedWeapons`, `getWornArmor` by slot ([What is equipped](#what-is-equipped)). `equipStack`, by its place. `reequipItem` and `reequipHeldWeapon`: what is equipped, equipped again so the game builds it anew. `refreshItemValues`: the resistances and weight the game keeps, worked out again after a change of item data. `WeaponRedraw`: the player's weapon drawn again after that ([Changing an inventory](#changing-an-inventory)). |
| [`BipedSlots.h`](BipedSlots.h) | An armor's biped slots by the Creation Kit's numbers, 30 to 61, listed there: `bipedSlotsOf(mask)`, `bipedSlotBit(slot)`. Plain std, unit tested. |
| [`ItemFacts.h`](ItemFacts.h) | What an item is by its record or its instance: `getWeaponAmmo` (its ammo, its magazine, and how many of the ammo fill one), `getDefaultMods` (the mods it comes with), `isNonPlayable`. |
| [`PowerArmor.h`](PowerArmor.h) | Power armor, of the player or any actor: the frame it is in (`getWornPowerArmorFrame`), its pieces by slot (`getWornPowerArmor`), their condition, the charge, `repairPowerArmor`, `refillPowerArmorCharge`. The frames standing in a cell (`findPowerArmorFrames`), and `placePowerArmor`, one with the contents given ([Power armor](#power-armor)). |
| [`PowerArmorSlots.h`](PowerArmorSlots.h) | The six slots, and a piece's slot and family by its keywords: `powerArmorSlotOfKeyword`, `powerArmorKeywordToken` (`dn_PowerArmor_T45` is `T45`). Plain std, unit tested. |
| [`Placing.h`](Placing.h) | `placeInWorld`: one of any object, an NPC too, where the player is, as the console's `placeatme`; `deleteReference` takes it away for good. `DelayedEnable`: shows a reference that was disabled, as one filled out of sight, and tells when its 3D is there. |
| [`PlayerTravel.h`](PlayerTravel.h) | Moving the player anywhere in the game: `movePlayerTo` a position of a worldspace or an interior, or a reference, `movePlayerToCell`, `movePlayerToSquare` of a worldspace; why it cannot be done now (`getPlayerMoveBlock`). `moveToPlayer`: an actor or any reference brought to the player ([Moving the player](#moving-the-player)). |
| [`Places.h`](Places.h) | What the place a reference is at is called (`getPlaceName`, `getCellName`), its cell and worldspace (`getReferenceCell`, `getWorldspace`), and what is around the player: `findReferencesNear`, `getCellsAroundPlayer` ([What is around](#what-is-around)). |
| [`Collision.h`](Collision.h) | The physics world's bodies near a place, each with its shape, layer and whose it is: `findCollisionBodies`, `updateCollisionBodies`, and `CollisionMeshes`, their shapes as lines ([Collision](#collision)). |
| [`MeshEdges.h`](MeshEdges.h) | Plain std: a triangle mesh as the lines that show its shape, `makeEdgeMesh`, those inside a flat face left out, and `edgesNear` a place. |
| [`RayCast.h`](RayCast.h) | What is between two points: `castRay(from, to, settings)` casts a ray through the physics world, past the layers it is told to pass through, and gives what stopped it and where ([Ray casts](#ray-casts)). The walk past them is in [`RayWalk.h`](RayWalk.h), plain std, unit tested. |
| [`Pointing.h`](Pointing.h) | What the player points at: `getThingsOnRay(ray, range, most)`, the things a ray meets one behind another, each with its place and reference, and `getGroundUnder(position, depth)` ([Pointing](#pointing)). |
| [`ScreenRay.h`](../../flat/game/ScreenRay.h) | Flat only. `getScreenRay(pixel)`, the ray through a pixel of the screen, as the mouse's, and `getScreenPixel(position)`, where a point of the world is on the screen. |
| [`MapMarkers.h`](MapMarkers.h) | Every map marker of the load order with its name, its worldspace and whether it is discovered (`getMapMarkers`), and `revealMapMarker`, one shown on the map, for fast travel too ([Map markers](#map-markers)). |
| [`Headings.h`](Headings.h) | A heading between the game's radians and degrees from 0 to under 360, to show or keep: `headingDegrees`, `headingRadians`. Plain std, unit tested. |
| [`Settlements.h`](Settlements.h) | The settlement the player is in, by its workshop (`getSettlementWorkshop`), its name, happiness and build limit, what it has and what of it is damaged (`getSettlementObjects`), `repairSettlement`, and settlers and objects it counts as its own: `addSettler`, `addBuiltObject` ([Settlements](#settlements)). |
| [`GameTime.h`](GameTime.h) | The date and time read and set (`getGameTime`, `setGameTime`, `stepDaysPassed`), the timescale, the game's speed, as slow motion (`setGameSpeed`), and the game time a frame took (`getFrameGameTime`, `isGamePaused`) ([Time](#time)). |
| [`GameCalendar.h`](GameCalendar.h) | The `GameTime` value, the days of a month in the game's calendar, and an hour as a clock: `clockText(13.5f)` is "13:30". Plain std, unit tested. |
| [`Spells.h`](Spells.h) | Casting a spell of an actor on itself at once, as Papyrus `Spell.Cast` (`castSpellOnSelf`), the effects an actor is under (`getActiveEffects`), what tells apart those the game has not numbered (`getEffectPlace`), and whether a spell is its own or its record's (`hasOwnSpell`). |
| [`Idles.h`](Idles.h) | An idle animation played on an actor near the player once its conditions hold (`playIdle`), left (`stopIdle`): the game keeps no record of which one it plays. |
| [`Sounds.h`](Sounds.h) | A sound descriptor played where a reference is, following it (`playSound`), by a handle that stops it (`stopSound`). |
| [`Weather.h`](Weather.h) | The weather the sky shows (`getSkyWeather`), setting one at once or blended in (`setWeather`), keeping one (`holdWeather`), and what kind a weather is (`getWeatherKind`) ([Weather](#weather)). Its kinds are in [`WeatherKinds.h`](WeatherKinds.h), plain std, unit tested. |
| [`Hostility.h`](Hostility.h) | An actor and the player: `isHostileToPlayer`, `makePlayerEnemy` (with the `DelayedAttack` that starts its attack), `makePlayerAlly`, `makePeaceWithPlayer`, after the player hit it, and `pacify`, which has it attack nobody ([Enemies and allies](#enemies-and-allies)). |
| [`Factions.h`](Factions.h) | How a faction treats the player, and setting it: `getReactionToPlayer`, `setReactionToPlayer`. `joinOnlyFaction`: an actor in one faction alone ([Enemies and allies](#enemies-and-allies)). |
| [`Companions.h`](Companions.h) | `getCompanions()`: the companion and Dogmeat with the player, of a mod that does not use the game's quest too. |
| [`NpcTemplates.h`](NpcTemplates.h) | What an NPC's record takes from its templates: whether it is leveled, and the race it will have (`getNpcTemplateFacts`), the factions it may have (`getNpcFactions`), each part from its own template where the record has one (`templateForms`), else the record's template. Safe on a worker. |
| [`ActorValues.h`](ActorValues.h) | The most health or action points fill to, `getMaxActorValue`. Setting health, radiation, speed or a bonus: `setCurrentActorValue`, `setActorValueThroughBase`, `setPermanentModifier`, and `refreshDerivedActorValue` after a game setting changed ([Actor values](#actor-values)). |
| [`Perks.h`](Perks.h) | The player's rank of a perk, read and set by its first rank's record: `getPerkRank`, `setPerkRank`, and the records of its ranks, `getPerkRanks`. A rank taken away is gone on a later frame. Its rules are in [`PerkRanks.h`](PerkRanks.h), plain std, unit tested. |
| [`PerkEntryPoints.h`](PerkEntryPoints.h) | `BGSEntryPoint::HandleEntryPoint`, which every perk entry point goes through: one hook for the DLL, chained with other plugins', which calls a mod's handler of an entry point with the call, the perk owner and the result the perks gave, which it may change (`setPerkEntryPointHandler`); the engine's table of entry points (`getPerkEntryPointInfo`) ([Perk entry points](#perk-entry-points)). |
| [`PlayerNodes.h`](PlayerNodes.h) | The player and its nodes on both runtimes: `isPlayerLoaded()`, `getPlayer()`, `getLoadedPlayer()` (null until a game is loaded), `getRootNode()`, `getFirstPersonSkeleton()`, `getWeaponNode()`... Those that read the player's 3D without a check are for while `isPlayerLoaded()`. |
| [`VRPlayerNodes.h`](../../vr/game/VRPlayerNodes.h) | VR only. `getVRPlayerNodes()`, CommonLibF4's `RE::VRPlayerNodes` (wands, HMD, Pip-Boy, scope...), and accessors such as `getPrimaryWandNode()`. |
| [`Hands.h`](../../vr/game/Hands.h) | VR only. `isPrimaryHand(hand)` by the player's handedness, and `setWandsVisibility`. |
| [`Skelly.h`](../../vr/game/Skelly.h) | `Skelly`: a bone's world transform by name, from the player's `RE::BSFlattenedBoneTree`, and a hand's index fingertip. The bone names are `RE::SkeletonBones`. |
| [`PlayerRotation.h`](../../vr/game/PlayerRotation.h) | Turns the player the way their comfort settings say, also where the game won't (dialogue, menus): `turnByThumbstick(axisX)` each frame, or `snapTurn` / `smoothTurn`. It rotates the VR room, not the actor ([design](../../../docs/tech/vr-player-rotation.md)). |
| [`ActivationSphereConfig.h`](ActivationSphereConfig.h) | An activation sphere's config section as values (`WandActivationConfig`, its visibility, orientation and icons), on both runtimes. |
| [`WandActivationSphere.h`](../../vr/game/WandActivationSphere.h) | VR only. A gesture zone around a node. See [Activation spheres](#activation-spheres). |
| [`SphereStyle.h`](SphereStyle.h) | How a sphere visual looks (activation spheres, the vrui fingertip marker): a mesh, and the color, glow, falloff and texture set on its shader at runtime. The presets (`findSphereStylePreset`). |
| [`ModelFiles.h`](ModelFiles.h) | The files a thing is drawn from, each by its path from the Data folder: a record's model (`getModelPath`), a loaded model's textures (`getTexturePaths`), and whether the game has a file, loose or in an archive (`dataFileExists`, `textureExists`): a missing model, a purple texture. |
| [`DataPaths.h`](DataPaths.h) | `dataPath(folder, path)`: a path as a record or a mesh writes it, from the Data folder: `dataPath("Meshes", "Props/Chair.nif")` is `Meshes\Props\Chair.nif`. Plain std, unit tested. |
| [`EffectShaderMaterials.h`](EffectShaderMaterials.h) | Live values on a cloned mesh's effect shaders (glows, beams, spheres): `makeEffectShaderMaterialsPrivate` on a fresh clone, before it is attached, then `forEachEffectShaderMaterial` to tint or fade it in place. |
| [`GameThread.h`](GameThread.h) | `runOnGameThread(task)`: work from any thread, run on the game thread at the start of the mod's next frame ([Game thread](#game-thread)). Plain std. |
| [`Hits.h`](Hits.h) | `subscribeToHits(key, filter, callback)`: the game's hits, the player's or every one, copied on the worker the game raises them on into a `Hit` and handed to the mod on the game thread once a frame ([Hits](#hits)). `subscribeToHealthLoss`: the health actors lose, to a hit or to anything else, as fire and poison ([Health loss](#health-loss)). The queue and filters are in [`HitDelivery.h`](HitDelivery.h), the matching of a loss to its hit in [`PendingHits.h`](PendingHits.h), plain std, unit tested. |
| [`GameEvents.h`](GameEvents.h) | `watchGameEvents(kinds, callback)`: the game's own events of the kinds given, 26 of them, from a death to a menu opened, copied on the thread each comes on into plain values and handed to the mod on the game thread once a frame ([Game events](#game-events)). The kinds, what an event of each has, and the queue are in [`GameEventQueue.h`](GameEventQueue.h), plain std, unit tested. |
| [`BodyParts.h`](BodyParts.h) | An actor's body parts, by the place a `Hit`'s `damageLimb` names: the record (`getBodyPart`), its name as VATS shows it (`getBodyPartName`), the limb it is of, on any race (`getLimb`), what it multiplies a hit's damage by (`getBodyPartDamageMult`), and the same part on the other side (`getOppositeBodyPart`) ([Hits](#hits)). |
| [`DamageTypes.h`](DamageTypes.h) | What kind of damage a damage type is, `getDamageKind(type, weapon)`: energy, fire, cryo..., a mod's own type too ([Hits](#hits)). The kinds and their IDs are in [`DamageKinds.h`](DamageKinds.h), plain std, unit tested. |
| [`SaveHolds.h`](SaveHolds.h) | `saveHolds()`: changes to what the game saves, as a global or a keyword on an actor, kept while the mod wants them and never left in a save ([Changes for a while](#changes-for-a-while)). Plain std, unit tested. |
| [`HeldGlobals.h`](HeldGlobals.h) | Globals held at other values: the steps of such a hold, and each one's value from before. |
| [`HeldKeyword.h`](HeldKeyword.h) | A keyword held on an actor: the steps of such a hold, which leave one the actor had already. |
| [`HeldSettings.h`](HeldSettings.h) | `heldSettings()`: game and INI settings changed while the mod wants them, kept against other mods, and put back ([Changes for a while](#changes-for-a-while)). Plain std, unit tested. |
| [`GameSettings.h`](GameSettings.h) | A game or INI setting's value by name: `getFloatSetting`, `getIntSetting`. |
| [`SavedGames.h`](SavedGames.h) | The game's saves: `saveGame` by a name, `loadGame`, every save in the folder (`getSaveFiles`) and the character's ID in their names (`getPlayerId`) ([Saves](#saves)). |
| [`SaveNames.h`](SaveNames.h) | A save's name and its file's: `cleanSaveName`, `saveFileName`, `saveNameOf`, `playerIdOf`. Plain std, unit tested. |
| [`CoSave.h`](CoSave.h) | The mod's records in F4SE's co-save, which `ModBase` hands to `onCoSaveWrite` and `onCoSaveRead`: `CoSaveWriter` (`write`, `writeText`, `writeValue`), `CoSaveReader` (`next`, `resolveFormID`), `coSaveTag` ([Co-save](#co-save)). |
| [`Console.h`](Console.h) | The game console: `startCapture()` copies every line it prints from then on, and the lines waiting in its buffer, into `lines()` (`ConsoleLines`: numbered in order, the last 4000, `since(n)` for those after a number); `executeCommand(command)` gives a command to the game as typed, which runs it on a later frame, and `runCommand(command, target)` runs one at once ([Console](#console)). |
| [`GameMenusHandler.h`](GameMenusHandler.h) | Menu open and close events, and `isVatsActive`, `isInScopeMenu`, `isFavoritesMenuOpen`. |
| [`GameInput.h`](../../flat/game/GameInput.h) | Flat only. `GameInput::get().wasPressed(code)`: a key, mouse or gamepad button pressed in the game's input queue since the frame before, by F4SE's code (a key's virtual-key code, the mouse from 256, the wheel 264 and 265, a gamepad button from 266 to 281 in F4SE's order), read before anything stops it, so a mod's key is seen while an ImGui canvas takes the input. `pressedKeys()`: each press of the frame with the Shift, Ctrl and Alt held as it went down (`MODIFIER_SHIFT` 1, `MODIFIER_CONTROL` 2, `MODIFIER_ALT` 4, MCM's bits), for a key the player binds. `isHeld(code)` is whether a key or button is down now, for a chord of a gamepad's buttons. `wasPressed(combo)` is an `input::KeyCombo` pressed, its key with exactly its modifiers and its held codes held: a key a mod reads from its config with `getKeyComboValue`, `"Ctrl+45"`. A stick's push is not a button: `thumbstick(left)` is where the left or right stick is pushed now. |
| [`HiddenMenu.h`](../../flat/game/HiddenMenu.h) | Flat only. A menu of the framework's own with the game's `CursorMenu.swf` loaded and never shown, taking no button event: the base of the draw host's menu and the ImGui input menu. A subclass can load another menu's movie by its name with the game's `LoadMovie` instead, so F4SE's plugins' Scaleform callbacks run on it, as MCM adds `root.mcm` to a hidden `MainMenu.swf`. |
| [`PauseMenuEntry.h`](PauseMenuEntry.h) | The mod's entry in the pause menu's Settings, after the game's categories: `PauseMenuEntry::get().add(text, onPress)` once the UI is there (`onGameLoaded`), and a press calls `onPress` on the game thread at the start of the next frame. It is put in while missing and never moved, beside MCM's, DearModdingUI's and other framework mods' entries; its `index` is from the mod's name. |
| [`GameTranslations.h`](GameTranslations.h) | `loadGameTranslations()`: a copy of the game's translation table as a [`common::Translations`](../common/Translations.h), the game's texts and every enabled plugin's translation file in the game's language, which its menus translate a `$` token with. Taken in the first `onFrameUpdate` after `onGameLoaded`, not in it: a mod without a plugin can add its own translation file on F4SE's kGameLoaded, which reaches the plugins in their load order. `gameLanguage()`: the game's `sLanguage` in lower case, for a mod's [`common::Texts`](../common/README.md#a-mods-texts). |
| [`ScaleformUtils.h`](ScaleformUtils.h) | GFx menus and the HUD: read values, show and hide, drive list menus, dispatch events, add a native function as an AS3 event listener (`addScaleformEventListener`), and find an entry of a list by its `index` and splice one in (`findScaleformListEntry`, `spliceScaleformListEntry`), as a row added to the pause menu. |
| [`ThumbstickControls.h`](../../vr/game/ThumbstickControls.h) | Turns the player's thumbstick movement off and on, through the controls' deadzone settings. |
| [`WandMovement.h`](../../vr/game/WandMovement.h) | Controller-direction movement with the offhand controller held reversed: `alignTo(key, worldForward)` each frame inverts the offhand stick the game reads while the controller points more than 90° away from that forward. A call lasts through the next frame, so stopping the calls ends it. |
| [`PapyrusGatewayBase.h`](PapyrusGatewayBase.h) | Calls Papyrus from C++, through a script that registers itself ([Papyrus](#papyrus)). |
| [`DebugDump.h`](DebugDump.h), [`DebugInventory.h`](DebugInventory.h) | `aDumpDataOnce` and `aAddItemsOnce` ([debug settings](../../../docs/debug-config.md)). `DebugInventory` also has a typed API (`ItemFilter` with a code `predicate`, `iterateObjects`). |

## Traps

- **Update after a move.** After moving or re-parenting nodes, call `RE::NiNodeUtils::UpdateWorldDataDown` /
  `UpdateTransformFromParent`, or the engine keeps the old world transforms: "the node moved, but nothing changed".
- **`startCombat` on an actor already fighting the target does nothing**, which is not a failure.
- **`isGameMenuTakingInput`** is true for a menu that pauses, uses the cursor, or is modal, which the VR
  UI stands down for. Workshop build mode sets none of those: pass `true` to count it too. The framework's own menus
  (`F4CF_` names) never count, so flat's input menu, open with the cursor while a mod's panel is, is no game menu.
- **The framework has no addresses of its own.** A game function, setting or hook site it needs goes in
  FO4-CommonLib, with a `// VR:` marker its address check reads.

## Quick reference

```cpp
#include "core/game/GameUtils.h"
using namespace f4cf::game;

// Find a node by name under the player root, then hide it (FO4-CommonLib's scene graph helpers):
if (auto* n = RE::NiNodeUtils::FindNode(playerRoot, "PrimaryWandLaserPointer")) {
    RE::NiNodeUtils::SetVisible(n, /*visible*/ false);
    RE::NiNodeUtils::UpdateTransformFromParent(n);
}

// Branch on game/player state:
if (isInPowerArmor() || isWeaponDrawn()) { /* ... */ }
if (RE::VRSettings::IsLeftHandedMode()) { /* swap hands */ }

// Tell the player something:
showNotification("Saved.");
```

The VR player nodes are CommonLibF4's `RE::VRPlayerNodes`, and [`VRPlayerNodes.h`](../../vr/game/VRPlayerNodes.h)
adds accessors such as `getPrimaryWandNode()`:

```cpp
RE::NiNode* hmd = getVRPlayerNodes()->hmdNode;
```

## Forms

A form ID changes with the load order, so a config, a list or a file keeps a form as its plugin's file name and its ID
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

- **The plugin that defines a form** is found by the form ID's index (`findPluginOf`), not `TESForm::GetFile(0)`, which
  for a placed reference can be a plugin that edits it. A record a plugin adds under its master's index is the master's.
- **Only enabled plugins count:** the game also lists the plugins of its Data folder that are not enabled, with no index.
  `findPlugin` and `findForm` skip them, so a plugin present but not enabled is not loaded.
- **Light plugins** (FE, a 12-bit index) work on flat, and on VR where FalloutVRESL or Daytripper adds them.
- **Once the game's data is loaded** (`onGameLoaded` on): before, plugins have no index. Then any thread may ask, as a
  `common::BackgroundRead` over the load order.
- **Names are not UTF-8 in the game.** An English plugin's texts are Windows-1252, a translated one's often UTF-8. ImGui
  draws, and JSON takes, only UTF-8: a name goes through `getFormName`, any other text of the game's data through
  `gameTextToUtf8`.

## Reading the load order

A list of every weapon, NPC or quest reads thousands of records, too slow for a frame: read them once on a worker, with a
[`common::BackgroundRead`](../common/README.md#reading-in-the-background), from the first ask after `onGameLoaded`:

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

- **Never walk a live form array on a worker:** the game adds to some as it runs, the NPCs' as it makes leveled actors.
  `FormArrays::copy` copies them on the game thread, without the forms made as the game runs (FF), which it may delete.
- **A plugin's place** (`getPluginRanks`) is its place in the game's file list, full and light plugins in one order. A
  form ID's index is no such order: the light plugins have indexes of their own, all under FE.
- **Forms by editor ID** (`readEditorIds`): the game's map of editor IDs has some types, as cells, and lacks others, as
  NPCs. Some of its entries point to no form, and a call on one crashes: each is checked
  against the form-by-ID map. To find one form by its editor ID, `RE::TESForm::GetFormByEditorID` does.

## Inventories

An inventory is a list of items, each with a chain of stacks: the copies that are alike, as a plain 10mm pistol and one
with a scope are two stacks of one item. `getInventoryStacks` takes them all, or one item's, from the player, an actor or
a container:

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

- **The lock is not held** once the stacks are returned, so anything may be done with them. A mod that walks
  `inventoryList` itself holds its `rwLock` for the walk, and must not add, remove or equip under it: the game takes the
  same lock to write, and waits forever for the read to end.
- **A stack's place** (`index`) is what the game's calls tell it by. A removal moves the item's later stacks up, and an
  add, an equip or a mod can split, merge or reorder them: remove from the last to the first, and take the stacks again
  after any other change. `isSameStack` finds one again across two reads, as to tell the stack an add made or grew.
- **For the work at hand:** the fields are those of the time the stacks were taken, while `getName()`, `getMods()` and the
  like read the stack as it is now, each under the lock. Don't keep stacks over frames, nor a raw pointer to a stack's
  extra data at all: the game frees and replaces it.
- **Instance data** is null for a stack with none of its own. The item is then as its record, whose data is
  `object->GetBaseInstanceData()`: a part of the record, so never in a `BSTSmartPointer`.
- **Not every entry of `getMods()` is attached:** one may be `disabled`, or dead (`isLiveMod` false), as a plugin no longer
  loaded leaves it.

### What is equipped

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

The held weapon can be asked for in several ways; which one to use:

| For | Use |
|-----|-----|
| The weapon as it is built: its instance data, ammo, aim model, muzzle flash, of any actor | `getHeldWeapon(actor)` |
| Grenades and mines too | `getEquippedWeapons(actor)` |
| The player's weapon record or its name, no more | `getEquippedWeapon()`, `getEquippedWeaponName()` ([`GameUtils.h`](GameUtils.h)) |
| The moment it changes, on VR, as to load a weapon's offsets | [`EquippedWeaponHandler`](../../vr/game/EquippedWeaponHandler.h) |
| Nothing new | `getEquippedWeaponData()` ([`PlayerNodes.h`](PlayerNodes.h)): the first equipped item's data, a grenade's where that is first |

- **`getData()` is the record's** where the weapon has no instance: a change to it changes every copy of the weapon, so
  keep what it was and put it back.
- **A slot is a place on the body, not an item:** one armor can fill several, as an outfit does the body and the hands,
  and each answers it. It is read from the actor's 3D, so a change shows once the game has built it, and an actor not
  loaded wears nothing; its equipped stacks (`isEquipped()`) are in the inventory all the same.
- **A magazine of a fusion core's weapon** is one core, whose shots are the weapon's capacity: give `perMagazine` of the
  ammo, not `capacity`.

### Changing an inventory

Adding, removing, renaming and mods work on any reference, equipping on an actor, `WeaponRedraw` on the player alone; all
on the game thread. A stack given to them is one just taken: after the change, take the stacks again.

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
- **One copy changes:** a mod or a name on a stack of more than one splits a copy off it. Of an equipped stack, a mod goes
  on the equipped copy, or with `StackCopy::Spare` on another; a name goes on another.
- **An equipped stack may not be the held one:** the engine gives a copy it splits off an equipped stack the equipped mark
  too. `StackCopy::Spare` and `renameStack` take it off, the game's own rename does not, and then two stacks are
  `isEquipped()` with one copy held. Ask `getHeldWeapon`, which reads the game's own list.
- **An item just added joins an equipped stack** of the same build, so a change to it alone is one to a spare.
- **Holstered on VR:** a re-equip, the game's own too, at times leaves the weapon holstered, the hand empty until the
  trigger draws it, and the engine ignores a draw asked too soon. `WeaponRedraw` asks until it takes.
- **Dead mods:** the engine removes the wrong mod of a stack where a dead one comes before it, so `attachMod` and
  `removeMod` move those to the end first. A mod that calls the engine itself must too.
- **What a change of data needs:** the game works some things out only as it equips an item, as a weapon's cone of fire:
  after changing what they come from, `reequipHeldWeapon` or `reequipItem`. The resistances worn armor gives and the
  weight carried it keeps too: after a change of an item's rating, resistances or weight, `refreshItemValues(actor)`.

### Power armor

Two ways to ask whether the player is in power armor, which differ for a short time as the player enters and leaves:

| For | Use |
|-----|-----|
| Rules: what the player can do, wears or carries, of any actor | `RE::PowerArmor::ActorInPowerArmor(actor)`, the engine's own state, which the game swaps at once |
| What goes by the body shown, as a hand's size or a UI offset | `isInPowerArmor()` ([`GameUtils.h`](GameUtils.h)), the player's 3D, which the game builds anew after the swap. False while the player has no 3D |

Neither is true during the walk-in, before the swap.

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

- **A frame never shown is still there,** disabled, and the save keeps it, as it is persistent: after the time limit,
  `deleteReference` it.
- **A piece's condition is kept twice** while it is worn: the stack's `getHealth()`, 0 to 1, which stays with the piece,
  and the actor value (`getPowerArmorConditionValue`), a percent. A change made to one is not one to the other;
  `repairPowerArmor` sets both.
- **A broken piece is not worn:** the game takes it off at health 0 and leaves it in the inventory.
- **The charge of a worn frame** is an actor value (`getPowerArmorCharge`); the core's health is written as the player
  steps out. Of a frame standing in the world it is the core's `getHealth()`, none for a full one.
- **An actor in power armor wears the frame too,** as an armor with the pieces' keyword (`isPowerArmorPiece`) and no slot.
- **A worn frame's reference is disabled,** so a check for a reference that is gone must spare `getWornPowerArmorFrame`.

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

- **A form ID is no way to keep a placed reference:** the game gives it to another once the first is deleted. The handle
  finds only the one placed.
- **A Unique NPC** (`TESNPC::IsUnique`) has its factions on its record, which every reference of it shares and the save
  keeps, so `makePlayerEnemy`, `makePlayerAlly` and `joinOnlyFaction` leave it as it is and say so.
- **Joining a faction is not enough:** the game goes by the friendliest relation of two actors' factions, so an actor made
  an enemy must leave its own. `getNpcFactions` finds them through the templates of a leveled NPC.
- **An actor the player hit stays hostile** after its combat is stopped: by its anger, and by its crime faction, which a
  companion has of its own. `makePeaceWithPlayer` undoes all three; then ask `isHostileToPlayer` for some frames.
- **An enemy by its factions is one still at peace.** `pacify` makes it Unaggressive too, which the game saves, so it
  attacks nobody until attacked, and `isPacified` tells it.
- **A faction's reaction is not all:** one that holds the player an enemy, or expelled them, treats them as an enemy
  whatever its reaction. `getReactionToPlayer` and `setReactionToPlayer` take the marks in.

### Actor values

A value is its base with three modifiers added: permanent, temporary (what effects as chems add while they last) and
damage. `GetActorValue` is all of it, what the value is now; `getMaxActorValue` is all but the damage, the most health
or action points fill to. All of it is the game's to save. Which call to use:

| To | Use |
|----|-----|
| Know the most health or action points fill to now, a chem's bonus in it | `getMaxActorValue(actor, value)` ([`ActorValues.h`](ActorValues.h)) |
| Set health, action points, radiation or a limb's condition to a number | `setCurrentActorValue(actor, value, target)`, no higher than `getMaxActorValue` |
| Set what the player's level-up sets, as a SPECIAL, or the maximum of a value | `actor.SetBaseActorValue(value, number)`, the engine's own, as the console's `setav` |
| Have a value be a number now, whatever perks and chems add, as movement speed | `setActorValueThroughBase(actor, value, target)` |
| Give a lasting bonus, as 50 more carry weight | `setPermanentModifier(actor, value, 50.0f)`: set, not added, so once a load is no harm |
| Have a changed game setting count, as carry weight's `fAVDCarryWeightBase` | `refreshDerivedActorValue(actor, value)` |
| Heal all, the limbs too | radiation to 0 first, as it lowers how far health goes, then `actor.RestoreFullHealthAndConditions()` |

```cpp
#include "core/game/ActorValues.h"

const auto& values = *RE::ActorValue::GetSingleton();
game::setCurrentActorValue(*player, *values.rads, 0.0f);
game::setCurrentActorValue(*player, *values.health, game::getMaxActorValue(*player, *values.health) * 0.5f);
```

- **`GetPermanentActorValue` is no maximum:** it is the base and the permanent modifier, without the temporary one a chem
  adds, so a value filled to it loses the chem's bonus, as action points of 105 with Buffjet set to 70.
- **`SetActorValue` sets the base,** as Papyrus `SetValue` does: on health it changes the maximum, not the health.
- **Radiation counts up** as damage from a maximum of 0: `RestoreActorValue` does not raise it, `setCurrentActorValue` does.
- **A worn power armor piece's condition** has its maximum lowered by a hit: `repairPowerArmor` is for that.

## The world

### Moving the player

| To | Use |
|----|-----|
| Go anywhere in the game, through a loading screen where it must | `movePlayerTo(place, position, heading)`, `movePlayerTo(reference)`, `movePlayerToCell(cell)`, `movePlayerToSquare(world, x, y)` ([`PlayerTravel.h`](PlayerTravel.h)) |
| Know whether that works now, and why not | `getPlayerMoveBlock()` |
| Know whether a step in the loaded world runs into something, as a dash or a teleport in sight | `isMovementSafe(player, from, to)` ([`GameUtils.h`](GameUtils.h)), a ray and no more |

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

- **The move is the game's, on a later frame.** `player->queuedTargetLoc.isValid` is true until it makes it; after it,
  wait for the `LoadingMenu` to close before reading the new place.
- **Two states spoil a move,** so the functions answer false in them: behind a game menu the game drops it without a
  word, and from furniture, a chair, a terminal or a vertibird, it loads without end. The console's `moveto` does too.
- **A place in an exterior is its worldspace,** not the exterior cell: `isPlayerDestination` tells whether a form is one.

### What is around

`findReferencesNear(origin, radius)` goes through every cell the game has loaded around the player, where a reference's
own cell is only one of many in an exterior. It answers disabled and deleted references too:

```cpp
#include "core/game/Places.h"
#include "core/game/PowerArmor.h"

// the power armor frames within 10 meters, in the next cell too
for (const auto& [reference, distance] : game::findReferencesNear(player->GetPosition(), 700.0f)) {
    const auto base = reference->GetObjectReference();
    if (base && game::isPowerArmorFrame(*base) && !reference->IsDisabled() && !reference->IsDeleted()) { /* ... */ }
}
```

- **One cell** is `findPowerArmorFrames(cell)` for frames, or the cell's `references` walked between `CellRefLockEnter()`
  and `CellRefLockLeave()`, as another thread changes them.
- **`cell->worldSpace` is a pointer for an exterior cell only:** `getWorldspace(cell)` is null for an interior.
- **A persistent reference has no parent cell while its cell is not loaded,** as a companion far away:
  `getReferenceCell` finds the one it is saved in.

### Ray casts

`castRay` tells what is between two points, as whether one is seen from the other, or what a wand points at:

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

- **The layers decide.** A ray stops on the first thing whose layer is not in `passThrough`. By default that leaves out the
  invisible volumes, which fill the air of most cells, and no more: a mask of a mod's own adds
  `RE::CollisionLayers::INVISIBLE_LAYERS` to it.
- **It meets the body it starts in**, as the player's from the HMD. Pass through `ACTOR_LAYERS`, or start outside it.
- **`endMargin` is for a point on a thing**, as a hit's impact: the ray ends that far before it, so the thing itself is not
  in the way.
- **No hit is not always clear.** `end` tells `Clear` from `NoWorld`, no physics world to cast in as while a cell loads,
  and `CastLimit`, after 6 casts: each thing passed through takes one more. A test that only asks for a `hit` takes both
  for clear.
- **What it passed through** comes in the vector given as `passed`, to find why a ray ended where it did:
  `RE::CollisionLayers::GetName(hit.filter)` names a layer.

### Collision

What things collide with: the bodies of the physics world, as a missing or misplaced one shows nowhere in the game.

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

- **The shape is Havok's own mesh of it,** which every shape class can make: a hull's faces moved out by its radius, a
  building's triangles, a compound's parts where they are. So a new kind of shape needs no code here.
- **A body is not a reference.** An actor has one for each limb; the land and the statics a cell merged have none of
  theirs, and `reference` is null.
- **The layer** is `RE::CollisionLayers::GetLayer(body.filter)`, its name `GetName(body.filter)`.
- **On the game thread, from `onFrameUpdate`:** each function takes the world's read lock, which a physics step's own
  callbacks must not wait for.
- `shape` only tells one shape from another: never read it, the body may be gone.

### Pointing

`getThingsOnRay` is `castRay` for a player who points: the first thing on a ray with its reference, or several, one
behind another, past the player's own body. The ray is a wand's on VR and the mouse's on flat:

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

- **No reference:** the land, and statics the game merged into the cell's mesh. The ray ends there.
- **What has no collision**, as a marker or a trigger volume, no ray meets.
- **`getGroundUnder`** is the floor under a point, through bodies: give a point above the surface.
- Game thread only.

### Map markers

```cpp
#include "core/game/MapMarkers.h"

// show every marker of the Commonwealth on the map, without fast travel to it
for (const auto& marker : game::getMapMarkers()) {
    if (marker.worldspace->formID == 0x3C) {
        game::revealMapMarker(*marker.reference, false);
    }
}
```

- **A marker is a reference, not a record:** the game changes its flags and enables it as it runs, and a save has its own,
  so the markers are read on the game thread, not by an index on a worker, and again after a load.
- **One marker's flags now** are `reference->GetMapMarkerData()->flags`: `kVisible` is discovered, `kCanTravelTo` a fast
  travel target. To reveal it, use the function: flags set alone are not saved, and the map is not told.
- **Go to one** with `movePlayerTo(*marker.reference)`.

### Settlements

A settlement is its workshop, the workbench reference its things are linked to:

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

- **Placing is not enough:** the settlement counts what its workshop is linked to and its script was told of, so follow
  `placeInWorld` with `addSettler`, or `addBuiltObject` for a workbench or a turret, which is an actor but no settler. Before
  `deleteReference`, take it out again with `removeSettler` or `removeBuiltObject`.
- **The script does it later:** those four queue a call to `WorkshopParentScript`, so the population does not change in the
  frame of the call.
- **A build limit of 0** is the game's default, not none: twice it is still the default. `getBuildLimit` is the
  settlement's own, 0 and all; `getBuildLimitInForce` has the default in its place, the limit to scale.
- **Its stock** is the workshop's own inventory: `addToInventory(*workshop, item, count)`.
- **What an object gives** is its base of each of `getSettlementResources()`, as food or beds. The settlement's own numbers
  are actor values of the workshop, Fallout4.esm's `WorkshopRating...` records, as `WorkshopRatingPopulation`.

### Time

```cpp
#include "core/game/GameTime.h"

// half past one in the afternoon of the same day
if (auto time = game::getGameTime()) {
    time->hour = 13.5f;
    game::setGameTime(*time);
}
```

- **`daysPassed` is what the game's timers count,** and the game works it out each frame: the whole days it counts itself,
  and the hour. So an hour set forward makes that time pass for them and one set back takes it away, a date set does
  neither, and a `daysPassed` written, also to the `GameDaysPassed` global, is gone in the next frame. Where the time set
  is over a midnight, `stepDaysPassed(1)`, or `-1` back, moves the count with it.
- **To freeze the time of day,** keep a `GameTime` and `setGameTime` it every frame: the timescale alone
  does not, as waiting, sleeping and fast travel move the time too.
- **`setGameSpeed`** is slow motion, the whole game's, and not the clock's timescale. The game neither saves it nor resets it
  at a load, so put 1 back in `onGameSessionLoaded`.
- **What moves or fades with the game** goes by `getFrameGameTime()`, the seconds of game time the frame took: slower in
  slow motion, 0 while `isGamePaused()`. The engine's own `BSTimer::delta` runs on in the pause menu.

### Weather

```cpp
#include "core/game/Weather.h"

game::setWeather(*storm, true); // blends in, and the climate goes on from it

// or, to keep it: every onFrameUpdate while it is wanted
game::holdWeather(*storm);
```

- **No engine call keeps a weather.** The override of `Sky::ForceWeather`, the console's `fw` with override, is cleared by the
  game in a few hours. `holdWeather` takes each change back before it shows; stop calling it and the climate goes on.
- **A weather set to blend in during a blend waits** for that one: `getSkyWeather()->next` has it.

## Changes for a while

A mod that changes a global, a keyword on an actor or a weapon's data while something is on has changed what the next
save keeps. A hold is such a change that no save has: a save made at any time has the values from before it, so a crash, or
the mod removed, leaves nothing to clean up.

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

- **`ModBase` does the rest:** it takes each change back at F4SE's pre-save message, before the game writes, and makes it
  again in the frame after the save. So holds need the frame hook (`Settings::setupMainGameLoop`): without it a change is
  gone after the first save.
- **A save is as clean as `putBack`:** what it leaves, the save has.
- **A load ends every hold** once `onGameSessionLoaded` returns, as the game has the save's values then. A mod whose change
  is to last makes the hold again in there. What a load does not set back, as a keyword on the player, whose reference
  stays in memory, `putBack` takes off; where a load needs another rule, give `afterLoad`.
- **One hold for one thing:** two on the same global put back each other's value.
- **The value put back is the one from before,** over what a script or the console wrote to a held global meanwhile.
- **A setting's kind** is the value's: a float, a `bool`, an `std::int32_t`, an `std::uint32_t` or a text, and `hold`
  refuses another kind than the setting's. `game::readSetting` (`GameSettings.h`) has a setting's value now. A color or a
  character is not held.
- **Settings are in no save,** so `heldSettings()` has nothing to do at one, and a load does not put them back: a mod whose
  change ends with the session calls `putBackAll()` in `onGameSessionLoaded`. Script mods such as Game Configuration Menu
  write their own values at every load: a held setting is checked every half second and written again. What the game
  computed from a setting is for `onPutBack`, as `refreshDerivedActorValue` for carry weight ([Actor values](#actor-values)).

## Saves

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

- **A save may never come:** the game drops one behind a message box without a word, so wait with a time limit.
- **A file's name carries the character:** the game reads the player ID after the name's first `-` or `_`, so `saveGame`
  makes them spaces and adds the ID: "Before the fight (_8B197FC5)". A save made with the console's `save` and a name alone
  has none.
- **The saves folder** is the game's own answer, `RE::BGSSaveLoadManager::GetSaveDirectoryPath`: a store's edition has its
  own folder of My Games, and Mod Organizer sets another for a profile with its own saves. Ask `getSaveFiles`, don't look
  in `Saves`.
- **A load** is the game's, on a later frame: after `loadGame` the session ends as at any load.
- **A name is UTF-8 here, the game's is ANSI:** these functions convert, but a call of the game's own takes the game's
  code page, and a name F4SE gives is in it: `common::utf8ToAnsi` / `ansiToUtf8` at that call.
- **To delete one,** `RE::BGSSaveLoadManager::DeleteSaveFile(common::utf8ToAnsi(file).c_str())` takes F4SE's co-save too.
  Not with a game menu open, as the Load menu's list would keep it.

## Game thread

A hook the game calls on another thread, a render callback or a file watcher hands the game thread what it must not do
itself, as touching nodes, forms or the player:

```cpp
#include "core/game/GameThread.h"

void onHitOnWorkerThread(const std::uint32_t formID, const float damage)
{
    // copies of plain values: the task runs later, after this call returned
    game::runOnGameThread([formID, damage] { applyHit(formID, damage); });
}
```

- **When:** at the start of the mod's next frame, before `onFrameUpdate` and after the controllers' state of the
  frame, in the order handed. A task handed from a task runs in the frame after.
- **Refused** (false, the task dropped) while no frame takes it: a mod without the frame hook
  (`Settings::setupMainGameLoop`), and one whose frame is stopped after it threw, which also drops the tasks waiting.
- **F4SE's task interface is no substitute:** on Fallout 4 VR, `AddTask` runs tasks on worker threads, not the game
  thread.
- **A task that throws** stops the mod's frame, as any exception from its frame does.
- devbench's game-thread actions go through the same queue.

## Hits

The game's hits, copied on the worker thread the game raises each on and handed to the mod on the game thread, with no
sink of the mod's own:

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

- **When:** once a frame, before the mod's `onFrameUpdate`, with the hits since the frame before that pass the filter
  (`Player`: those the player dealt or took; `All`), in the order raised; not in a frame with none. The span is the
  call's only: copy what is kept. A callback may subscribe or unsubscribe; one it adds is called from the next frame.
- **Pays for what is asked.** The first subscription registers the framework's one `TESHitEvent` sink, never removed;
  while no mod subscribes it returns at one atomic load, and a `Player`-only subscription copies no hit between others.
- **The hit data first.** The game raises the event before it fills the event's own `target` and `cause`, so `target`
  and `attacker` are the hit data's; the event's only where those are empty, which may not be set yet.
- **Not every hit is an actor's.** A hit on what is not an actor (a car, a sign) has no hit-data target
  (`targetIsActor` false). `usesHitData` is false for that, and for the copy an explosion raises for an actor it already
  reported.
- **`healthDamage` is before the difficulty.** The game multiplies the damage the player deals (`fDiffMultHPByPC*`) and
  takes (`fDiffMultHPToPC*`), no one else's, as it takes the health: `difficultyMult` is that multiplier. On Very Hard
  the target of the player's hit loses half of `healthDamage`.
- **`healthDamage` has the body part's multiplier in it, `totalDamage` not.** A race gives each body part a damage
  multiplier (a human's head 2, an Assaultron's 0.33): `getBodyPartDamageMult(actor, hit.damageLimb)` (`BodyParts.h`).
  A head shot has `healthDamage` past `totalDamage`; the total times it is the damage the part took.
- **Before and after resistance.** `physicalDamage` is after resistance, and `physicalDamage + resistedPhysicalDamage`
  before; `totalDamage` has the physical damage before resistance and the typed damage after it (a Cryolator's hit: 20
  cryo in `damageTypes`, 0.2 resisted, a total of 19.8).
- **Before the damage.** The event comes before its damage lands: `targetHealth`, read on the worker as the event came,
  is the health before the hit.
- **An explosion strikes at no point:** the game gives it (0,0,0), and `impact` is empty; `targetPosition` is where the
  target stood.
- **Where on the body:** `damageLimb` is a place in the actor's body parts, -1 for none, as an explosion's, and what is
  there is the race's. `BodyParts.h` tells: `getLimb(actor, hit.damageLimb)` is the limb, as `Limb::LeftLeg`, by the
  condition the hit lowers, and `getBodyPartName(actor, hit.damageLimb)` its name in the game's language, "Left Leg". A
  foot is its leg, and a part that is no limb, as the camera's, has neither. `getBodyPartDamageMult` is what the part
  multiplies the damage by.
- **What kind of damage:** `damageTypes` has the weapon's types and their amounts, before resistance, and none for plain
  physical damage, which is in `physicalDamage`. `getDamageKind(*damage.type, hit.weapon)` (`DamageTypes.h`) is a type's
  kind, as `DamageKind::Fire`, by the resistance that stops it. Pass the weapon: the game's data has the Cryolator's, the
  Flamer's, the Shishkebab's and the Tesla Rifle's damage as energy.
- **Kept values.** References are handles (`target.get()`), resolved on the game thread; hits raised before a save loads
  come after it, with handles that resolve to nothing. Records (the weapon's, the damage types', the effects) are
  pointers, as load-order records live as long as the game.
- **At most 512 wait** for a frame (a mod without the frame hook, or a stopped one): past it the oldest are dropped and
  logged, sampled. The last unsubscribe drops those waiting.
- **Work on the worker, in the event,** needs a sink of the mod's own: the delivery comes later on another thread.

### Health loss

A hit's event is not all the damage there is: fire, poison and bleeding raise none. `subscribeToHealthLoss` hands every
loss of health, by `Actor::HandleHealthDamage`, which the game calls for each, with who dealt it:

```cpp
game::subscribeToHealthLoss("MyMod.losses", game::HitFilter::All, [](const std::span<const game::HealthLoss> losses) {
    for (const auto& loss : losses) {
        if (loss.hitId == 0 && loss.byPlayer) {
            addBurn(loss.targetId, loss.amount); // the player's fire, poison or bleed: a little of it, this frame's
        }
    }
});
```

- **As `subscribeToHits`** in when it calls, its filters, what is kept and how many wait. A frame's hits come before its
  losses, so a mod subscribed to both has a loss's `Hit` by its `hitId`.
- **An effect over time is one loss a frame**, of a fraction of a point, and one for each effect: a Molotov's fire is two.
  A mod that shows it gathers it.
- **`amount` is what Health dropped by**, the difficulty in it. A killing hit's is less than its damage: the game stops
  a dead actor's health at -30. Healing is no loss.
- **`hitId` is told by the target and the amount** on the hit's worker thread, where the game takes the health right after
  the event, so a loss the game changed by much is still its hit's.
- **The attacker is the game's**: a spell's caster, a Molotov's thrower, none for the console.
- The first subscription hooks `HandleHealthDamage` in the vtables of `Actor` and `PlayerCharacter`, chained onto another
  plugin's hook there, and never removed. With no subscriber it costs a loss one atomic load.

## Game events

What the game tells its own scripts of, in the order it does: activations, deaths, doors, cells attached and loaded, quest
stages, scenes, AI packages, menus.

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

- **An event is plain values**: form IDs, 0 for none, a number, a flag. What each kind has in them is told at its name in
  `GameEventKind`. The form may be gone by the time the callback runs, as an effect put off or a reference deleted is.
- **One watch at a time**, for the DLL. A mod that wants the numbers of a hit subscribes to [Hits](#hits) instead.
- **A kind's sink is registered the first time it is watched** and never removed, as the game may be inside it on a worker.
  A kind not watched costs an event one atomic load.
- **At most 2048 wait for a frame**; past it the newest are dropped, with a warning in the log. AI packages and effects
  come many times a second in a full cell.

## Perk entry points

Every perk entry point goes through `BGSEntryPoint::HandleEntryPoint`, the player's and any actor's: a mod changes what
the perks give, as a weapon's spread or a chem's duration, with a handler of the entry point, without a perk of its own.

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

- **One hook for the DLL**, on the function's start ([`common::writeFunctionStartHook`](../common/README.md#hooking-a-functions-start)),
  chained with other plugins' hooks of it: a second framework mod's chains onto the first's. It is never removed; an
  entry point with no handler costs it one flag.
- **When it goes in:** `preparePerkEntryPointHook` in `onGameLoaded`. Every supported game has room for a hot patch, right
  before the function (VR, flat 1.10.163) or in filler 0x69 bytes back (1.10.984, 1.11.240): the hook waits for the first
  `installPerkEntryPointHook`, a hot patch while the game runs, or a chain onto one. Where another plugin's jump or bytes
  leave no safe write, it goes in at once, while no other thread runs the function, and `installPerkEntryPointHook` only
  answers whether it did. `getPerkEntryPointHookState()` tells why it cannot go in now
  (`whyNot`, for a row's check), why the last try failed, the DLL it chained onto, and whether its jump is still
  there (`place`: covered by a hook written after it, or gone).
- **Handlers run on the thread that calls the function**, the game thread or a worker (detection, AI), many times a
  frame, after the perks gave their results: quick, reading only what is safe there, the mod's own state in atomics,
  changing only the call's result. One that throws is logged, sampled, and the call goes on. Handlers of an entry point
  run in the order first set; a key replaces the same key's handler. A handler may set or remove handlers.
- **The call:** `owner` may be null. `arguments` are the 6 past the owner, as the caller passed them: its other filter
  arguments, then its results. A filter argument points to a pointer to its form: `getPerkEntryPointForm(argument)`,
  null where it is no form. `result` is the first result where the entry point's is one float, null otherwise;
  `resultBefore` its value before the perks ran, `readResult()` now, read guarded. `caller` is the address the call
  returns to, in the code that reads the result.
- **The table:** `getPerkEntryPointInfo(entryPoint)` has an entry point's name, filter arguments (the owner first), value
  type, results and the first result's place in `arguments` (-1 where none fits). None until the table is found, its
  name checked: by the install or a state's check.
- **A perk's own entry points:** `getPerkEntryConditions(perk)` has their conditions, a list for each argument that has
  some: the entry point's and the argument's name ("Mod Attack Damage", "Weapon"), and the `TESCondition` for
  `checkConditions`. The game asks each list of its argument with no target: the perk owner's, place 0, of the actor.
- **A result the game keeps:** some entry points are read at a moment and kept, as the aim model's cone of fire as a
  weapon is equipped and the VATS criticals stored as the player's perk entries change: a changed result shows at the
  next such moment.

## Co-save

Per-save data goes in F4SE's co-save, the `.f4se` file beside each save, as records under the mod's ID. `ModBase` registers it
when `Settings::coSaveId` is set, and calls the mod inside the game's save and a save's load:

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

- **Order:** at a save's load, `onGameSessionUnloading` resets the mod, then `onCoSaveRead` reads the records, then
  `onGameSessionLoaded`. `onCoSaveRead` is not called for a save without the mod's records, as one made before the mod
  was installed, and a new game has none: the reset is what a session starts from.
- **Records:** each is read whole, in the order written, with the type and version it was written with. The version is
  the record's format: a mod that changes it reads the old one too, or skips it, rather than throwing. A record cut short,
  as in a damaged co-save, ends the reading.
- **What goes in:** plain values and text, never a pointer. A form goes in by its form ID, resolved on load, as the
  saved session's load order may differ from this one's.
- **The ID** is four characters no other plugin uses: two plugins with one ID read each other's records.
- **An exception** from either hook is logged and stops the mod's frame for the session, as from any of its hooks.

## Console

```cpp
#include "core/game/Console.h"

game::console::startCapture();                       // game thread, once; false where it could not install
const auto after = game::console::executeCommand("player.getpos x");  // its lines come after this number
for (const auto& line : game::console::lines().since(after)) { ... }  // a frame later: "player.getpos x", "GetPos: X >> 2048.00"
```

- **Copied at the call, on demand.** `startCapture` redirects the call in `ConsoleLog::Print` that hands each line to
  `AddString` (`RE::VRHookSites::ConsolePrintAddString`), through the trampoline `ModBase` allocates for the
  framework's hooks. It is installed on the first call, not at load, so a
  game that never asks pays nothing; a failed install is logged once and not tried again. On flat there is no call site
  yet: `startCapture` logs it and returns false, and `executeCommand` still gives the command.
- **Chained.** Another plugin's hook of the same call, another framework mod's too, is called through, and the log
  names it.
- **What came before.** The lines waiting in the console's buffer are taken first. The Console menu empties that buffer
  as it takes lines, so before the menu is first made it holds everything printed since the game started (up to 64 KB,
  past which `AddString` drops prints), and after it little or nothing.
- **A command runs later.** `executeCommand` is `RE::Console::ExecuteCommand`: the game prints the command at once and
  queues it, then runs it on a later frame against the console's selected reference, as a command typed into the
  console. Its output comes then, in `lines()`, after the number `executeCommand` returned, with whatever else was
  printed meanwhile. As the game runs it from its own queue, a command that leaves the world (`load`, `coc`, `qqq`)
  is safe to give from anywhere on the game thread.
- **Or at once.** `runCommand` compiles and runs a command in place (`Script::CompileAndRun`), against the reference given
  or none, whatever the console has selected: a toggle as `tai` acts on the selected actor alone where there is one. Never
  for a command that leaves the world, which hangs the game run in place.
- **Threads.** A print can come from any thread, so `lines()` is safe from any thread. `startCapture` and
  `executeCommand` are game thread calls.
- **Text** comes in the game's ANSI code page and is kept in UTF-8; a command is given in UTF-8.

## Papyrus

Papyrus goes through FO4-CommonLib's VM, `RE::GameVM::GetSingleton()->GetVM()`, both ways. A mod on
the F4SE VR SDK's `F4SEVR` Papyrus calls ports them with the
[migration table](../../../docs/tech/f4sevr-to-commonlib-migration.md#papyrus).

**Natives a script calls** are bound with `BindNativeMethod(script, function, fn)`, in `onGameLoaded`
or in the callback `registerPapyrusNativeFunctions` takes in `onModLoaded`, which gets the VM. A global
native's first parameter is `std::monostate`; the others are `bool`, integers, `float`, a string
(`std::string`, `RE::BSFixedString`), a `std::vector<T>` for an array, a form pointer, or a
`ScriptObject` as `RE::BSTSmartPointer<RE::BSScript::Object>`:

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

An argument list built at runtime goes packed: `PackVariable` each value into a
`RE::BSScrapArray<RE::BSScript::Variable>`, and pass it to `DispatchStaticCallPacked` or
`DispatchMethodCallPacked` (by handle and script name, or on a script object).

A script's `CustomEvent` is sent with `SendCustomEvent(sender, "MyMod:Sender_OnThing", args...)`, by the name the
Papyrus compiler gives it: the declaring script and the event joined by `_`, not the bare event name.

[`PapyrusGatewayBase`](PapyrusGatewayBase.h) wraps the second: a script calls the gateway's native to
register itself, and the mod then calls functions on it with `executePapyrusScript("Fn", args...)`.

**Reading what a form's scripts hold**, a quest's say, is [`readAttachedScripts(form)`](Scripts.h): each script with its
state, its variables and its properties, a value as a `ScriptValue`: a number, a text, an object with the form or the
alias it is of, a struct with its members, an array with its size and first elements. The game thread only, and not each
frame: a script may have hundreds.

- **Only the variadic calls.** `DispatchStaticCall` / `DispatchMethodCall` with the arguments listed
  build the argument callable Fallout 4 VR expects. The overloads that take a callable themselves
  (`SendEvent`, `ForEachBoundObject`, a dispatch given a lambda) don't compile on VR: its callable has
  an older layout than `std::function`, which a C++ lambda can't be made into. For the scripts bound to a form, use
  `readAttachedScripts`.

## Activation spheres

An activation sphere is a gesture: a zone around a node (a wand, the HMD, a prop on the body) that a
hand reaches into and presses a binding in. The player's side, every config key and preset, is
[`docs/activation-spheres.md`](../../../docs/activation-spheres.md).

- **`WandActivationConfig`** is one config section: the zone and its power-armor variant, two bindings,
  the entry and per-binding haptics, when the sphere, the icon and the binding icon show, and their
  styles. Load it with `ConfigBase::loadWandActivationConfig(config, "Section", defaults)`.
- **`WandActivationSphere`** is the zone at runtime, one per gesture, constructed with an owner key.
  Each frame `onFrameUpdate(node, config, onActivated)` runs the proximity test, suppresses each
  `suppress` binding while a hand is inside (under that key), plays the haptics, applies a cooldown and
  draws the visuals. `onActivated(binding)` gets the binding that fired and returns whether it handled
  it; the first one handled wins the frame. `isSuppressing(binding)` tells whether a hand is in the
  zone for a `suppress` binding this frame. `mod-template/` drives one, a head gesture.
- **Gating:** a binding with no action in the current state (no weapon drawn) is passed as disabled for
  that frame through the `Frame` overload. `whenavailable` visuals then show only what will work.
- **Handedness:** the caller mirrors the zone transform for left-handed mode.
- **Where the sphere hangs:** the zone is measured from `node`, but a raw tracking node (HMD, wand)
  doesn't render children, so the sphere hangs under `sphereAttachNode` (the primary-hand UI node by
  default) and is moved to the zone each frame. Never attach it inside the player's 3D: character
  creation rebuilds that tree, and a sphere inside it crashes the game.
- **`Frame::showZone`** draws the sphere at the zone's true size whatever the config says, for a tuning
  mode that shows every zone.
- **Lit from the menu:** while the ray of [Mods Config FO4 VR](../modsconfig/README.md)'s menu is on a row
  of the sphere's section, the sphere is drawn as `showZone` draws it, with nothing for the mod to add.
  `loadWandActivationConfig` keeps the section in `WandActivationConfig::section`, and `Frame::config`
  names the config the frame is built from, which the config overload sets. A zone's row lights it only
  while that zone is the one in use (`tZonePA` in power armor, when the config has one).

The icon (`ActivationIconStyle`: texture, tint, size) faces the HMD and fades in and out, drawn on one
`render` layer shared by every sphere, so it needs no mesh. The binding icon (`ActivationBindingIconStyle`)
is drawn the same way: the `vrui::bindingIconPaths` icons of the bindings it selects, in a row placed by
its transform in the plane facing the HMD. It is fed from the frame's bindings, the first being the
primary and the second the secondary, and a binding of any hand shows the hand inside the zone. The
selection and the row are `WandActivationSphere::selectIconBindings` and `layoutIconRow`. The sphere is
a mesh restyled at runtime by a [`SphereStyle`](SphereStyle.h); a style change reloads a freshly styled
clone.

Because the sphere's texture is set by code, its mesh names no mod, and every mod ships the same files
from `mod-template`, under its own folder:

- `Meshes\<ModName>\f4cf\activation-sphere.nif`, the one mesh every preset draws on
- `Textures\<ModName>\f4cf\activation-sphere.dds` and `debug-sphere.dds`
- `Textures\<ModName>\f4cf\activation-icon-hand.dds` (the default icon), `activation-icon-ring.dds` and
  `activation-icon-circle.dds`
- `Textures\<ModName>\f4cf\bindings\`, the binding icons, which the binding icon draws
