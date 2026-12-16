#include "SaveNames.h"

#include <algorithm>
#include <format>

namespace
{
    /**
     * The player ID a text starts with, as playerIdText writes it: 8 hex digits, then S, then M, each flag or none.
     * Empty where it starts with none.
     */
    std::string_view leadingPlayerId(const std::string_view text)
    {
        constexpr std::size_t DIGITS = 8;
        const auto digits = text.substr(0, DIGITS);
        if (digits.size() < DIGITS || digits.find_first_not_of("0123456789ABCDEF") != std::string_view::npos) {
            return {};
        }
        auto length = DIGITS;
        for (const char flag : { 'S', 'M' }) {
            if (text.substr(length).starts_with(flag)) {
                ++length;
            }
        }
        return text.substr(0, length);
    }
}

namespace f4cf::game
{
    /**
     * A save's name as the console's `save "<name>"` and a file name take it: without the characters a Windows file
     * name cannot hold (`"\/:*?<>|`) or control characters, each '-' and '_' a space, as the game reads the player ID
     * after the first of them (saveFileName), runs of spaces one, at most `maxCharacters` UTF-8 characters, and without
     * the spaces at its ends. Empty when nothing is left.
     */
    std::string cleanSaveName(const std::string_view name, const std::size_t maxCharacters)
    {
        std::string clean;
        clean.reserve(name.size());
        std::size_t characters = 0;
        for (const char c : name) {
            const auto byte = static_cast<unsigned char>(c);
            if (byte < 0x20 || byte == 0x7F || std::string_view(R"("\/:*?<>|)").find(c) != std::string_view::npos) {
                continue;
            }
            const char kept = c == '-' || c == '_' ? ' ' : c;
            if (kept == ' ' && !clean.empty() && clean.back() == ' ') {
                continue;
            }
            // a byte that is not a UTF-8 continuation starts a character
            if ((byte & 0xC0) != 0x80 && ++characters > maxCharacters) {
                break;
            }
            clean.push_back(kept);
        }
        const auto first = clean.find_first_not_of(' ');
        if (first == std::string::npos) {
            return {};
        }
        return clean.substr(first, clean.find_last_not_of(' ') - first + 1);
    }

    /**
     * A named save's file name, which carries the character's player ID so the game knows the character when it loads:
     * "Combat test (_8B197FC5)", the name alone with no ID. The game reads the ID after the name's first '-' or '_'
     * (GetPlayerIDFromFileName, VR 0x140D3D020), so a name has neither (cleanSaveName); it shows the whole file name in
     * its Load menu, as it does for any name not starting with Save, Autosave, Quicksave or Exitsave.
     */
    std::string saveFileName(const std::string_view name, const std::string_view playerId)
    {
        return playerId.empty() ? std::string(name) : std::format("{} (_{})", name, playerId);
    }

    /**
     * A save's name from its file's, without the " (_<player ID>)" saveFileName adds; any other file name as it is.
     */
    std::string saveNameOf(const std::string_view file)
    {
        const auto open = file.rfind(" (_");
        if (open == std::string_view::npos || !file.ends_with(')')) {
            return std::string(file);
        }
        const auto id = file.substr(open + 3, file.size() - open - 4);
        return std::string(!id.empty() && leadingPlayerId(id) == id ? file.substr(0, open) : file);
    }

    /**
     * A player ID as the game's save names write it and the game reads it back (TranslateFileIDToPlayerID, VR
     * 0x140D3CB10): its low 32 bits as 8 hex digits in capitals, then S where bit 33 (a Survival character) and M where
     * bit 32 (a modded one) are set, in that order ("82A3938DS"); empty for none.
     */
    std::string playerIdText(const std::uint64_t playerId)
    {
        if (playerId == 0) {
            return {};
        }
        constexpr std::uint64_t MODDED = 1ull << 32;
        constexpr std::uint64_t SURVIVAL = 1ull << 33;
        return std::format("{:08X}{}{}", playerId & 0xFFFFFFFFull, (playerId & SURVIVAL) ? "S" : "", (playerId & MODDED) ? "M" : "");
    }

    /**
     * The player ID in a save's file name, the game's own ("Save3_82A3938DS_...") or saveFileName's, read where the game
     * reads it, after the first '-' or '_'. Empty where it has none, as a save made in the console with a name alone.
     */
    std::string playerIdOf(const std::string_view file)
    {
        const auto mark = file.find_first_of("-_");
        return mark == std::string_view::npos ? std::string() : std::string(leadingPlayerId(file.substr(mark + 1)));
    }
}
