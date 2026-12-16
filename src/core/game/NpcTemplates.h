#pragma once

#include <vector>

// What an NPC's record takes from its template: a leveled NPC's record says little itself, and the NPC it is comes from the
// template, often a leveled list from which the game picks one for the player's level. Safe on a worker.
namespace f4cf::game
{
    /**
     * What an NPC's record is once its templates are followed.
     */
    struct NpcTemplateFacts
    {
        // the chain reaches a leveled list, so which NPC it is is known only once one is placed
        bool leveled = false;
        // the race it will have, a leveled list's first NPC standing for the list; null for a record with none
        RE::TESRace* race = nullptr;
    };

    NpcTemplateFacts getNpcTemplateFacts(const RE::TESNPC& npc);
    std::vector<RE::TESFaction*> getNpcFactions(const RE::TESForm& record);
}
