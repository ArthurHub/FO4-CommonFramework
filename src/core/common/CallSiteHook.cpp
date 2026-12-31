#include "CallSiteHook.h"

#include <array>
#include <atomic>
#include <cstring>
#include <limits>
#include <utility>

#include <windows.h>

#include "HookBytes.h"

namespace f4cf::common
{
    namespace
    {
        constexpr std::uint8_t CALL_REL32_OPCODE = 0xE8;
        constexpr std::size_t CALL_REL32_LENGTH = 5;

        /**
         * Points the call at `target`, which must be within 2 GB of it. The offset is one 4-byte store, so a thread
         * running the call takes it to the old target or the new one, unless the offset lies across a cache line.
         */
        bool redirectCall(const std::uintptr_t callsite, const std::uintptr_t target)
        {
            auto* const at = reinterpret_cast<void*>(callsite + 1);
            const auto offset = static_cast<std::int32_t>(static_cast<std::intptr_t>(target - (callsite + CALL_REL32_LENGTH)));
            DWORD protection = 0;
            if (!VirtualProtect(at, sizeof(offset), PAGE_EXECUTE_READWRITE, &protection)) {
                return false;
            }
            std::atomic_thread_fence(std::memory_order_release);
            *static_cast<volatile std::int32_t*>(at) = offset;
            VirtualProtect(at, sizeof(offset), protection, &protection);
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(callsite), CALL_REL32_LENGTH);
            return true;
        }

        /**
         * Whether a call at the site reaches the target with its 4-byte offset.
         */
        bool isInReach(const std::uintptr_t callsite, const std::uintptr_t target)
        {
            const auto distance = static_cast<std::intptr_t>(target - (callsite + CALL_REL32_LENGTH));
            return distance >= (std::numeric_limits<std::int32_t>::min)() && distance <= (std::numeric_limits<std::int32_t>::max)();
        }
    }

    namespace detail
    {
        /**
         * Whether the game executable's image contains the address. REL::Module exposes the base but
         * not the size, so the size comes from the image's own PE headers.
         */
        bool isInsideGameImage(const std::uintptr_t address)
        {
            const std::uintptr_t base = REL::Module::get().base();
            const auto* dosHeader = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            const auto* ntHeaders = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dosHeader->e_lfanew);
            return address >= base && address < base + ntHeaders->OptionalHeader.SizeOfImage;
        }

        /**
         * Whether `length` bytes at the address are committed, executable memory - checked before
         * reading another plugin's code, or trusting that a call into it is a hook.
         */
        bool isExecutableMemory(const std::uintptr_t address, const std::size_t length)
        {
            MEMORY_BASIC_INFORMATION info{};
            if (VirtualQuery(reinterpret_cast<LPCVOID>(address), &info, sizeof(info)) != sizeof(info)) {
                return false;
            }
            constexpr DWORD EXECUTABLE = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
            const auto regionEnd = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
            return info.State == MEM_COMMIT && (info.Protect & EXECUTABLE) != 0 && address + length <= regionEnd;
        }
    }

    /**
     * Puts bytes in the mod's trampoline, which has the room, and returns where.
     */
    std::uintptr_t detail::putInTrampoline(const std::span<const std::uint8_t> bytes)
    {
        auto* at = F4SE::GetTrampoline().allocate(bytes.size());
        std::memcpy(at, bytes.data(), bytes.size());
        return reinterpret_cast<std::uintptr_t>(at);
    }

    using detail::isExecutableMemory;
    using detail::isInsideGameImage;

    /**
     * Say whether a 5-byte call site still calls the function, or has been hooked by another plugin,
     * before a hook patches it. The caller proves the function itself, by its prologue (writeCallHook does both).
     *
     * The call has to land either on the function, untouched, or on executable code outside the game's
     * image - which can only be another plugin's hook of this call, and is chained onto rather than
     * refused: several framework mods, each with its own copy of the framework, hook the same calls.
     * A call landing anywhere else inside the game is not the call we expect, logged under hookName.
     */
    CallSite inspectCallSite(const std::uintptr_t callsite, const std::uintptr_t function, const std::string_view hookName)
    {
        const auto* callBytes = reinterpret_cast<const std::uint8_t*>(callsite);
        if (callBytes[0] != CALL_REL32_OPCODE) {
            logger::warn("{} not installed: no call instruction at the expected call site", hookName);
            return {};
        }

        std::int32_t relative = 0;
        std::memcpy(&relative, callBytes + 1, sizeof(relative));
        const std::uintptr_t target = callsite + CALL_REL32_LENGTH + static_cast<std::intptr_t>(relative);
        if (target == function) {
            return CallSite{ .state = CallSiteState::Untouched, .target = target };
        }
        if (!isInsideGameImage(target) && isExecutableMemory(target, 1)) {
            return CallSite{ .state = CallSiteState::AlreadyHooked, .target = target };
        }

        logger::warn("{} not installed: the call site targets neither the expected function nor another plugin's hook", hookName);
        return {};
    }

    /**
     * Name the module an existing hook's code belongs to, for the log. A hook written through a
     * trampoline lands first on a stub - jmp qword ptr [rip+0] followed by the absolute address -
     * in memory no module owns, so one such stub is followed to the detour behind it.
     */
    std::string describeHookOwner(std::uintptr_t target)
    {
        constexpr std::array<std::uint8_t, 6> ABSOLUTE_JMP{ 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };
        if (isExecutableMemory(target, ABSOLUTE_JMP.size() + sizeof(std::uintptr_t)) &&
            std::memcmp(reinterpret_cast<const void*>(target), ABSOLUTE_JMP.data(), ABSOLUTE_JMP.size()) == 0) {
            std::memcpy(&target, reinterpret_cast<const void*>(target + ABSOLUTE_JMP.size()), sizeof(target));
        }

        HMODULE module = nullptr;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(target), &module)) {
            return "memory owned by no module";
        }
        std::array<char, MAX_PATH> path{};
        const DWORD length = GetModuleFileNameA(module, path.data(), static_cast<DWORD>(path.size()));
        const std::string_view fullPath(path.data(), length);
        const auto separator = fullPath.find_last_of("\\/");
        return std::string(separator == std::string_view::npos ? fullPath : fullPath.substr(separator + 1));
    }

    /**
     * Redirect a 5-byte call to the hook through the mod's trampoline, chained onto another plugin's hook of the same
     * call. What the hook calls on to, the function or that other hook, is stored in `original` before any thread can
     * reach the hook. Returns false and writes nothing when the function doesn't start with functionPrologue (empty skips
     * the check), the call is neither the function's nor another plugin's hook (inspectCallSite), or the trampoline has no
     * room: F4SE's write to a full trampoline is fatal. Each outcome is logged under hookName, a chained hook with the
     * module it chains onto.
     */
    bool writeCallHook(const std::uintptr_t callsite, const std::uintptr_t function, const std::uintptr_t hook, std::uintptr_t& original, const std::string_view hookName,
        const std::span<const std::uint8_t> functionPrologue)
    {
        if (!callsite || !function) {
            logger::warn("{} not installed: the game has no such call in this runtime", hookName);
            return false;
        }
        if (!functionPrologue.empty() && std::memcmp(reinterpret_cast<const void*>(function), functionPrologue.data(), functionPrologue.size()) != 0) {
            logger::warn("{} not installed: the called function does not start with the expected instructions", hookName);
            return false;
        }
        const auto callSite = inspectCallSite(callsite, function, hookName);
        if (callSite.state == CallSiteState::Invalid) {
            return false;
        }
        if (const auto free = F4SE::GetTrampoline().free_size(); free < ABSOLUTE_JUMP_SIZE) {
            logger::error("{} not installed: {} bytes of trampoline are free, it needs {}; allocate more in ModBase::Settings", hookName, free, ABSOLUTE_JUMP_SIZE);
            return false;
        }

        // not the trampoline's write_call, which gives the original only once the call is redirected
        const auto jump = detail::putInTrampoline(absoluteJump(hook));
        if (!isInReach(callsite, jump)) {
            logger::error("{} not installed: the trampoline is out of the call's reach", hookName);
            return false;
        }
        const auto before = std::exchange(original, callSite.target);
        if (!redirectCall(callsite, jump)) {
            original = before;
            logger::error("{} not installed: the call could not be made writable", hookName);
            return false;
        }
        if (callSite.state == CallSiteState::AlreadyHooked) {
            logger::info("{} installed, chained onto an existing hook of the same call in {}", hookName, describeHookOwner(callSite.target));
        } else {
            logger::info("{} installed", hookName);
        }
        return true;
    }
}
