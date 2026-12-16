#pragma once

#include <vector>

// The player's perks by rank. Each rank of a perk is a record of its own, which names the next one, and the player has every
// rank up to theirs: the engine's GetPerkRank() of a record tells whether the player has that rank, not which rank they are at.
// A perk is told by the record of its first rank.
namespace f4cf::game
{
    std::vector<RE::BGSPerk*> getPerkRanks(RE::BGSPerk& firstRank);
    int getPerkRank(RE::PlayerCharacter& player, RE::BGSPerk& firstRank);
    void setPerkRank(RE::PlayerCharacter& player, RE::BGSPerk& firstRank, int rank);
}
