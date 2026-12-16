#include <catch2/catch_test_macros.hpp>

#include "ZeroedObject.h"
#include "core/game/Perks.h"

using f4cf::game::getPerkRanks;
using f4cf::tests::ZeroedObject;

TEST_CASE("Perks: the ranks are the chain of records from the first")
{
    ZeroedObject<RE::BGSPerk> first;
    ZeroedObject<RE::BGSPerk> second;
    ZeroedObject<RE::BGSPerk> third;
    first.get().nextPerk = &second.get();
    second.get().nextPerk = &third.get();

    REQUIRE(getPerkRanks(first.get()) == std::vector<RE::BGSPerk*>{ &first.get(), &second.get(), &third.get() });
    REQUIRE(getPerkRanks(third.get()) == std::vector<RE::BGSPerk*>{ &third.get() });
}

TEST_CASE("Perks: a chain that comes back on itself ends, at its first rank or a later one")
{
    ZeroedObject<RE::BGSPerk> first;
    ZeroedObject<RE::BGSPerk> second;
    first.get().nextPerk = &second.get();

    second.get().nextPerk = &first.get();
    REQUIRE(getPerkRanks(first.get()).size() == 2);

    second.get().nextPerk = &second.get();
    REQUIRE(getPerkRanks(first.get()).size() == 2);
}
