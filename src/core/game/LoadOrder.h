#pragma once

#include <cstddef>
#include <functional>
#include <initializer_list>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Plugins.h"

// Reading every record of the load order, as an index of its items or NPCs does: the forms of a type, each plugin's
// place, and the forms by editor ID. Too slow for a frame, so made for a worker (common::BackgroundRead), and only once the
// game's data is loaded.
namespace f4cf::game
{
    /**
     * The data handler's form arrays of some types, copied on the game thread for a read on a worker: the game adds to
     * some as it runs (the NPCs' as it makes leveled actors), so a worker never walks one. Forms made as the game runs (FF)
     * are left out, as the game may delete one at any time; the load order's own records stay as they are, so any thread
     * may read their fields, names and keywords.
     */
    class FormArrays
    {
    public:
        static FormArrays copy(std::initializer_list<RE::ENUM_FORM_ID> types);

        [[nodiscard]] std::span<RE::TESForm* const> of(RE::ENUM_FORM_ID type) const;

        /**
         * The forms of a type by its class, none for a type not copied. A form's TESForm is its first base, as for the
         * data handler's own arrays (TESDataHandler::GetFormArray).
         */
        template <typename T>
        [[nodiscard]] std::span<T* const> of() const
        {
            const auto forms = of(T::FORM_ID);
            return { reinterpret_cast<T* const*>(forms.data()), forms.size() };
        }

    private:
        std::vector<std::pair<RE::ENUM_FORM_ID, std::vector<RE::TESForm*>>> _arrays;
    };

    std::unordered_map<std::string, std::size_t> getPluginRanks();
    std::vector<Plugin> getPlugins();

    /**
     * A form with the editor ID the game finds it by, in UTF-8.
     */
    struct EditorIdForm
    {
        std::string editorId;
        RE::TESForm* form = nullptr;
    };

    /**
     * What readEditorIds() read: how many entries the game's map has, how many of the types wanted point to no form, and the
     * milliseconds it held the lock of the editor-ID map and then of the form-by-ID map, where a thread that adds a form
     * waits.
     */
    struct EditorIdStats
    {
        std::size_t mapEntries = 0;
        std::size_t notForms = 0;
        double mapMs = 0.0;
        double checkMs = 0.0;
    };

    std::vector<EditorIdForm> readEditorIds(const std::function<bool(RE::ENUM_FORM_ID)>& wanted, EditorIdStats* stats = nullptr);
}
