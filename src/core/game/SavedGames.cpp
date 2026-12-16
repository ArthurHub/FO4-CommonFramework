#include "SavedGames.h"

#include <filesystem>
#include <format>
#include <system_error>

#include "Console.h"
#include "GameUtils.h"
#include "core/config/ConfigBase.h"

namespace
{
    constexpr auto SAVE_EXTENSION = ".fos";

    /**
     * The folder of the game's saves: `sLocalSavePath` of the INI under the game's folder of My Games, `Saves\` by
     * default. With Mod Organizer's saves of a profile it is another one, `__MO_Saves\`.
     */
    std::filesystem::path savesFolder()
    {
        std::string folder = "Saves\\";
        if (const auto setting = f4cf::game::getIniSetting("sLocalSavePath:General");
            setting && setting->GetType() == RE::Setting::SETTING_TYPE::kString && !setting->GetString().empty()) {
            folder = setting->GetString();
        }
        return std::filesystem::path(f4cf::config::myGamesPath()) / folder;
    }

    /**
     * Whether the saves folder has a save of the file name, its case ignored, as Windows does.
     */
    bool hasSaveFile(const std::string_view file)
    {
        const auto name = std::string(file) + SAVE_EXTENSION;
        std::error_code error;
        return std::filesystem::exists(savesFolder() / std::u8string(name.begin(), name.end()), error);
    }
}

namespace f4cf::game
{
    /**
     * The file names of the saves in the saves folder, read from the disk now: every character's, which playerIdOf tells
     * apart. None, logged, where the folder cannot be read.
     */
    std::vector<std::string> getSaveFiles()
    {
        const auto folder = savesFolder();
        std::vector<std::string> files;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
            if (entry.path().extension() == SAVE_EXTENSION) {
                const auto stem = entry.path().stem().u8string();
                files.emplace_back(stem.begin(), stem.end());
            }
        }
        if (error) {
            logger::warn("The saves folder {} cannot be read: {}", folder.string(), error.message());
        }
        return files;
    }

    /**
     * The loaded character's player ID, by which the game tells whose a save is, as a save's file name has it
     * (playerIdText): BGSSaveLoadManager's currentPlayerID, checked in VR against the game's save names. Empty where
     * there is none yet.
     */
    std::string getPlayerId()
    {
        const auto manager = RE::BGSSaveLoadManager::GetSingleton();
        return playerIdText(manager ? manager->currentPlayerID : 0);
    }

    /**
     * Makes a save of the name, cleaned (cleanSaveName), with the console's `save`; a name whose file is there already
     * gets " 2", " 3", so no save is written over. None for a name with nothing left. The game saves on a later frame,
     * and drops it behind a message box without a word: it is made once ModBase::onGameSaved gives its file. It saves in
     * Survival too, where the game has the player save only in a bed.
     */
    std::optional<NamedSave> saveGame(const std::string_view name)
    {
        const auto cleaned = cleanSaveName(name);
        if (cleaned.empty()) {
            return std::nullopt;
        }
        const auto playerId = getPlayerId();
        NamedSave save{ .name = cleaned, .file = saveFileName(cleaned, playerId) };
        for (int number = 2; hasSaveFile(save.file); ++number) {
            save.name = std::format("{} {}", cleaned, number);
            save.file = saveFileName(save.name, playerId);
        }
        logger::info("Save the game as '{}'", save.file);
        console::executeCommand(std::format("save \"{}\"", save.file));
        return save;
    }

    /**
     * Loads a save by its file's name with the console's `load`, which the game runs on a later frame: a load run in
     * place, from a frame's work, can hang the game. False where the saves folder has no such save, or a game menu takes
     * the input, as the game drops a load behind a message box without a word.
     */
    bool loadGame(const std::string_view file)
    {
        if (!hasSaveFile(file) || isGameMenuTakingInput()) {
            return false;
        }
        logger::info("Load the save '{}'", file);
        console::executeCommand(std::format("load \"{}\"", file));
        return true;
    }
}
