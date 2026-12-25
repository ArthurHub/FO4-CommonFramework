#include <catch2/catch_test_macros.hpp>

#include <array>
#include <vector>

#include "core/game/MeshEdges.h"

using namespace f4cf::game;

namespace
{
    /**
     * A cube of a side from the origin, each face its own four points and two triangles, as a mesh of parts has them.
     */
    struct Cube
    {
        std::vector<MeshPoint> points;
        std::vector<MeshTriangle> triangles;

        explicit Cube(const float side)
        {
            const auto face = [&](const MeshPoint& at, const MeshPoint& u, const MeshPoint& v) {
                const auto first = static_cast<std::int32_t>(points.size());
                for (const auto& [i, j] : { std::pair{ 0, 0 }, std::pair{ 1, 0 }, std::pair{ 1, 1 }, std::pair{ 0, 1 } }) {
                    points.push_back({ at.x + u.x * i + v.x * j, at.y + u.y * i + v.y * j, at.z + u.z * i + v.z * j });
                }
                triangles.push_back({ first, first + 1, first + 2 });
                triangles.push_back({ first, first + 2, first + 3 });
            };
            const MeshPoint x{ side, 0, 0 };
            const MeshPoint y{ 0, side, 0 };
            const MeshPoint z{ 0, 0, side };
            face({}, y, x);
            face({}, x, z);
            face({}, z, y);
            face(z, x, y);
            face(y, z, x);
            face(x, y, z);
        }
    };
}

TEST_CASE("MeshEdges: a cube is its twelve edges, no line across a face, though each face has its own points")
{
    const Cube cube(10.0f);
    const auto mesh = makeEdgeMesh(cube.points, cube.triangles);
    CHECK(mesh.points.size() == 8);
    CHECK(mesh.edges.size() == 12);
}

TEST_CASE("MeshEdges: the rim of an open sheet is drawn, a fold in it too")
{
    // two squares that meet at a right angle
    const std::vector<MeshPoint> points{ { 0, 0, 0 }, { 10, 0, 0 }, { 10, 10, 0 }, { 0, 10, 0 }, { 10, 0, 10 }, { 10, 10, 10 } };
    const std::vector<MeshTriangle> triangles{ { 0, 1, 2 }, { 0, 2, 3 }, { 1, 4, 5 }, { 1, 5, 2 } };
    CHECK(makeEdgeMesh(points, triangles).edges.size() == 7);
}

TEST_CASE("MeshEdges: a triangle with no area or a point the mesh lacks is left out")
{
    const std::vector<MeshPoint> points{ { 0, 0, 0 }, { 10, 0, 0 }, { 20, 0, 0 }, { 0, 10, 0 } };
    CHECK(makeEdgeMesh(points, std::vector<MeshTriangle>{ { 0, 1, 2 }, { 0, 1, 9 }, { -1, 1, 3 } }).edges.empty());
    CHECK(makeEdgeMesh(points, std::vector<MeshTriangle>{ { 0, 1, 3 } }).edges.size() == 3);
    CHECK(makeEdgeMesh({}, {}).edges.empty());
}

TEST_CASE("MeshEdges: the edges near a place, the nearest first, by their nearest point")
{
    const EdgeMesh mesh{ .points = { { 0, 0, 0 }, { 100, 0, 0 }, { 0, 30, 0 }, { 100, 30, 0 }, { 0, 90, 0 }, { 100, 90, 0 } }, .edges = { { 4, 5 }, { 2, 3 }, { 0, 1 } } };
    CHECK(edgesNear(mesh, { 50, 0, 0 }, 40, 10) == std::vector<std::uint32_t>{ 2, 1 });
    CHECK(edgesNear(mesh, { 50, 0, 0 }, 1000, 2) == std::vector<std::uint32_t>{ 2, 1 });
    CHECK(edgesNear(mesh, { 0, 0, 500 }, 40, 10).empty());
}
