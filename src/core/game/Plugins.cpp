#include "Plugins.h"

#include <algorithm>
#include <iterator>
#include <unordered_set>

namespace
{
    /**
     * A file name to compare as Windows does, its case left out: ASCII letters only, as plugins are named.
     */
    std::string foldedName(std::string name)
    {
        std::ranges::transform(name, name.begin(), [](const char letter) {
            return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
        });
        return name;
    }
}

namespace f4cf::game
{
    /**
     * Fills in each plugin's missing masters: those its header names that no loaded plugin of the list is, in any case of
     * their names.
     */
    void findMissingMasters(std::vector<Plugin>& plugins)
    {
        std::unordered_set<std::string> loaded;
        for (const auto& plugin : plugins) {
            if (plugin.loaded) {
                loaded.insert(foldedName(plugin.name));
            }
        }
        for (auto& plugin : plugins) {
            plugin.missingMasters.clear();
            std::ranges::copy_if(plugin.masters, std::back_inserter(plugin.missingMasters), [&](const std::string& master) {
                return !loaded.contains(foldedName(master));
            });
        }
    }
}
