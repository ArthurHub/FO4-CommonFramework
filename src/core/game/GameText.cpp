#include "GameText.h"

#include <array>
#include <cstdint>

namespace
{
    // Windows-1252's 0x80 to 0x9F, where it differs from Latin-1; its five unused bytes are U+FFFD
    // clang-format off
    constexpr std::array<char16_t, 32> CP1252_HIGH{
        0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD,
        0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178,
    };
    // clang-format on

    /**
     * Whether a text is valid UTF-8: each lead byte followed by its continuation bytes, with no overlong two-byte form
     * and no lead byte past F4.
     */
    bool isUtf8(const std::string_view text)
    {
        std::size_t i = 0;
        while (i < text.size()) {
            const auto lead = static_cast<unsigned char>(text[i]);
            std::size_t more = 0;
            if (lead < 0x80) {
                ++i;
                continue;
            }
            if (lead >= 0xC2 && lead <= 0xDF) {
                more = 1;
            } else if ((lead & 0xF0) == 0xE0) {
                more = 2;
            } else if (lead >= 0xF0 && lead <= 0xF4) {
                more = 3;
            } else {
                return false;
            }
            if (i + more >= text.size()) {
                return false;
            }
            for (std::size_t k = 1; k <= more; ++k) {
                if ((static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80) {
                    return false;
                }
            }
            i += more + 1;
        }
        return true;
    }

    /**
     * Appends a character of the Basic Multilingual Plane as UTF-8, which every Windows-1252 one is in.
     */
    void appendUtf8(std::string& out, const char32_t c)
    {
        if (c < 0x80) {
            out.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (c >> 6)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xE0 | (c >> 12)));
            out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
}

namespace f4cf::game
{
    /**
     * A text of the game's data (a name, a description, a plugin's file name) as UTF-8, which ImGui, JSON and files take:
     * as it is where it is UTF-8 already, as many translated plugins are, else read as Windows-1252, the code page of the
     * English game's plugins. The game does not say which a text is in. Any thread.
     */
    std::string gameTextToUtf8(const std::string_view text)
    {
        if (isUtf8(text)) {
            return std::string(text);
        }
        std::string out;
        out.reserve(text.size() + text.size() / 2);
        for (const char ch : text) {
            const auto byte = static_cast<unsigned char>(ch);
            appendUtf8(out, byte >= 0x80 && byte < 0xA0 ? CP1252_HIGH[byte - 0x80] : static_cast<char32_t>(byte));
        }
        return out;
    }
}
