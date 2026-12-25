#pragma once

#include <cstddef>
#include <optional>
#include <vector>

// What a ray from a hand or through the screen points at in the world, with its reference, and the ground under a point.
// The ray is the runtime's: imgui::pointer().handRay() on VR (ImGuiPointer.h), getScreenRay() on flat (ScreenRay.h). Game
// thread only.
namespace f4cf::game
{
    /**
     * A ray in the world: where it starts and its direction, of length 1.
     */
    struct Ray
    {
        RE::NiPoint3 origin;
        RE::NiPoint3 direction;
    };

    /**
     * A thing on a ray: where the ray meets it, how far that is from the ray's start in game units, and its reference,
     * none for the land and for statics the game merged.
     */
    struct PointedThing
    {
        RE::NiPoint3 position;
        float distance = 0.0f;
        RE::NiPointer<RE::TESObjectREFR> reference;
    };

    std::vector<PointedThing> getThingsOnRay(const Ray& ray, float range, std::size_t most = 1);
    std::optional<RE::NiPoint3> getGroundUnder(const RE::NiPoint3& position, float depth);
}
