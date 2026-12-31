#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

namespace f4cf::common
{
    /**
     * What a game call site holds before a hook patches it.
     */
    enum class CallSiteState : std::uint8_t
    {
        // not the call we expect; nothing may be written
        Invalid,
        // the engine's own call, straight to the function
        Untouched,
        // already redirected by another plugin's hook of the same call, which the patch chains onto
        AlreadyHooked,
    };

    struct CallSite
    {
        CallSiteState state = CallSiteState::Invalid;
        // where the call lands now: the function, or the hook already there
        std::uintptr_t target = 0;
    };

    CallSite inspectCallSite(std::uintptr_t callsite, std::uintptr_t function, std::string_view hookName);

    std::string describeHookOwner(std::uintptr_t target);

    bool writeCallHook(std::uintptr_t callsite, std::uintptr_t function, std::uintptr_t hook, std::uintptr_t& original, std::string_view hookName,
        std::span<const std::uint8_t> functionPrologue = {});

    /**
     * The same with the hook and `original` as the function pointers they are, which must be of one type.
     */
    template <class R, class... Args>
    bool writeCallHook(const std::uintptr_t callsite, const std::uintptr_t function, R (*hook)(Args...), std::type_identity_t<R (*)(Args...)>& original,
        const std::string_view hookName, const std::span<const std::uint8_t> functionPrologue = {})
    {
        return writeCallHook(callsite, function, reinterpret_cast<std::uintptr_t>(hook), reinterpret_cast<std::uintptr_t&>(original), hookName, functionPrologue);
    }

    // Internal: what the call and function-start hooks share
    namespace detail
    {
        std::uintptr_t putInTrampoline(std::span<const std::uint8_t> bytes);
        bool isInsideGameImage(std::uintptr_t address);
        bool isExecutableMemory(std::uintptr_t address, std::size_t length);
    }
}
