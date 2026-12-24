#include "HookBytes.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <format>
#include <limits>

namespace f4cf::common
{
    namespace
    {
        constexpr std::uint8_t INT3 = 0xCC;
        constexpr std::uint8_t LONG_JUMP_OPCODE = 0xE9;
        constexpr std::uint8_t SHORT_JUMP_OPCODE = 0xEB;
        constexpr std::array<std::uint8_t, 2> INDIRECT_JUMP_OPCODE{ 0xFF, 0x25 };
        constexpr std::size_t OFFSET_SIZE = sizeof(std::int32_t);

        /**
         * The 32-bit offset from `base` to `to`, none where `to` is out of its reach.
         */
        std::optional<std::int32_t> offsetTo(const std::uintptr_t base, const std::uintptr_t to)
        {
            const auto offset = static_cast<std::int64_t>(to) - static_cast<std::int64_t>(base);
            if (offset < std::numeric_limits<std::int32_t>::min() || offset > std::numeric_limits<std::int32_t>::max()) {
                return std::nullopt;
            }
            return static_cast<std::int32_t>(offset);
        }

        std::int32_t readOffset(const std::uint8_t* at)
        {
            std::int32_t value = 0;
            std::memcpy(&value, at, sizeof(value));
            return value;
        }

        std::uintptr_t plus(const std::uintptr_t base, const std::int64_t offset)
        {
            return static_cast<std::uintptr_t>(static_cast<std::int64_t>(base) + offset);
        }

        /**
         * The `size` bytes at an address within the bytes read around the start, none where they are not all there.
         */
        std::optional<std::span<const std::uint8_t>> bytesAt(const FunctionStartBytes& bytes, const std::uintptr_t address, const std::size_t size)
        {
            const auto beforeBase = bytes.function - bytes.before.size();
            if (address >= beforeBase && address + size <= bytes.function) {
                return bytes.before.subspan(address - beforeBase, size);
            }
            if (address >= bytes.function && address + size <= bytes.function + bytes.start.size()) {
                return bytes.start.subspan(address - bytes.function, size);
            }
            return std::nullopt;
        }

        /**
         * Reads another hook's jump at the start into the plan: its form, where it lands and the offset a chain rewrites;
         * the plan's problem where the start is no jump a hook chains onto.
         */
        void readJump(const FunctionStartBytes& bytes, FunctionStartPlan& plan)
        {
            const auto start = bytes.start;
            const auto function = bytes.function;
            if (start[0] == LONG_JUMP_OPCODE) {
                plan.form = FunctionStartForm::LongJump;
                plan.offsetAt = function + 1;
                plan.target = plus(function + LONG_JUMP_SIZE, readOffset(start.data() + 1));
            } else if (start[0] == INDIRECT_JUMP_OPCODE[0] && start[1] == INDIRECT_JUMP_OPCODE[1]) {
                plan.form = FunctionStartForm::IndirectJump;
                plan.offsetAt = function + INDIRECT_JUMP_OPCODE.size();
                plan.addressAt = plus(function + INDIRECT_JUMP_SIZE, readOffset(start.data() + INDIRECT_JUMP_OPCODE.size()));
                if (const auto address = bytesAt(bytes, plan.addressAt, sizeof(std::uint64_t))) {
                    std::uint64_t target = 0;
                    std::memcpy(&target, address->data(), sizeof(target));
                    plan.target = static_cast<std::uintptr_t>(target);
                }
            } else if (start[0] == SHORT_JUMP_OPCODE) {
                const auto landing = plus(function + SHORT_JUMP_SIZE, static_cast<std::int8_t>(start[1]));
                const auto longJump = landing < function ? bytesAt(bytes, landing, LONG_JUMP_SIZE) : std::nullopt;
                if (!longJump || (*longJump)[0] != LONG_JUMP_OPCODE) {
                    plan.problem = std::format("a short jump to no long jump in the padding before the function: {}", hexBytes(start.first(START_READ)));
                    return;
                }
                plan.form = FunctionStartForm::HotPatch;
                plan.offsetAt = landing + 1;
                plan.target = plus(landing + LONG_JUMP_SIZE, readOffset(longJump->data() + 1));
            } else {
                plan.problem = std::format("neither the expected instructions nor a jump: {}", hexBytes(start.first(START_READ)));
                return;
            }
            plan.state = FunctionStartState::AlreadyHooked;
            plan.whileRunning = isAtomicStore(plan.offsetAt, OFFSET_SIZE);
        }
    }

    /**
     * The 2 bytes a hot patch stores over a function's start: a short jump from the end of those 2 bytes to the long jump
     * `back` bytes before the start, so for the 5 right before it an offset of -7 (EB F9). None where the long jump would
     * reach over the start, or is further back than a short jump goes.
     */
    std::optional<std::array<std::uint8_t, SHORT_JUMP_SIZE>> shortJumpBack(const std::size_t back)
    {
        if (back < LONG_JUMP_SIZE || back > MAX_PADDING_BACK) {
            return std::nullopt;
        }
        const auto offset = -static_cast<int>(back + SHORT_JUMP_SIZE);
        return std::array{ SHORT_JUMP_OPCODE, static_cast<std::uint8_t>(static_cast<std::int8_t>(offset)) };
    }

    /**
     * A long jump written at `from` that lands on `to` (E9 rel32, the offset from the byte after it); none where `to`
     * is out of the 32-bit offset's reach.
     */
    std::optional<std::array<std::uint8_t, LONG_JUMP_SIZE>> longJump(const std::uintptr_t from, const std::uintptr_t to)
    {
        const auto offset = offsetTo(from + LONG_JUMP_SIZE, to);
        if (!offset) {
            return std::nullopt;
        }
        std::array<std::uint8_t, LONG_JUMP_SIZE> bytes{ LONG_JUMP_OPCODE };
        std::memcpy(bytes.data() + 1, &*offset, sizeof(*offset));
        return bytes;
    }

    /**
     * A jump to any address from anywhere: jmp qword ptr [rip+0] (FF 25 00000000), then the address, little-endian.
     */
    std::array<std::uint8_t, ABSOLUTE_JUMP_SIZE> absoluteJump(const std::uintptr_t to)
    {
        std::array<std::uint8_t, ABSOLUTE_JUMP_SIZE> bytes{ INDIRECT_JUMP_OPCODE[0], INDIRECT_JUMP_OPCODE[1] };
        const auto address = static_cast<std::uint64_t>(to);
        std::memcpy(bytes.data() + INDIRECT_JUMP_SIZE, &address, sizeof(address));
        return bytes;
    }

    /**
     * The code that runs a patched function as it was: the instructions the patch went over, copied, then an absolute
     * jump on to `back`, the first byte past them. The copied instructions run anywhere only if none is RIP-relative.
     */
    std::vector<std::uint8_t> thunk(const std::span<const std::uint8_t> copied, const std::uintptr_t back)
    {
        std::vector<std::uint8_t> bytes(copied.begin(), copied.end());
        const auto jump = absoluteJump(back);
        bytes.insert(bytes.end(), jump.begin(), jump.end());
        return bytes;
    }

    /**
     * Whether a store of `size` bytes at `address` is one atomic store on x64: a size of 1, 2, 4 or 8, naturally
     * aligned, so it never splits across a cache line and a thread running the bytes sees them all old or all new.
     */
    bool isAtomicStore(const std::uintptr_t address, const std::size_t size)
    {
        return size > 0 && size <= sizeof(std::uint64_t) && std::has_single_bit(size) && address % size == 0;
    }

    /**
     * Bytes as hex for a log, "48 8B C4".
     */
    std::string hexBytes(const std::span<const std::uint8_t> bytes)
    {
        std::string text;
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            text += std::format("{}{:02X}", i ? " " : "", bytes[i]);
        }
        return text;
    }

    /**
     * Reads how a hook goes on a function's start. The expected prologue (whole instructions, at least 5 bytes, none
     * RIP-relative, which a thunk copies) means untouched: a hot patch where the 5 bytes `paddingBack` before a 2-aligned
     * start are int3, safe while the game runs, else a long jump over the start, only at game load. Another hook's jump
     * (E9, FF 25, or a short jump back to an E9) is chained onto by rewriting its 4-byte offset, safe while the game runs
     * where that offset is 4-aligned. Anything else is Invalid.
     */
    FunctionStartPlan planFunctionStartHook(const FunctionStartBytes& bytes, const std::span<const std::uint8_t> prologue, const std::size_t paddingBack)
    {
        FunctionStartPlan plan{ .function = bytes.function };
        if (prologue.size() < LONG_JUMP_SIZE) {
            plan.problem = "the expected instructions are shorter than a long jump";
            return plan;
        }
        if (bytes.start.size() < std::max(prologue.size(), START_READ)) {
            plan.problem = "too few bytes were read from the function's start";
            return plan;
        }
        if (std::ranges::equal(prologue, bytes.start.first(prologue.size()))) {
            plan.state = FunctionStartState::Untouched;
            const auto padding = shortJumpBack(paddingBack) ? bytesAt(bytes, bytes.function - paddingBack, HOT_PATCH_PADDING) : std::nullopt;
            const bool padded = padding && std::ranges::all_of(*padding, [](const std::uint8_t b) {
                return b == INT3;
            });
            plan.form = padded && isAtomicStore(bytes.function, SHORT_JUMP_SIZE) ? FunctionStartForm::HotPatch : FunctionStartForm::LongJump;
            plan.whileRunning = plan.form == FunctionStartForm::HotPatch;
            plan.paddingAt = plan.whileRunning ? bytes.function - paddingBack : 0;
            return plan;
        }
        readJump(bytes, plan);
        return plan;
    }

    /**
     * The writes that put a hook's jump to `jumpTo` on the function's start, in the order to make them; none where
     * `jumpTo` is out of reach or the plan is Invalid. Untouched: a hot patch's long jump into the padding, which no
     * thread runs, then its short jump as one atomic store; or a long jump over the start. AlreadyHooked: the found
     * jump's offset, rewritten to `jumpTo`, its form kept; for an indirect jump `jumpTo` is where the hook's address is.
     */
    std::optional<std::vector<PatchWrite>> functionStartWrites(const FunctionStartPlan& plan, const std::uintptr_t jumpTo)
    {
        if (plan.state == FunctionStartState::Untouched) {
            const bool hotPatch = plan.form == FunctionStartForm::HotPatch;
            const auto at = hotPatch ? plan.paddingAt : plan.function;
            const auto jump = longJump(at, jumpTo);
            const auto shortJump = shortJumpBack(plan.function - at);
            if (!jump || (hotPatch && !shortJump)) {
                return std::nullopt;
            }
            std::vector<PatchWrite> writes{ { .address = at, .bytes = { jump->begin(), jump->end() } } };
            if (hotPatch) {
                writes.push_back({ .address = plan.function, .bytes = { shortJump->begin(), shortJump->end() }, .atomic = true });
            }
            return writes;
        }
        if (plan.state == FunctionStartState::AlreadyHooked) {
            const auto offset = offsetTo(plan.offsetAt + OFFSET_SIZE, jumpTo);
            if (!offset) {
                return std::nullopt;
            }
            std::vector<std::uint8_t> bytes(OFFSET_SIZE);
            std::memcpy(bytes.data(), &*offset, OFFSET_SIZE);
            return std::vector<PatchWrite>{ { .address = plan.offsetAt, .bytes = std::move(bytes), .atomic = isAtomicStore(plan.offsetAt, OFFSET_SIZE) } };
        }
        return std::nullopt;
    }

    /**
     * Where a hook stands now, from the bytes around the start and what it wrote: in place where every write is still
     * there; covered where another hook's jump is, in a form that chains; gone otherwise, the original instructions
     * back or anything else.
     */
    HookPlace placeOfHook(const FunctionStartBytes& now, const std::span<const PatchWrite> written, const std::span<const std::uint8_t> prologue)
    {
        const bool inPlace = !written.empty() && std::ranges::all_of(written, [&](const PatchWrite& write) {
            const auto bytes = bytesAt(now, write.address, write.bytes.size());
            return bytes && std::ranges::equal(*bytes, write.bytes);
        });
        if (inPlace) {
            return HookPlace::InPlace;
        }
        return planFunctionStartHook(now, prologue).state == FunctionStartState::AlreadyHooked ? HookPlace::Covered : HookPlace::Gone;
    }
}
