#pragma once

#include <cstddef>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

// The rules of a perk's ranks, each a record of its own that the player has or not: what Perks.h reads and changes by.
namespace f4cf::game
{
    /**
     * The ranks to take and to give, each by its place, 0 for the first, in the order to do it in.
     */
    struct PerkRankChange
    {
        std::vector<std::size_t> remove;
        std::vector<std::size_t> add;

        bool operator==(const PerkRankChange&) const = default;
    };

    int perkRankOf(const std::vector<bool>& held);
    PerkRankChange perkRankChange(const std::vector<bool>& held, int rank);
}
