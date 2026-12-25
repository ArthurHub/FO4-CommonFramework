#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    /**
     * A kind of the game's events. What a GameEvent of each has in `subject`, `object`, `form`, `number` and `flag` is told
     * here; a field not named has nothing.
     */
    enum class GameEventKind : std::uint8_t
    {
        // subject: hit; object: who hit it; form: the weapon, spell or explosion; amount: the damage to health
        Hit,
        // subject: dying; object: its killer; flag: dead, after the event of it dying
        Death,
        // subject: the actor whose combat state changed; object: its target; number: 0 none, 1 combat, 2 searching
        Combat,
        // subject: an actor that goes down
        Bleedout,
        // subject: an actor; form: the condition of the limb crippled
        LimbCrippled,
        // subject: activated; object: who activated it
        Activate,
        // subject: what opened or closed; object: who did it; flag: opened
        OpenClose,
        // subject: what was locked or unlocked; flag: locked now
        Lock,
        // subject: an actor; object: the furniture; flag: got in, else out
        Furniture,
        // subject: the trigger; object: what is in it; flag: entered, else left
        Trigger,
        // subject: what the player grabbed or let go; flag: grabbed
        Grab,
        // subject: an actor; form: the item; flag: equipped, else unequipped
        Equip,
        // subject: who has the item now, none for dropped or destroyed; object: who had it; form: the item; number: how many
        ItemMoved,
        // form: the cell; number: 0 about to attach, 1 attached, 2 about to detach, 3 detached
        CellAttach,
        // form: the cell, every reference of it loaded
        CellLoaded,
        // subject: an actor; form: the location it is in now; number: the form ID of the one it left
        Location,
        // a save loaded
        SaveLoaded,
        // subject: a reference put back to how its plugin has it
        Reset,
        // form: the quest; flag: started, else stopped
        QuestStartStop,
        // form: the quest; number: the stage set
        QuestStage,
        // form: the scene; number: what of it, 0 begins, 1 ends
        Scene,
        // subject: who speaks; form: the line; number: 0 begins, 1 ends
        Line,
        // subject: an actor; form: its AI package; number: 0 starts, 1 changes, 2 ends
        Package,
        // subject: who the effect is on; object: who cast it; number: the effect's number on it; flag: put on, else gone
        Effect,
        // subject: who cast it; form: the spell
        SpellCast,
        // text: the menu; flag: opened
        Menu,
    };

    inline constexpr std::size_t GAME_EVENT_KINDS = static_cast<std::size_t>(GameEventKind::Menu) + 1;

    /**
     * A set of kinds of events.
     */
    class GameEventKinds
    {
    public:
        constexpr GameEventKinds() = default;

        constexpr GameEventKinds(const std::initializer_list<GameEventKind> kinds)
        {
            for (const auto kind : kinds) {
                add(kind);
            }
        }

        static constexpr GameEventKinds all()
        {
            return fromBits((std::uint64_t{ 1 } << GAME_EVENT_KINDS) - 1);
        }

        static constexpr GameEventKinds fromBits(const std::uint64_t bits)
        {
            GameEventKinds kinds;
            kinds._bits = bits;
            return kinds;
        }

        constexpr void add(const GameEventKind kind)
        {
            _bits |= std::uint64_t{ 1 } << static_cast<unsigned>(kind);
        }

        constexpr void add(const GameEventKinds& kinds)
        {
            _bits |= kinds._bits;
        }

        [[nodiscard]] constexpr bool has(const GameEventKind kind) const
        {
            return (_bits >> static_cast<unsigned>(kind) & 1) != 0;
        }

        [[nodiscard]] constexpr bool empty() const
        {
            return _bits == 0;
        }

        [[nodiscard]] constexpr std::uint64_t bits() const
        {
            return _bits;
        }

        constexpr bool operator==(const GameEventKinds&) const = default;

    private:
        std::uint64_t _bits = 0;
    };

    /**
     * One of the game's events, copied on the thread it was raised on into plain values: references and records by their
     * form IDs, 0 for none, as either may be gone when it is read. What each field has is the kind's to say.
     */
    struct GameEvent
    {
        GameEventKind kind = GameEventKind::Hit;
        std::uint32_t subject = 0;
        std::uint32_t object = 0;
        std::uint32_t form = 0;
        std::int32_t number = 0;
        float amount = 0.0f;
        bool flag = false;
        std::string text;
        std::chrono::steady_clock::time_point time;
    };

    /**
     * The game's events of the kinds wanted, held for the game thread. At most `capacity` wait: past it the newest is
     * dropped and counted, as a flood is told by its start. `wants`, `push` and `dropped` are for any thread.
     */
    class GameEventQueue
    {
    public:
        static constexpr std::size_t DEFAULT_CAPACITY = 2048;

        explicit GameEventQueue(const std::size_t capacity = DEFAULT_CAPACITY)
            : _capacity(capacity)
        {}

        /**
         * Whether a kind is wanted: one relaxed load, so a sink can return before it reads anything of an event nobody wants.
         */
        [[nodiscard]] bool wants(const GameEventKind kind) const
        {
            return GameEventKinds::fromBits(_wanted.load(std::memory_order_relaxed)).has(kind);
        }

        /**
         * Sets the kinds wanted. The events waiting of a kind not among them are dropped, not counted.
         */
        void want(const GameEventKinds kinds)
        {
            std::scoped_lock lock(_lock);
            _wanted.store(kinds.bits(), std::memory_order_relaxed);
            std::erase_if(_waiting, [&](const GameEvent& event) {
                return !kinds.has(event.kind);
            });
            _hasWaiting.store(!_waiting.empty(), std::memory_order_relaxed);
        }

        void push(GameEvent event)
        {
            std::scoped_lock lock(_lock);
            if (!wants(event.kind)) {
                return;
            }
            if (_waiting.size() >= _capacity) {
                _dropped.fetch_add(1, std::memory_order_relaxed);
                return;
            }
            _waiting.push_back(std::move(event));
            _hasWaiting.store(true, std::memory_order_relaxed);
        }

        /**
         * Takes the events waiting, in the order raised.
         */
        std::vector<GameEvent> take()
        {
            std::vector<GameEvent> events;
            if (_hasWaiting.load(std::memory_order_relaxed)) {
                std::scoped_lock lock(_lock);
                events.swap(_waiting);
                _hasWaiting.store(false, std::memory_order_relaxed);
            }
            return events;
        }

        /**
         * How many events were dropped past the capacity since the start.
         */
        [[nodiscard]] std::uint64_t dropped() const
        {
            return _dropped.load(std::memory_order_relaxed);
        }

    private:
        const std::size_t _capacity;
        std::mutex _lock;
        std::vector<GameEvent> _waiting;
        std::atomic<std::uint64_t> _wanted{ 0 };
        std::atomic<bool> _hasWaiting{ false };
        std::atomic<std::uint64_t> _dropped{ 0 };
    };
}
