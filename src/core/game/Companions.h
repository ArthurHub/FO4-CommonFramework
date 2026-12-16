#pragma once

#include <cstdint>
#include <vector>

// Who follows the player. Game thread only.
namespace f4cf::game
{
    // Fallout4.esm's Followers quest, which keeps the companions with the player and has their script (FollowersScript)
    inline constexpr std::uint32_t FOLLOWERS_QUEST_FORM_ID = 0x000289E4;

    /**
     * Who is with the player. Dogmeat has a place of his own, beside a companion or alone.
     */
    struct Companions
    {
        // the companion, null for none
        RE::NiPointer<RE::Actor> companion;
        RE::NiPointer<RE::Actor> dogmeat;
        // the teammates near the player, read only where the game's quest has neither: the followers of a mod that does not
        // use it, the first of them also the companion
        std::vector<RE::NiPointer<RE::Actor>> teammates;
    };

    Companions getCompanions();
}
