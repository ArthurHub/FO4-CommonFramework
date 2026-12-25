#include "Hostility.h"

#include "Factions.h"
#include "GameUtils.h"
#include "PlayerNodes.h"

namespace
{
    // Aggression's Aggressive: attacks the enemies it sees, the least an enemy has
    constexpr float AGGRESSIVE = 1.0f;
    // attacks nobody of its own accord
    constexpr float UNAGGRESSIVE = 0.0f;

    /**
     * Puts an actor in a faction of Fallout4.esm alone; false where it can not be (joinOnlyFaction).
     */
    bool joinOnly(RE::Actor& actor, const std::uint32_t factionId)
    {
        const auto faction = RE::TESForm::GetFormByID<RE::TESFaction>(factionId);
        return faction && game::joinOnlyFaction(actor, *faction);
    }
}

namespace f4cf::game
{
    /**
     * Whether it is over: the attack started, or the actor is gone, deleted or disabled. False while the actor has no AI
     * process yet or no player is loaded. It never gives up, and an actor may get none, so the caller stops after a time of
     * its own, some seconds.
     */
    bool DelayedAttack::poll()
    {
        const auto reference = _attacker ? _attacker.get() : RE::NiPointer<RE::TESObjectREFR>();
        const auto actor = reference ? reference->As<RE::Actor>() : nullptr;
        if (!actor || actor->IsDeleted() || actor->IsDisabled()) {
            return true;
        }
        const auto player = getLoadedPlayer();
        if (!player || !actor->currentProcess || !actor->currentProcess->high) {
            return false;
        }
        startCombat(actor, player);
        logger::debug("Actor {:08X} attacks the player", actor->formID);
        return true;
    }

    /**
     * Whether an actor is the player's enemy now, as the engine reads it: its anger at the player's attacks, its relationship
     * with the player and its factions' reactions. False for a dead one and for the player.
     */
    bool isHostileToPlayer(RE::Actor& actor)
    {
        const auto player = getLoadedPlayer();
        return player && &actor != player && !isDead(actor) && actor.GetHostileToActor(player);
    }

    /**
     * Makes an actor the player's enemy, one that attacks: it leaves its factions for RaiderFaction, so it is hostile to the
     * player and the player's allies and not to others made so, and one that would flee is made aggressive. The attack starts
     * by the DelayedAttack, polled each frame. None, with nothing changed, for a Unique NPC (joinOnlyFaction()).
     */
    std::optional<DelayedAttack> makePlayerEnemy(RE::Actor& actor)
    {
        if (!joinOnly(actor, RAIDER_FACTION_FORM_ID)) {
            return std::nullopt;
        }
        const auto aggression = RE::ActorValue::GetSingleton()->aggression;
        if (aggression && actor.GetActorValue(*aggression) < AGGRESSIVE) {
            actor.SetBaseActorValue(*aggression, AGGRESSIVE);
        }
        return DelayedAttack(actor.GetHandle());
    }

    /**
     * Makes an actor the player's ally: it leaves its factions for the player's own, so it is hostile to who is hostile to the
     * player. It does not follow the player. False, with nothing changed, for a Unique NPC (joinOnlyFaction()).
     */
    bool makePlayerAlly(RE::Actor& actor)
    {
        return joinOnly(actor, PLAYER_FACTION_FORM_ID);
    }

    /**
     * Undoes what the player's assault on an actor did, as of a companion: its crime faction no longer holds the player an
     * enemy, its combat and alarm end and its anger goes; a stop of the combat alone has it attack again. Done over some
     * frames: ask isHostileToPlayer() until it is false, with a time limit, as an actor hostile by its relationship or its
     * other factions stays so.
     */
    void makePeaceWithPlayer(RE::Actor& actor)
    {
        const auto lists = RE::ProcessLists::GetSingleton();
        // as Papyrus Faction.SetPlayerEnemy(false), the cached reactions dropped so the actor reads its faction again
        if (const auto crimeFaction = actor.GetCrimeTrackingFaction(); crimeFaction && crimeFaction->GetPCAnEnemy()) {
            crimeFaction->SetPCAnEnemy(false, true);
            if (lists) {
                lists->ClearCachedFactionFightReactions();
            }
        }
        // in the order of Papyrus Actor.StopCombatAlarm
        if (lists) {
            lists->StopCombatAndAlarmOnActor(&actor, false);
        }
        actor.StopCombat();
        actor.SetAngryAtPlayer(false);
    }

    /**
     * Whether an actor attacks nobody of its own accord: Unaggressive, and in no combat.
     */
    bool isPacified(RE::Actor& actor)
    {
        const auto aggression = RE::ActorValue::GetSingleton()->aggression;
        return aggression && actor.GetActorValue(*aggression) < AGGRESSIVE && !actor.IsInActiveCombat();
    }

    /**
     * Has an actor attack nobody until it is attacked, whoever its enemies are: at peace with the player, its combat ended,
     * and Unaggressive. The game saves the Aggression.
     */
    void pacify(RE::Actor& actor)
    {
        const auto aggression = RE::ActorValue::GetSingleton()->aggression;
        if (aggression && actor.GetActorValue(*aggression) >= AGGRESSIVE) {
            actor.SetBaseActorValue(*aggression, UNAGGRESSIVE);
        }
        makePeaceWithPlayer(actor);
    }
}
