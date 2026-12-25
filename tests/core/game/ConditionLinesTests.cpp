#include <catch2/catch_test_macros.hpp>

#include "core/game/ConditionLines.h"

using namespace f4cf::game;
using Kind = ConditionValue::Kind;

TEST_CASE("ConditionLines: a condition is its function, its parameters, the comparison and the value")
{
    CHECK(conditionText({ .function = "GetIsID",
              .parameters = { { .kind = Kind::Form, .text = "Sturges", .formId = 0x0001A4D7 } },
              .comparison = "==",
              .value = { .kind = Kind::Decimal, .decimal = 1.0f } }) == "GetIsID(Sturges) == 1");
    CHECK(conditionText({ .function = "GetLevel", .comparison = ">=", .value = { .kind = Kind::Decimal, .decimal = 12.5f } }) == "GetLevel >= 12.5");
    CHECK(conditionText({ .function = "GetStageDone",
              .parameters = { { .kind = Kind::Form, .formId = 0x000229EB }, { .whole = 40 } },
              .comparison = "!=",
              .value = { .kind = Kind::Form, .text = "MyGlobal", .formId = 0x800 } }) == "GetStageDone(000229EB, 40) != MyGlobal");
}

TEST_CASE("ConditionLines: the comparisons in the game's order, and one it has not")
{
    CHECK(conditionComparison(0) == "==");
    CHECK(conditionComparison(3) == ">=");
    CHECK(conditionComparison(5) == "<=");
    CHECK(conditionComparison(6) == "?");
}

TEST_CASE("ConditionLines: GetEventData's first parameter is a function and a member of the event")
{
    // HasKeyword, of 'K1'
    const auto parameters = eventDataParameters(0x314B0003);
    REQUIRE(parameters.size() == 2);
    CHECK(parameters[0].text == "HasKeyword");
    CHECK(parameters[1].text == "K1");
    CHECK(eventDataParameters(0x314C0009)[0].whole == 9);
}
