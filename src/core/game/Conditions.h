#pragma once

#include <vector>

#include "ConditionLines.h"

// The conditions a form carries, read as lines. Only read: nothing here evaluates one.
namespace f4cf::game
{
    std::vector<ConditionLine> readConditions(const RE::TESCondition& condition);
}
