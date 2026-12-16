#include <catch2/catch_test_macros.hpp>

#include <string>

#include "core/game/SaveNames.h"

using namespace f4cf::game;

TEST_CASE("SaveNames: a name loses what a file name cannot hold, and its spaces at the ends")
{
    CHECK(cleanSaveName("Combat test") == "Combat test");
    CHECK(cleanSaveName(R"( My "best": a/b\c*?<>|  )") == "My best abc");
    CHECK(cleanSaveName("tab\there") == "tabhere");
    CHECK(cleanSaveName(R"( "?" )").empty());
}

TEST_CASE("SaveNames: each '-' and '_' is a space, as the game reads the player ID after the first of them")
{
    CHECK(cleanSaveName("Before-fight_2") == "Before fight 2");
    CHECK(cleanSaveName("Raiders - wave 3") == "Raiders wave 3");
    CHECK(cleanSaveName("__test__") == "test");
    CHECK(cleanSaveName(" - _ ").empty());
}

TEST_CASE("SaveNames: a name is cut at the most characters asked for, counted in UTF-8")
{
    const std::string fifty(50, 'a');
    CHECK(cleanSaveName(fifty, 40) == std::string(40, 'a'));

    CHECK(cleanSaveName(fifty) == fifty);
    // the space the cut leaves at the end goes
    CHECK(cleanSaveName("Combat test", 7) == "Combat");

    // é is two bytes and one character
    std::string accented;
    for (int i = 0; i < 45; ++i) {
        accented += "\xC3\xA9";
    }
    CHECK(cleanSaveName(accented, 40).size() == 80);
}

TEST_CASE("SaveNames: a player ID is written as the game's save names have it")
{
    CHECK(playerIdText(0x26BDD57B) == "26BDD57B");
    CHECK(playerIdText(0x9D5A0EC) == "09D5A0EC");
    CHECK(playerIdText(0).empty());
    // the flags as the game's save names have them: S for Survival (bit 33), M for modded (bit 32)
    CHECK(playerIdText(0x82A3938Dull | (1ull << 33)) == "82A3938DS");
    CHECK(playerIdText(0x810179F0ull | (1ull << 32)) == "810179F0M");
    CHECK(playerIdText(0x810179F0ull | (3ull << 32)) == "810179F0SM");
}

TEST_CASE("SaveNames: a save file is named with the character's player ID, the name alone with none")
{
    CHECK(saveFileName("Combat test", "8B197FC5") == "Combat test (_8B197FC5)");
    CHECK(saveFileName("Combat test", "82A3938DS") == "Combat test (_82A3938DS)");
    CHECK(saveFileName("Combat test", "") == "Combat test");
}

TEST_CASE("SaveNames: a save's name is its file's without the player ID")
{
    CHECK(saveNameOf("Combat test (_8B197FC5)") == "Combat test");
    CHECK(saveNameOf("Combat test (_82A3938DS)") == "Combat test");
    CHECK(saveNameOf("Combat test (_810179F0SM)") == "Combat test");
    CHECK(saveNameOf("Combat test") == "Combat test");
    CHECK(saveNameOf("Combat test (_notanid)") == "Combat test (_notanid)");
    CHECK(saveNameOf("Combat test (_8B197FC5X)") == "Combat test (_8B197FC5X)");
    CHECK(saveNameOf(saveFileName("Raiders (wave 2)", "8B197FC5")) == "Raiders (wave 2)");
}

TEST_CASE("SaveNames: a file's player ID is read after its first '-' or '_', in the game's own names too")
{
    CHECK(playerIdOf("Save7_1CC73EC2_61646F6E6973_Commonwealth_000046_20261129000606_1_2") == "1CC73EC2");
    CHECK(playerIdOf("Autosave1_09D5A0EC__SanctuaryHillsWorld_000001_20260914215042_1_2") == "09D5A0EC");
    // Survival, modded, and both, also with no character name after the flags
    CHECK(playerIdOf("Autosave1_82A3938DS_SanctuaryHillsWorld_000003_20241230013539_1_2") == "82A3938DS");
    CHECK(playerIdOf("Autosave1_810179F0M_SanctuaryHillsWorld_000001_20250606191407_1_2") == "810179F0M");
    CHECK(playerIdOf("Autosave1_AAEB1A36SM417274687572_Commonwealth_051705_20170415122802_36_2") == "AAEB1A36SM");
    CHECK(playerIdOf(saveFileName("Raiders (wave 2)", "82A3938DS")) == "82A3938DS");

    CHECK(playerIdOf("Combat test").empty());
    CHECK(playerIdOf("Combat_test").empty());
    CHECK(playerIdOf("Combat test_").empty());
    CHECK(playerIdOf("Save1_8B197FC").empty());
    CHECK(playerIdOf("").empty());
}
