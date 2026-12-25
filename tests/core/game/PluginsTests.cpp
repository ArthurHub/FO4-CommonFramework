#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "core/game/Plugins.h"

using f4cf::game::findMissingMasters;
using f4cf::game::Plugin;

TEST_CASE("Plugins: a master the game has not loaded is missing, in the Data folder or not, whatever the case of its name")
{
    std::vector<Plugin> plugins{ { .name = "Fallout4.esm", .loaded = true },
        { .name = "Unofficial.esp", .loaded = true, .index = 1, .masters = { "FALLOUT4.ESM", "DLCCoast.esm" } },
        { .name = "Off.esp", .masters = { "Fallout4.esm" } },
        { .name = "Patch.esp", .loaded = true, .index = 2, .masters = { "Fallout4.esm", "off.esp", "Gone.esm" } } };
    findMissingMasters(plugins);

    CHECK(plugins[0].missingMasters.empty());
    CHECK(plugins[1].missingMasters == std::vector<std::string>{ "DLCCoast.esm" });
    CHECK(plugins[2].missingMasters.empty());
    CHECK(plugins[3].missingMasters == std::vector<std::string>{ "off.esp", "Gone.esm" });

    // asked again once the game loaded it, as after a change of the list
    plugins[2].loaded = true;
    findMissingMasters(plugins);
    CHECK(plugins[3].missingMasters == std::vector<std::string>{ "Gone.esm" });
}
