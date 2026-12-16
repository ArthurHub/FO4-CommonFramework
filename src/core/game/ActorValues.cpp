#include "ActorValues.h"

namespace f4cf::game
{
    /**
     * The most a value fills to now, as full health or action points: its base with the permanent and temporary modifiers,
     * what a chem adds while it lasts too; the value now is this less its damage. GetPermanentActorValue() leaves the
     * temporary modifier out, so filling a value to it takes a chem's bonus away.
     */
    float getMaxActorValue(const RE::Actor& actor, const RE::ActorValueInfo& value)
    {
        return actor.GetPermanentActorValue(value) + actor.GetModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, value);
    }

    /**
     * Brings what a value is now to a target and leaves its maximum as it is: for health, action points, radiation, a limb's
     * condition. It goes through the value's damage: raising it takes damage back, so it stops at the maximum, and lowering
     * it does damage. Radiation is kept the other way round, as damage that counts up from a maximum of 0, and is raised by
     * damage too, as a restore would clamp it to 0.
     */
    void setCurrentActorValue(RE::Actor& actor, const RE::ActorValueInfo& value, const float target)
    {
        const float delta = target - actor.GetActorValue(value);
        const bool countsUp = &value == RE::ActorValue::GetSingleton()->rads;
        if (delta > 0.0f && !countsUp) {
            actor.RestoreActorValue(value, delta);
        } else if (delta < 0.0f || delta > 0.0f) {
            actor.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, value, delta);
        }
    }

    /**
     * Brings what a value is now to a target by moving its base, so what perks and chems add to it stays on top and goes as
     * it wears off: for a value with no maximum to fill, as movement speed (speedMult, a percent: 100 is the game's speed).
     */
    void setActorValueThroughBase(RE::Actor& actor, const RE::ActorValueInfo& value, const float target)
    {
        const float delta = target - actor.GetActorValue(value);
        actor.SetBaseActorValue(value, actor.GetBaseActorValue(value) + delta);
    }

    /**
     * Sets the permanent bonus on a value, as more carry weight, 0 for none: the whole of its permanent modifier, also what
     * else put something there. The engine's own ModActorValue() adds to it, and the game saves it, so a mod that adds its
     * bonus on every load has it grow.
     */
    void setPermanentModifier(RE::Actor& actor, const RE::ActorValueInfo& value, const float amount)
    {
        constexpr auto PERMANENT = RE::ACTOR_VALUE_MODIFIER::kPermanent;
        actor.ModActorValue(PERMANENT, value, amount - actor.GetModifier(PERMANENT, value));
    }

    /**
     * Has the game work out a derived value again after a game setting it comes from changed, as carry weight's
     * fAVDCarryWeightBase: the engine keeps the result as the value's base until a value it derives from changes. Drops that
     * base and the cached values, as Actor::ResetDerivedActorValues does for every derived value. Not for a value that is not
     * derived, whose base is its own.
     */
    void refreshDerivedActorValue(RE::Actor& actor, const RE::ActorValueInfo& value)
    {
        actor.avStorage.RemoveBaseActorValue(value);
        actor.ClearCachedActorValues(false);
    }
}
