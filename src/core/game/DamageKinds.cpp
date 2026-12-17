#include "DamageKinds.h"

#include <array>
#include <cstddef>
#include <utility>

namespace f4cf::game
{
    namespace
    {
        // by DamageKind's order
        constexpr std::array<std::string_view, 7> KIND_IDS{ "physical", "energy", "fire", "cryo", "electrical", "radiation", "poison" };

        constexpr std::array<std::pair<std::string_view, DamageKind>, 4> WEAPON_KEYWORDS{ {
            { "WeaponTypeCryolater", DamageKind::Cryo }, // the game's own spelling
            { "WeaponTypeFlamer", DamageKind::Fire },
            { "WeaponTypeShishkebab", DamageKind::Fire },
            { "AnimsLightningGun", DamageKind::Electrical }, // Automatron's Tesla Rifle, which has no type keyword of its own
        } };
    }

    /**
     * A kind's ID, `electrical`: for a file, a log or a text's key, not a text for the player.
     */
    std::string_view damageKindId(const DamageKind kind)
    {
        return KIND_IDS[static_cast<std::size_t>(kind)];
    }

    /**
     * The kind an ID is of, as damageKindId writes it; nothing for any other text.
     */
    std::optional<DamageKind> damageKindFromId(const std::string_view id)
    {
        for (std::size_t i = 0; i < KIND_IDS.size(); ++i) {
            if (id == KIND_IDS[i]) {
                return static_cast<DamageKind>(i);
            }
        }
        return std::nullopt;
    }

    /**
     * The kind of damage of a weapon the game's data has as energy though it is of another, by the editor ID of a keyword of
     * the weapon: the Cryolator's cold, the Flamer's and the Shishkebab's fire, the Tesla Rifle's lightning. Nothing for any
     * other keyword.
     */
    std::optional<DamageKind> weaponKeywordDamageKind(const std::string_view keyword)
    {
        for (const auto& [id, kind] : WEAPON_KEYWORDS) {
            if (keyword == id) {
                return kind;
            }
        }
        return std::nullopt;
    }
}
