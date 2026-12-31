#pragma once

#include <algorithm>
#include <string>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::common
{
    /**
     * An ASCII letter in lower case. Any other byte is as it is, so UTF-8 text stays whole.
     */
    constexpr char toLower(const char c)
    {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }

    /**
     * A copy of the text with its ASCII letters in lower case.
     */
    inline std::string lowered(const std::string_view text)
    {
        std::string lower(text);
        std::ranges::transform(lower, lower.begin(), toLower);
        return lower;
    }

    /**
     * Whether two texts are the same but for the case of their ASCII letters.
     */
    constexpr bool equalIgnoringCase(const std::string_view a, const std::string_view b)
    {
        return std::ranges::equal(a, b, {}, toLower, toLower);
    }

    /**
     * The text without the spaces, tabs and line breaks around it: a view into the text given, which has to outlive it.
     */
    constexpr std::string_view trimmed(const std::string_view text)
    {
        constexpr std::string_view WHITESPACE = " \t\r\n\v\f";
        const auto first = text.find_first_not_of(WHITESPACE);
        return first == std::string_view::npos ? std::string_view() : text.substr(first, text.find_last_not_of(WHITESPACE) - first + 1);
    }
}
