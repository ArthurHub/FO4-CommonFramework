#include "PerkEntryPoints.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <intrin.h>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "core/common/CallSiteHook.h"
#include "core/common/FunctionStartHook.h"

namespace f4cf::game
{
    namespace
    {
        // the entry points the engine has: HandleEntryPoint returns at once for one at or past it (cmp ebx, 0x9E)
        constexpr std::uint32_t ENTRY_POINT_COUNT = std::to_underlying(PerkEntryPoint::kTotal);

        // the value type of one float result; each type's result count is the engine's (VR 0x373AE60, flat 1.10.163
        // 0x37135A0, 1.10.984 0x2C974E0, 1.11.240 0x2F08770)
        constexpr std::uint32_t FLOAT_VALUE_TYPE = 0;

        // HandleEntryPoint's start, which the hook goes over: the 4 instructions FO4-CommonLib's hook site has, the same in
        // VR 1.2.72 (0x14054B7E0) and flat 1.10.163 (0x140560D00), 1.10.984 (0x1405C4B70) and 1.11.240 (0x140618860), none
        // with a RIP-relative operand, so a thunk runs them as they are copied, and each 16-byte aligned. The 5 int3 bytes a
        // hot patch needs are right before the start in VR (16, at 0x14054B7D0) and 1.10.163 (16), and 0x69 before it in
        // 1.10.984 and 1.11.240 (9, filler between two earlier functions), where the hook site's PaddingAddress is. Checked
        // in the decrypted exes with capstone, and in the VR game with devbench's memory.
#ifdef ENABLE_FALLOUT_VR
        constexpr auto& HOOK_SITE = RE::VRHookSites::HandleEntryPointStart;
#else
        constexpr auto& HOOK_SITE = RE::FlatHookSites::HandleEntryPointStart;
#endif

        // HandleEntryPoint as the hook calls on to it: variadic in the game, so the hook passes a fixed number of slots,
        // more than any entry point reads; on x64 the caller owns its stack, so the slots past the real arguments are
        // harmless
        using HandleEntryPoint = void (*)(std::uint32_t, RE::Actor*, void*, void*, void*, void*, void*, void*);

        // what the hook calls on to: the thunk of the copied start, or the hook it chained onto. Set before the hook can
        // be reached, never changed after
        std::uintptr_t g_original = 0;
        // the engine's tables, kept once found as expected and never written after, which the hook reads
        std::atomic<const RE::BGSEntryPoint::EntryPointData*> g_rows{ nullptr };
        std::atomic<const std::uint32_t*> g_resultCounts{ nullptr };
        // an entry point a handler is set for: the one flag the hook reads for the others
        std::array<std::atomic<bool>, ENTRY_POINT_COUNT> g_handled{};

        struct Handler
        {
            std::string key;
            PerkEntryPointHandler handler;
        };

        using Handlers = std::vector<Handler>;

        /**
         * The handlers by entry point, each list replaced whole under the mutex, so the hook takes one without a lock
         * and a handler may set or remove handlers.
         */
        struct HandlerTable
        {
            std::mutex mutex;
            std::array<std::atomic<std::shared_ptr<const Handlers>>, ENTRY_POINT_COUNT> lists;
        };

        HandlerTable& handlerTable()
        {
            static HandlerTable table;
            return table;
        }

        /**
         * The hook's install, on the game thread: at game load, and at a first use.
         */
        struct InstallState
        {
            std::mutex mutex;
            bool prepared = false;
            bool atFirstUse = false;
            std::uintptr_t function = 0;
            std::string failure;
            std::optional<common::FunctionStartHook> hook;
            std::string chainedOnto;
            std::atomic<bool> installed{ false };
        };

        InstallState& installState()
        {
            static InstallState state;
            return state;
        }

        /**
         * Finds the engine's entry point table where it is as expected, a row's name checked; empty, or why not.
         */
        std::string findTable()
        {
            if (g_rows.load()) {
                return {};
            }
            const auto rows = RE::BGSEntryPoint::GetEntryPoints();
            const auto& coneOfFire = rows[std::to_underlying(PerkEntryPoint::kModConeOfFireMult)];
            if (!coneOfFire.name || std::strcmp(coneOfFire.name, "Mod Cone-of-fire Mult") != 0 || coneOfFire.argumentCount == 0) {
                return "the engine's entry point table is not where it is expected";
            }
            g_resultCounts.store(RE::BGSEntryPoint::GetResultCounts().data());
            g_rows.store(rows.data());
            return {};
        }

        std::uint32_t resultCount(const std::uint32_t valueType)
        {
            const auto counts = g_resultCounts.load(std::memory_order_relaxed);
            return counts && valueType < RE::BGSEntryPoint::RESULT_TYPE_COUNT ? counts[valueType] : 0;
        }

        /**
         * Where an entry point's first result is among the arguments past the owner: after its other filter arguments.
         * -1 where the table gives no result, or more than the hook forwards.
         */
        int firstResultIndex(const RE::BGSEntryPoint::EntryPointData& row)
        {
            const auto arguments = static_cast<std::size_t>(row.argumentCount);
            const auto count = resultCount(row.resultType);
            return arguments > 0 && count > 0 && arguments - 1 + count <= PERK_ENTRY_POINT_ARGUMENTS ? static_cast<int>(arguments - 1) : -1;
        }

        // __except's filter: EXCEPTION_EXECUTE_HANDLER
        constexpr int EXECUTE_HANDLER = 1;

        /**
         * Reads a float the table says is a result, where the table may still be wrong: a bad pointer answers false
         * instead of crashing the game. No C++ object here, as SEH needs.
         */
        bool readFloatGuarded(const float* where, float* out)
        {
            __try {
                *out = *where;
                return true;
            } __except (EXECUTE_HANDLER) {
                return false;
            }
        }

        /**
         * Reads a pointer-sized value a caller passed, guarded as readFloatGuarded.
         */
        bool readPointerGuarded(const std::uintptr_t* where, std::uintptr_t* out)
        {
            __try {
                *out = *where;
                return true;
            } __except (EXECUTE_HANDLER) {
                return false;
            }
        }

        std::optional<float> readFloat(const float* where)
        {
            float value = 0.0f;
            if (where && readFloatGuarded(where, &value)) {
                return value;
            }
            return std::nullopt;
        }

        /**
         * The hook's work for an entry point a handler is set for: the original runs, then each handler, in the order
         * set, with the call and its float result.
         */
        void handleCall(const std::uint32_t entryPoint, RE::Actor* owner, const std::array<void*, PERK_ENTRY_POINT_ARGUMENTS>& arguments, const std::uintptr_t caller)
        {
            PerkEntryPointCall call{ .entryPoint = static_cast<PerkEntryPoint>(entryPoint), .owner = owner, .arguments = arguments, .caller = caller };
            if (const auto rows = g_rows.load(std::memory_order_relaxed)) {
                const auto first = firstResultIndex(rows[entryPoint]);
                if (first >= 0 && rows[entryPoint].resultType == FLOAT_VALUE_TYPE) {
                    call.result = static_cast<float*>(arguments[static_cast<std::size_t>(first)]);
                    call.resultBefore = readFloat(call.result);
                }
            }

            reinterpret_cast<HandleEntryPoint>(g_original)(entryPoint, owner, arguments[0], arguments[1], arguments[2], arguments[3], arguments[4], arguments[5]);

            const auto handlers = handlerTable().lists[entryPoint].load();
            if (!handlers) {
                return;
            }
            for (const auto& [key, handler] : *handlers) {
                try {
                    handler(call);
                } catch (const std::exception& e) {
                    logger::sampleError(5000, "Perk entry points: a handler threw: {}", e.what());
                }
            }
        }

        /**
         * The detour on BGSEntryPoint::HandleEntryPoint, which every perk entry point goes through, very often and on
         * worker threads too: for an entry point no handler is set for it tests one flag and calls on. The function's
         * start jumps here, so the return address is its caller's.
         */
        void detour(const std::uint32_t entryPoint, RE::Actor* owner, void* a3, void* a4, void* a5, void* a6, void* a7, void* a8)
        {
            if (entryPoint >= ENTRY_POINT_COUNT || !g_handled[entryPoint].load(std::memory_order_relaxed)) {
                reinterpret_cast<HandleEntryPoint>(g_original)(entryPoint, owner, a3, a4, a5, a6, a7, a8);
                return;
            }
            handleCall(entryPoint, owner, { a3, a4, a5, a6, a7, a8 }, reinterpret_cast<std::uintptr_t>(_ReturnAddress()));
        }

        /**
         * How far before HandleEntryPoint the hook site's int3 padding begins; right before it where the site gives none, so
         * the start's own check says why it cannot be hot patched.
         */
        std::size_t paddingBack()
        {
            const auto padding = HOOK_SITE.PaddingAddress();
            return padding ? HOOK_SITE.address() - padding : common::HOT_PATCH_PADDING;
        }

        /**
         * Installs the hook at the moment given, under the install's lock, after the table is found: true where it went
         * in, the reason kept otherwise. Every outcome is logged.
         */
        bool installLocked(InstallState& state, const common::HookMoment moment)
        {
            state.failure = findTable();
            if (!state.failure.empty()) {
                logger::error("Entry point hook not installed: {}", state.failure);
                return false;
            }
            auto hook = common::writeFunctionStartHook(state.function,
                HOOK_SITE.expected,
                reinterpret_cast<std::uintptr_t>(&detour),
                g_original,
                "Entry point hook",
                moment,
                paddingBack());
            if (!hook.written()) {
                state.failure = hook.failure();
                return false;
            }
            state.chainedOnto = hook.chainedOnto() ? common::describeHookOwner(hook.chainedOnto()) : std::string();
            state.hook = std::move(hook);
            state.installed.store(true);
            return true;
        }
    }

    /**
     * The call's float result now, none where it has none or it cannot be read.
     */
    std::optional<float> PerkEntryPointCall::readResult() const
    {
        return readFloat(result);
    }

    /**
     * At game load (onGameLoaded), finds HandleEntryPoint at FO4-CommonLib's hook site (VR 0x14054B7E0; flat's function
     * is ID 714336 on 1.10.163, 2206243 on NG and AE) and picks when the hook goes in: where it can be written safely
     * while the game runs, as every supported game has room for a hot patch, it waits for the first use; where another
     * plugin's jump or bytes leave no safe write, it goes in now, while no other thread runs the function. Game thread only.
     */
    void preparePerkEntryPointHook()
    {
        auto& state = installState();
        std::scoped_lock lock(state.mutex);
        if (state.prepared) {
            return;
        }
        state.prepared = true;
        state.function = HOOK_SITE.address();
        const auto start = common::inspectFunctionStart(state.function, HOOK_SITE.expected, common::HookMoment::WhileRunning, paddingBack());
        state.atFirstUse = start.state != common::FunctionStartState::Invalid && start.whileRunning;
        if (state.atFirstUse) {
            logger::debug("Entry point hook: HandleEntryPoint at {:X} takes a {} at first use",
                state.function,
                start.state == common::FunctionStartState::Untouched ? "hot patch" : "chain onto the hot patch there");
            return;
        }
        installLocked(state, common::HookMoment::AtLoad);
    }

    /**
     * Installs the hook at its first use, as a hot patch or chained onto the hook there, after its checks: true where it
     * is in. Where the game took it at load, only that install's result: no other moment is safe for it. Game thread only.
     */
    bool installPerkEntryPointHook()
    {
        auto& state = installState();
        if (state.installed.load()) {
            return true;
        }
        std::scoped_lock lock(state.mutex);
        if (state.installed.load()) {
            return true;
        }
        if (!state.atFirstUse) {
            if (state.failure.empty()) {
                state.failure = "the game's data is not loaded yet";
            }
            return false;
        }
        return installLocked(state, common::HookMoment::WhileRunning);
    }

    /**
     * The hook as it stands, checked without writing to the game: cheap enough for a row's check each frame. Before it
     * is in, `whyNot` finds the engine's table, which getPerkEntryPointInfo reads.
     */
    PerkEntryPointHookState getPerkEntryPointHookState()
    {
        auto& state = installState();
        std::scoped_lock lock(state.mutex);
        PerkEntryPointHookState result{ .installed = state.installed.load(),
            .atFirstUse = state.atFirstUse,
            .address = state.function,
            .failure = state.failure,
            .chainedOnto = state.chainedOnto };
        if (state.hook) {
            result.place = state.hook->place();
        } else if (!state.atFirstUse) {
            result.whyNot = state.failure.empty() ? "the game's data is not loaded yet" : state.failure;
        } else {
            result.whyNot = findTable();
            if (result.whyNot.empty()) {
                result.whyNot = common::inspectFunctionStart(state.function, HOOK_SITE.expected, common::HookMoment::WhileRunning, paddingBack()).problem;
            }
        }
        return result;
    }

    /**
     * Calls the handler at every call of the entry point from now on, after the perks gave their results, under a key
     * that the same key replaces. It runs once the hook is in (installPerkEntryPointHook), on the thread that calls
     * HandleEntryPoint, the game thread or a worker, very often: it is quick, reads only what is safe there, and changes
     * only the call's result. Handlers of one entry point run in the order first set.
     */
    void setPerkEntryPointHandler(const std::string_view key, const PerkEntryPoint entryPoint, PerkEntryPointHandler handler)
    {
        const auto index = std::to_underlying(entryPoint);
        if (index >= ENTRY_POINT_COUNT || !handler) {
            return;
        }
        auto& table = handlerTable();
        std::scoped_lock lock(table.mutex);
        const auto current = table.lists[index].load();
        auto next = std::make_shared<Handlers>(current ? *current : Handlers{});
        const auto same = std::ranges::find(*next, key, &Handler::key);
        if (same != next->end()) {
            same->handler = std::move(handler);
        } else {
            next->push_back({ std::string(key), std::move(handler) });
        }
        table.lists[index].store(std::move(next));
        g_handled[index].store(true);
    }

    /**
     * Stops the handler set under the key for the entry point; the entry point costs one flag again once none is left.
     */
    void removePerkEntryPointHandler(const std::string_view key, const PerkEntryPoint entryPoint)
    {
        const auto index = std::to_underlying(entryPoint);
        if (index >= ENTRY_POINT_COUNT) {
            return;
        }
        auto& table = handlerTable();
        std::scoped_lock lock(table.mutex);
        const auto current = table.lists[index].load();
        if (!current || std::ranges::find(*current, key, &Handler::key) == current->end()) {
            return;
        }
        auto next = std::make_shared<Handlers>(*current);
        std::erase_if(*next, [key](const Handler& handler) {
            return handler.key == key;
        });
        g_handled[index].store(!next->empty());
        table.lists[index].store(std::move(next));
    }

    /**
     * An entry point as the engine's table has it (FO4-CommonLib's BGSEntryPoint::EntryPointData; VR 0x3739860, flat
     * 1.10.163 0x3711FC0, 1.10.984 0x2C95F70, 1.11.240 0x2F07200), none until the table is found as expected: at the
     * hook's install or its state's check.
     */
    std::optional<PerkEntryPointInfo> getPerkEntryPointInfo(const PerkEntryPoint entryPoint)
    {
        const auto index = std::to_underlying(entryPoint);
        const auto rows = g_rows.load();
        if (!rows || index >= ENTRY_POINT_COUNT) {
            return std::nullopt;
        }
        const auto& row = rows[index];
        return PerkEntryPointInfo{ .name = row.name ? std::string_view(row.name) : std::string_view(),
            .arguments = static_cast<std::uint32_t>(row.argumentCount),
            .valueType = row.resultType,
            .results = resultCount(row.resultType),
            .firstResult = firstResultIndex(row) };
    }

    /**
     * The conditions of a perk's entry points, in the perk's order, one for each argument that has some. An argument's name
     * and kind are the engine's (EntryPointData::argumentTypes, rows of a name and whether it is a form given beside the
     * conditions, as VR 0x54B9E0 reads them). None where the engine's table is not found. Game thread only.
     */
    std::vector<PerkEntryConditions> getPerkEntryConditions(const RE::BGSPerk& perk)
    {
        struct ArgumentType
        {
            const char* name; // 00
            std::uint8_t isItem; // 08
        };

        static_assert(sizeof(ArgumentType) == 0x10);
        std::vector<PerkEntryConditions> found;
        if (!findTable().empty()) {
            return found;
        }
        const auto rows = g_rows.load();
        for (const auto entry : perk.perkEntries) {
            if (!entry || entry->GetType() != RE::PERK_ENTRY_TYPE::kEntryPoint) {
                continue;
            }
            const auto& point = static_cast<const RE::BGSEntryPointPerkEntry&>(*entry);
            const auto index = static_cast<std::size_t>(std::to_underlying(point.entryPoint.get()));
            if (index >= ENTRY_POINT_COUNT || !point.conditions) {
                continue;
            }
            const auto& row = rows[index];
            const auto types = static_cast<const ArgumentType*>(row.argumentTypes);
            // the engine asks no entry whose count is not the table's
            if (!types || point.numArgs != static_cast<std::uint8_t>(row.argumentCount)) {
                continue;
            }
            for (std::uint32_t place = 0; place < point.numArgs; ++place) {
                if (point.conditions[place]) {
                    found.push_back({ .entryPoint = point.entryPoint.get(),
                        .name = row.name ? std::string_view(row.name) : std::string_view(),
                        .argument = types[place].name ? std::string_view(types[place].name) : std::string_view(),
                        .place = place,
                        .isItem = types[place].isItem != 0,
                        .conditions = &point.conditions[place] });
                }
            }
        }
        return found;
    }

    /**
     * The form a filter argument points to, null where it is not one: the engine passes each as a pointer to a pointer
     * to the form (DetectionManager::CanRunDetection builds them on its stack), so the form is the pointer the argument
     * points to, taken where the game finds a form of its form ID at that very address. Safe on the hook's threads.
     */
    RE::TESForm* getPerkEntryPointForm(const void* argument)
    {
        constexpr std::uintptr_t FORM_ID_OFFSET = offsetof(RE::TESForm, formID);
        std::uintptr_t pointer = 0;
        if (!argument || !readPointerGuarded(static_cast<const std::uintptr_t*>(argument), &pointer) || pointer < 0x10000) {
            return nullptr;
        }
        std::uintptr_t idWord = 0;
        if (!readPointerGuarded(reinterpret_cast<const std::uintptr_t*>(pointer + FORM_ID_OFFSET), &idWord)) {
            return nullptr;
        }
        const auto form = RE::TESForm::GetFormByID(static_cast<std::uint32_t>(idWord));
        return form && reinterpret_cast<std::uintptr_t>(form) == pointer ? form : nullptr;
    }
}
