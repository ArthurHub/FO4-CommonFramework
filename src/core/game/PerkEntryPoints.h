#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/common/HookBytes.h"

// BGSEntryPoint::HandleEntryPoint, which every perk entry point goes through: the engine's table of entry points, and
// one hook on the function for the DLL, which calls the mod's handlers of the entry points it asks for.
namespace f4cf::game
{
    using PerkEntryPoint = RE::BGSEntryPoint::ENTRY_POINT;

    // the arguments a call passes past the perk owner, which the hook forwards: the engine's table has 4 filter arguments
    // at most, the owner the first, and a value type of 3 results at most
    inline constexpr std::size_t PERK_ENTRY_POINT_ARGUMENTS = 6;

    /**
     * An entry point as the engine's table has it.
     */
    struct PerkEntryPointInfo
    {
        // as the Creation Kit shows it ("Mod Cone-of-fire Mult")
        std::string_view name;
        // the filter arguments a caller passes, the perk owner the first
        std::uint32_t arguments = 0;
        // the type its results follow: 0 is one float
        std::uint32_t valueType = 0;
        // the results a caller passes after the filter arguments
        std::uint32_t results = 0;
        // the first result's place in PerkEntryPointCall::arguments, -1 where the table gives none that fits
        int firstResult = -1;
    };

    /**
     * One call of HandleEntryPoint as a handler sees it, after the perks gave their results.
     */
    struct PerkEntryPointCall
    {
        PerkEntryPoint entryPoint = PerkEntryPoint::kTotal;
        // the perk owner, null where the caller gave none
        RE::Actor* owner = nullptr;
        // the arguments past the owner, as the caller passed them: its other filter arguments, then its results. A
        // filter argument is a pointer to a pointer to its form (getPerkEntryPointForm)
        std::array<void*, PERK_ENTRY_POINT_ARGUMENTS> arguments{};
        // the first result where the entry point's is one float: what the perks gave, which the handler may change
        float* result = nullptr;
        // that result before the perks ran, none where there is none or it could not be read
        std::optional<float> resultBefore;
        // the address the call returns to, in the code that reads the result
        std::uintptr_t caller = 0;

        std::optional<float> readResult() const;
    };

    /**
     * One of the lists of conditions of a perk's entry point, a tab of its in the Creation Kit: a list for each filter
     * argument the entry point is given, asked of that one.
     */
    struct PerkEntryConditions
    {
        PerkEntryPoint entryPoint = PerkEntryPoint::kTotal;
        // the entry point's name, as the Creation Kit shows it
        std::string_view name;
        // the argument's name ("Perk Owner", "Weapon", "Target"), its place, the owner's 0, and whether it is a form with no
        // place in the world, as a weapon or a spell
        std::string_view argument;
        std::uint32_t place = 0;
        bool isItem = false;
        // the perk's own
        const RE::TESCondition* conditions = nullptr;
    };

    using PerkEntryPointHandler = std::function<void(PerkEntryPointCall& call)>;

    /**
     * The hook on HandleEntryPoint as it stands, for a check before a feature turns on and for a debug answer.
     */
    struct PerkEntryPointHookState
    {
        bool installed = false;
        // it goes in at the first installPerkEntryPointHook, written safely while the game runs, rather than at game load
        bool atFirstUse = false;
        // HandleEntryPoint's address, 0 before preparePerkEntryPointHook
        std::uintptr_t address = 0;
        // why it cannot go in now, empty where it is in or can go in
        std::string whyNot;
        // why the last try did not go in, empty where it did or none was made
        std::string failure;
        // the module of the hook it chained onto, empty where it found the function untouched or is not in
        std::string chainedOnto;
        // where its jump stands now, once in: covered by a hook written after it, or gone
        std::optional<common::HookPlace> place;
    };

    void preparePerkEntryPointHook();
    bool installPerkEntryPointHook();
    PerkEntryPointHookState getPerkEntryPointHookState();

    void setPerkEntryPointHandler(std::string_view key, PerkEntryPoint entryPoint, PerkEntryPointHandler handler);
    void removePerkEntryPointHandler(std::string_view key, PerkEntryPoint entryPoint);

    std::optional<PerkEntryPointInfo> getPerkEntryPointInfo(PerkEntryPoint entryPoint);
    std::vector<PerkEntryConditions> getPerkEntryConditions(const RE::BGSPerk& perk);
    RE::TESForm* getPerkEntryPointForm(const void* argument);
}
