#pragma once

#include <string>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    std::string gameTextToUtf8(std::string_view text);
}
