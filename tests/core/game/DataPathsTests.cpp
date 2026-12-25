#include <catch2/catch_test_macros.hpp>

#include "core/game/DataPaths.h"

using f4cf::game::dataPath;

TEST_CASE("DataPaths: a path without its folder gets it")
{
    CHECK(dataPath("Meshes", "Props\\Chair.nif") == "Meshes\\Props\\Chair.nif");
    CHECK(dataPath("Textures", "props/chair_d.dds") == "Textures\\props\\chair_d.dds");
}

TEST_CASE("DataPaths: a path with its folder stays as it is, in any case")
{
    CHECK(dataPath("Meshes", "meshes\\Props\\Chair.nif") == "meshes\\Props\\Chair.nif");
    CHECK(dataPath("Textures", "TEXTURES/chair.dds") == "TEXTURES\\chair.dds");
    CHECK(dataPath("Textures", "TexturesOfMine\\chair.dds") == "Textures\\TexturesOfMine\\chair.dds");
}

TEST_CASE("DataPaths: what is before the Data folder is cut")
{
    CHECK(dataPath("Textures", "Data\\Textures\\chair.dds") == "Textures\\chair.dds");
    CHECK(dataPath("Textures", "C:\\Projects\\Fallout4\\Build\\PC\\Data\\textures\\chair.dds") == "textures\\chair.dds");
    CHECK(dataPath("Meshes", "\\Props\\Chair.nif") == "Meshes\\Props\\Chair.nif");
}

TEST_CASE("DataPaths: an empty path stays empty")
{
    CHECK(dataPath("Meshes", "").empty());
    CHECK(dataPath("Meshes", "\\").empty());
    CHECK(dataPath("Meshes", "Data\\").empty());
}
