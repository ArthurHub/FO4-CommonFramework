#pragma once

#include <cstdint>
#include <optional>

// Moving the player anywhere in the game, and a reference to the player. Game thread only.
namespace f4cf::game
{
    /**
     * What keeps the player from being moved now, as getPlayerMoveBlock() finds it.
     */
    enum class PlayerMoveBlock : std::uint8_t
    {
        NoGame, // no game is loaded
        GameMenu, // a game menu is open, as the Pip-Boy: the game drops the move
        Furniture, // in a chair, at a terminal, in a vertibird: the game loads without end
    };

    std::optional<PlayerMoveBlock> getPlayerMoveBlock();

    bool isPlayerDestination(const RE::TESForm& form);
    bool movePlayerTo(RE::TESForm& place, const RE::NiPoint3& position, float heading);
    bool movePlayerTo(const RE::TESObjectREFR& reference);
    bool movePlayerToCell(RE::TESObjectCELL& cell);
    bool movePlayerToSquare(RE::TESWorldSpace& world, std::int32_t x, std::int32_t y);

    bool moveToPlayer(RE::TESObjectREFR& reference, const RE::NiPoint3& position, float heading);
}
