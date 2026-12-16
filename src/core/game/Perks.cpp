#include "Perks.h"

#include <algorithm>

#include "PerkRanks.h"

namespace
{
    /**
     * Whether the player has each of a perk's ranks.
     */
    std::vector<bool> heldRanks(RE::PlayerCharacter& player, const std::vector<RE::BGSPerk*>& ranks)
    {
        std::vector<bool> held;
        for (const auto rank : ranks) {
            held.push_back(player.GetPerkRank(rank) > 0);
        }
        return held;
    }
}

namespace f4cf::game
{
    /**
     * The records of a perk's ranks, the first to the last. The chain is followed until it comes back on itself, as that of
     * some of the game's own perks does. Safe on a worker.
     */
    std::vector<RE::BGSPerk*> getPerkRanks(RE::BGSPerk& firstRank)
    {
        std::vector<RE::BGSPerk*> ranks;
        for (auto rank = &firstRank; rank && !std::ranges::contains(ranks, rank); rank = rank->nextPerk) {
            ranks.push_back(rank);
        }
        return ranks;
    }

    /**
     * The player's rank of a perk, 1 for the first, 0 for none. Game thread only.
     */
    int getPerkRank(RE::PlayerCharacter& player, RE::BGSPerk& firstRank)
    {
        return perkRankOf(heldRanks(player, getPerkRanks(firstRank)));
    }

    /**
     * Gives the player a rank of a perk, 0 to take the perk away, at no perk points and whatever the perk requires. The ranks
     * below it are given too. The game does a removal on a later frame, so getPerkRank() has the old rank until then. Game
     * thread only.
     */
    void setPerkRank(RE::PlayerCharacter& player, RE::BGSPerk& firstRank, const int rank)
    {
        const auto ranks = getPerkRanks(firstRank);
        const auto change = perkRankChange(heldRanks(player, ranks), rank);
        for (const auto place : change.remove) {
            player.RemovePerk(ranks[place]);
        }
        for (const auto place : change.add) {
            player.AddPerk(ranks[place], 0);
        }
    }
}
