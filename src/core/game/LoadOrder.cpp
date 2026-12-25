#include "LoadOrder.h"

#include <algorithm>
#include <chrono>
#include <cstdint>

#include "FormIds.h"
#include "GameText.h"

namespace
{
    using Clock = std::chrono::steady_clock;

    /**
     * Milliseconds since a time.
     */
    double msSince(const Clock::time_point start)
    {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }

    /**
     * An entry of the editor-ID map as read under its lock. Its form is not used before the form-by-ID map has that very
     * form for its ID. The editor ID is the game's string, which lives as long as the map keeps the entry.
     */
    struct MapEntry
    {
        const char* editorId = nullptr;
        RE::TESForm* form = nullptr;
        std::uint32_t formId = 0;
    };
}

namespace f4cf::game
{
    /**
     * Copies the data handler's arrays of the types given, each without the forms made as the game runs. Game thread only;
     * none with no data handler.
     */
    FormArrays FormArrays::copy(const std::initializer_list<RE::ENUM_FORM_ID> types)
    {
        FormArrays arrays;
        // not GetSingleton(false): on VR the first plain call has CommonLib fill its lists of the plugins, with no lock, so
        // it is made here, and not by the worker that reads the copy
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return arrays;
        }
        for (const auto type : types) {
            std::vector<RE::TESForm*> forms;
            const auto& array = dataHandler->formArrays[std::to_underlying(type)];
            forms.reserve(array.size());
            for (const auto form : array) {
                if (form && !isRuntimeFormId(form->GetFormID())) {
                    forms.push_back(form);
                }
            }
            arrays._arrays.emplace_back(type, std::move(forms));
        }
        return arrays;
    }

    /**
     * The forms of a type, none for a type not copied.
     */
    std::span<RE::TESForm* const> FormArrays::of(const RE::ENUM_FORM_ID type) const
    {
        const auto found = std::ranges::find(_arrays, type, &std::pair<RE::ENUM_FORM_ID, std::vector<RE::TESForm*>>::first);
        return found != _arrays.end() ? std::span<RE::TESForm* const>(found->second) : std::span<RE::TESForm* const>();
    }

    /**
     * Each plugin's place in the load order, 0 up with no gaps, by its file name as PluginForm has it. The order is the
     * game's own file list, which has the full and the light plugins in one: a form ID's index orders each kind alone. A
     * plugin of the Data folder that is not enabled has a place too. Empty with no data handler. Any thread.
     */
    std::unordered_map<std::string, std::size_t> getPluginRanks()
    {
        std::unordered_map<std::string, std::size_t> ranks;
        const auto dataHandler = RE::TESDataHandler::GetSingleton(false);
        if (!dataHandler) {
            return ranks;
        }
        // the file list and not CommonLib's compiled collection, which on VR is FalloutVRESL's and not Daytripper's; the
        // active file goes last, wherever the list has it
        const auto active = dataHandler->activeFile;
        for (const auto file : dataHandler->files) {
            if (file && file != active && file->filename[0] != '\0') {
                ranks.try_emplace(gameTextToUtf8(file->filename), ranks.size());
            }
        }
        if (active && active->filename[0] != '\0') {
            ranks.try_emplace(gameTextToUtf8(active->filename), ranks.size());
        }
        return ranks;
    }

    /**
     * Every plugin of the Data folder, in the game's order: those it loaded, and those it did not, being turned off or
     * without a master. Not CommonLib's lists of the loaded ones, for the reason getPluginRanks() gives. Empty with no data
     * handler. Any thread, once the game's data is loaded.
     */
    std::vector<Plugin> getPlugins()
    {
        std::vector<Plugin> plugins;
        const auto dataHandler = RE::TESDataHandler::GetSingleton(false);
        if (!dataHandler) {
            return plugins;
        }
        for (const auto file : dataHandler->files) {
            if (!file || file->filename[0] == '\0') {
                continue;
            }
            const bool light = file->IsLight();
            Plugin plugin{ .name = gameTextToUtf8(file->filename),
                .loaded = file->IsActive(),
                .light = light,
                .index = static_cast<std::uint16_t>(light ? file->GetSmallFileCompileIndex() : file->GetCompileIndex()) };
            for (const auto master : file->masters) {
                if (master && *master != '\0') {
                    plugin.masters.push_back(gameTextToUtf8(master));
                }
            }
            plugins.push_back(std::move(plugin));
        }
        findMissingMasters(plugins);
        return plugins;
    }

    /**
     * The load order's forms of the types wanted that the game's editor-ID map has, in no order; the map lacks some types,
     * as NPCs. Some of its entries point to no form, and a call on one crashes, so each is checked against the form-by-ID
     * map. `wanted` runs under the map's lock and can get any value from such an entry: it only compares. Any thread.
     */
    std::vector<EditorIdForm> readEditorIds(const std::function<bool(RE::ENUM_FORM_ID)>& wanted, EditorIdStats* stats)
    {
        EditorIdStats read;
        std::vector<MapEntry> entries;
        auto start = Clock::now();
        {
            const auto [map, lock] = RE::TESForm::GetAllFormsByEditorID();
            const RE::BSAutoReadLock guard{ lock.get() };
            if (map) {
                read.mapEntries = map->size();
                entries.reserve(map->size() / 2);
                for (const auto& [editorId, form] : *map) {
                    if (form && !isRuntimeFormId(form->GetFormID()) && wanted(form->GetFormType())) {
                        entries.push_back({ .editorId = editorId.c_str(), .form = form, .formId = form->GetFormID() });
                    }
                }
            }
        }
        read.mapMs = msSince(start);

        // under its own lock, the first one released: this never waits for one while it holds the other
        start = Clock::now();
        const auto before = entries.size();
        {
            const auto [forms, lock] = RE::TESForm::GetAllForms();
            const RE::BSAutoReadLock guard{ lock.get() };
            std::erase_if(entries, [forms](const MapEntry& entry) {
                if (!forms) {
                    return true;
                }
                const auto found = forms->find(entry.formId);
                return found == forms->end() || found->second != entry.form;
            });
        }
        read.notForms = before - entries.size();
        read.checkMs = msSince(start);

        if (stats) {
            *stats = read;
        }
        std::vector<EditorIdForm> forms;
        forms.reserve(entries.size());
        for (const auto& entry : entries) {
            forms.push_back({ .editorId = gameTextToUtf8(entry.editorId ? entry.editorId : ""), .form = entry.form });
        }
        return forms;
    }
}
