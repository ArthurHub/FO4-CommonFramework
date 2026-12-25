#pragma once

// Spells cast by the engine from code, and the effects an actor is under. Game thread only.
namespace f4cf::game
{
    bool castSpellOnSelf(RE::Actor& actor, RE::MagicItem& spell);
    std::vector<RE::ActiveEffect*> getActiveEffects(RE::Actor& actor);
}
