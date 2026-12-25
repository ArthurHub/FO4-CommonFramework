#include "ConditionLines.h"

#include <array>
#include <format>

namespace f4cf::game
{
    /**
     * Whether a form's conditions hold as a whole, from each line's check, as the game combines them: each run of lines
     * tied by `orNext` holds where one of them does, and every run has to; none is true. A line not evaluated leaves the
     * whole so only where the others do not settle it.
     */
    ConditionResult conditionsResult(const std::span<const ConditionLine> lines, const std::span<const ConditionCheck> checks)
    {
        auto whole = ConditionResult::True;
        auto run = ConditionResult::False;
        for (std::size_t place = 0; place < lines.size(); ++place) {
            const auto result = place < checks.size() ? checks[place].result : ConditionResult::NotEvaluated;
            if (result == ConditionResult::True || run == ConditionResult::False) {
                run = result;
            }
            if (lines[place].orNext && place + 1 < lines.size()) {
                continue;
            }
            if (run == ConditionResult::False) {
                return ConditionResult::False;
            }
            if (run == ConditionResult::NotEvaluated) {
                whole = run;
            }
            run = ConditionResult::False;
        }
        return whole;
    }

    /**
     * A comparison as it is written, by the game's number of it (ENUM_COMPARISON_CONDITION); "?" for one it has not.
     */
    std::string_view conditionComparison(const std::size_t comparison)
    {
        constexpr std::array<std::string_view, 6> COMPARISONS{ "==", "!=", ">", ">=", "<", "<=" };
        return comparison < COMPARISONS.size() ? COMPARISONS[comparison] : std::string_view("?");
    }

    /**
     * A parameter as text: a number as it is, a text in quotes, a form by its name, its form ID where it has none.
     */
    std::string conditionValueText(const ConditionValue& value)
    {
        switch (value.kind) {
        case ConditionValue::Kind::Whole:
            return std::to_string(value.whole);
        case ConditionValue::Kind::Decimal:
            return std::format("{:g}", value.decimal);
        case ConditionValue::Kind::Text:
            return "\"" + value.text + "\"";
        case ConditionValue::Kind::Form:
            return value.text.empty() ? std::format("{:08X}", value.formId) : value.text;
        }
        return {};
    }

    /**
     * A condition as text, "GetIsID(Sturges) == 1"; what it is asked of is not in it.
     */
    std::string conditionText(const ConditionLine& line)
    {
        std::string parameters;
        for (const auto& parameter : line.parameters) {
            parameters += (parameters.empty() ? "" : ", ") + conditionValueText(parameter);
        }
        return std::format("{}{} {} {}", line.function, parameters.empty() ? "" : "(" + parameters + ")", line.comparison, conditionValueText(line.value));
    }

    /**
     * GetEventData's first parameter taken apart: the function it asks of the event's data in the low 16 bits, and in the
     * high ones the two letters of the member it asks it of ("K1", "L2"), as xEdit names both.
     */
    std::vector<ConditionValue> eventDataParameters(const std::uint32_t packed)
    {
        constexpr std::array<std::string_view, 5> FUNCTIONS{ "GetIsID", "IsInList", "GetValue", "HasKeyword", "GetItemValue" };
        const auto function = packed & 0xFFFF;
        std::vector<ConditionValue> parameters;
        if (function < FUNCTIONS.size()) {
            parameters.push_back({ .kind = ConditionValue::Kind::Text, .text = std::string(FUNCTIONS[function]) });
        } else {
            parameters.push_back({ .whole = static_cast<std::int32_t>(function) });
        }
        const std::string member{ static_cast<char>(packed >> 16 & 0xFF), static_cast<char>(packed >> 24 & 0xFF) };
        parameters.push_back({ .kind = ConditionValue::Kind::Text, .text = member });
        return parameters;
    }
}
