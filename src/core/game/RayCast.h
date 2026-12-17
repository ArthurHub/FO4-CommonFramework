#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "RayWalk.h"

// A ray through the game's physics world: what is between two points. Game thread only.
namespace f4cf::game
{
    /**
     * What a ray passes through, and where it ends.
     */
    struct RaySettings
    {
        // the layers it passes through, a mask of RE::CollisionLayers'. Without the invisible ones it stops in mid-air
        std::uint64_t passThrough = RE::CollisionLayers::INVISIBLE_LAYERS;
        // how far before its end it stops, in game units: to a point on or in a thing, so the thing does not hide the point
        float endMargin = 0.0f;
        // the collision filter it is cast with, which decides what it can meet at all
        std::uint32_t filter = RE::CollisionLayers::ITEM_PICK_FILTER;
    };

    /**
     * A thing a ray met.
     */
    struct RayHit
    {
        RE::NiPoint3 position;
        // from the ray's start, in game units
        float distance = 0.0f;
        // its collision filter word, for RE::CollisionLayers: GetLayer, GetName, IsInMask
        std::uint32_t filter = 0;
        // its node in the scene, null for a body with none. RE::TESObjectREFR::FindReferenceFor3D gives its reference, null
        // for the land and for statics the game merged
        RE::NiPointer<RE::NiAVObject> object;
    };

    /**
     * How a ray ended, and what stopped it, for RayEnd::Hit alone.
     */
    struct RayResult
    {
        RayEnd end = RayEnd::Clear;
        std::optional<RayHit> hit;
    };

    RayResult castRay(const RE::NiPoint3& from, const RE::NiPoint3& to, const RaySettings& settings = {}, std::vector<RayHit>* passed = nullptr);
}
