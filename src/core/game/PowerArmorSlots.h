#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

// The six slots of power armor and the keywords that name them. The game's data has a piece's slot in no field: a piece has
// a keyword for its slot (dn_PowerArmor_LeftArm) and one for its family (dn_PowerArmor_T45), DLC and mod pieces too, as
// the game makes a piece's name of them.
namespace f4cf::game
{
    /**
     * A slot of power armor, in the order the game has the slots' condition actor values.
     */
    enum class PowerArmorSlot : std::uint8_t
    {
        Helmet,
        Torso,
        LeftArm,
        RightArm,
        LeftLeg,
        RightLeg,
    };

    inline constexpr std::size_t POWER_ARMOR_SLOTS = 6;

    std::string_view powerArmorKeywordToken(std::string_view keyword);
    std::optional<PowerArmorSlot> powerArmorSlotOfKeyword(std::string_view keyword);
    std::string_view powerArmorSlotId(PowerArmorSlot slot);
}
