#include "Factions.h"

#include "NpcTemplates.h"

namespace f4cf::game
{
    /**
     * How a faction treats the player now: kEnemy wherever it holds the player an enemy or has expelled them, whatever its
     * reaction, else its reaction toward the player's faction. Papyrus Faction.GetFactionReaction reports kFriend as neutral,
     * this does not. An enemy mark whose time has passed is dropped, as the engine's own read does.
     */
    RE::FIGHT_REACTION getReactionToPlayer(RE::TESFaction& faction)
    {
        if (faction.GetPCAnEnemy() || faction.IsPlayerExpelled()) {
            return RE::FIGHT_REACTION::kEnemy;
        }
        return faction.GetFightReaction(RE::TESForm::GetFormByID<RE::TESFaction>(PLAYER_FACTION_FORM_ID));
    }

    /**
     * Sets how a faction treats the player, seen at once and kept by the save; whether it reads so after. A reaction is one
     * way, so it is set both ways; the marks of an enemy and of the expelled win over it, so both are set for kEnemy and
     * cleared for the others; and the reactions the loaded actors cached are dropped, or they go on as before.
     */
    bool setReactionToPlayer(RE::TESFaction& faction, const RE::FIGHT_REACTION reaction)
    {
        const auto playerFaction = RE::TESForm::GetFormByID<RE::TESFaction>(PLAYER_FACTION_FORM_ID);
        if (!playerFaction) {
            return false;
        }
        faction.SetFactionFightReaction(playerFaction, reaction);
        playerFaction->SetFactionFightReaction(&faction, reaction);
        const bool enemy = reaction == RE::FIGHT_REACTION::kEnemy;
        faction.SetPCAnEnemy(enemy, true);
        faction.SetFlag(RE::FACTION_DATA::kPlayerExpelled, enemy);
        if (const auto processLists = RE::ProcessLists::GetSingleton()) {
            processLists->ClearCachedFactionFightReactions();
        }
        return getReactionToPlayer(faction) == reaction;
    }

    /**
     * Takes an actor out of every faction its record gives it and puts it in one, at rank 0: the game settles a conflict of
     * factions for the friendliest relation, so one it kept could win over the one it joins. False, with nothing
     * changed, for a Unique NPC: the game writes its factions to its record, which every reference of it shares.
     */
    bool joinOnlyFaction(RE::Actor& actor, RE::TESFaction& faction)
    {
        const auto record = actor.GetObjectReference();
        const auto npc = record ? record->As<RE::TESNPC>() : nullptr;
        if (!npc || npc->IsUnique()) {
            return false;
        }
        for (const auto own : getNpcFactions(*npc)) {
            if (own != &faction) {
                actor.SetFactionRank(own, -1);
            }
        }
        actor.SetFactionRank(&faction, 0);
        return true;
    }
}
