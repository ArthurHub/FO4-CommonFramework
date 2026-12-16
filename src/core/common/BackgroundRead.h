#pragma once

#include <atomic>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <thread>
#include <utility>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::common
{
    namespace detail
    {
        /**
         * The count backgroundReadsFinished() gives, one for the whole DLL.
         */
        inline std::atomic<std::uint64_t>& finishedReads()
        {
            static std::atomic<std::uint64_t> count{ 0 };
            return count;
        }
    }

    /**
     * How many background reads have finished their work since the DLL loaded, a count that only grows. Any thread. A
     * view that showed a read under way asks again when it moves: the value of every read counted is there to take.
     */
    inline std::uint64_t backgroundReadsFinished()
    {
        return detail::finishedReads().load(std::memory_order_acquire);
    }

    /**
     * Whether an ask for a value read on a worker waits for it. A frame never does, so neither does what a view draws; a run
     * that cannot go on without the value does, which at worst waits as long as reading it there would.
     */
    enum class Await
    {
        No,
        Yes,
    };

    /**
     * A value read once on a worker thread, such as an index of the game's records too slow to build in a frame. The
     * thread that asks owns it (the game thread): the first get() or wait() calls `start` there, which copies what only
     * that thread may read and gives the work, which runs on a thread of its own. get() never waits, null until the
     * work is done; wait() waits for it. Once taken, the value is the owner's to change. An exception the work throws is
     * thrown again by every get() and wait(). Plain std.
     */
    template <typename T>
    class BackgroundRead
    {
    public:
        using Work = std::move_only_function<T()>;
        using Start = std::move_only_function<Work()>;

        explicit BackgroundRead(Start start)
            : _start(std::move(start))
        {}

        /**
         * The value, null while the work runs unless the ask waits. The first call starts it. A function that gives a read's
         * value to both a view and a press takes their Await and passes it here.
         */
        T* get(const Await await = Await::No)
        {
            if (await == Await::Yes) {
                return &wait();
            }
            if (!_value && !_error) {
                if (!_shared) {
                    begin();
                }
                if (!_shared->done.load(std::memory_order_acquire)) {
                    return nullptr;
                }
                take();
            }
            if (_error) {
                std::rethrow_exception(_error);
            }
            return &*_value;
        }

        /**
         * The value, waiting for the work to finish where it runs; the first call starts it. For a run that cannot go
         * on without the value, as a player's press: at worst it waits as long as reading it here would.
         */
        T& wait()
        {
            if (!_value && !_error) {
                if (!_shared) {
                    begin();
                }
                _shared->done.wait(false, std::memory_order_acquire);
                take();
            }
            if (_error) {
                std::rethrow_exception(_error);
            }
            return *_value;
        }

        /**
         * Whether the work is started and its value not taken yet, so a view says it is being read.
         */
        [[nodiscard]] bool reading() const
        {
            return _shared != nullptr;
        }

    private:
        /**
         * What the worker hands over: its value or its exception, then `done`.
         */
        struct Shared
        {
            std::optional<T> value;
            std::exception_ptr error;
            std::atomic<bool> done{ false };
        };

        /**
         * Calls the start on this thread and runs its work on a new one. The thread is detached: nothing waits for it at
         * exit, where Windows ends it before the DLL's statics.
         */
        void begin()
        {
            auto work = _start();
            _shared = std::make_shared<Shared>();
            std::thread([shared = _shared, work = std::move(work)]() mutable {
                try {
                    shared->value.emplace(work());
                } catch (...) {
                    shared->error = std::current_exception();
                }
                shared->done.store(true, std::memory_order_release);
                shared->done.notify_all();
                detail::finishedReads().fetch_add(1, std::memory_order_release);
            }).detach();
        }

        /**
         * Takes the worker's value or exception, once it is done.
         */
        void take()
        {
            if (_shared->value) {
                _value.emplace(std::move(*_shared->value));
            }
            _error = _shared->error;
            _shared.reset();
        }

        Start _start;

        // set while the work runs or its value waits to be taken
        std::shared_ptr<Shared> _shared;

        // the owner's, once taken
        std::optional<T> _value;
        std::exception_ptr _error;
    };
}
