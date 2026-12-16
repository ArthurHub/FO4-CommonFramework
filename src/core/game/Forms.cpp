#include "Forms.h"

#include <cstring>

#include "FormIds.h"
#include "GameText.h"

namespace
{
    /**
     * Whether a plugin defines a form ID. One that is not enabled is never asked by its index: it has none, and a light
     * one's reads as the first light plugin's.
     */
    bool defines(const RE::TESFile* plugin, const std::uint32_t formId)
    {
        return plugin && plugin->IsActive() && plugin->IsFormInMod(formId);
    }

    /**
     * The plugin at a form ID's index in the game's lists of the plugins it loaded, whose order is the index. VR's own
     * list has no light plugins, and is off by any plugin FalloutVRESL gives no index; FalloutVRESL keeps lists of both
     * kinds, as flat does. Where it is not installed CommonLib fills those itself, as they are at its first ask. So the
     * plugin found is checked, null where it is not the form's.
     */
    RE::TESFile* pluginAtIndex(RE::TESDataHandler& dataHandler, const std::uint32_t formId)
    {
        const auto index = game::pluginIndexOf(formId);
        const bool light = game::isLightFormId(formId);
        if (const auto vrList = dataHandler.GetVRModData(); vrList && !light && index < vrList->loadedModCount) {
            if (const auto plugin = vrList->loadedMods[index]; defines(plugin, formId)) {
                return plugin;
            }
        }
        if (const auto lists = dataHandler.GetCompiledFileCollection()) {
            const auto& plugins = light ? lists->smallFiles : lists->files;
            if (index < plugins.size() && defines(plugins[index], formId)) {
                return plugins[index];
            }
        }
        return nullptr;
    }
}

namespace f4cf::game
{
    /**
     * A form's plugin and its form ID within it. None for a form no plugin defines: one made as the game runs, or one
     * the game hardcodes, with no record in any file. For the game's loaded data; any thread.
     */
    std::optional<PluginForm> getPluginForm(const RE::TESForm& form)
    {
        if (!form.GetFile(0)) {
            return std::nullopt;
        }
        const auto plugin = findPluginOf(form.formID);
        if (!plugin || plugin->filename[0] == '\0') {
            return std::nullopt;
        }
        return PluginForm{ .plugin = gameTextToUtf8(plugin->filename), .localId = localFormId(form.formID) };
    }

    /**
     * A form by its plugin's file name and its form ID within that plugin, as the load order numbers it now. Null where
     * no such plugin is enabled, or it has no such form. CommonLib's LookupForm is no substitute: on VR without FalloutVRESL it looks in
     * a list of the plugins it fills once, at the first TESDataHandler::GetSingleton call, however early that is.
     */
    RE::TESForm* findForm(const std::string_view plugin, const std::uint32_t localId)
    {
        const auto file = findPlugin(plugin);
        if (!file) {
            return nullptr;
        }
        return RE::TESForm::GetFormByID(file->IsLight() ? lightFormId(file->GetSmallFileCompileIndex(), localId) : fullFormId(file->GetCompileIndex(), localId));
    }

    /**
     * An enabled plugin by its file name, in any case as Windows compares file names; null where none of that name is
     * loaded. The game's list also has the plugins of its Data folder that are not enabled (IsActive() false): they have no
     * index, so a form ID made from one is no form of theirs, and they are skipped.
     */
    RE::TESFile* findPlugin(const std::string_view fileName)
    {
        const auto dataHandler = RE::TESDataHandler::GetSingleton(false);
        if (!dataHandler) {
            return nullptr;
        }
        for (const auto file : dataHandler->files) {
            if (file && file->IsActive() && fileName.size() == std::strlen(file->filename) && _strnicmp(file->filename, fileName.data(), fileName.size()) == 0) {
                return file;
            }
        }
        return nullptr;
    }

    /**
     * The plugin that defines a form, by its form ID's load-order index. Null for a form made as the game runs. Not the
     * form's GetFile(0), the first file with its record, which for a placed reference can be a plugin that edits it.
     * Quick enough for a scan of the load order, and for the game's loaded data: no plugin has its index before. Any
     * thread, on VR once the game thread has called TESDataHandler::GetSingleton(), as FormArrays::copy does.
     */
    RE::TESFile* findPluginOf(const std::uint32_t formId)
    {
        if (isRuntimeFormId(formId)) {
            return nullptr;
        }
        // on VR, true also gets CommonLib the lists it answers light plugins from: FalloutVRESL's, or, without it (Daytripper
        // adds light plugins too), ones CommonLib fills at the first ask with no lock
        const auto dataHandler = RE::TESDataHandler::GetSingleton(isLightFormId(formId));
        if (!dataHandler) {
            return nullptr;
        }
        if (const auto plugin = pluginAtIndex(*dataHandler, formId)) {
            return plugin;
        }
        for (const auto file : dataHandler->files) {
            if (defines(file, formId)) {
                return file;
            }
        }
        return nullptr;
    }

    /**
     * A form's name as the game shows it, in UTF-8; empty for one with none. A placed reference has none of its own: ask
     * for its base object's (GetObjectReference), or GetDisplayFullName for the name the player sees.
     */
    std::string getFormName(const RE::TESForm& form)
    {
        return gameTextToUtf8(RE::TESFullName::GetFullName(form));
    }

    /**
     * The editor IDs of a form's keywords, which the game keeps for keywords; empty for a form that takes none. To ask for
     * one keyword, BGSKeywordForm has HasKeywordID, and HasKeywordString by its editor ID in any case.
     */
    std::vector<std::string> getKeywordEditorIds(const RE::TESForm& form)
    {
        std::vector<std::string> ids;
        if (const auto keywords = form.As<RE::BGSKeywordForm>()) {
            keywords->ForEachKeyword([&](const RE::BGSKeyword* keyword) {
                ids.emplace_back(keyword->formEditorID.c_str());
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        return ids;
    }
}
