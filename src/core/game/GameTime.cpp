#include "GameTime.h"

#include <algorithm>
#include <cmath>

#include "PlayerNodes.h"

namespace
{
    // the GameYear global is the year less this: 287 is 2287
    constexpr int YEAR_OFFSET = 2000;

    /**
     * The game's calendar while a game is loaded, with every global it points to there (Fallout4.esm's GameYear to
     * TimeScale, 0x35 to 0x3A); else null.
     */
    RE::Calendar* loadedCalendar()
    {
        const auto calendar = f4cf::game::isPlayerLoaded() ? RE::Calendar::GetSingleton() : nullptr;
        if (!calendar) {
            return nullptr;
        }
        if (!calendar->gameYear || !calendar->gameMonth || !calendar->gameDay || !calendar->gameHour || !calendar->gameDaysPassed || !calendar->timeScale) {
            logger::sampleWarn(5000, "Game time: a global of the calendar is missing");
            return nullptr;
        }
        return calendar;
    }

    int wholeValue(const RE::TESGlobal& global)
    {
        return static_cast<int>(std::lround(global.value));
    }
}

namespace f4cf::game
{
    /**
     * The game's date and time; none while no game is loaded, when the calendar's globals are no game's.
     */
    std::optional<GameTime> getGameTime()
    {
        const auto calendar = loadedCalendar();
        if (!calendar) {
            return std::nullopt;
        }
        return GameTime{ .year = wholeValue(*calendar->gameYear) + YEAR_OFFSET,
            .month = wholeValue(*calendar->gameMonth),
            .day = wholeValue(*calendar->gameDay),
            .hour = calendar->gameHour->value,
            .daysPassed = calendar->gameDaysPassed->value };
    }

    /**
     * Sets the game's date and time, which the save keeps: change what getGameTime() gave. A day past its month's end is
     * the month's last. The hour moves `daysPassed` with it, back too: the game works that out each frame, as the days it
     * counts (Calendar's rawDaysPassed and midnightsPassed) and the hour, so one written here holds for the frame alone.
     * False, nothing set, while no game is loaded or for no month (1 to 12).
     */
    bool setGameTime(const GameTime& time)
    {
        const auto calendar = loadedCalendar();
        if (!calendar || daysInMonth(time.month) == 0) {
            return false;
        }
        calendar->gameYear->value = static_cast<float>(time.year - YEAR_OFFSET);
        calendar->gameMonth->value = static_cast<float>(time.month);
        calendar->gameDay->value = static_cast<float>(dayInMonth(time.day, time.month));
        calendar->gameHour->value = time.hour;
        calendar->gameDaysPassed->value = time.daysPassed;
        return true;
    }

    /**
     * Moves the days the game counts by whole days, as its clock passing midnight does, for a caller whose setGameTime()
     * takes the time over a midnight: that one leaves the count. False while no game is loaded, or for more days back than
     * have passed.
     */
    bool stepDaysPassed(const int days)
    {
        const auto calendar = loadedCalendar();
        if (!calendar || static_cast<std::int64_t>(calendar->midnightsPassed) + days < 0) {
            return false;
        }
        // the counts of Calendar::Update (VR 0xD67E10), which makes GameDaysPassed of rawDaysPassed and the hour each frame
        calendar->midnightsPassed += days;
        calendar->rawDaysPassed += static_cast<float>(days);
        return true;
    }

    /**
     * How many times faster than real time the game's clock runs, 20 the game's own; none while no game is loaded.
     */
    std::optional<float> getTimescale()
    {
        const auto calendar = loadedCalendar();
        return calendar ? std::optional(calendar->timeScale->value) : std::nullopt;
    }

    /**
     * Sets how many times faster than real time the game's clock runs, which the save keeps. Waiting, sleeping and
     * fast travel move the time further still. False while no game is loaded.
     */
    bool setTimescale(const float timescale)
    {
        const auto calendar = loadedCalendar();
        if (!calendar) {
            return false;
        }
        calendar->timeScale->value = timescale;
        return true;
    }

    /**
     * How fast the game runs, 1 its own speed: the engine's global time multiplier, as the console's sgtm, VATS or a mod
     * set it.
     */
    float getGameSpeed()
    {
        return RE::BSTimer::QGlobalTimeMultiplier();
    }

    /**
     * Sets how fast the game runs at once, not eased in as VATS does: 0.25 a quarter, 0 stops its time while frames go on.
     * It scales the physics step too, so past 2 fast bodies may pass through what they hit. The game neither saves it nor
     * puts it back at a load: the caller does, with 1. False where the game has no timer.
     */
    bool setGameSpeed(const float speed)
    {
        const auto timer = RE::BSTimer::GetSingleton();
        if (!timer) {
            return false;
        }
        timer->SetGlobalTimeMultiplier(speed, true);
        return true;
    }

    /**
     * Whether a menu has stopped the game's time, as the pause menu does, by the engine's count of such menus. A menu that
     * leaves the game running, as a dialogue, does not count.
     */
    bool isGamePaused()
    {
        const auto ui = RE::UI::GetSingleton();
        return ui && ui->menuMode > 0;
    }

    /**
     * The seconds of game time this frame took: the frame's, slower under slow motion, and 0 while a menu pauses the game,
     * when the engine's own timer runs on.
     */
    float getFrameGameTime()
    {
        const auto timer = RE::BSTimer::GetSingleton();
        return timer && !isGamePaused() ? (std::max)(timer->delta, 0.0f) : 0.0f;
    }
}
