#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    /**
     * What kind of damage a damage type is, as getDamageKind() (DamageTypes.h) tells it. Radiation is both of the game's, by
     * exposure and by what is eaten.
     */
    enum class DamageKind : std::uint8_t
    {
        Physical,
        Energy,
        Fire,
        Cryo,
        Electrical,
        Radiation,
        Poison,
    };

    std::string_view damageKindId(DamageKind kind);
    std::optional<DamageKind> damageKindFromId(std::string_view id);
    std::optional<DamageKind> weaponKeywordDamageKind(std::string_view keyword);
}
