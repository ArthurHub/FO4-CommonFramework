#pragma once

#include <functional>
#include <span>

#include "GameEventQueue.h"

// The game's own events (a death, an activation, a cell attached, a quest's stage, a menu), copied on the thread each comes
// on and handed to the mod on the game thread once a frame. A hit with all its numbers is Hits.h's.
namespace f4cf::game
{
    using GameEventsCallback = std::function<void(std::span<const GameEvent> events)>;

    void watchGameEvents(GameEventKinds kinds, GameEventsCallback callback);
    void stopWatchingGameEvents();
}
