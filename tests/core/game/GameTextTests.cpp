#include <catch2/catch_test_macros.hpp>

#include "core/game/GameText.h"

using f4cf::game::gameTextToUtf8;

TEST_CASE("GameText: UTF-8 stays as it is")
{
    CHECK(gameTextToUtf8("Laser Gun") == "Laser Gun");
    CHECK(gameTextToUtf8("Caf\xC3\xA9") == "Caf\xC3\xA9");
    CHECK(gameTextToUtf8("").empty());
}

TEST_CASE("GameText: anything else is read as Windows-1252")
{
    // é in Latin-1's upper half, and the right single quote and the euro sign of its 0x80 to 0x9F
    CHECK(gameTextToUtf8("Caf\xE9") == "Caf\xC3\xA9");
    CHECK(gameTextToUtf8("Grognak\x92s") == "Grognak\xE2\x80\x99s");
    CHECK(gameTextToUtf8("\x80") == "\xE2\x82\xAC");
    // a lead byte cut short is no UTF-8
    CHECK(gameTextToUtf8("a\xC3") == "a\xC3\x83");
}

TEST_CASE("GameText: one byte that is not UTF-8 has the whole text read as Windows-1252")
{
    // a UTF-8 é beside a Windows-1252 one: each byte of the first is read as a character
    CHECK(gameTextToUtf8("\xC3\xA9 \xE9") == "\xC3\x83\xC2\xA9 \xC3\xA9");
    // a byte Windows-1252 leaves unused
    CHECK(gameTextToUtf8("\x81") == "\xEF\xBF\xBD");
}

TEST_CASE("GameText: UTF-8 of three and four bytes stays as it is")
{
    CHECK(gameTextToUtf8("\xE6\xAD\xA6\xE5\x99\xA8") == "\xE6\xAD\xA6\xE5\x99\xA8");
    CHECK(gameTextToUtf8("\xF0\x9F\x94\xAB") == "\xF0\x9F\x94\xAB");
}
