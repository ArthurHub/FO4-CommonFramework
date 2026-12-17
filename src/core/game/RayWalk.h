#pragma once

#include <algorithm>
#include <optional>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    /**
     * How a ray ended: at its end with nothing in the way, at something that stops it, after its last cast, the rest of it
     * unknown, or not cast at all, with no physics world to cast it in.
     */
    enum class RayEnd
    {
        Clear,
        Hit,
        CastLimit,
        NoWorld,
    };

    /**
     * What one cast met first: how far along the whole ray, and whether the ray passes through it.
     */
    struct RayStop
    {
        float distance = 0.0f;
        bool passes = false;
    };

    /**
     * How a walked ray ended, how far along it that was (its length when clear), and the casts it took.
     */
    struct RayWalk
    {
        RayEnd end = RayEnd::Clear;
        float distance = 0.0f;
        int casts = 0;
    };

    // how far past a thing the ray passes through its next cast starts, in game units, and the most casts of one ray
    inline constexpr float RAY_STEP = 2.0f;
    inline constexpr int MAX_RAY_CASTS = 6;

    /**
     * Walks a ray of a length through the things it passes: the game's cast gives only the first thing met, so the next one
     * starts just past it. `cast(start)` casts from that far along the ray to its end and gives the RayStop met, its
     * distance from the ray's own start, or nothing.
     */
    template <typename Cast>
    RayWalk walkRay(const float length, Cast&& cast)
    {
        RayWalk walk;
        float start = 0.0f;
        while (start < length) {
            if (walk.casts == MAX_RAY_CASTS) {
                walk.end = RayEnd::CastLimit;
                walk.distance = start;
                return walk;
            }
            ++walk.casts;
            const std::optional<RayStop> stop = cast(start);
            if (!stop) {
                break;
            }
            if (!stop->passes) {
                walk.end = RayEnd::Hit;
                walk.distance = stop->distance;
                return walk;
            }
            // from the farther of the two: a cast that starts inside a body may give a stop at or behind its start
            start = (std::max)(start, stop->distance) + RAY_STEP;
        }
        walk.distance = length > 0.0f ? length : 0.0f;
        return walk;
    }
}
