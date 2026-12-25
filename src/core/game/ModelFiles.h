#pragma once

#include <string>
#include <string_view>
#include <vector>

// The files a record's model and a loaded model's textures are in, and whether the game has them, loose or in an archive.
namespace f4cf::game
{
    bool dataFileExists(const std::string& path);
    bool textureExists(const std::string& path);
    std::string getModelPath(RE::TESBoundObject& base);
    std::vector<std::string> getTexturePaths(RE::NiAVObject* model);
}
