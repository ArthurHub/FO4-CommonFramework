#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "Inventory.h"
#include "PowerArmorSlots.h"

// Power armor: its pieces and frames, what an actor wears of it, its condition and charge, and placing one. Whether an actor
// is in power armor is the engine's own RE::PowerArmor::ActorInPowerArmor(actor): true as soon as the game swaps the actor
// into the frame, false as soon as it swaps it out. Game thread only, but for what a record is.
namespace f4cf::game
{
    // Fallout4.esm's furniture that placePowerArmor() places, a frame whose record comes with part of a worn T-45 set
    inline constexpr std::uint32_t POWER_ARMOR_FRAME_FORM_ID = 0x0019DED9;

    // Fallout4.esm's Fusion Core, ammo whose stacks' health is their charge
    inline constexpr std::uint32_t FUSION_CORE_FORM_ID = 0x00075FE4;

    /**
     * The charge of the power armor an actor wears, as the game counts it down: 100 a full core, unless a mod changes the
     * game setting (fNewBatteryCapacity). Both are -1 where the frame was entered with no core.
     */
    struct PowerArmorCharge
    {
        float current = 0.0f;
        float capacity = 0.0f;
    };

    bool isPowerArmorPiece(const RE::TESForm& item);
    bool isPowerArmorFrame(const RE::TESForm& furniture);
    std::optional<PowerArmorSlot> getPowerArmorSlot(const RE::TESForm& item);

    RE::NiPointer<RE::TESObjectREFR> getWornPowerArmorFrame(const RE::Actor& actor);
    std::array<std::optional<InventoryStack>, POWER_ARMOR_SLOTS> getWornPowerArmor(RE::Actor& actor);

    const RE::ActorValueInfo& getPowerArmorConditionValue(PowerArmorSlot slot);
    int repairPowerArmor(RE::Actor& actor);

    PowerArmorCharge getPowerArmorCharge(const RE::Actor& actor);
    void refillPowerArmorCharge(RE::Actor& actor);

    std::vector<RE::NiPointer<RE::TESObjectREFR>> findPowerArmorFrames(RE::TESObjectCELL& cell);
    RE::ObjectRefHandle placePowerArmor(const RE::NiPoint3& position, float heading, const std::vector<RE::TESBoundObject*>& contents);
}
