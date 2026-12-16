#include <catch2/catch_test_macros.hpp>

#include <cstring>

#include "ZeroedObject.h"
#include "core/game/Factions.h"
#include "core/game/GameUtils.h"
#include "core/game/Hostility.h"

using namespace f4cf::game;
using f4cf::tests::ZeroedObject;

namespace
{
    /**
     * Sets an actor's life state where its runtime has it, as ActorState::GetLifeState reads it.
     */
    void setLifeState(RE::Actor& actor, const RE::LIFE_STATE state)
    {
        const std::uint32_t flags = std::to_underlying(state) << (REL::Module::IsVR() ? 18 : 17);
        std::memcpy(reinterpret_cast<std::byte*>(static_cast<RE::ActorState*>(&actor)) + 0x08, &flags, sizeof(flags));
    }
}

TEST_CASE("GameUtils: an actor is dead from its dying on, and not while only down")
{
    ZeroedObject<RE::Actor> actor;
    REQUIRE_FALSE(isDead(actor.get()));

    for (const auto state : { RE::LIFE_STATE::kDying, RE::LIFE_STATE::kDead }) {
        setLifeState(actor.get(), state);
        REQUIRE(isDead(actor.get()));
    }
    for (const auto state : { RE::LIFE_STATE::kUnconscious, RE::LIFE_STATE::kEssentialDown, RE::LIFE_STATE::kBleedout }) {
        setLifeState(actor.get(), state);
        REQUIRE_FALSE(isDead(actor.get()));
    }
}

TEST_CASE("Hostility: an attack by an actor that is not there is over")
{
    DelayedAttack attack{ RE::ObjectRefHandle() };

    REQUIRE(attack.poll());
}

TEST_CASE("Factions: a Unique NPC's factions are left alone, as its record has them")
{
    ZeroedObject<RE::Actor> actor;
    ZeroedObject<RE::TESNPC> npc;
    ZeroedObject<RE::TESFaction> faction;
    npc.get().formType = RE::ENUM_FORM_ID::kNPC_;
    npc.get().actorData.actorBaseFlags.set(RE::ACTOR_BASE_DATA::Flag::kUnique);
    actor.get().data.objectReference = &npc.get();

    REQUIRE_FALSE(joinOnlyFaction(actor.get(), faction.get()));
}
