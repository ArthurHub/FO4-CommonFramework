#include "Pointing.h"

#include <algorithm>

#include "PlayerNodes.h"
#include "RayCast.h"

namespace
{
    // how far past a thing the next cast starts, in game units, so a thin wall is left behind and little is missed after it
    constexpr float PAST_THING = 8.0f;
    // the most casts of one ray: a thick thing can take some of its own
    constexpr int MAX_CASTS = 32;
}

namespace f4cf::game
{
    /**
     * What a ray meets within `range` game units, nearest first, at most `most` things, each reference once. It passes
     * through the invisible volumes and the player's own body, and ends at the first thing with no reference, the land or a
     * merged static, which is the last given. One cast for the first thing, more for those behind it.
     */
    std::vector<PointedThing> getThingsOnRay(const Ray& ray, const float range, const std::size_t most)
    {
        std::vector<PointedThing> things;
        const RE::TESObjectREFR* player = getPlayer();
        const auto end = ray.origin + ray.direction * range;
        float start = 0.0f;
        for (int casts = 0; casts < MAX_CASTS && things.size() < most && start < range; ++casts) {
            const auto cast = castRay(ray.origin + ray.direction * start, end);
            if (!cast.hit) {
                break;
            }
            const float distance = start + cast.hit->distance;
            start = distance + PAST_THING;
            const auto reference = cast.hit->object ? RE::TESObjectREFR::FindReferenceFor3D(cast.hit->object.get()) : nullptr;
            if (reference && (reference == player || std::ranges::any_of(things, [&](const PointedThing& thing) {
                    return thing.reference.get() == reference;
                }))) {
                continue;
            }
            things.push_back({ .position = cast.hit->position, .distance = distance, .reference = RE::NiPointer<RE::TESObjectREFR>(reference) });
            if (!reference) {
                break;
            }
        }
        return things;
    }

    /**
     * The first surface under a point, within `depth` game units, bodies passed through; none where there is no ground.
     * Give a point above the surface, as one on it may be just under it.
     */
    std::optional<RE::NiPoint3> getGroundUnder(const RE::NiPoint3& position, const float depth)
    {
        const RaySettings settings{ .passThrough = RE::CollisionLayers::INVISIBLE_LAYERS | RE::CollisionLayers::ACTOR_LAYERS };
        const auto cast = castRay(position, position - RE::NiPoint3(0.0f, 0.0f, depth), settings);
        return cast.hit ? std::optional(cast.hit->position) : std::nullopt;
    }
}
