#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "ZeroedObject.h"
#include "core/game/HeldGlobals.h"

using namespace f4cf::game;
using Catch::Matchers::WithinAbs;
using f4cf::tests::ZeroedObject;

namespace
{
    constexpr float TOLERANCE = 0.0001f;

    /**
     * Two of the game's globals, at 5 and 1, held at 100 and 0 with a third that is not loaded.
     */
    struct Globals
    {
        ZeroedObject<RE::TESGlobal> firstObject, secondObject;
        RE::TESGlobal& first = firstObject.get();
        RE::TESGlobal& second = secondObject.get();
        HeldGlobals held;

        Globals()
        {
            first.value = 5.0f;
            second.value = 1.0f;
            held = HeldGlobals({ { &first, 100.0f }, { nullptr, 7.0f }, { &second, 0.0f } });
        }
    };
}

TEST_CASE("HeldGlobals: globals are held, and out of the game while a save is written")
{
    Globals globals;
    SaveHolds holds;

    holds.hold("legendary", globals.held.steps());
    CHECK_THAT(globals.first.value, WithinAbs(100.0f, TOLERANCE));
    CHECK_THAT(globals.second.value, WithinAbs(0.0f, TOLERANCE));
    REQUIRE(globals.held.getOriginal(globals.first));
    CHECK_THAT(*globals.held.getOriginal(globals.first), WithinAbs(5.0f, TOLERANCE));

    holds.gameSaving();
    CHECK_THAT(globals.first.value, WithinAbs(5.0f, TOLERANCE));
    CHECK_THAT(globals.second.value, WithinAbs(1.0f, TOLERANCE));
    CHECK_FALSE(globals.held.getOriginal(globals.first));

    holds.gameSaved();
    CHECK_THAT(globals.first.value, WithinAbs(100.0f, TOLERANCE));

    holds.release("legendary");
    CHECK_THAT(globals.first.value, WithinAbs(5.0f, TOLERANCE));
    CHECK_THAT(globals.second.value, WithinAbs(1.0f, TOLERANCE));
}

TEST_CASE("HeldGlobals: a load's own value is left, and a global it gave none is put back")
{
    Globals globals;
    SaveHolds holds;
    holds.hold("legendary", globals.held.steps());

    // the save has a value of the first, and none of the second
    globals.first.value = 20.0f;
    holds.endAll();

    CHECK_THAT(globals.first.value, WithinAbs(20.0f, TOLERANCE));
    CHECK_THAT(globals.second.value, WithinAbs(1.0f, TOLERANCE));
    CHECK_FALSE(globals.held.getOriginal(globals.second));
}

TEST_CASE("HeldGlobals: a hold needs only the steps")
{
    ZeroedObject<RE::TESGlobal> object;
    auto& global = object.get();
    SaveHolds holds;

    holds.hold("legendary", HeldGlobals({ { &global, 100.0f } }).steps());
    CHECK_THAT(global.value, WithinAbs(100.0f, TOLERANCE));

    holds.release("legendary");
    CHECK_THAT(global.value, WithinAbs(0.0f, TOLERANCE));
}
