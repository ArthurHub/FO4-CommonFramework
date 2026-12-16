#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Forms as a mod keeps and shows them: a form by its plugin's file name and its ID within that plugin, which a change of
// the load order leaves as they are, and its name fit to draw.
namespace f4cf::game
{
    /**
     * A form by the file name of the plugin that defines it, in UTF-8, and its form ID within that plugin: what a config,
     * a list or a file keeps of a form, as its form ID changes with the load order.
     */
    struct PluginForm
    {
        std::string plugin;
        std::uint32_t localId = 0;
    };

    std::optional<PluginForm> getPluginForm(const RE::TESForm& form);
    RE::TESForm* findForm(std::string_view plugin, std::uint32_t localId);

    RE::TESFile* findPlugin(std::string_view fileName);
    RE::TESFile* findPluginOf(std::uint32_t formId);

    std::string getFormName(const RE::TESForm& form);
    std::vector<std::string> getKeywordEditorIds(const RE::TESForm& form);
}
