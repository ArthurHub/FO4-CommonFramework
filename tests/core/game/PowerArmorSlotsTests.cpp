#include <catch2/catch_test_macros.hpp>

#include <string>

#include "core/game/PowerArmorSlots.h"

using namespace f4cf::game;

TEST_CASE("PowerArmorSlots: a slot keyword names its slot, any case; a family's keyword and another kind name none")
{
    CHECK(powerArmorSlotOfKeyword("dn_PowerArmor_Helmet") == PowerArmorSlot::Helmet);
    CHECK(powerArmorSlotOfKeyword("dn_PowerArmor_LeftArm") == PowerArmorSlot::LeftArm);
    CHECK(powerArmorSlotOfKeyword("DN_POWERARMOR_rightleg") == PowerArmorSlot::RightLeg);
    CHECK_FALSE(powerArmorSlotOfKeyword("dn_PowerArmor_T45"));
    CHECK_FALSE(powerArmorSlotOfKeyword("dn_PowerArmor_"));
    CHECK_FALSE(powerArmorSlotOfKeyword("ArmorTypePower"));
    CHECK_FALSE(powerArmorSlotOfKeyword(""));
}

TEST_CASE("PowerArmorSlots: a slot's ID and its keyword name each other")
{
    for (std::size_t i = 0; i < POWER_ARMOR_SLOTS; ++i) {
        const auto slot = static_cast<PowerArmorSlot>(i);
        CHECK(powerArmorSlotOfKeyword("dn_PowerArmor_" + std::string(powerArmorSlotId(slot))) == slot);
    }
}

TEST_CASE("PowerArmorSlots: a naming keyword's token is what it names, any other keyword has none")
{
    CHECK(powerArmorKeywordToken("dn_PowerArmor_T45") == "T45");
    CHECK(powerArmorKeywordToken("DN_powerarmor_LeftArm") == "LeftArm");
    CHECK(powerArmorKeywordToken("dn_PowerArmor_").empty());
    CHECK(powerArmorKeywordToken("dn_PowerArmor").empty());
    CHECK(powerArmorKeywordToken("ma_PA_T45").empty());
    CHECK(powerArmorKeywordToken("").empty());
}
