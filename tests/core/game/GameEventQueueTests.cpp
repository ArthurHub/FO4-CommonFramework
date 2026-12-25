#include <catch2/catch_test_macros.hpp>

#include "core/game/GameEventQueue.h"

using namespace f4cf::game;
using enum GameEventKind;

TEST_CASE("GameEventQueue: keeps the kinds wanted, in the order raised, and hands them over once")
{
    GameEventQueue queue;
    queue.push({ .kind = Death, .subject = 1 });
    CHECK(queue.take().empty());

    queue.want({ Death, Menu });
    CHECK(queue.wants(Death));
    CHECK_FALSE(queue.wants(Hit));
    queue.push({ .kind = Menu, .text = "PipboyMenu" });
    queue.push({ .kind = Hit, .subject = 2 });
    queue.push({ .kind = Death, .subject = 3 });
    const auto events = queue.take();
    REQUIRE(events.size() == 2);
    CHECK(events[0].text == "PipboyMenu");
    CHECK(events[1].subject == 3);
    CHECK(queue.take().empty());
}

TEST_CASE("GameEventQueue: a kind no longer wanted is dropped of those waiting, and the newest past the capacity, counted")
{
    GameEventQueue queue(2);
    queue.want({ Death, Hit });
    queue.push({ .kind = Hit, .subject = 1 });
    queue.push({ .kind = Death, .subject = 2 });
    queue.push({ .kind = Death, .subject = 3 });
    CHECK(queue.dropped() == 1);
    queue.want({ Death });
    const auto events = queue.take();
    REQUIRE(events.size() == 1);
    CHECK(events[0].subject == 2);
    CHECK(queue.dropped() == 1);
}

TEST_CASE("GameEventKinds: a set of kinds, every one among them")
{
    GameEventKinds kinds{ Hit, Menu };
    CHECK(kinds.has(Hit));
    CHECK(kinds.has(Menu));
    CHECK_FALSE(kinds.has(Death));
    kinds.add(GameEventKinds{ Death });
    CHECK(kinds.has(Death));
    CHECK(GameEventKinds{}.empty());
    for (std::size_t kind = 0; kind < GAME_EVENT_KINDS; ++kind) {
        CHECK(GameEventKinds::all().has(static_cast<GameEventKind>(kind)));
    }
}
