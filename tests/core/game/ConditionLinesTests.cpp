#include <utility>
#include <vector>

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

TEST_CASE("ConditionLines: runs of lines tied by or, each of which has to hold")
{
    constexpr auto NO = ConditionResult::False;
    constexpr auto YES = ConditionResult::True;
    constexpr auto UNKNOWN = ConditionResult::NotEvaluated;
    // each a result and whether the next line is tied to it
    const auto whole = [](const std::vector<std::pair<ConditionResult, bool>>& conditions) {
        std::vector<ConditionLine> lines;
        std::vector<ConditionCheck> checks;
        for (const auto& [result, orNext] : conditions) {
            lines.push_back({ .orNext = orNext });
            checks.push_back({ .result = result });
        }
        return conditionsResult(lines, checks);
    };

    CHECK(whole({}) == YES);
    CHECK(whole({ { YES, false }, { YES, false } }) == YES);
    CHECK(whole({ { YES, false }, { NO, false } }) == NO);
    CHECK(whole({ { NO, true }, { YES, false }, { YES, false } }) == YES);
    CHECK(whole({ { YES, false }, { NO, true }, { NO, false } }) == NO);
    // the last line's or has no next
    CHECK(whole({ { NO, false }, { YES, true } }) == NO);
    CHECK(whole({ { YES, true } }) == YES);

    // one not evaluated: settled by another of its run, or by a run that does not hold
    CHECK(whole({ { UNKNOWN, true }, { YES, false } }) == YES);
    CHECK(whole({ { YES, true }, { UNKNOWN, false } }) == YES);
    CHECK(whole({ { NO, true }, { UNKNOWN, false } }) == UNKNOWN);
    CHECK(whole({ { UNKNOWN, true }, { NO, false } }) == UNKNOWN);
    CHECK(whole({ { UNKNOWN, false }, { YES, false } }) == UNKNOWN);
    CHECK(whole({ { UNKNOWN, false }, { NO, false } }) == NO);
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
