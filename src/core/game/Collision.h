#pragma once

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "MeshEdges.h"

// The physics world's bodies near a place, each with its collision shape as the game has it: what a thing collides with,
// which may be missing, off its model or on the wrong layer.
namespace f4cf::game
{
    /**
     * How a body moves: never, as the game tells it (a door, an actor's limbs while it is animated), or by the physics.
     */
    enum class CollisionMotion : std::uint8_t
    {
        Static,
        Keyframed,
        Dynamic,
    };

    /**
     * A capsule in its body's space, a ball where its ends are one.
     */
    struct CollisionCapsule
    {
        RE::NiPoint3 start;
        RE::NiPoint3 end;
        float radius = 0.0f;
    };

    /**
     * A body of the physics world, in game units.
     */
    struct CollisionBody
    {
        std::uint32_t id = 0;
        CollisionMotion motion = CollisionMotion::Static;
        // its collision filter, which RE::CollisionLayers reads the layer from
        std::uint32_t filter = 0;
        RE::NiTransform transform;
        // the box round it, along the world's axes
        RE::NiPoint3 boxMin;
        RE::NiPoint3 boxMax;
        // its shape, which only tells one from another: it may be gone by the next frame
        const RE::hknpShape* shape = nullptr;
        RE::hknpShapeType::Enum shapeType{};
        // its shape where that is a capsule or a ball
        std::optional<CollisionCapsule> capsule;
        // from the place asked about to the nearest point of its box
        float distance = 0.0f;
        // whose it is, none for the land and for statics the game merged
        RE::ObjectRefHandle reference;
    };

    std::vector<CollisionBody> findCollisionBodies(const RE::NiPoint3& position, float range);
    void updateCollisionBodies(std::vector<CollisionBody>& bodies);

    /**
     * The shapes of bodies as lines, in each body's space, built once and kept while the body is asked for. Game thread.
     */
    class CollisionMeshes
    {
    public:
        const EdgeMesh* find(const CollisionBody& body) const;
        std::size_t build(std::span<const CollisionBody> bodies, std::chrono::microseconds budget);
        void clear();

    private:
        std::map<std::pair<std::uint32_t, const RE::hknpShape*>, EdgeMesh> _meshes;
    };
}
