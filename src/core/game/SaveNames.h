#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

// The names of the game's saves, in UTF-8. A save's name is what the player gave it; its file's name, here without
// ".fos", has the character's player ID too: "Combat test" is the file "Combat test (_8B197FC5)".
namespace f4cf::game
{
    std::string cleanSaveName(std::string_view name, std::size_t maxCharacters = std::string_view::npos);
    std::string saveFileName(std::string_view name, std::string_view playerId);
    std::string saveNameOf(std::string_view file);

    std::string playerIdText(std::uint64_t playerId);
    std::string playerIdOf(std::string_view file);
}
