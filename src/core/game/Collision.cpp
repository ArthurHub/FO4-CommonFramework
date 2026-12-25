#include "Collision.h"

#include <algorithm>

namespace f4cf::game
{
    namespace
    {
        /**
         * hkGeometry with its members, which CommonLibF4 has without names: the points and triangles
         * hknpShape::BuildSurfaceGeometry fills. Laid out as hkGeometry::clear and hknpCompressedMeshShape's
         * BuildSurfaceGeometry use it (VR 0x18B2170, 0x16042B0), and made as hknpCompoundShape's makes its own (0x16E2920):
         * not counted, its arrays empty.
         */
        struct alignas(0x10) SurfaceGeometry
        {
            struct Triangle
            {
                std::int32_t a;
                std::int32_t b;
                std::int32_t c;
                std::int32_t material;
            };

            std::uintptr_t vtable = RE::VTABLE::hkGeometry[0].address(); // 00
            std::uint32_t sizeAndReferences = 0xFFFF0001; // 08
            std::uint32_t pad0C = 0; // 0C
            RE::hkArray<RE::hkVector4f> vertices; // 10
            RE::hkArray<Triangle> triangles; // 20

            SurfaceGeometry() = default;
            SurfaceGeometry(const SurfaceGeometry&) = delete;
            SurfaceGeometry& operator=(const SurfaceGeometry&) = delete;

            ~SurfaceGeometry()
            {
                vertices.clear_and_deallocate();
                triangles.clear_and_deallocate();
            }
        };

        static_assert(sizeof(SurfaceGeometry) == sizeof(RE::hkGeometry));

        /**
         * hknpShape::BuildSurfaceGeometryConfig, which CommonLibF4 only names. The radius mode is Havok's
         * ConvexRadiusDisplayMode: 1 moves a convex shape's faces out by its radius, to where things touch it.
         */
        struct SurfaceConfig
        {
            std::int32_t radiusMode = 1; // 00
            bool storeFacesAsMaterials = false; // 04
            const RE::hknpShapeKeyMask* mask = nullptr; // 08 - every part where null
            std::int32_t unk10 = 0; // 10
        };

        static_assert(sizeof(SurfaceConfig) == 0x18);

        /**
         * The physics world the player is in, null while there is none, as while a cell loads.
         */
        RE::hknpBSWorld* getWorld()
        {
            const auto player = RE::PlayerCharacter::GetSingleton();
            const auto cell = player ? player->parentCell : nullptr;
            return cell ? RE::hknpBSWorld::FromBhkWorld(cell->GetbhkWorld()) : nullptr;
        }

        /**
         * A body by its ID while it is in the simulation, else null. Under the world's lock.
         */
        const RE::hknpBody* getBody(const RE::hknpBSWorld& world, const std::uint32_t id)
        {
            const auto& bodies = world.bodyManager.bodies;
            if (id >= static_cast<std::uint32_t>(bodies.size())) {
                return nullptr;
            }
            const auto& body = bodies.data()[id];
            constexpr auto inUse = std::to_underlying(RE::hknpCollisionFlagsEnum::kIsStatic) | std::to_underlying(RE::hknpCollisionFlagsEnum::kIsDynamic);
            const bool simulated = (body.flags & inUse) != 0 && body.broadPhaseId != 0xFFFFFFFF && body.shape;
            return simulated ? &body : nullptr;
        }

        void readPlace(RE::hknpBSWorld& world, const RE::hknpBody& body, CollisionBody& out)
        {
            out.transform = RE::HK_TO_NI<RE::NiTransform>(reinterpret_cast<const RE::hkTransformf&>(body));
            RE::hkAabb box{};
            world.GetBodyAabb(body.bodyId, &box);
            out.boxMin = RE::HK_TO_NI<RE::NiPoint3>(box.min);
            out.boxMax = RE::HK_TO_NI<RE::NiPoint3>(box.max);
        }

        std::optional<CollisionCapsule> capsuleOf(const RE::hknpShape& shape)
        {
            const float radius = shape.convexRadius * RE::HK_TO_BS_SCALE;
            if (shape.GetType() == RE::hknpShapeType::Enum::kCapsule) {
                const auto& capsule = static_cast<const RE::hknpCapsuleShape&>(shape);
                return CollisionCapsule{ .start = RE::HK_TO_NI<RE::NiPoint3>(capsule.a), .end = RE::HK_TO_NI<RE::NiPoint3>(capsule.b), .radius = radius };
            }
            RE::hkcdVertex corners[8];
            if (shape.GetType() == RE::hknpShapeType::Enum::kSphere) {
                const auto vertices = shape.GetSupportVertices(corners, static_cast<std::int32_t>(std::size(corners)));
                const auto center = RE::HK_TO_NI<RE::NiPoint3>(static_cast<const RE::hkVector4f&>(*vertices));
                return CollisionCapsule{ .start = center, .end = center, .radius = radius };
            }
            return std::nullopt;
        }

        float distanceToBox(const RE::NiPoint3& position, const RE::NiPoint3& low, const RE::NiPoint3& high)
        {
            const auto outside = [](const float at, const float from, const float to) {
                return (std::max)({ from - at, at - to, 0.0f });
            };
            return RE::NiPoint3(outside(position.x, low.x, high.x), outside(position.y, low.y, high.y), outside(position.z, low.z, high.z)).Length();
        }

        /**
         * A shape as lines, by the mesh Havok makes of any shape to show it: a hull's faces, a mesh's own triangles, a
         * compound's parts where they are. Empty for one Havok makes none of.
         */
        EdgeMesh buildMesh(const RE::hknpShape& shape)
        {
            SurfaceGeometry geometry;
            const SurfaceConfig config;
            shape.BuildSurfaceGeometry(reinterpret_cast<const RE::hknpShape::BuildSurfaceGeometryConfig&>(config), reinterpret_cast<RE::hkGeometry*>(&geometry));
            std::vector<MeshPoint> points;
            points.reserve(static_cast<std::size_t>(geometry.vertices.size()));
            for (const auto& vertex : geometry.vertices) {
                points.push_back({ vertex.x * RE::HK_TO_BS_SCALE, vertex.y * RE::HK_TO_BS_SCALE, vertex.z * RE::HK_TO_BS_SCALE });
            }
            std::vector<MeshTriangle> triangles;
            triangles.reserve(static_cast<std::size_t>(geometry.triangles.size()));
            for (const auto& [a, b, c, material] : geometry.triangles) {
                triangles.push_back({ a, b, c });
            }
            return makeEdgeMesh(points, triangles);
        }
    }

    /**
     * The bodies of the player's physics world whose box is within a range of a place, the nearest first. Those not in the
     * simulation, as a disabled thing's, are left out. Game thread, not from a physics step.
     */
    std::vector<CollisionBody> findCollisionBodies(const RE::NiPoint3& position, const float range)
    {
        std::vector<CollisionBody> found;
        const auto world = getWorld();
        if (!world) {
            return found;
        }
        {
            const RE::hknpBSWorld::ReadLock lock(*world);
            const auto count = static_cast<std::uint32_t>(world->bodyManager.bodies.size());
            for (std::uint32_t id = 0; id < count; ++id) {
                const auto body = getBody(*world, id);
                if (!body) {
                    continue;
                }
                CollisionBody near{ .id = id };
                readPlace(*world, *body, near);
                near.distance = distanceToBox(position, near.boxMin, near.boxMax);
                if (near.distance > range) {
                    continue;
                }
                near.motion = RE::IsBodyDynamic(*body) ? CollisionMotion::Dynamic : (RE::IsBodyKeyframed(*body) ? CollisionMotion::Keyframed : CollisionMotion::Static);
                near.filter = body->collisionFilterInfo;
                near.shape = body->shape;
                near.shapeType = body->shape->GetType();
                near.capsule = capsuleOf(*body->shape);
                found.push_back(std::move(near));
            }
        }
        std::ranges::sort(found, {}, &CollisionBody::distance);
        for (auto& body : found) {
            if (const auto reference = RE::TESHavokUtilities::FindBodyIdRef(*world, { body.id })) {
                body.reference = reference->GetHandle();
            }
        }
        return found;
    }

    /**
     * Moves the bodies to where they are now, and drops those that are gone or have another shape. For each frame that
     * shows them: findCollisionBodies walks every body of the world.
     */
    void updateCollisionBodies(std::vector<CollisionBody>& bodies)
    {
        const auto world = getWorld();
        if (!world) {
            bodies.clear();
            return;
        }
        const RE::hknpBSWorld::ReadLock lock(*world);
        std::erase_if(bodies, [&](CollisionBody& body) {
            const auto now = getBody(*world, body.id);
            if (!now || now->shape != body.shape) {
                return true;
            }
            if (body.motion != CollisionMotion::Static) {
                readPlace(*world, *now, body);
            }
            return false;
        });
    }

    /**
     * A body's shape as lines, null until build has made it.
     */
    const EdgeMesh* CollisionMeshes::find(const CollisionBody& body) const
    {
        const auto mesh = _meshes.find({ body.id, body.shape });
        return mesh != _meshes.end() ? &mesh->second : nullptr;
    }

    /**
     * Builds the shapes of these bodies that are not kept yet, in their order, until the time given is spent, and forgets
     * those of any other body. A capsule needs none. How many are left to build: call it each frame until 0.
     */
    std::size_t CollisionMeshes::build(const std::span<const CollisionBody> bodies, const std::chrono::microseconds budget)
    {
        std::map<std::pair<std::uint32_t, const RE::hknpShape*>, EdgeMesh> kept;
        std::vector<const CollisionBody*> missing;
        for (const auto& body : bodies) {
            if (body.capsule) {
                continue;
            }
            if (auto mesh = _meshes.extract({ body.id, body.shape })) {
                kept.insert(std::move(mesh));
            } else {
                missing.push_back(&body);
            }
        }
        _meshes = std::move(kept);
        const auto world = missing.empty() ? nullptr : getWorld();
        if (!world) {
            return missing.size();
        }
        const auto end = std::chrono::steady_clock::now() + budget;
        std::size_t left = missing.size();
        const RE::hknpBSWorld::ReadLock lock(*world);
        for (const auto body : missing) {
            const auto now = getBody(*world, body->id);
            if (now && now->shape == body->shape) {
                _meshes.emplace(std::pair(body->id, body->shape), buildMesh(*body->shape));
            }
            --left;
            if (std::chrono::steady_clock::now() >= end) {
                break;
            }
        }
        return left;
    }

    void CollisionMeshes::clear()
    {
        _meshes.clear();
    }
}
