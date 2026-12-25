#include "Spells.h"

namespace
{
    // the actor's caster that casts at once, with no hand and no magicka: the last of Actor::magicCasters. FO4-CommonLib
    // has no names for the values of MagicSystem::CastingSource.
    constexpr auto INSTANT_CASTER = static_cast<RE::MagicSystem::CastingSource>(3);
}

namespace f4cf::game
{
    /**
     * Casts a spell of an actor on itself at once, as Papyrus Spell.Cast(actor, actor): its effects apply in the call, by
     * their conditions, with no animation. False where the actor has no caster.
     */
    bool castSpellOnSelf(RE::Actor& actor, RE::MagicItem& spell)
    {
        const auto caster = actor.GetMagicCaster(INSTANT_CASTER);
        if (!caster) {
            return false;
        }
        caster->CastSpellImmediate(&spell, false, &actor, 1.0f, false, 0.0f, nullptr);
        return true;
    }

    /**
     * The effects on an actor now, each with a record, of its spells, chems, food, gear and addictions; the ones whose
     * conditions hold them off too. The game ends them on its own: keep none past the frame.
     */
    std::vector<RE::ActiveEffect*> getActiveEffects(RE::Actor& actor)
    {
        std::vector<RE::ActiveEffect*> effects;
        if (const auto list = static_cast<RE::MagicTarget&>(actor).GetActiveEffectList()) {
            for (const auto& pointer : list->data) {
                const auto effect = pointer.get();
                if (effect && effect->effect && effect->effect->effectSetting) {
                    effects.push_back(effect);
                }
            }
        }
        return effects;
    }
}
