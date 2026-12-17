#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "core/game/HitDelivery.h"

using f4cf::game::HitDelivery;
using f4cf::game::HitFilter;
using f4cf::game::passesHitFilter;

namespace
{
    struct FakeHit
    {
        int id = 0;
        bool byPlayer = false;
        bool onPlayer = false;
    };

    FakeHit dealt(const int id)
    {
        return { .id = id, .byPlayer = true };
    }

    FakeHit taken(const int id)
    {
        return { .id = id, .onPlayer = true };
    }

    FakeHit between(const int id)
    {
        return { .id = id };
    }

    /**
     * A subscriber's calls: the ids of each call's hits.
     */
    struct Calls
    {
        std::vector<std::vector<int>> calls;

        HitDelivery<FakeHit>::Callback callback()
        {
            return [this](const std::span<const FakeHit> hits) {
                auto& ids = calls.emplace_back();
                for (const auto& hit : hits) {
                    ids.push_back(hit.id);
                }
            };
        }
    };
}

TEST_CASE("HitDelivery: Player passes a hit the player dealt or took, All passes every one")
{
    CHECK(passesHitFilter(HitFilter::Player, true, false));
    CHECK(passesHitFilter(HitFilter::Player, false, true));
    CHECK(passesHitFilter(HitFilter::Player, true, true));
    CHECK_FALSE(passesHitFilter(HitFilter::Player, false, false));
    CHECK(passesHitFilter(HitFilter::All, false, false));
    CHECK(passesHitFilter(HitFilter::All, true, true));
}

TEST_CASE("HitDelivery: nothing is wanted or kept without a subscriber")
{
    HitDelivery<FakeHit> delivery;
    CHECK_FALSE(delivery.wants(true, true));
    delivery.push(dealt(1));
    CHECK_FALSE(delivery.hasWaiting());

    Calls calls;
    REQUIRE(delivery.subscribe("a", HitFilter::Player, calls.callback()));
    CHECK(delivery.wants(true, false));
    CHECK(delivery.wants(false, true));
    CHECK_FALSE(delivery.wants(false, false));
    delivery.deliver();
    CHECK(calls.calls.empty());
}

TEST_CASE("HitDelivery: wants follows the union of the subscribers' filters")
{
    HitDelivery<FakeHit> delivery;
    Calls player;
    Calls all;
    delivery.subscribe("player", HitFilter::Player, player.callback());
    delivery.subscribe("all", HitFilter::All, all.callback());
    CHECK(delivery.wants(false, false));

    delivery.unsubscribe("all");
    CHECK_FALSE(delivery.wants(false, false));
    CHECK(delivery.wants(true, false));

    delivery.unsubscribe("player");
    CHECK_FALSE(delivery.wants(true, true));
}

TEST_CASE("HitDelivery: an empty callback is refused")
{
    HitDelivery<FakeHit> delivery;
    CHECK_FALSE(delivery.subscribe("a", HitFilter::All, nullptr));
    CHECK_FALSE(delivery.wants(false, false));
}

TEST_CASE("HitDelivery: each subscriber gets the hits its filter passes, in order, once")
{
    HitDelivery<FakeHit> delivery;
    Calls player;
    Calls all;
    delivery.subscribe("player", HitFilter::Player, player.callback());
    delivery.subscribe("all", HitFilter::All, all.callback());

    delivery.push(dealt(1));
    delivery.push(between(2));
    delivery.push(taken(3));
    delivery.push(between(4));
    CHECK(delivery.hasWaiting());
    delivery.deliver();
    CHECK_FALSE(delivery.hasWaiting());

    CHECK(player.calls == std::vector<std::vector<int>>{ { 1, 3 } });
    CHECK(all.calls == std::vector<std::vector<int>>{ { 1, 2, 3, 4 } });

    delivery.deliver();
    CHECK(player.calls.size() == 1);
    CHECK(all.calls.size() == 1);
}

TEST_CASE("HitDelivery: a subscriber with no hit that passes is not called")
{
    HitDelivery<FakeHit> delivery;
    Calls player;
    Calls all;
    delivery.subscribe("player", HitFilter::Player, player.callback());
    delivery.subscribe("all", HitFilter::All, all.callback());

    delivery.push(between(1));
    delivery.deliver();
    CHECK(player.calls.empty());
    CHECK(all.calls == std::vector<std::vector<int>>{ { 1 } });
}

TEST_CASE("HitDelivery: a Player subscriber alone keeps no hit between others")
{
    HitDelivery<FakeHit> delivery;
    Calls player;
    delivery.subscribe("player", HitFilter::Player, player.callback());
    delivery.push(between(1));
    CHECK_FALSE(delivery.hasWaiting());
}

TEST_CASE("HitDelivery: hits taken are delivered later, without those pushed since")
{
    HitDelivery<FakeHit> delivery;
    Calls calls;
    delivery.subscribe("a", HitFilter::All, calls.callback());
    delivery.push(dealt(1));
    const auto taken = delivery.take();
    CHECK_FALSE(delivery.hasWaiting());
    delivery.push(dealt(2));

    delivery.deliver(taken);
    CHECK(calls.calls == std::vector<std::vector<int>>{ { 1 } });
    CHECK(delivery.take().size() == 1);
    CHECK(delivery.take().empty());
}

TEST_CASE("HitDelivery: past the capacity the oldest are dropped and counted")
{
    HitDelivery<FakeHit> delivery(3);
    Calls all;
    delivery.subscribe("all", HitFilter::All, all.callback());
    for (int id = 1; id <= 5; ++id) {
        delivery.push(between(id));
    }
    CHECK(delivery.dropped() == 2);
    delivery.deliver();
    CHECK(all.calls == std::vector<std::vector<int>>{ { 3, 4, 5 } });
}

TEST_CASE("HitDelivery: the last unsubscribe drops what waits")
{
    HitDelivery<FakeHit> delivery;
    Calls first;
    delivery.subscribe("a", HitFilter::All, first.callback());
    delivery.push(between(1));
    delivery.unsubscribe("a");
    CHECK_FALSE(delivery.hasWaiting());

    Calls second;
    delivery.subscribe("b", HitFilter::All, second.callback());
    delivery.deliver();
    CHECK(second.calls.empty());
    CHECK(first.calls.empty());
    CHECK(delivery.dropped() == 0);
}

TEST_CASE("HitDelivery: an unsubscribe that leaves another keeps what waits for it")
{
    HitDelivery<FakeHit> delivery;
    Calls a;
    Calls b;
    delivery.subscribe("a", HitFilter::All, a.callback());
    delivery.subscribe("b", HitFilter::All, b.callback());
    delivery.push(between(1));
    delivery.unsubscribe("a");
    delivery.deliver();
    CHECK(a.calls.empty());
    CHECK(b.calls == std::vector<std::vector<int>>{ { 1 } });
}

TEST_CASE("HitDelivery: one unsubscribed by an earlier callback is not called, one subscribed is from the next delivery")
{
    HitDelivery<FakeHit> delivery;
    Calls later;
    Calls added;
    bool changed = false;
    delivery.subscribe("first", HitFilter::All, [&](std::span<const FakeHit>) {
        if (!changed) {
            changed = true;
            delivery.unsubscribe("later");
            delivery.subscribe("added", HitFilter::All, added.callback());
        }
    });
    delivery.subscribe("later", HitFilter::All, later.callback());

    delivery.push(between(1));
    delivery.deliver();
    CHECK(later.calls.empty());
    CHECK(added.calls.empty());

    delivery.push(between(2));
    delivery.deliver();
    CHECK(later.calls.empty());
    CHECK(added.calls == std::vector<std::vector<int>>{ { 2 } });
}

TEST_CASE("HitDelivery: one replaced by an earlier callback is called anew from the next delivery")
{
    HitDelivery<FakeHit> delivery;
    Calls before;
    Calls after;
    bool replaced = false;
    delivery.subscribe("first", HitFilter::All, [&](std::span<const FakeHit>) {
        if (!replaced) {
            replaced = true;
            delivery.subscribe("later", HitFilter::All, after.callback());
        }
    });
    delivery.subscribe("later", HitFilter::All, before.callback());

    delivery.push(between(1));
    delivery.deliver();
    CHECK(before.calls.empty());
    CHECK(after.calls.empty());

    delivery.push(between(2));
    delivery.deliver();
    CHECK(before.calls.empty());
    CHECK(after.calls == std::vector<std::vector<int>>{ { 2 } });
}

TEST_CASE("HitDelivery: a callback may unsubscribe itself")
{
    HitDelivery<FakeHit> delivery;
    int calls = 0;
    delivery.subscribe("self", HitFilter::All, [&](std::span<const FakeHit>) {
        ++calls;
        delivery.unsubscribe("self");
    });
    delivery.push(between(1));
    delivery.deliver();
    CHECK(calls == 1);
    CHECK_FALSE(delivery.wants(false, false));
}

TEST_CASE("HitDelivery: the same key replaces the callback and the filter")
{
    HitDelivery<FakeHit> delivery;
    Calls before;
    Calls after;
    delivery.subscribe("a", HitFilter::All, before.callback());
    delivery.subscribe("a", HitFilter::Player, after.callback());
    CHECK_FALSE(delivery.wants(false, false));

    delivery.push(dealt(1));
    delivery.deliver();
    CHECK(before.calls.empty());
    CHECK(after.calls == std::vector<std::vector<int>>{ { 1 } });
}

TEST_CASE("HitDelivery: pushes from several threads during deliveries are each delivered or dropped")
{
    HitDelivery<FakeHit> delivery(64);
    std::size_t delivered = 0;
    delivery.subscribe("all", HitFilter::All, [&](const std::span<const FakeHit> hits) {
        delivered += hits.size();
    });

    constexpr int THREADS = 4;
    constexpr int PUSHES = 5000;
    std::atomic<int> running = THREADS;
    std::vector<std::thread> threads;
    for (int thread = 0; thread < THREADS; ++thread) {
        threads.emplace_back([&, thread] {
            for (int i = 0; i < PUSHES; ++i) {
                delivery.push(between(thread * PUSHES + i));
            }
            --running;
        });
    }
    while (running > 0) {
        delivery.deliver();
    }
    for (auto& thread : threads) {
        thread.join();
    }
    delivery.deliver();

    CHECK(delivered + delivery.dropped() == static_cast<std::size_t>(THREADS * PUSHES));
}
