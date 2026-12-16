#include "PerkRanks.h"

#include <algorithm>

namespace f4cf::game
{
    /**
     * The rank of a perk, 1 for the first, by whether each of its ranks is held: the last one held, 0 for none.
     */
    int perkRankOf(const std::vector<bool>& held)
    {
        for (std::size_t rank = held.size(); rank > 0; --rank) {
            if (held[rank - 1]) {
                return static_cast<int>(rank);
            }
        }
        return 0;
    }

    /**
     * What brings a perk to a rank, from 0 to its ranks: those above it removed, the highest first, so the chain stays whole,
     * and those up to it added, one skipped in between too.
     */
    PerkRankChange perkRankChange(const std::vector<bool>& held, const int rank)
    {
        PerkRankChange change;
        const auto target = static_cast<std::size_t>(std::clamp(rank, 0, static_cast<int>(held.size())));
        for (std::size_t place = held.size(); place > target; --place) {
            if (held[place - 1]) {
                change.remove.push_back(place - 1);
            }
        }
        for (std::size_t place = 0; place < target; ++place) {
            if (!held[place]) {
                change.add.push_back(place);
            }
        }
        return change;
    }
}
