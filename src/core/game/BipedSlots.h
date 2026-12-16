#pragma once

#include <cstdint>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

// The biped slots an armor is worn in, by the Creation Kit's numbers, 30 to 61, which modders know them by. The game has
// them as a mask, whose bit 0 is slot 30 (TESObjectARMO::GetSlotMask), and as places in BipedAnim::object, 0 the first.
//   30 hair top (hats, helmets)   31 hair long   32 face    33 body    34, 35 left, right hand
//   36 torso   37, 38 left, right arm   39, 40 left, right leg: under the armor
//   41 torso   42, 43 left, right arm   44, 45 left, right leg: the armor
//   46 headband   47 eyes   48 beard   49 mouth   50 neck   51 ring   52 scalp   53 decapitation
//   54 to 58 unnamed, mods use them   59 shield   60 Pip-Boy   61 FX
namespace f4cf::game
{
    constexpr int FIRST_BIPED_SLOT = 30;
    constexpr int LAST_BIPED_SLOT = 61;

    /**
     * A slot's bit in an armor's slot mask; 0 for a number that is no slot.
     */
    constexpr std::uint32_t bipedSlotBit(const int slot)
    {
        return slot >= FIRST_BIPED_SLOT && slot <= LAST_BIPED_SLOT ? 1u << (slot - FIRST_BIPED_SLOT) : 0u;
    }

    /**
     * The slots of an armor's slot mask, lowest first.
     */
    constexpr std::vector<int> bipedSlotsOf(const std::uint32_t mask)
    {
        std::vector<int> slots;
        for (int slot = FIRST_BIPED_SLOT; slot <= LAST_BIPED_SLOT; ++slot) {
            if ((mask & bipedSlotBit(slot)) != 0) {
                slots.push_back(slot);
            }
        }
        return slots;
    }
}
