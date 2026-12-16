#pragma once

#include <string>
#include <vector>

// Where a reference is and what that place is called, and what is around the player. Game thread only.
namespace f4cf::game
{
    /**
     * A reference and how far it is from the point asked about, in game units: 70 are a meter.
     */
    struct NearbyReference
    {
        RE::NiPointer<RE::TESObjectREFR> reference;
        float distance = 0.0f;
    };

    RE::TESWorldSpace* getWorldspace(const RE::TESObjectCELL& cell);
    RE::TESObjectCELL* getReferenceCell(const RE::TESObjectREFR& reference);

    std::string getCellName(const RE::TESObjectCELL& cell);
    std::string getPlaceName(const RE::TESObjectREFR& reference);

    std::vector<RE::TESObjectCELL*> getCellsAroundPlayer();
    std::vector<NearbyReference> findReferencesNear(const RE::NiPoint3& origin, float radius);
}
