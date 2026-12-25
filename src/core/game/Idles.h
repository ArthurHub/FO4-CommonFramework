#pragma once

// Idle animations of the load order played on an actor. Game thread only.
namespace f4cf::game
{
    bool playIdle(RE::Actor& actor, RE::TESIdleForm& idle);
    bool stopIdle(RE::Actor& actor);
}
