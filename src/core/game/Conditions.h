#pragma once

#include <vector>

#include "ConditionLines.h"

// The conditions a form carries: read as lines, and evaluated now, line by line.
namespace f4cf::game
{
    /**
     * What a form's conditions are asked of, as the game asks them: the subject, the target, the form that carries them,
     * whose quest and package data they may name, and the event that runs them. Any may be null.
     */
    struct ConditionScope
    {
        RE::TESObjectREFR* subject = nullptr;
        RE::TESObjectREFR* target = nullptr;
        const RE::TESForm* owner = nullptr;
        const RE::BGSStoryEvent* event = nullptr;
    };

    /**
     * A form's conditions evaluated: the lines, each with its check in the same place, and whether they hold as a whole.
     */
    struct CheckedConditions
    {
        std::vector<ConditionLine> lines;
        std::vector<ConditionCheck> checks;
        ConditionResult result = ConditionResult::True;
    };

    std::vector<ConditionLine> readConditions(const RE::TESCondition& condition);
    CheckedConditions checkConditions(const RE::TESCondition& condition, const ConditionScope& scope);
    CheckedConditions uncheckedConditions(const RE::TESCondition& condition, ConditionNeed needs);
    ConditionScope getPackageScope(RE::Actor& actor);
    ConditionScope getEffectScope(const RE::ActiveEffect& effect);
}
