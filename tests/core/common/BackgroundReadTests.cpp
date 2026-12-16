#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <future>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "core/common/BackgroundRead.h"

using f4cf::common::Await;
using f4cf::common::BackgroundRead;
using f4cf::common::backgroundReadsFinished;

namespace
{
    /**
     * Asks get() until it gives the value, for at most two seconds; null if it never did.
     */
    template <typename T>
    T* getWithin(BackgroundRead<T>& read)
    {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (std::chrono::steady_clock::now() < until) {
            if (const auto value = read.get()) {
                return value;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return nullptr;
    }
}

TEST_CASE("BackgroundRead: get() gives nothing while the work runs, then its value")
{
    std::promise<void> release;
    auto released = release.get_future().share();
    BackgroundRead<std::string> read([released] {
        return [released] {
            released.wait();
            return std::string("items");
        };
    });

    CHECK_FALSE(read.reading());
    CHECK(read.get() == nullptr);
    CHECK(read.reading());
    CHECK(read.get() == nullptr);

    release.set_value();
    const auto value = getWithin(read);
    REQUIRE(value != nullptr);
    CHECK(*value == "items");
    CHECK_FALSE(read.reading());
    // the same value from then on, the owner's to change
    *value += "!";
    CHECK(*read.get() == "items!");
}

TEST_CASE("BackgroundRead: the start runs once on the asking thread, the work on another")
{
    const auto asking = std::this_thread::get_id();
    int starts = 0;
    std::thread::id startedOn;
    std::thread::id workedOn;
    BackgroundRead<int> read([&] {
        ++starts;
        startedOn = std::this_thread::get_id();
        // what the start copies goes to the work
        std::vector<int> copied{ 1, 2, 3 };
        return [&, copied = std::move(copied)] {
            workedOn = std::this_thread::get_id();
            return static_cast<int>(copied.size());
        };
    });

    read.get();
    read.get();
    CHECK(read.wait() == 3);
    read.get();
    CHECK(starts == 1);
    CHECK(startedOn == asking);
    CHECK(workedOn != asking);
}

TEST_CASE("BackgroundRead: wait() starts the work where nothing did and waits for it")
{
    BackgroundRead<int> read([] {
        return [] {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            return 42;
        };
    });

    CHECK(read.wait() == 42);
    CHECK_FALSE(read.reading());
    REQUIRE(read.get() != nullptr);
    CHECK(*read.get() == 42);
}

TEST_CASE("BackgroundRead: wait() after get() waits for the work get() started")
{
    std::promise<void> release;
    auto released = release.get_future().share();
    int starts = 0;
    BackgroundRead<int> read([&] {
        ++starts;
        return [released] {
            released.wait();
            return 7;
        };
    });

    CHECK(read.get() == nullptr);
    std::thread releaser([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        release.set_value();
    });
    CHECK(read.wait() == 7);
    releaser.join();
    CHECK(starts == 1);
}

TEST_CASE("BackgroundRead: get(Await::Yes) waits for the value, get(Await::No) never does")
{
    std::promise<void> release;
    auto released = release.get_future().share();
    BackgroundRead<int> read([released] {
        return [released] {
            released.wait();
            return 7;
        };
    });

    CHECK(read.get(Await::No) == nullptr);
    std::thread releaser([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        release.set_value();
    });
    const auto value = read.get(Await::Yes);
    releaser.join();
    REQUIRE(value != nullptr);
    CHECK(*value == 7);
    CHECK(read.get(Await::No) == value);
    CHECK(read.get(Await::Yes) == value);
}

TEST_CASE("BackgroundRead: an exception of the work is thrown again by every ask")
{
    BackgroundRead<int> read([] {
        return []() -> int {
            throw std::runtime_error("no data handler");
        };
    });

    CHECK_THROWS_AS(read.wait(), std::runtime_error);
    CHECK_THROWS_AS(read.get(), std::runtime_error);
    CHECK_THROWS_AS(read.get(Await::Yes), std::runtime_error);
    CHECK_THROWS_AS(read.wait(), std::runtime_error);
    CHECK_FALSE(read.reading());
}

TEST_CASE("BackgroundRead: a start that throws starts nothing, and the next ask starts again")
{
    int starts = 0;
    BackgroundRead<int> read([&]() -> BackgroundRead<int>::Work {
        if (++starts == 1) {
            throw std::runtime_error("not yet");
        }
        return [] {
            return 5;
        };
    });

    CHECK_THROWS_AS(read.get(), std::runtime_error);
    CHECK_FALSE(read.reading());
    CHECK(read.wait() == 5);
    CHECK(starts == 2);
}

TEST_CASE("BackgroundRead: the finished count moves once the value is there to take")
{
    std::promise<void> release;
    auto released = release.get_future().share();
    BackgroundRead<int> read([released] {
        return [released] {
            released.wait();
            return 1;
        };
    });

    const auto before = backgroundReadsFinished();
    CHECK(read.get() == nullptr);
    CHECK(backgroundReadsFinished() == before);

    release.set_value();
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (backgroundReadsFinished() == before && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(backgroundReadsFinished() == before + 1);
    // counted after its value is handed over, so an ask on seeing the count gets it
    CHECK(read.get() != nullptr);
}
