#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

// A form's conditions as lines a mod can show, as the Creation Kit lists them: Conditions.h reads them from the game.
namespace f4cf::game
{
    /**
     * A condition's parameter, or what it compares with: a number, a text, or a form with its name, which is empty where
     * the form has none.
     */
    struct ConditionValue
    {
        enum class Kind : std::uint8_t
        {
            Whole,
            Decimal,
            Text,
            Form,
        };

        Kind kind = Kind::Whole;
        std::int32_t whole = 0;
        float decimal = 0.0f;
        // a text, or a form's name
        std::string text;
        std::uint32_t formId = 0;
    };

    /**
     * What a condition is asked of (CONDITIONITEMOBJECT), in the game's order.
     */
    enum class ConditionSubject : std::uint8_t
    {
        Self,
        Target,
        Reference,
        CombatTarget,
        LinkedReference,
        QuestAlias,
        PackageData,
        EventData,
        CommandTarget,
        EventCameraReference,
        MyKiller,
    };

    /**
     * One condition: a function of the game's, asked of a subject, with its parameters, compared with a value. `orNext`
     * ties it to the next one: a run of lines tied so holds where one of them does, and each run has to hold.
     */
    struct ConditionLine
    {
        std::string function;
        std::vector<ConditionValue> parameters;
        // "==", "!=", ">", ">=", "<" or "<="
        std::string_view comparison;
        ConditionValue value;
        ConditionSubject subject = ConditionSubject::Self;
        // the reference asked, for ConditionSubject::Reference
        ConditionValue reference;
        // the subject and the target take each other's place
        bool swapped = false;
        bool orNext = false;
    };

    /**
     * Whether a condition holds now, or a list of them; NotEvaluated where that takes what is not at hand.
     */
    enum class ConditionResult : std::uint8_t
    {
        False,
        True,
        NotEvaluated,
    };

    /**
     * What a condition that is not evaluated needs and has not: a quest's alias, a package's data, an event's data, a
     * function the game evaluates, or what a perk's entry point is given as it fires: a weapon, an item, a target.
     */
    enum class ConditionNeed : std::uint8_t
    {
        None,
        QuestAlias,
        PackageData,
        EventData,
        Function,
        EntryPoint,
    };

    /**
     * A condition's line evaluated: its result, and what it needs where it has none.
     */
    struct ConditionCheck
    {
        ConditionResult result = ConditionResult::NotEvaluated;
        ConditionNeed needs = ConditionNeed::None;
    };

    ConditionResult conditionsResult(std::span<const ConditionLine> lines, std::span<const ConditionCheck> checks);
    std::string_view conditionComparison(std::size_t comparison);
    std::string conditionValueText(const ConditionValue& value);
    std::string conditionText(const ConditionLine& line);
    std::vector<ConditionValue> eventDataParameters(std::uint32_t packed);
}
