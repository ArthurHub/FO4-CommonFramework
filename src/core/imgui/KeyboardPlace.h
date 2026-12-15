#pragma once

#include <cstdint>

// Where the framework's VR keyboard opens for a text field, as the field tells it.
namespace f4cf::imgui
{
    void setItemKeyboardBelow();

    namespace internal
    {
        bool keyboardBelowOf(std::uint32_t field);
    }
}
