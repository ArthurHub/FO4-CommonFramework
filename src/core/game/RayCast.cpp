#include "RayCast.h"

namespace f4cf::game
{
    /**
     * Casts a ray between two points of the player's cell, or of the world around it, to the first thing it does not pass
     * through. What it passes through is added to `passed`, nearest first. Only RayEnd::Hit says that something is in the
     * way: with no physics world, as while a cell loads, or after MAX_RAY_CASTS, there is no hit either.
     */
    RayResult castRay(const RE::NiPoint3& from, const RE::NiPoint3& to, const RaySettings& settings, std::vector<RayHit>* passed)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto cell = player ? player->parentCell : nullptr;
        const auto world = cell ? cell->GetbhkWorld() : nullptr;
        if (!world) {
            return { .end = RayEnd::NoWorld };
        }

        const auto line = to - from;
        const float fullLength = line.Length();
        const float length = fullLength - settings.endMargin;
        if (!(length > 0.0f)) {
            return {};
        }
        const auto direction = line / fullLength;
        const auto end = from + direction * length;

        RayResult result;
        const auto walk = walkRay(length, [&](const float start) -> std::optional<RayStop> {
            RE::bhkPickData pick;
            pick.SetStartEnd(from + direction * start, end);
            pick.collisionFilter.filter = settings.filter;
            if (!world->PickObject(pick) || !pick.HasHit()) {
                return std::nullopt;
            }
            const float distance = start + pick.GetHitFraction() * (length - start);
            const std::uint32_t filter = pick.result.hitBodyInfo.m_shapeCollisionFilterInfo.storage;
            const bool passes = RE::CollisionLayers::IsInMask(filter, settings.passThrough);
            if (!passes || passed) {
                RayHit hit{ .position = from + direction * distance, .distance = distance, .filter = filter, .object = RE::NiPointer<RE::NiAVObject>(pick.GetNiAVObject()) };
                if (passes) {
                    passed->push_back(std::move(hit));
                } else {
                    result.hit = std::move(hit);
                }
            }
            return RayStop{ .distance = distance, .passes = passes };
        });
        result.end = walk.end;
        return result;
    }
}
