#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace f4cf::common
{
    std::uintptr_t vtableOf(const void* object);

    bool writeVtableHook(std::uintptr_t vtable, std::size_t slot, std::uintptr_t hook, std::uintptr_t& original, std::string_view hookName);

    /**
     * The same with the hook and `original` as the function pointers they are, which must be of one type.
     */
    template <class R, class... Args>
    bool writeVtableHook(const std::uintptr_t vtable, const std::size_t slot, R (*hook)(Args...), std::type_identity_t<R (*)(Args...)>& original, const std::string_view hookName)
    {
        return writeVtableHook(vtable, slot, reinterpret_cast<std::uintptr_t>(hook), reinterpret_cast<std::uintptr_t&>(original), hookName);
    }
}
