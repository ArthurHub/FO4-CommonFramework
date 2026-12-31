#include "VtableHook.h"

#include <atomic>

#include <windows.h>

#include "CallSiteHook.h"

namespace f4cf::common
{
    namespace
    {
        /**
         * The module whose image holds the address, null where none does, as in a trampoline.
         */
        HMODULE moduleOf(const std::uintptr_t address)
        {
            HMODULE module = nullptr;
            GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(address), &module);
            return module;
        }
    }

    /**
     * The vtable of an object whose class has one, by the pointer at its start; 0 for no object. An object of several
     * bases is cast to the base whose vtable is meant first.
     */
    std::uintptr_t vtableOf(const void* object)
    {
        return object ? *static_cast<const std::uintptr_t*>(object) : 0;
    }

    /**
     * Puts the hook in one slot of a vtable, for every object of the class. What the slot held, the class's function or
     * another plugin's hook, is stored in `original` before any thread can reach the hook, which calls on to it. The slot
     * is written in one store and never put back. Returns whether the hook is in the slot: written now, or by an earlier
     * call with the same `original`. Otherwise nothing is written. Each outcome is logged, a failure sampled, as a caller
     * may try again each frame.
     */
    bool writeVtableHook(const std::uintptr_t vtable, const std::size_t slot, const std::uintptr_t hook, std::uintptr_t& original, const std::string_view hookName)
    {
        if (!vtable) {
            logger::sampleWarn(logger::SampleKey(hookName), 5000, "{} not installed: there is no vtable to hook", hookName);
            return false;
        }
        auto* const at = reinterpret_cast<std::uintptr_t*>(vtable) + slot;
        const auto held = *at;
        if (held == hook && original) {
            return true;
        }
        if (!held || held == hook) {
            logger::sampleWarn(logger::SampleKey(hookName),
                5000,
                "{} not installed: slot {} of the vtable at {:X} is {}",
                hookName,
                slot,
                vtable,
                held ? "this hook already" : "empty");
            return false;
        }

        DWORD protection = 0;
        if (!VirtualProtect(at, sizeof(*at), PAGE_EXECUTE_READWRITE, &protection)) {
            logger::sampleWarn(logger::SampleKey(hookName), 5000, "{} not installed: slot {} of the vtable at {:X} could not be made writable", hookName, slot, vtable);
            return false;
        }
        original = held;
        std::atomic_ref(*at).store(hook);
        VirtualProtect(at, sizeof(*at), protection, &protection);

        // a class's functions are in the module its vtable is in; anything else in the slot was put there
        if (moduleOf(held) == moduleOf(vtable)) {
            logger::info("{} installed", hookName);
        } else {
            logger::info("{} installed, chained onto an existing hook of the same function in {}", hookName, describeHookOwner(held));
        }
        return true;
    }
}
