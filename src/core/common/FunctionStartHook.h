#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "HookBytes.h"

namespace f4cf::common
{
    /**
     * When a hook on a function's start is written: at game load, while no other thread runs the function, or while the
     * game runs, where only a write no thread can see half of is safe.
     */
    enum class HookMoment : std::uint8_t
    {
        AtLoad,
        WhileRunning,
    };

    /**
     * What a function's start holds and how a hook would go on it now, read without writing.
     */
    struct FunctionStart
    {
        FunctionStartState state = FunctionStartState::Invalid;
        // the form the hook takes: its own on an untouched start, the found hook's where it chains
        FunctionStartForm form = FunctionStartForm::None;
        // AlreadyHooked: the hook it chains onto
        std::uintptr_t target = 0;
        // whether it can be written while the game runs, or only at game load
        bool whileRunning = false;
        // why it cannot be written at the moment asked, empty where it can
        std::string problem;
    };

    /**
     * A hook written on a function's start: what it found there, and a check that its jump is still there.
     */
    class FunctionStartHook
    {
    public:
        bool written() const
        {
            return !_writes.empty();
        }

        FunctionStartForm form() const
        {
            return _form;
        }

        // the hook it chained onto, 0 where it found the function untouched
        std::uintptr_t chainedOnto() const
        {
            return _chainedOnto;
        }

        // why it was not written, empty where it was
        const std::string& failure() const
        {
            return _failure;
        }

        HookPlace place() const;

    private:
        friend FunctionStartHook writeFunctionStartHook(std::uintptr_t, std::span<const std::uint8_t>, std::uintptr_t, std::uintptr_t&, std::string_view, HookMoment, std::size_t);

        std::uintptr_t _function = 0;
        std::vector<std::uint8_t> _prologue;
        std::vector<PatchWrite> _writes;
        FunctionStartForm _form = FunctionStartForm::None;
        std::uintptr_t _chainedOnto = 0;
        std::string _failure;
    };

    FunctionStart inspectFunctionStart(std::uintptr_t function, std::span<const std::uint8_t> prologue, HookMoment moment, std::size_t paddingBack = HOT_PATCH_PADDING);

    FunctionStartHook writeFunctionStartHook(std::uintptr_t function, std::span<const std::uint8_t> prologue, std::uintptr_t hook, std::uintptr_t& original,
        std::string_view hookName, HookMoment moment, std::size_t paddingBack = HOT_PATCH_PADDING);
}
