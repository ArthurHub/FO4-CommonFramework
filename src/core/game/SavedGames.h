#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "SaveNames.h"

// The game's saves: listed, made by name and loaded. A file is named here in UTF-8 and without ".fos" (SaveNames.h). Game
// thread.
namespace f4cf::game
{
    /**
     * A save asked for: its name, and its file's, which ModBase::onGameSaved gives once the save is made.
     */
    struct NamedSave
    {
        std::string name;
        std::string file;
    };

    std::vector<std::string> getSaveFiles();
    std::string getPlayerId();

    std::optional<NamedSave> saveGame(std::string_view name);
    bool loadGame(std::string_view file);
}
