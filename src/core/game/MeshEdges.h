#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    struct MeshPoint
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    struct MeshTriangle
    {
        std::int32_t a = 0;
        std::int32_t b = 0;
        std::int32_t c = 0;
    };

    struct MeshEdge
    {
        std::uint32_t a = 0;
        std::uint32_t b = 0;
    };

    /**
     * A mesh as the lines that show its shape: its points, and the edges between them.
     */
    struct EdgeMesh
    {
        std::vector<MeshPoint> points;
        std::vector<MeshEdge> edges;
    };

    EdgeMesh makeEdgeMesh(std::span<const MeshPoint> points, std::span<const MeshTriangle> triangles);
    std::vector<std::uint32_t> edgesNear(const EdgeMesh& mesh, const MeshPoint& position, float range, std::size_t most);
}
