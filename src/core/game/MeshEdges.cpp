#include "MeshEdges.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <utility>

namespace f4cf::game
{
    namespace
    {
        // two points this close are one, as a mesh of several parts has the points between them once a part
        constexpr float WELD_DISTANCE = 0.05f;

        // the cosine of the angle two triangles may turn by at their edge and still be one flat face: 5 degrees
        constexpr float FLAT_COSINE = 0.9962f;

        struct GridPoint
        {
            std::int64_t x = 0;
            std::int64_t y = 0;
            std::int64_t z = 0;

            bool operator==(const GridPoint&) const = default;
        };

        struct GridHash
        {
            std::size_t operator()(const GridPoint& point) const
            {
                return static_cast<std::size_t>(point.x * 73856093 ^ point.y * 19349663 ^ point.z * 83492791);
            }
        };

        /**
         * An edge as its triangles are walked: the way its first triangle faces, how many it has, and whether they are flat
         * at it.
         */
        struct SharedEdge
        {
            MeshPoint normal;
            int triangles = 0;
            bool flat = false;
        };

        MeshPoint minus(const MeshPoint& a, const MeshPoint& b)
        {
            return { a.x - b.x, a.y - b.y, a.z - b.z };
        }

        float dot(const MeshPoint& a, const MeshPoint& b)
        {
            return a.x * b.x + a.y * b.y + a.z * b.z;
        }

        MeshPoint cross(const MeshPoint& a, const MeshPoint& b)
        {
            return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
        }
    }

    /**
     * The lines that show a mesh's shape: each edge of its triangles once, without those inside a flat face, which only tell
     * how the face was cut up. Points in the same place are one; a triangle with no area is left out.
     */
    EdgeMesh makeEdgeMesh(const std::span<const MeshPoint> points, const std::span<const MeshTriangle> triangles)
    {
        EdgeMesh mesh;
        std::unordered_map<GridPoint, std::uint32_t, GridHash> places;
        std::vector<std::uint32_t> welded;
        welded.reserve(points.size());
        for (const auto& point : points) {
            const GridPoint grid{ std::llround(point.x / WELD_DISTANCE), std::llround(point.y / WELD_DISTANCE), std::llround(point.z / WELD_DISTANCE) };
            const auto [place, added] = places.try_emplace(grid, static_cast<std::uint32_t>(mesh.points.size()));
            if (added) {
                mesh.points.push_back(point);
            }
            welded.push_back(place->second);
        }

        std::unordered_map<std::uint64_t, SharedEdge> shared;
        std::vector<std::uint64_t> order;
        const auto isPoint = [&](const std::int32_t index) {
            return index >= 0 && static_cast<std::size_t>(index) < welded.size();
        };
        for (const auto& [ia, ib, ic] : triangles) {
            if (!isPoint(ia) || !isPoint(ib) || !isPoint(ic)) {
                continue;
            }
            const std::uint32_t corners[]{ welded[ia], welded[ib], welded[ic] };
            auto normal = cross(minus(mesh.points[corners[1]], mesh.points[corners[0]]), minus(mesh.points[corners[2]], mesh.points[corners[0]]));
            const float length = std::sqrt(dot(normal, normal));
            if (!(length > 0.0f)) {
                continue;
            }
            normal = { normal.x / length, normal.y / length, normal.z / length };
            for (int side = 0; side < 3; ++side) {
                const auto [low, high] = std::minmax(corners[side], corners[(side + 1) % 3]);
                const auto key = static_cast<std::uint64_t>(low) << 32 | high;
                auto [edge, added] = shared.try_emplace(key, SharedEdge{ .normal = normal });
                if (added) {
                    order.push_back(key);
                }
                auto& [first, count, flat] = edge->second;
                ++count;
                flat = count == 2 && dot(first, normal) > FLAT_COSINE;
            }
        }
        for (const auto key : order) {
            if (!shared.at(key).flat) {
                mesh.edges.push_back({ static_cast<std::uint32_t>(key >> 32), static_cast<std::uint32_t>(key) });
            }
        }
        return mesh;
    }

    /**
     * The edges with a point of theirs within a range of a position, by their places in the mesh, at most `most`, the
     * nearest first.
     */
    std::vector<std::uint32_t> edgesNear(const EdgeMesh& mesh, const MeshPoint& position, const float range, const std::size_t most)
    {
        std::vector<std::pair<float, std::uint32_t>> found;
        for (std::uint32_t place = 0; place < mesh.edges.size(); ++place) {
            const auto& [a, b] = mesh.edges[place];
            const auto& start = mesh.points[a];
            const auto along = minus(mesh.points[b], start);
            const auto toStart = minus(position, start);
            const float square = dot(along, along);
            const float part = square > 0.0f ? std::clamp(dot(toStart, along) / square, 0.0f, 1.0f) : 0.0f;
            const auto apart = minus(toStart, { along.x * part, along.y * part, along.z * part });
            if (const float distance = dot(apart, apart); distance <= range * range) {
                found.emplace_back(distance, place);
            }
        }
        std::ranges::sort(found);
        if (found.size() > most) {
            found.resize(most);
        }
        std::vector<std::uint32_t> places;
        places.reserve(found.size());
        for (const auto& [distance, place] : found) {
            places.push_back(place);
        }
        return places;
    }
}
