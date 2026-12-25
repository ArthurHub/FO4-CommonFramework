#pragma once

#include <functional>

#include "SaveHolds.h"

namespace f4cf::game
{
    HoldSteps heldKeywordSteps(std::function<RE::Actor*()> actor, RE::BGSKeyword* keyword);
}
