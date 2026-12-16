#pragma once

#include "Inventory.h"

// Attaching and removing object mods (OMOD) on an item in an inventory, as the workbench does. isLiveMod() and
// InventoryStack::getMods(), which read them, are in Inventory.h.
namespace f4cf::game
{
    /**
     * Which copy a change takes of an equipped stack of more than one, as it changes one and splits it off: the one held or
     * worn, or a spare. The engine gives a spare it splits off the stack's equipped flags and clears them on neither, so
     * after Spare both stacks read as isEquipped(), where the actor has one equipped. A stack not equipped has only spares.
     */
    enum class StackCopy
    {
        Equipped,
        Spare,
    };

    bool attachMod(RE::TESObjectREFR& reference, const InventoryStack& stack, RE::BGSMod::Attachment::Mod& mod, StackCopy copy = StackCopy::Equipped);
    bool removeMod(RE::TESObjectREFR& reference, const InventoryStack& stack, RE::BGSMod::Attachment::Mod& mod);
}
