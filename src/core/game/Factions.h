#pragma once

#include <cstdint>

// How a faction treats the player, and an actor's place in factions. Game thread only.
namespace f4cf::game
{
    // Fallout4.esm's PlayerFaction: the player is in it, and a faction's reaction toward it is how the faction treats the player
    inline constexpr std::uint32_t PLAYER_FACTION_FORM_ID = 0x0001C21C;

    // Fallout4.esm's RaiderFaction, hostile to the player and the player's allies
    inline constexpr std::uint32_t RAIDER_FACTION_FORM_ID = 0x0001CBED;

    RE::FIGHT_REACTION getReactionToPlayer(RE::TESFaction& faction);
    bool setReactionToPlayer(RE::TESFaction& faction, RE::FIGHT_REACTION reaction);

    bool joinOnlyFaction(RE::Actor& actor, RE::TESFaction& faction);
}
