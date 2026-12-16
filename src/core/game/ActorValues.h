#pragma once

// Setting an actor's values, each by the part of the value the job is about: what it is now, its base, or a bonus on it.
// The README says which to use. Reading needs nothing here: GetActorValue() is the value now, GetPermanentActorValue() its
// maximum, GetBaseActorValue() its base. Game thread only.
namespace f4cf::game
{
    void setCurrentActorValue(RE::Actor& actor, const RE::ActorValueInfo& value, float target);
    void setActorValueThroughBase(RE::Actor& actor, const RE::ActorValueInfo& value, float target);
    void setPermanentModifier(RE::Actor& actor, const RE::ActorValueInfo& value, float amount);
    void refreshDerivedActorValue(RE::Actor& actor, const RE::ActorValueInfo& value);
}
