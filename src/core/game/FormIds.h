#pragma once

#include <cstdint>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

// How a form ID is made: the plugin's index in the load order, then the form's ID within the plugin. A full plugin's
// index is the top 8 bits, and the local ID the other 24. A light plugin's forms start with FE, then its 12-bit index
// among the light plugins, then a local ID of 12 bits. FF is the forms the game makes as it runs, which no plugin has.
namespace f4cf::game
{
    /**
     * Whether a form is one the game made as it runs (FF): no plugin defines it, its ID means nothing in another
     * session, and the game can delete it at any time.
     */
    constexpr bool isRuntimeFormId(const std::uint32_t formId)
    {
        return formId >> 24 == 0xFF;
    }

    /**
     * Whether a form is a light plugin's (FE).
     */
    constexpr bool isLightFormId(const std::uint32_t formId)
    {
        return formId >> 24 == 0xFE;
    }

    /**
     * The index of a form's plugin: among the light plugins for a light plugin's form, else among the full ones.
     */
    constexpr std::uint32_t pluginIndexOf(const std::uint32_t formId)
    {
        return isLightFormId(formId) ? formId >> 12 & 0xFFF : formId >> 24;
    }

    /**
     * A form's ID within its plugin, which stays the same wherever the load order puts the plugin.
     */
    constexpr std::uint32_t localFormId(const std::uint32_t formId)
    {
        return formId & (isLightFormId(formId) ? 0x00000FFFu : 0x00FFFFFFu);
    }

    /**
     * The form ID of a full plugin's form, by the plugin's index and the form's local ID, its bits past 24 dropped.
     */
    constexpr std::uint32_t fullFormId(const std::uint32_t pluginIndex, const std::uint32_t localId)
    {
        return pluginIndex << 24 | (localId & 0x00FFFFFFu);
    }

    /**
     * The form ID of a light plugin's form, by the plugin's index among the light ones and the form's local ID, its bits
     * past 12 dropped.
     */
    constexpr std::uint32_t lightFormId(const std::uint32_t pluginIndex, const std::uint32_t localId)
    {
        return 0xFE000000u | (pluginIndex & 0xFFFu) << 12 | (localId & 0x00000FFFu);
    }
}
