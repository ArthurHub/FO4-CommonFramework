#include <catch2/catch_test_macros.hpp>

#include "core/game/BipedSlots.h"

using namespace f4cf::game;

TEST_CASE("BipedSlots: slot 30 is the mask's first bit and 61 its last")
{
    CHECK(bipedSlotBit(30) == 0x1);
    CHECK(bipedSlotBit(33) == 0x8);
    CHECK(bipedSlotBit(61) == 0x80000000);
}

TEST_CASE("BipedSlots: a number that is no slot has no bit")
{
    CHECK(bipedSlotBit(29) == 0);
    CHECK(bipedSlotBit(62) == 0);
    CHECK(bipedSlotBit(0) == 0);
    CHECK(bipedSlotBit(-1) == 0);
}

TEST_CASE("BipedSlots: a mask's slots are listed lowest first")
{
    CHECK(bipedSlotsOf(0).empty());
    CHECK(bipedSlotsOf(0x80000001) == std::vector{ 30, 61 });
    CHECK(bipedSlotsOf(bipedSlotBit(46) | bipedSlotBit(31) | bipedSlotBit(30)) == std::vector{ 30, 31, 46 });
    CHECK(bipedSlotsOf(0xFFFFFFFF).size() == 32);
}
