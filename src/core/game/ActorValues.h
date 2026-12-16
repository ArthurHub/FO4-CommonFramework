#pragma once

// Setting an actor's values, each by the part of the value the job is about: what it is now, its base, or a bonus on it.
// The README says which to use. GetActorValue() is the value now, GetBaseActorValue() its base, and getMaxActorValue() the
// most it fills to, with what a chem adds, which GetPermanentActorValue() leaves out. Game thread only.
namespace f4cf::game
{
    float getMaxActorValue(const RE::Actor& actor, const RE::ActorValueInfo& value);
    void setCurrentActorValue(RE::Actor& actor, const RE::ActorValueInfo& value, float target);
    void setActorValueThroughBase(RE::Actor& actor, const RE::ActorValueInfo& value, float target);
    void setPermanentModifier(RE::Actor& actor, const RE::ActorValueInfo& value, float amount);
    void refreshDerivedActorValue(RE::Actor& actor, const RE::ActorValueInfo& value);
}
