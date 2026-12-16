#include "PowerArmor.h"

#include "Equipping.h"

namespace
{
    using game::POWER_ARMOR_SLOTS;
    using game::PowerArmorSlot;

    // a worn piece's condition actor value at full condition, a percent of its health
    constexpr float FULL_CONDITION = 100.0f;

    // a bool for each slot, in PowerArmorSlot's order
    using SlotFlags = std::array<bool, POWER_ARMOR_SLOTS>;

    /**
     * The slots an actor wears a piece in.
     */
    SlotFlags wornSlots(RE::Actor& actor)
    {
        const auto pieces = game::getWornPowerArmor(actor);
        SlotFlags worn{};
        for (std::size_t slot = 0; slot < worn.size(); ++slot) {
            worn[slot] = pieces[slot].has_value();
        }
        return worn;
    }

    /**
     * Sets the worn pieces' own health full, their stacks' ExtraHealth, under the inventory's write lock: the game lowers it
     * as a piece is hit and keeps it when the actor steps out, whatever the condition actor value says. The pieces that had
     * lost health, by slot, null for the others.
     */
    std::array<RE::TESBoundObject*, POWER_ARMOR_SLOTS> repairWornItems(RE::Actor& actor)
    {
        std::array<RE::TESBoundObject*, POWER_ARMOR_SLOTS> repaired{};
        if (!actor.inventoryList) {
            return repaired;
        }
        const RE::BSAutoWriteLock lock{ actor.inventoryList->rwLock };
        for (auto& item : actor.inventoryList->data) {
            const auto slot = item.object ? game::getPowerArmorSlot(*item.object) : std::nullopt;
            for (auto stack = item.stackData.get(); slot && stack; stack = stack->nextStack.get()) {
                const auto health = stack->IsEquipped() && stack->extra ? stack->extra->GetByType<RE::ExtraHealth>() : nullptr;
                if (health && health->health < 1.0f) {
                    health->health = 1.0f;
                    repaired[static_cast<std::size_t>(*slot)] = item.object;
                }
            }
        }
        return repaired;
    }

    /**
     * A broken piece the game took off: in the actor's inventory, not equipped, its health 0.
     */
    struct BrokenPiece
    {
        RE::TESBoundObject* object = nullptr;
        std::uint32_t stack = 0;
        std::size_t slot = 0;
    };

    /**
     * Sets the health of the broken pieces of the empty slots full, one a slot, under the inventory's write lock, so they can
     * be equipped again: the game unequips a piece whose health reaches 0, and leaves it in the inventory.
     */
    std::vector<BrokenPiece> mendBrokenPieces(RE::Actor& actor, const SlotFlags& worn)
    {
        std::vector<BrokenPiece> mended;
        if (!actor.inventoryList) {
            return mended;
        }
        auto filled = worn;
        const RE::BSAutoWriteLock lock{ actor.inventoryList->rwLock };
        for (auto& item : actor.inventoryList->data) {
            const auto slot = item.object ? game::getPowerArmorSlot(*item.object) : std::nullopt;
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); slot && stack; stack = stack->nextStack.get(), ++index) {
                const auto place = static_cast<std::size_t>(*slot);
                const auto health = stack->extra ? stack->extra->GetByType<RE::ExtraHealth>() : nullptr;
                if (filled[place] || stack->IsEquipped() || !health || health->health > 0.0f) {
                    continue;
                }
                health->health = 1.0f;
                filled[place] = true;
                mended.push_back({ .object = item.object, .stack = index, .slot = place });
            }
        }
        return mended;
    }

    /**
     * Equips the mended pieces again, with the arguments reequipItem() equips with.
     */
    void equipMended(RE::Actor& actor, const std::vector<BrokenPiece>& mended)
    {
        const auto manager = RE::ActorEquipManager::GetSingleton();
        for (const auto& piece : mended) {
            const RE::BGSObjectInstance instance(piece.object, nullptr);
            if (!manager || !manager->EquipObject(&actor, instance, piece.stack, 1, nullptr, true, false, true, false, false)) {
                logger::warn("The mended power armor piece {:08X} is not equipped again", piece.object->GetFormID());
            }
        }
    }

    /**
     * Brings a piece's condition actor value back to full: its base moved so its permanent value is full, as a hit lowers
     * that and not only the current value, then any damage restored. Whether it was not full.
     */
    bool restoreCondition(RE::Actor& actor, const RE::ActorValueInfo& condition)
    {
        const float lost = FULL_CONDITION - actor.GetPermanentActorValue(condition);
        const float damage = actor.GetPermanentActorValue(condition) - actor.GetActorValue(condition);
        if (lost > 0.0f) {
            actor.SetBaseActorValue(condition, actor.GetBaseActorValue(condition) + lost);
        }
        if (const float left = actor.GetPermanentActorValue(condition) - actor.GetActorValue(condition); left > 0.0f) {
            actor.RestoreActorValue(condition, left);
        }
        return lost > 0.0f || damage > 0.0f;
    }
}

namespace f4cf::game
{
    /**
     * Whether an item's record is power armor, by its ArmorTypePower keyword. The armor record of the frame itself, which an
     * actor in power armor wears too, has it and fills no slot (getPowerArmorSlot()). Safe on a worker.
     */
    bool isPowerArmorPiece(const RE::TESForm& item)
    {
        const auto keywords = item.As<RE::BGSKeywordForm>();
        return keywords && keywords->HasKeywordString("ArmorTypePower");
    }

    /**
     * Whether a record is the furniture a power armor frame stands in the world as, by its FurnitureTypePowerArmor keyword.
     * Of a reference, ask for its base object (GetObjectReference). Safe on a worker.
     */
    bool isPowerArmorFrame(const RE::TESForm& furniture)
    {
        const auto record = furniture.As<RE::TESFurniture>();
        return record && record->HasKeywordString("FurnitureTypePowerArmor");
    }

    /**
     * The slot a power armor piece goes in, by its slot keyword (PowerArmorSlots.h); none for any other item, or a mod's
     * piece that lacks the keyword. Safe on a worker.
     */
    std::optional<PowerArmorSlot> getPowerArmorSlot(const RE::TESForm& item)
    {
        std::optional<PowerArmorSlot> slot;
        if (const auto keywords = item.As<RE::BGSKeywordForm>()) {
            keywords->ForEachKeyword([&](const RE::BGSKeyword* keyword) {
                slot = powerArmorSlotOfKeyword(keyword->formEditorID.c_str());
                return slot ? RE::BSContainer::ForEachResult::kStop : RE::BSContainer::ForEachResult::kContinue;
            });
        }
        return slot;
    }

    /**
     * The frame an actor is in, null for an actor in none. The actor's ExtraPowerArmor has it: the frame's reference is
     * disabled while it is worn, and the player's lastUsedPowerArmor stays empty, so neither tells it. The extra data alone
     * does not mean worn, as the game adds it when the walk-in starts.
     */
    RE::NiPointer<RE::TESObjectREFR> getWornPowerArmorFrame(const RE::Actor& actor)
    {
        if (!actor.extraList || !RE::PowerArmor::ActorInPowerArmor(actor)) {
            return nullptr;
        }
        const auto extra = actor.extraList->GetByType<RE::ExtraPowerArmor>();
        return extra ? extra->frame.get() : nullptr;
    }

    /**
     * The power armor pieces an actor wears, by PowerArmorSlot, none for an empty slot: while an actor is in power armor, the
     * frame's pieces are in the actor's inventory, equipped. A stack's getHealth() is the piece's own health, which stays
     * with it; a piece that breaks is taken off and stays in the inventory.
     */
    std::array<std::optional<InventoryStack>, POWER_ARMOR_SLOTS> getWornPowerArmor(RE::Actor& actor)
    {
        std::array<std::optional<InventoryStack>, POWER_ARMOR_SLOTS> worn;
        for (const auto& stack : getInventoryStacks(actor)) {
            if (const auto slot = stack.isEquipped() ? getPowerArmorSlot(*stack.object) : std::nullopt) {
                worn[static_cast<std::size_t>(*slot)] = stack;
            }
        }
        return worn;
    }

    /**
     * The actor value of a slot's condition, the worn piece's health as a percent. It means something only while the actor
     * wears a piece in the slot, and a hit lowers its permanent value, not only the current one:
     * `actor.GetActorValue(getPowerArmorConditionValue(slot))`.
     */
    const RE::ActorValueInfo& getPowerArmorConditionValue(const PowerArmorSlot slot)
    {
        const auto values = RE::ActorValue::GetSingleton();
        switch (slot) {
        case PowerArmorSlot::Helmet:
            return *values->powerArmorHeadCondition;
        case PowerArmorSlot::Torso:
            return *values->powerArmorTorsoCondition;
        case PowerArmorSlot::LeftArm:
            return *values->powerArmorLeftArmCondition;
        case PowerArmorSlot::RightArm:
            return *values->powerArmorRightArmCondition;
        case PowerArmorSlot::LeftLeg:
            return *values->powerArmorLeftLegCondition;
        default:
            return *values->powerArmorRightLegCondition;
        }
    }

    /**
     * Repairs the power armor an actor wears, as a power armor station does, and gives back how many pieces it repaired; 0 in
     * none. It sets both what the game keeps of a piece's condition, its own health and the actor value, and equips a piece
     * that broke and was taken off again, done on a later frame. A slot with no piece stays empty.
     */
    int repairPowerArmor(RE::Actor& actor)
    {
        if (!RE::PowerArmor::ActorInPowerArmor(actor)) {
            return 0;
        }
        auto worn = wornSlots(actor);
        SlotFlags itemRepaired{};
        const auto repairedItems = repairWornItems(actor);
        for (std::size_t slot = 0; slot < repairedItems.size(); ++slot) {
            if (repairedItems[slot]) {
                // the Pip-Boy shows a worn piece's health as it was until the piece is equipped again
                reequipItem(actor, *repairedItems[slot]);
                itemRepaired[slot] = true;
            }
        }
        const auto mended = mendBrokenPieces(actor, worn);
        equipMended(actor, mended);
        for (const auto& piece : mended) {
            worn[piece.slot] = true;
            itemRepaired[piece.slot] = true;
        }
        int repaired = 0;
        for (std::size_t slot = 0; slot < POWER_ARMOR_SLOTS; ++slot) {
            if (worn[slot] && (restoreCondition(actor, getPowerArmorConditionValue(static_cast<PowerArmorSlot>(slot))) || itemRepaired[slot])) {
                ++repaired;
            }
        }
        return repaired;
    }

    /**
     * The charge of the power armor an actor wears, its PowerArmorBattery actor value. While it is worn this is the charge,
     * and the core's own health stays as it was: the game writes it as the actor steps out. Out of power armor it means
     * nothing: a frame's charge is then the getHealth() of the fusion core in its inventory.
     */
    PowerArmorCharge getPowerArmorCharge(const RE::Actor& actor)
    {
        const auto& battery = *RE::ActorValue::GetSingleton()->powerArmorBattery;
        return { .current = actor.GetActorValue(battery), .capacity = actor.GetPermanentActorValue(battery) };
    }

    /**
     * Fills the charge of the power armor an actor wears up to its capacity; nothing for an actor in none, or a frame with no
     * core. Quick enough for each frame.
     */
    void refillPowerArmorCharge(RE::Actor& actor)
    {
        if (!RE::PowerArmor::ActorInPowerArmor(actor)) {
            return;
        }
        const auto charge = getPowerArmorCharge(actor);
        if (const float missing = charge.capacity - charge.current; missing > 0.0f) {
            actor.RestoreActorValue(*RE::ActorValue::GetSingleton()->powerArmorBattery, missing);
        }
    }

    /**
     * The power armor frames standing in a cell, read under the cell's lock: not one that is worn, as the game disables it.
     * An exterior is many cells, so a frame near an actor can be in a neighbor of the actor's cell.
     */
    std::vector<RE::NiPointer<RE::TESObjectREFR>> findPowerArmorFrames(RE::TESObjectCELL& cell)
    {
        std::vector<RE::NiPointer<RE::TESObjectREFR>> frames;
        cell.CellRefLockEnter();
        for (const auto& reference : cell.references) {
            const auto base = reference ? reference->GetObjectReference() : nullptr;
            if (base && !reference->IsDisabled() && !reference->IsDeleted() && isPowerArmorFrame(*base)) {
                frames.push_back(reference);
            }
        }
        cell.CellRefLockLeave();
        return frames;
    }

    /**
     * Places a power armor frame in the player's cell with one of each item of `contents` in it, the pieces and a core
     * (FUSION_CORE_FORM_ID), and no other; it faces `heading`, in radians, and is entered from behind. Persistent, as a frame
     * the player leaves is. It is disabled, so its 3D loads from what it holds: show it with a DelayedEnable (Placing.h).
     * An empty handle where there is no player in a cell or the game does not place it.
     */
    RE::ObjectRefHandle placePowerArmor(const RE::NiPoint3& position, const float heading, const std::vector<RE::TESBoundObject*>& contents)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto furniture = RE::TESForm::GetFormByID<RE::TESFurniture>(POWER_ARMOR_FRAME_FORM_ID);
        if (!player || !player->GetParentCell() || !furniture) {
            return {};
        }
        auto at = position;
        RE::NiPoint3 angle(0.0f, 0.0f, heading);
        // as the console's placeatme places it
        const auto handle = RE::ScriptUtil::PlaceAtMeFunctionBase(player, furniture, 1, at, angle, 1.0f, true, false);
        const auto frame = handle.get();
        if (!frame) {
            return {};
        }
        frame->Disable();
        // the game fills a new frame with the set its record comes with
        emptyInventory(*frame);
        for (const auto item : contents) {
            addToInventory(*frame, *item, 1);
        }
        return handle;
    }
}
