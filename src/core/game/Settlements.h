#pragma once

#include <optional>
#include <string>
#include <vector>

// The settlements, each by its workshop, the workbench reference the game keeps everything of a settlement on: what it has
// and what of it is broken, its build limit, and settlers and objects added so that it counts them. Game thread only.
namespace f4cf::game
{
    /**
     * An object or actor that gives a settlement a resource, as getSettlementObjects() found it.
     */
    struct SettlementObject
    {
        RE::NiPointer<RE::TESObjectREFR> reference; // never null
        bool damaged = false;
    };

    /**
     * A settlement's build limit, the size bar of workshop mode: the triangles and the draw calls of all that is built there.
     * The bar goes by whichever of the two is nearer its limit.
     */
    struct BuildLimit
    {
        float triangles = 0.0f;
        float draws = 0.0f;
    };

    RE::TESObjectREFR* getSettlementWorkshop();
    std::string getSettlementName(const RE::TESObjectREFR& workshop);
    float getSettlementHappiness(const RE::TESObjectREFR& workshop);
    BuildLimit getBuildLimit(const RE::TESObjectREFR& workshop);
    BuildLimit getBuildLimitInForce(const RE::TESObjectREFR& workshop);
    void setBuildLimit(RE::TESObjectREFR& workshop, const BuildLimit& limit);

    std::vector<RE::ActorValueInfo*> getSettlementResources();
    std::vector<SettlementObject> getSettlementObjects(const RE::TESObjectREFR& workshop);
    std::optional<int> repairSettlement(const RE::TESObjectREFR& workshop);

    bool addSettler(RE::TESObjectREFR& workshop, RE::Actor& settler, bool work);
    bool removeSettler(RE::Actor& settler);
    bool addBuiltObject(RE::TESObjectREFR& workshop, RE::TESObjectREFR& object);
    bool removeBuiltObject(RE::TESObjectREFR& object);
}
