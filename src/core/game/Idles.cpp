#include "Idles.h"

namespace f4cf::game
{
    /**
     * Plays an idle on an actor near the player, as Papyrus Actor.PlayIdle: the idle itself, or the one its children's
     * conditions lead to. False where its conditions are false on the actor, or its behavior is not the actor's, as another
     * race's.
     */
    bool playIdle(RE::Actor& actor, RE::TESIdleForm& idle)
    {
        const auto process = actor.currentProcess;
        return process && process->middleHigh && process->PlayIdle(actor, &idle, nullptr);
    }

    /**
     * Has an actor leave the idle it plays, blending out of it; the game keeps no record of which one that is. False for an
     * actor the game does not process near the player.
     */
    bool stopIdle(RE::Actor& actor)
    {
        const auto process = actor.currentProcess;
        if (!process || !process->middleHigh) {
            return false;
        }
        process->StopCurrentIdle(&actor, false, true);
        return true;
    }
}
