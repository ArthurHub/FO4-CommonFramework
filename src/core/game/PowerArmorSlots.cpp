#include "PowerArmorSlots.h"

#include <array>

#include "core/common/AsciiText.h"

namespace
{
    using f4cf::game::POWER_ARMOR_SLOTS;
    using f4cf::game::PowerArmorSlot;

    constexpr std::string_view KEYWORD_PREFIX = "dn_PowerArmor_";

    // the slots' tokens in their keywords, in the slots' order
    constexpr std::array<std::string_view, POWER_ARMOR_SLOTS> SLOT_TOKENS{ "Helmet", "Torso", "LeftArm", "RightArm", "LeftLeg", "RightLeg" };
}

namespace f4cf::game
{
    /**
     * What a power armor naming keyword names, by the keyword's editor ID: a slot (dn_PowerArmor_LeftArm is LeftArm) or a
     * family (dn_PowerArmor_T45 is T45). Empty for a keyword of another kind.
     */
    std::string_view powerArmorKeywordToken(const std::string_view keyword)
    {
        if (!common::equalIgnoringCase(keyword.substr(0, KEYWORD_PREFIX.size()), KEYWORD_PREFIX)) {
            return {};
        }
        return keyword.substr(KEYWORD_PREFIX.size());
    }

    /**
     * The slot a keyword names, by its editor ID; none for a family's keyword or one of another kind.
     */
    std::optional<PowerArmorSlot> powerArmorSlotOfKeyword(const std::string_view keyword)
    {
        const auto token = powerArmorKeywordToken(keyword);
        for (std::size_t slot = 0; slot < POWER_ARMOR_SLOTS; ++slot) {
            if (common::equalIgnoringCase(token, SLOT_TOKENS[slot])) {
                return static_cast<PowerArmorSlot>(slot);
            }
        }
        return std::nullopt;
    }

    /**
     * A slot's ID, as its keyword has it (`Helmet`, `LeftArm`): for a file or a log, not a text for the player.
     */
    std::string_view powerArmorSlotId(const PowerArmorSlot slot)
    {
        return SLOT_TOKENS[static_cast<std::size_t>(slot)];
    }
}
