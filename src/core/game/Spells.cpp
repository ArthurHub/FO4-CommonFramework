#include "Spells.h"

#include <algorithm>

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

    /**
     * The place of an effect among those of the spell or item it comes from. With that spell it tells apart the effects the
     * game holds off, whose uniqueID is 0 until they first act. 0 for one that comes from nothing.
     */
    std::uint32_t getEffectPlace(const RE::ActiveEffect& effect)
    {
        if (!effect.spell) {
            return 0;
        }
        const auto& items = effect.spell->listOfEffects;
        const auto found = std::ranges::find(items, effect.effect);
        return found == items.end() ? 0 : static_cast<std::uint32_t>(found - items.begin());
    }

    /**
     * Whether a spell is one of the actor's own, which it was given in the game and its save keeps (Actor::AddSpell,
     * RemoveSpell), not one its base record or its race gives every actor of them: Actor::HasSpell answers for all three.
     */
    bool hasOwnSpell(const RE::Actor& actor, const RE::SpellItem& spell)
    {
        return std::ranges::find(actor.addedSpells, &spell) != actor.addedSpells.end();
    }
}
