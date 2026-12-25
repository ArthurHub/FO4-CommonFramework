#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    /**
     * A plugin of the game's Data folder: its file name, in UTF-8; whether the game loaded it; its index, which the form IDs
     * of its records start with, among the light plugins (FE) for a light one; the masters its header names, and those of
     * them the game has not loaded.
     */
    struct Plugin
    {
        std::string name;
        bool loaded = false;
        bool light = false;
        std::uint16_t index = 0;
        std::vector<std::string> masters;
        std::vector<std::string> missingMasters;
    };

    void findMissingMasters(std::vector<Plugin>& plugins);
}
