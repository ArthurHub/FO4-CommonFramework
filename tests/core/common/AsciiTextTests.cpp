#include <catch2/catch_test_macros.hpp>

#include "core/common/AsciiText.h"

using namespace f4cf::common;

TEST_CASE("AsciiText: ASCII letters go to lower case, and other bytes stay")
{
    CHECK(toLower('A') == 'a');
    CHECK(toLower('Z') == 'z');
    CHECK(toLower('@') == '@');
    CHECK(toLower('[') == '[');
    CHECK(lowered("Hello World 42") == "hello world 42");
    CHECK(lowered("\xC3\x89T\xC3\x89") == "\xC3\x89t\xC3\x89");
    CHECK(lowered("").empty());
}

TEST_CASE("AsciiText: two texts are equal ignoring the case of their ASCII letters")
{
    CHECK(equalIgnoringCase("dn_PowerArmor_T45", "DN_powerarmor_t45"));
    CHECK(equalIgnoringCase("", ""));
    CHECK_FALSE(equalIgnoringCase("Pause", "Paus"));
    CHECK_FALSE(equalIgnoringCase("Paus", "Pause"));
    CHECK_FALSE(equalIgnoringCase("@", "`"));
    CHECK_FALSE(equalIgnoringCase("\xC3\x89", "\xC3\xA9"));
}

TEST_CASE("AsciiText: a text without the whitespace around it")
{
    CHECK(trimmed("  two words \t") == "two words");
    CHECK(trimmed("\r\n\v\ftext\r\n") == "text");
    CHECK(trimmed("text") == "text");
    CHECK(trimmed(" \t\r\n").empty());
    CHECK(trimmed("").empty());

    constexpr std::string_view TEXT = " a ";
    CHECK(trimmed(TEXT).data() == TEXT.data() + 1);
}
