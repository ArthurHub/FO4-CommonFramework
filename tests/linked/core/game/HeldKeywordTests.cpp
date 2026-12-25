#include <catch2/catch_test_macros.hpp>

#include "ZeroedObject.h"
#include "core/game/HeldKeyword.h"

using namespace f4cf::game;
using f4cf::tests::ZeroedObject;

TEST_CASE("HeldKeyword: with no actor or no keyword the hold is on and changes nothing")
{
    ZeroedObject<RE::BGSKeyword> keyword;
    int asked = 0;
    const auto nobody = [&asked]() -> RE::Actor* {
        ++asked;
        return nullptr;
    };
    SaveHolds holds;

    holds.hold("noDamage", heldKeywordSteps(nobody, &keyword.get()));
    CHECK(holds.isOn("noDamage"));
    CHECK_FALSE(holds.isApplied("noDamage"));
    CHECK(asked == 1);

    // the actor is asked for again after a save, as it may be there by then
    holds.gameSaving();
    holds.gameSaved();
    CHECK(asked == 2);
    holds.release("noDamage");
    CHECK(asked == 2);

    holds.hold("noDamage", heldKeywordSteps(nobody, nullptr));
    CHECK_FALSE(holds.isApplied("noDamage"));
    CHECK(asked == 2);
}
