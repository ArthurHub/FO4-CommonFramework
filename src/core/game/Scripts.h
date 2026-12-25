#pragma once

#include <cstddef>
#include <vector>

#include "ScriptValues.h"

// The Papyrus scripts attached to a form, with their variables and properties as they are now. Game thread only.
namespace f4cf::game
{
    std::vector<AttachedScript> readAttachedScripts(const RE::TESForm& form, std::size_t mostElements = 3);
}
