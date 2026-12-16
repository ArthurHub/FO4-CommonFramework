#include "Settlements.h"

#include "Forms.h"
#include "GameUtils.h"
#include "PlayerNodes.h"
#include "core/common/CommonUtils.h"

namespace
{
    // Fallout4.esm's WorkshopItemKeyword, the keyword everything of a settlement is linked to its workshop by (the engine's
    // Workshop::GetWorkshopLinkedRefKeyword)
    constexpr std::uint32_t WORKSHOP_ITEM_KEYWORD = 0x00054BA6;

    // the vanilla quest whose script, WorkshopParentScript, keeps every workshop and its settlers
    constexpr std::uint32_t WORKSHOP_PARENT_QUEST = 0x0002058E;

    // the workshop's actor values: WorkshopParentScript's WorkshopMaxTriangles and WorkshopMaxDraws, which are the engine's
    // own, no records of Fallout4.esm, and its record WorkshopRatingHappiness
    constexpr std::uint32_t WORKSHOP_MAX_TRIANGLES = 0x00000349;
    constexpr std::uint32_t WORKSHOP_MAX_DRAWS = 0x0000034B;
    constexpr std::uint32_t WORKSHOP_HAPPINESS = 0x00129157;

    // a workshop actor's wounded flag, WorkshopParentScript's WorkshopActorWounded: an engine actor value, no record of
    // Fallout4.esm, which workshopObjectActorScript.HandleDeath sets and HandleRepair clears
    constexpr std::uint32_t WORKSHOP_ACTOR_WOUNDED = 0x0000033B;

    RE::ActorValueInfo* findActorValue(const std::uint32_t formId)
    {
        return RE::TESForm::GetFormByID<RE::ActorValueInfo>(formId);
    }

    float baseActorValue(const RE::TESObjectREFR& reference, const std::uint32_t formId)
    {
        const auto info = findActorValue(formId);
        return info ? reference.GetBaseActorValue(*info) : 0.0f;
    }

    /**
     * An unsigned setting of the game's as a float, as an actor value keeps it; 0 where the game has no such setting.
     */
    float uintSetting(const char* name)
    {
        const auto setting = game::findSetting(name);
        return setting && setting->GetType() == RE::Setting::SETTING_TYPE::kUInt ? static_cast<float>(setting->GetUInt()) : 0.0f;
    }

    void setBaseActorValue(RE::TESObjectREFR& reference, const std::uint32_t formId, const float value)
    {
        if (const auto info = findActorValue(formId)) {
            reference.SetBaseActorValue(*info, value);
        }
    }

    RE::BGSKeyword* workshopItemKeyword()
    {
        return RE::TESForm::GetFormByID<RE::BGSKeyword>(WORKSHOP_ITEM_KEYWORD);
    }

    /**
     * Queues a call to a function of WorkshopParentScript, the vanilla script of every settlement.
     */
    template <class... Args>
    bool callWorkshopParent(const char* function, Args... args)
    {
        return game::callPapyrusMethod(RE::TESForm::GetFormByID<RE::TESQuest>(WORKSHOP_PARENT_QUEST), function, args...);
    }

    /**
     * Repairs a workshop actor, a turret or a settler, as a turret's workshopObjectActorScript.HandleRepair does, through
     * the engine calls behind it: a dead or downed one resurrected as Papyrus Actor.Resurrect does (its inventory reset, its
     * 3D attached where it has it), as the engine's repair does nothing for a dead actor (Workshop::IsWorkshopItem, VR
     * 0x202730), its wounded flag cleared, then the repair.
     */
    void repairActor(RE::Actor& actor, RE::TaskQueueInterface& tasks)
    {
        // not isDead(): the script's IsDead counts an essential actor that is down too (VR Actor::IsDead, 0xDDA8B0)
        if (actor.IsDead(false)) {
            actor.Resurrect(true, actor.Get3D() != nullptr);
        }
        if (const auto wounded = findActorValue(WORKSHOP_ACTOR_WOUNDED)) {
            actor.SetActorValue(*wounded, 0.0f);
        }
        tasks.QueueWorkshopItemRepair(&actor);
    }
}

namespace f4cf::game
{
    /**
     * The workshop of the settlement the player is in, the player's own or not: the nearest in the loaded cells whose
     * buildable area the player stands in. Null outside a settlement, and with no game loaded. For another reference than
     * the player it is the engine's RE::Workshop::FindNearestValidWorkshop(reference).
     */
    RE::TESObjectREFR* getSettlementWorkshop()
    {
        const auto player = getLoadedPlayer();
        return player ? RE::Workshop::FindNearestValidWorkshop(*player) : nullptr;
    }

    /**
     * A settlement's name in UTF-8, "Sanctuary Hills": the location's its workshop is in, else the workshop's own record's.
     */
    std::string getSettlementName(const RE::TESObjectREFR& workshop)
    {
        if (const auto location = workshop.GetCurrentLocation()) {
            if (auto name = getFormName(*location); !name.empty()) {
                return name;
            }
        }
        return getFormName(*workshop.GetObjectReference());
    }

    /**
     * A settlement's happiness now, at most 100. Reading only: the workshop script moves it toward a target it works out
     * anew in each day's update, so a happiness set alone does not stay.
     */
    float getSettlementHappiness(const RE::TESObjectREFR& workshop)
    {
        const auto info = findActorValue(WORKSHOP_HAPPINESS);
        return info ? workshop.GetActorValue(*info) : 0.0f;
    }

    /**
     * A settlement's own build limit, 0 for what it has none of: the game's default is the limit then, the settings
     * uWorkshopBudgetTriangleCount:Workshop and uWorkshopBudgetDrawCount:Workshop.
     */
    BuildLimit getBuildLimit(const RE::TESObjectREFR& workshop)
    {
        return { .triangles = baseActorValue(workshop, WORKSHOP_MAX_TRIANGLES), .draws = baseActorValue(workshop, WORKSHOP_MAX_DRAWS) };
    }

    /**
     * The build limit a settlement has now: its own, and the game's default for what it has none of (0), the settings
     * uWorkshopBudgetTriangleCount:Workshop and uWorkshopBudgetDrawCount:Workshop (both named in the VR exe). The limit to
     * scale: twice an own limit of 0 is 0, still the default.
     */
    BuildLimit getBuildLimitInForce(const RE::TESObjectREFR& workshop)
    {
        auto limit = getBuildLimit(workshop);
        if (limit.triangles <= 0.0f) {
            limit.triangles = uintSetting("uWorkshopBudgetTriangleCount:Workshop");
        }
        if (limit.draws <= 0.0f) {
            limit.draws = uintSetting("uWorkshopBudgetDrawCount:Workshop");
        }
        return limit;
    }

    /**
     * Sets a settlement's build limit; 0 is the game's default. The game reads it as workshop mode starts
     * (Workshop::StartWorkshop, VR 0x219CC0), so one set in workshop mode holds from the next time.
     */
    void setBuildLimit(RE::TESObjectREFR& workshop, const BuildLimit& limit)
    {
        setBaseActorValue(workshop, WORKSHOP_MAX_TRIANGLES, limit.triangles);
        setBaseActorValue(workshop, WORKSHOP_MAX_DRAWS, limit.draws);
    }

    /**
     * The actor values of the load order that are settlement resources, as food, water, safety and power: those of the
     * resource type and not depreciated, as Papyrus GetWorkshopResourceObjects walks them with none given (VR 0x1414B2208).
     * How much of one an object gives is its base of it, what it gives now its value.
     */
    std::vector<RE::ActorValueInfo*> getSettlementResources()
    {
        std::vector<RE::ActorValueInfo*> values;
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return values;
        }
        for (const auto info : dataHandler->GetFormArray<RE::ActorValueInfo>()) {
            if (info && info->GetAVType() == RE::ActorValue::AVType::kResource && !info->GetFlags().any(RE::ActorValue::Flags::kDepreciated)) {
                values.push_back(info);
            }
        }
        return values;
    }

    /**
     * Everything that gives a settlement a resource, its settlers too, as population is one: the references linked to its
     * workshop by WorkshopItemKeyword, neither deleted nor disabled, with a base of a resource. Damaged is one with a
     * resource not at its base, as Papyrus GetWorkshopResourceObjects finds it, which reads the same links off the workshop
     * (ExtraLinkedRefChildren). Walls and furniture that give nothing are not in it.
     */
    std::vector<SettlementObject> getSettlementObjects(const RE::TESObjectREFR& workshop)
    {
        std::vector<SettlementObject> objects;
        const auto keyword = workshopItemKeyword();
        const auto children = workshop.extraList ? workshop.extraList->GetByType<RE::ExtraLinkedRefChildren>() : nullptr;
        if (!keyword || !children) {
            return objects;
        }
        const auto resources = getSettlementResources();
        for (const auto& child : children->Children()) {
            if (child.keyword != keyword) {
                continue;
            }
            auto reference = child.child.get();
            if (!reference || reference->IsDeleted() || reference->IsDisabled()) {
                continue;
            }
            bool gives = false;
            bool damaged = false;
            for (const auto info : resources) {
                const float base = reference->GetBaseActorValue(*info);
                if (common::fEqual(base, 0.0f)) {
                    continue;
                }
                gives = true;
                damaged = damaged || !common::fEqual(reference->GetActorValue(*info), base);
            }
            if (gives) {
                objects.push_back({ .reference = std::move(reference), .damaged = damaged });
            }
        }
        return objects;
    }

    /**
     * Repairs all that is damaged in a settlement: an object by the engine's repair, as Papyrus ObjectReference.Repair, a
     * turret as its own script does it, a dead one brought back with its inventory reset. Not a dead settler: the game takes
     * one out of the settlement as it dies. How many, none where the game has no task queue to repair with. The engine may
     * do the repairs a little later.
     */
    std::optional<int> repairSettlement(const RE::TESObjectREFR& workshop)
    {
        const auto tasks = RE::TaskQueueInterface::GetSingleton();
        if (!tasks) {
            return std::nullopt;
        }
        int repaired = 0;
        for (const auto& [reference, damaged] : getSettlementObjects(workshop)) {
            if (!damaged) {
                continue;
            }
            if (const auto actor = reference->As<RE::Actor>()) {
                repairActor(*actor, *tasks);
            } else {
                tasks->QueueWorkshopItemRepair(reference.get());
            }
            ++repaired;
        }
        return repaired;
    }

    /**
     * Makes an actor a settler of a settlement, so it counts in its population and gets a free bed, and with `work` a job too,
     * through the vanilla script (WorkshopParentScript.AddActorToWorkshopPUBLIC, which takes the script's lock, then
     * TryToAutoAssignActor). The actor must have WorkshopNPCScript, as the game's settlers do. Queued: the script runs later.
     * False, logged, where the game does not take the call.
     */
    bool addSettler(RE::TESObjectREFR& workshop, RE::Actor& settler, const bool work)
    {
        if (!callWorkshopParent("AddActorToWorkshopPUBLIC", &settler, &workshop, false)) {
            return false;
        }
        return !work || callWorkshopParent("TryToAutoAssignActor", &workshop, &settler);
    }

    /**
     * Takes a settler out of its settlement, its jobs and the population, through the vanilla script
     * (WorkshopParentScript.RemoveActorFromWorkshopPUBLIC); it stays in the world. Call it before a settler is deleted,
     * so the settlement counts it no more. Queued. False, logged, where the game does not take the call.
     */
    bool removeSettler(RE::Actor& settler)
    {
        return callWorkshopParent("RemoveActorFromWorkshopPUBLIC", &settler);
    }

    /**
     * Makes an object placed in a settlement one built there, so the settlement counts what it gives and it can be scrapped:
     * linked to the workshop, at once, which the vanilla script's BuildObjectPUBLIC leaves to its caller, then given to that
     * script, queued. False, logged, where the game does not take the call.
     */
    bool addBuiltObject(RE::TESObjectREFR& workshop, RE::TESObjectREFR& object)
    {
        object.SetLinkedRef(&workshop, workshopItemKeyword());
        return callWorkshopParent("BuildObjectPUBLIC", &object, &workshop);
    }

    /**
     * Takes a built object out of its settlement before it is deleted, through the vanilla script
     * (WorkshopParentScript.RemoveObjectPUBLIC), which unassigns the settler that works it. Queued. False for an object of no
     * settlement, or, logged, where the game does not take the call.
     */
    bool removeBuiltObject(RE::TESObjectREFR& object)
    {
        const auto workshop = object.GetLinkedRef(workshopItemKeyword());
        return workshop && callWorkshopParent("RemoveObjectPUBLIC", &object, workshop);
    }
}
