#include "FunctionStartHook.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <format>
#include <optional>

#include <windows.h>

#include "CallSiteHook.h"

namespace f4cf::common
{
    namespace
    {
        // the address an indirect jump reads, which a chain onto one puts in the trampoline
        constexpr std::size_t ADDRESS_SIZE = sizeof(std::uint64_t);

        /**
         * The bytes around a function's start, copied out of the game: BEFORE_START_READ before it, and the prologue's
         * or START_READ from it, whichever is more.
         */
        struct StartCopy
        {
            std::uintptr_t function = 0;
            std::array<std::uint8_t, BEFORE_START_READ> before{};
            std::vector<std::uint8_t> start;

            FunctionStartBytes bytes() const
            {
                return { .function = function, .before = before, .start = start };
            }
        };

        /**
         * Copies the bytes around a function's start; none where they are not executable memory, as at an address
         * that is no function.
         */
        std::optional<StartCopy> readStart(const std::uintptr_t function, const std::size_t prologueSize)
        {
            const auto size = (std::max)(prologueSize, START_READ);
            if (!detail::isExecutableMemory(function - BEFORE_START_READ, BEFORE_START_READ + size)) {
                return std::nullopt;
            }
            StartCopy copy{ .function = function, .start = std::vector<std::uint8_t>(size) };
            std::memcpy(copy.before.data(), reinterpret_cast<const void*>(function - BEFORE_START_READ), BEFORE_START_READ);
            std::memcpy(copy.start.data(), reinterpret_cast<const void*>(function), size);
            return copy;
        }

        /**
         * Whether `length` bytes at the address are committed memory that can be read, where an indirect jump's address
         * may sit: in a trampoline or in a module's data.
         */
        bool isReadableMemory(const std::uintptr_t address, const std::size_t length)
        {
            MEMORY_BASIC_INFORMATION info{};
            if (VirtualQuery(reinterpret_cast<LPCVOID>(address), &info, sizeof(info)) != sizeof(info)) {
                return false;
            }
            const auto regionEnd = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
            return info.State == MEM_COMMIT && (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) == 0 && address + length <= regionEnd;
        }

        /**
         * Where a trampoline stub at `target` jumps on to (jmp qword ptr [rip+0] and the address), else `target`.
         */
        std::uintptr_t throughStub(const std::uintptr_t target)
        {
            const auto stub = absoluteJump(0);
            if (!detail::isExecutableMemory(target, stub.size()) || std::memcmp(reinterpret_cast<const void*>(target), stub.data(), INDIRECT_JUMP_SIZE) != 0) {
                return target;
            }
            std::uint64_t address = 0;
            std::memcpy(&address, reinterpret_cast<const void*>(target + INDIRECT_JUMP_SIZE), sizeof(address));
            return static_cast<std::uintptr_t>(address);
        }

        /**
         * The trampoline bytes a hook takes: a thunk of the copied prologue and a stub on to the hook over an untouched
         * start; a stub on to the hook, or for an indirect jump only the hook's address, where it chains.
         */
        std::size_t trampolineNeeded(const FunctionStartPlan& plan, const std::size_t prologueSize)
        {
            if (plan.state == FunctionStartState::Untouched) {
                return prologueSize + 2 * ABSOLUTE_JUMP_SIZE;
            }
            return plan.form == FunctionStartForm::IndirectJump ? ADDRESS_SIZE : ABSOLUTE_JUMP_SIZE;
        }

        /**
         * Why a plan cannot be written while the game runs: a long jump over an untouched start, or a found jump whose
         * offset is no atomic store.
         */
        std::string notWhileRunning(const FunctionStartPlan& plan, const StartCopy& copy, const std::size_t paddingBack)
        {
            if (plan.state == FunctionStartState::AlreadyHooked) {
                return std::format("the hook found ({}) is chained onto only at game load: its jump's offset at {:X} is not one atomic store",
                    describeHookOwner(plan.target),
                    plan.offsetAt);
            }
            if (!isAtomicStore(plan.function, SHORT_JUMP_SIZE)) {
                return std::format("the function at {:X} is not 2-byte aligned, so its short jump is not one atomic store", plan.function);
            }
            if (!shortJumpBack(paddingBack)) {
                return std::format("the padding {} bytes before the function is out of a short jump's reach, so the hook goes in only at game load", paddingBack);
            }
            return std::format("the {} bytes {} before the function are not int3 padding (another plugin may use them), so the hook goes in only at game load: {}",
                HOT_PATCH_PADDING,
                paddingBack,
                hexBytes(std::span(copy.before).last(paddingBack).first(HOT_PATCH_PADDING)));
        }

        /**
         * Reads the function's start and plans the hook, and says why it cannot be written at the moment given, empty
         * where it can: an Invalid start, a found jump that lands in the game's own code, not in code, or on this very
         * hook, a write not safe while the game runs, too little trampoline.
         */
        std::string planHook(const std::uintptr_t function, const std::span<const std::uint8_t> prologue, const std::uintptr_t hook, const HookMoment moment,
            const std::size_t paddingBack, FunctionStartPlan& plan)
        {
            if (!function) {
                return "the function has no address on this game";
            }
            const auto copy = readStart(function, prologue.size());
            if (!copy) {
                return std::format("the function at {:X} is not in executable memory", function);
            }
            plan = planFunctionStartHook(copy->bytes(), prologue, paddingBack);
            if (plan.state == FunctionStartState::Invalid) {
                return std::format("the function does not start as expected, nor with another plugin's jump: {}", plan.problem);
            }
            if (plan.state == FunctionStartState::AlreadyHooked) {
                if (plan.form == FunctionStartForm::IndirectJump && !plan.target && isReadableMemory(plan.addressAt, ADDRESS_SIZE)) {
                    std::memcpy(&plan.target, reinterpret_cast<const void*>(plan.addressAt), ADDRESS_SIZE);
                }
                if (!plan.target || detail::isInsideGameImage(plan.target) || !detail::isExecutableMemory(plan.target, 1)) {
                    return std::format("the function starts with a jump to {:X}, which is not another plugin's code: {}", plan.target, hexBytes(copy->start));
                }
                if (hook && (plan.target == hook || throughStub(plan.target) == hook)) {
                    return "the function is hooked by this very hook already";
                }
            }
            if (moment == HookMoment::WhileRunning && !plan.whileRunning) {
                return notWhileRunning(plan, *copy, paddingBack);
            }
            const auto needed = trampolineNeeded(plan, prologue.size());
            if (const auto free = F4SE::GetTrampoline().free_size(); free < needed) {
                return std::format("{} bytes of trampoline are free, it needs {}", free, needed);
            }
            return {};
        }

        /**
         * Puts bytes in the trampoline and returns where.
         */
        std::uintptr_t allocate(const std::span<const std::uint8_t> bytes)
        {
            auto* at = F4SE::GetTrampoline().allocate(bytes.size());
            std::memcpy(at, bytes.data(), bytes.size());
            return reinterpret_cast<std::uintptr_t>(at);
        }

        /**
         * Stores 2 or 4 aligned bytes as one locked store, the page made writable around it: a thread running them sees
         * them all old or all new.
         */
        bool storeAtomic(const PatchWrite& write)
        {
            auto* at = reinterpret_cast<void*>(write.address);
            DWORD protection = 0;
            if (!VirtualProtect(at, write.bytes.size(), PAGE_EXECUTE_READWRITE, &protection)) {
                return false;
            }
            if (write.bytes.size() == sizeof(std::uint16_t)) {
                std::uint16_t value = 0;
                std::memcpy(&value, write.bytes.data(), sizeof(value));
                std::atomic_ref(*static_cast<std::uint16_t*>(at)).store(value);
            } else {
                std::uint32_t value = 0;
                std::memcpy(&value, write.bytes.data(), sizeof(value));
                std::atomic_ref(*static_cast<std::uint32_t*>(at)).store(value);
            }
            VirtualProtect(at, write.bytes.size(), protection, &protection);
            return true;
        }

        /**
         * Makes one write of the plan, atomic where it is marked so, and flushes the instruction cache over it.
         */
        bool applyWrite(const PatchWrite& write)
        {
            if (write.atomic) {
                if (!storeAtomic(write)) {
                    return false;
                }
            } else {
                REL::safe_write(write.address, write.bytes.data(), write.bytes.size());
            }
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(write.address), write.bytes.size());
            return true;
        }

        std::string_view describeForm(const FunctionStartForm form)
        {
            return form == FunctionStartForm::HotPatch ? "hot patched" : "at game load";
        }
    }

    /**
     * What a function's start holds and whether a hook can go on it at the moment given, read without writing to the
     * game: cheap enough for a check each frame. `paddingBack` as writeFunctionStartHook takes it.
     */
    FunctionStart inspectFunctionStart(const std::uintptr_t function, const std::span<const std::uint8_t> prologue, const HookMoment moment, const std::size_t paddingBack)
    {
        FunctionStartPlan plan;
        auto problem = planHook(function, prologue, 0, moment, paddingBack, plan);
        return { .state = plan.state, .form = plan.form, .target = plan.target, .whileRunning = plan.whileRunning, .problem = std::move(problem) };
    }

    /**
     * Where the hook's jump stands now: in place, covered by another hook's that chains, or gone.
     */
    HookPlace FunctionStartHook::place() const
    {
        const auto copy = _writes.empty() ? std::nullopt : readStart(_function, _prologue.size());
        return copy ? placeOfHook(copy->bytes(), _writes, _prologue) : HookPlace::Gone;
    }

    /**
     * Detours a function's start to the hook, game thread only. `prologue` is the function's first whole instructions,
     * at least 5 bytes, none RIP-relative. Untouched, it is hot patched where int3 padding allows, else a long jump goes
     * over it at game load, the prologue run from a thunk; over another plugin's jump it chains, keeping that jump's form.
     * The 5 int3 bytes begin `paddingBack` before the start, right before it unless given, at most MAX_PADDING_BACK.
     * `original`, what the hook calls on to, is set before any thread can reach the hook. Each outcome is logged.
     */
    FunctionStartHook writeFunctionStartHook(const std::uintptr_t function, const std::span<const std::uint8_t> prologue, const std::uintptr_t hook, std::uintptr_t& original,
        const std::string_view hookName, const HookMoment moment, const std::size_t paddingBack)
    {
        FunctionStartHook result;
        result._function = function;
        result._prologue.assign(prologue.begin(), prologue.end());

        FunctionStartPlan plan;
        result._failure = planHook(function, prologue, hook, moment, paddingBack, plan);
        if (!result._failure.empty()) {
            logger::warn("{} not installed: {}", hookName, result._failure);
            return result;
        }

        std::uintptr_t jumpTo = 0;
        std::uintptr_t next = plan.target;
        if (plan.state == FunctionStartState::Untouched) {
            next = allocate(thunk(prologue, function + prologue.size()));
            jumpTo = allocate(absoluteJump(hook));
        } else if (plan.form == FunctionStartForm::IndirectJump) {
            const auto address = static_cast<std::uint64_t>(hook);
            jumpTo = allocate(std::span(reinterpret_cast<const std::uint8_t*>(&address), sizeof(address)));
        } else {
            jumpTo = allocate(absoluteJump(hook));
        }
        const auto writes = functionStartWrites(plan, jumpTo);
        if (!writes) {
            result._failure = "the trampoline is out of a jump's reach of the function";
            logger::warn("{} not installed: {}", hookName, result._failure);
            return result;
        }

        // what the hook calls on to is in place before a thread can reach the hook: the last write makes it reachable
        original = next;
        for (const auto& write : *writes) {
            if (!applyWrite(write)) {
                result._failure = "the function's start could not be made writable";
                logger::error("{} not installed: {}", hookName, result._failure);
                return result;
            }
        }
        result._writes = *writes;
        result._form = plan.form;
        if (plan.state == FunctionStartState::AlreadyHooked) {
            result._chainedOnto = plan.target;
            logger::info("{} installed at {:X}, chained onto an existing hook of the function in {}", hookName, function, describeHookOwner(plan.target));
        } else {
            logger::info("{} installed at {:X}, {}", hookName, function, describeForm(plan.form));
        }
        return result;
    }
}
