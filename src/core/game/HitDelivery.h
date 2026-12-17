#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <utility>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    /**
     * Which hits, or losses of health, a subscriber gets: those the player dealt or took, or every one.
     */
    enum class HitFilter : std::uint8_t
    {
        Player,
        All
    };

    /**
     * Whether a hit passes a filter, by whether the player dealt it and whether the player took it.
     */
    constexpr bool passesHitFilter(const HitFilter filter, const bool byPlayer, const bool onPlayer)
    {
        return filter == HitFilter::All || byPlayer || onPlayer;
    }

    /**
     * Hits, or losses of health, copied on the game's worker threads, held for the game thread and handed to each subscriber whose filter they
     * pass, once a delivery, in the order pushed. At most `capacity` wait: past it the oldest is dropped and counted, as
     * when no frame runs to deliver them. `wants`, `push`, `hasWaiting` and `dropped` are for any thread, the rest for
     * the game thread. T has bool members `byPlayer` and `onPlayer`, and is copied for a subscriber that gets only some.
     */
    template <class T>
    class HitDelivery
    {
    public:
        using Callback = std::function<void(std::span<const T>)>;
        static constexpr std::size_t DEFAULT_CAPACITY = 512;

        explicit HitDelivery(const std::size_t capacity = DEFAULT_CAPACITY)
            : _capacity(capacity == 0 ? 1 : capacity)
        {}

        /**
         * Whether some subscriber wants a hit, by who dealt and who took it: one relaxed load of the subscribers' filters,
         * so a sink can return before it reads anything of a hit nobody wants.
         */
        bool wants(const bool byPlayer, const bool onPlayer) const
        {
            return wantedBy(_wanted.load(std::memory_order_relaxed), byPlayer, onPlayer);
        }

        /**
         * Keeps a hit for the next delivery, unless no subscriber wants it now (the last may have gone since `wants`).
         * Past the capacity the oldest waiting is dropped and counted.
         */
        void push(T hit)
        {
            std::scoped_lock lock(_waitingLock);
            if (!wantedBy(_wanted.load(std::memory_order_relaxed), hit.byPlayer, hit.onPlayer)) {
                return;
            }
            if (_waiting.size() >= _capacity) {
                _waiting.erase(_waiting.begin());
                _dropped.fetch_add(1, std::memory_order_relaxed);
            }
            _waiting.push_back(std::move(hit));
            _hasWaiting.store(true, std::memory_order_relaxed);
        }

        /**
         * Calls `callback` at each delivery with the hits since the last that pass `filter`. The same key replaces the
         * callback and filter of the one before. False, and nothing changed, for an empty callback.
         */
        bool subscribe(const std::string& key, const HitFilter filter, Callback callback)
        {
            if (!callback) {
                return false;
            }
            auto shared = std::make_shared<Callback>(std::move(callback));
            const auto found = std::ranges::find(_subscribers, key, &Subscriber::key);
            if (found != _subscribers.end()) {
                *found = { key, filter, std::move(shared), ++_lastId };
            } else {
                _subscribers.push_back({ key, filter, std::move(shared), ++_lastId });
            }
            updateWanted();
            return true;
        }

        /**
         * Stops calling the key's callback. With the last subscriber gone, the hits waiting are dropped, so none is kept
         * that nobody reads.
         */
        void unsubscribe(const std::string& key)
        {
            const auto removed = std::erase_if(_subscribers, [&key](const Subscriber& subscriber) {
                return subscriber.key == key;
            });
            if (removed > 0) {
                updateWanted();
            }
        }

        /**
         * Whether hits wait: one relaxed load, for a frame to skip the delivery while none does.
         */
        bool hasWaiting() const
        {
            return _hasWaiting.load(std::memory_order_relaxed);
        }

        /**
         * Takes the hits waiting, for a deliver() that comes later.
         */
        std::vector<T> take()
        {
            std::vector<T> hits;
            if (hasWaiting()) {
                std::scoped_lock lock(_waitingLock);
                hits.swap(_waiting);
                _hasWaiting.store(false, std::memory_order_relaxed);
            }
            return hits;
        }

        /**
         * Hands the hits waiting to each subscriber.
         */
        void deliver()
        {
            deliver(take());
        }

        /**
         * Hands hits taken before to each subscriber, in the order subscribed, those that pass its filter, in the order
         * pushed. A subscriber with none that pass is not called. One unsubscribed or replaced by an earlier callback of
         * this delivery is not called, one subscribed in it is from the next. The span is valid only during the call.
         */
        void deliver(const std::vector<T>& hits)
        {
            if (hits.empty()) {
                return;
            }
            // the callbacks may change the subscribers; each is called if it is still subscribed when its turn comes
            const auto subscribers = _subscribers;
            // the player's hits copied apart only where others came too, for an All subscriber
            const bool allPlayerHits = std::ranges::all_of(hits, isPlayerHit);
            std::vector<T> playerHits;
            if (!allPlayerHits && std::ranges::any_of(subscribers, isPlayerSubscriber)) {
                std::ranges::copy_if(hits, std::back_inserter(playerHits), isPlayerHit);
            }
            for (const auto& subscriber : subscribers) {
                if (std::ranges::find(_subscribers, subscriber.id, &Subscriber::id) == _subscribers.end()) {
                    continue;
                }
                const auto passing = subscriber.filter == HitFilter::All || allPlayerHits ? std::span<const T>(hits) : std::span<const T>(playerHits);
                if (!passing.empty()) {
                    (*subscriber.callback)(passing);
                }
            }
        }

        /**
         * How many hits were dropped past the capacity since the start.
         */
        std::uint64_t dropped() const
        {
            return _dropped.load(std::memory_order_relaxed);
        }

    private:
        static constexpr std::uint8_t WANTS_PLAYER = 1;
        static constexpr std::uint8_t WANTS_ALL = 2;

        struct Subscriber
        {
            std::string key;
            HitFilter filter = HitFilter::Player;
            // shared, so a callback that unsubscribes or replaces itself is not destroyed while it runs
            std::shared_ptr<Callback> callback;
            std::uint64_t id = 0;
        };

        static bool wantedBy(const std::uint8_t wanted, const bool byPlayer, const bool onPlayer)
        {
            return (wanted & WANTS_ALL) != 0 || ((wanted & WANTS_PLAYER) != 0 && (byPlayer || onPlayer));
        }

        static bool isPlayerHit(const T& hit)
        {
            return passesHitFilter(HitFilter::Player, hit.byPlayer, hit.onPlayer);
        }

        static bool isPlayerSubscriber(const Subscriber& subscriber)
        {
            return subscriber.filter == HitFilter::Player;
        }

        /**
         * The union of the subscribers' filters, which the sink and `push` read; set under the waiting lock, so a push
         * never keeps a hit after the last subscriber dropped those waiting.
         */
        void updateWanted()
        {
            std::uint8_t wanted = 0;
            for (const auto& subscriber : _subscribers) {
                wanted |= subscriber.filter == HitFilter::All ? WANTS_ALL : WANTS_PLAYER;
            }
            std::scoped_lock lock(_waitingLock);
            _wanted.store(wanted, std::memory_order_relaxed);
            if (wanted == 0) {
                _waiting.clear();
                _hasWaiting.store(false, std::memory_order_relaxed);
            }
        }

        const std::size_t _capacity;

        // any thread: the hits waiting, guarded by the lock; the filters' union and the counters, read without it
        std::mutex _waitingLock;
        std::vector<T> _waiting;
        std::atomic<std::uint8_t> _wanted{ 0 };
        std::atomic<bool> _hasWaiting{ false };
        std::atomic<std::uint64_t> _dropped{ 0 };

        // game thread: the subscribers in the order subscribed
        std::vector<Subscriber> _subscribers;
        std::uint64_t _lastId = 0;
    };
}
