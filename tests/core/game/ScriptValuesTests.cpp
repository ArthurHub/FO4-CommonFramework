#include <catch2/catch_test_macros.hpp>

#include "core/game/ScriptValues.h"

using namespace f4cf::game;

TEST_CASE("ScriptValues: the variable behind an auto property has the property's name, one of the script's own none")
{
    CHECK(scriptPropertyOf("::Count_var") == "Count");
    CHECK(scriptPropertyOf("::My_Var_var") == "My_Var");
    CHECK(scriptPropertyOf("count").empty());
    CHECK(scriptPropertyOf("::temp1").empty());
    CHECK(scriptPropertyOf("count_var").empty());
    CHECK(scriptPropertyOf("::_var").empty());
    CHECK(scriptPropertyOf("").empty());
}

TEST_CASE("ScriptValues: a handle is a form's, an alias's of a quest, a part of a form's, or of nothing")
{
    CHECK(scriptOwnerOf(0x0000FFFF0001A4D8) == ScriptOwner{ .formId = 0x0001A4D8 });
    CHECK(scriptOwnerOf(0x0000000300229EE7) == ScriptOwner{ .formId = 0x00229EE7, .aliasId = 3 });
    CHECK(scriptOwnerOf(0x0001000500000014) == ScriptOwner{ .formId = 0x14, .part = true });
    CHECK_FALSE(scriptOwnerOf(0x0000FFFF00000000));
    CHECK_FALSE(scriptOwnerOf(0));
}
