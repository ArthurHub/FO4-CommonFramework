#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <string>
#include <vector>

#include "core/game/SaveHolds.h"

using namespace f4cf::game;

namespace
{
    /**
     * A change a mod makes in the game, as a keyword on the player: whether it is in the game now, and every step
     * the holds ran, in order.
     */
    struct FakeChange
    {
        bool inGame = false;
        // false: the change cannot be made, as with no player loaded
        bool canApply = true;
        std::vector<std::string> log;

        /**
         * The steps a mod gives for it; `ownLoadStep` gives an `afterLoad`, `kept` a `keep`.
         */
        HoldSteps steps(const bool ownLoadStep = false, const bool kept = false)
        {
            HoldSteps steps{ .apply =
                                 [this] {
                                     log.emplace_back("apply");
                                     inGame = canApply;
                                     return canApply;
                                 },
                .putBack =
                    [this] {
                        log.emplace_back("putBack");
                        inGame = false;
                    } };
            if (ownLoadStep) {
                steps.afterLoad = [this] {
                    log.emplace_back("afterLoad");
                    inGame = false;
                };
            }
            if (kept) {
                steps.keep = [this] {
                    log.emplace_back("keep");
                };
            }
            return steps;
        }
    };

    using Log = std::vector<std::string>;

    /**
     * A load as ModBase tells the holds of it, with what the mod does in onGameSessionLoaded.
     */
    void load(SaveHolds& holds, const std::function<void()>& onGameSessionLoaded = {})
    {
        holds.sessionLoaded();
        if (onGameSessionLoaded) {
            onGameSessionLoaded();
        }
        holds.endPrevious();
    }
}

TEST_CASE("SaveHolds: a hold makes its change, and a release takes it back")
{
    SaveHolds holds;
    FakeChange keyword;

    holds.hold("neverBreaks", keyword.steps());

    CHECK(holds.isOn("neverBreaks"));
    CHECK(holds.isApplied("neverBreaks"));
    CHECK(keyword.inGame);

    holds.release("neverBreaks");

    CHECK_FALSE(holds.isOn("neverBreaks"));
    CHECK_FALSE(holds.isApplied("neverBreaks"));
    CHECK_FALSE(keyword.inGame);
    CHECK(keyword.log == Log{ "apply", "putBack" });

    // one that is not on is left as it is
    holds.release("neverBreaks");
    holds.release("other");
    CHECK(keyword.log == Log{ "apply", "putBack" });
}

TEST_CASE("SaveHolds: a change that could not be made is on, with nothing to put back")
{
    SaveHolds holds;
    FakeChange keyword{ .canApply = false };

    holds.hold("neverBreaks", keyword.steps());

    CHECK(holds.isOn("neverBreaks"));
    CHECK_FALSE(holds.isApplied("neverBreaks"));

    holds.release("neverBreaks");

    CHECK(keyword.log == Log{ "apply" });
}

TEST_CASE("SaveHolds: a hold given again takes back the change of the one before")
{
    SaveHolds holds;
    FakeChange codsworth, piper;

    holds.hold("infiniteAmmo", codsworth.steps());
    holds.hold("infiniteAmmo", piper.steps());

    CHECK_FALSE(codsworth.inGame);
    CHECK(piper.inGame);
    CHECK(codsworth.log == Log{ "apply", "putBack" });

    holds.release("infiniteAmmo");

    CHECK_FALSE(piper.inGame);
    CHECK(codsworth.log == Log{ "apply", "putBack" });
}

TEST_CASE("SaveHolds: a save is written with every change taken back, and each is made again after it")
{
    SaveHolds holds;
    FakeChange keyword, globals;
    holds.hold("neverBreaks", keyword.steps());
    holds.hold("alwaysLegendary", globals.steps());

    holds.gameSaving();

    CHECK(holds.isSaving());
    CHECK_FALSE(keyword.inGame);
    CHECK_FALSE(globals.inGame);
    // still on: the switch shows it, and it comes back after the save
    CHECK(holds.isOn("neverBreaks"));
    CHECK_FALSE(holds.isApplied("neverBreaks"));

    holds.gameSaved();

    CHECK_FALSE(holds.isSaving());
    CHECK(keyword.inGame);
    CHECK(globals.inGame);
    CHECK(keyword.log == Log{ "apply", "putBack", "apply" });
}

TEST_CASE("SaveHolds: a hold turned on while a save is written is made after it")
{
    SaveHolds holds;
    FakeChange keyword;
    holds.gameSaving();

    holds.hold("neverBreaks", keyword.steps());

    CHECK(holds.isOn("neverBreaks"));
    CHECK_FALSE(keyword.inGame);
    CHECK(keyword.log.empty());

    holds.gameSaved();

    CHECK(keyword.inGame);
    CHECK(keyword.log == Log{ "apply" });
}

TEST_CASE("SaveHolds: a hold turned off while a save is written stays off after it")
{
    SaveHolds holds;
    FakeChange keyword;
    holds.hold("neverBreaks", keyword.steps());
    holds.gameSaving();

    holds.release("neverBreaks");
    holds.gameSaved();

    CHECK_FALSE(holds.isOn("neverBreaks"));
    CHECK_FALSE(keyword.inGame);
    // taken back once, by the save's start
    CHECK(keyword.log == Log{ "apply", "putBack" });
}

TEST_CASE("SaveHolds: a change that could not be made before a save is tried again after it")
{
    SaveHolds holds;
    FakeChange keyword{ .canApply = false };
    holds.hold("neverBreaks", keyword.steps());

    holds.gameSaving();
    keyword.canApply = true;
    holds.gameSaved();

    CHECK(holds.isApplied("neverBreaks"));
    CHECK(keyword.log == Log{ "apply", "apply" });
}

TEST_CASE("SaveHolds: a load ends every hold, its change taken back where it was made")
{
    SaveHolds holds;
    FakeChange keyword, notMade{ .canApply = false };
    holds.hold("neverBreaks", keyword.steps());
    holds.hold("infiniteAmmo", notMade.steps());

    load(holds);

    CHECK_FALSE(holds.isOn("neverBreaks"));
    CHECK_FALSE(holds.isOn("infiniteAmmo"));
    CHECK_FALSE(keyword.inGame);
    CHECK(keyword.log == Log{ "apply", "putBack" });
    CHECK(notMade.log == Log{ "apply" });

    // nothing of them comes back with the next save
    holds.gameSaving();
    holds.gameSaved();
    CHECK(keyword.log == Log{ "apply", "putBack" });
}

TEST_CASE("SaveHolds: a load runs a hold's own step in place of the put back, made or not")
{
    SaveHolds holds;
    FakeChange globals, weapon{ .canApply = false };
    holds.hold("alwaysLegendary", globals.steps(true));
    holds.hold("weapon", weapon.steps(true));

    load(holds);

    CHECK(globals.log == Log{ "apply", "afterLoad" });
    CHECK(weapon.log == Log{ "apply", "afterLoad" });
}

TEST_CASE("SaveHolds: a load during a save ends the save's wait")
{
    SaveHolds holds;
    FakeChange keyword;
    holds.hold("neverBreaks", keyword.steps());
    holds.gameSaving();

    load(holds);

    CHECK_FALSE(holds.isSaving());
    // taken back by the save's start already
    CHECK(keyword.log == Log{ "apply", "putBack" });

    holds.hold("neverBreaks", keyword.steps());
    CHECK(keyword.inGame);
}

TEST_CASE("SaveHolds: a load step that asks about its hold finds it off")
{
    SaveHolds holds;
    bool onAtLoad = true;
    holds.hold("weapon",
        { .apply =
                [] {
                    return true;
                },
            .afterLoad =
                [&] {
                    onAtLoad = holds.isOn("weapon");
                } });

    load(holds);

    CHECK_FALSE(onAtLoad);
}

TEST_CASE("SaveHolds: keep runs each frame only while the change is made")
{
    SaveHolds holds;
    FakeChange weapon, keyword;
    holds.hold("weapon", weapon.steps(false, true));
    holds.hold("neverBreaks", keyword.steps());

    holds.keep();
    holds.keep();

    CHECK(weapon.log == Log{ "apply", "keep", "keep" });
    CHECK(keyword.log == Log{ "apply" });

    // not while a save is written
    holds.gameSaving();
    holds.keep();
    CHECK(weapon.log == Log{ "apply", "keep", "keep", "putBack" });

    holds.gameSaved();
    holds.keep();
    CHECK(weapon.log == Log{ "apply", "keep", "keep", "putBack", "apply", "keep" });

    holds.release("weapon");
    holds.keep();
    CHECK(weapon.log == Log{ "apply", "keep", "keep", "putBack", "apply", "keep", "putBack" });
}

TEST_CASE("SaveHolds: keep does not run for a change that could not be made")
{
    SaveHolds holds;
    FakeChange weapon{ .canApply = false };
    holds.hold("weapon", weapon.steps(false, true));

    holds.keep();

    CHECK(weapon.log == Log{ "apply" });
}

TEST_CASE("SaveHolds: a hold is on until the mod handled the load, and one made there stays")
{
    SaveHolds holds;
    FakeChange keyword, globals, weapon;
    holds.hold("neverBreaks", keyword.steps());
    holds.hold("alwaysLegendary", globals.steps(true));

    load(holds, [&] {
        CHECK(holds.isOn("neverBreaks"));
        CHECK(holds.isOn("alwaysLegendary"));
        // held again, as a mod whose change is to last does, and a new one
        holds.hold("alwaysLegendary", globals.steps(true));
        holds.hold("weapon", weapon.steps());
    });

    CHECK_FALSE(holds.isOn("neverBreaks"));
    CHECK(holds.isApplied("alwaysLegendary"));
    CHECK(holds.isApplied("weapon"));
    CHECK(keyword.log == Log{ "apply", "putBack" });
    // the load's rule ended the hold of the session before, not its put back
    CHECK(globals.log == Log{ "apply", "afterLoad", "apply" });
    CHECK(weapon.log == Log{ "apply" });

    // one of this session is released as any other
    holds.release("alwaysLegendary");
    CHECK(globals.log == Log{ "apply", "afterLoad", "apply", "putBack" });
}

TEST_CASE("SaveHolds: a mod can end the holds of the session before at a point of its own")
{
    SaveHolds holds;
    FakeChange keyword, globals;
    holds.hold("neverBreaks", keyword.steps());
    holds.hold("alwaysLegendary", globals.steps(true));

    load(holds, [&] {
        const bool wasOn = holds.isOn("neverBreaks");
        holds.endAll();
        CHECK_FALSE(holds.isOn("neverBreaks"));
        CHECK_FALSE(keyword.inGame);
        if (wasOn) {
            holds.hold("neverBreaks", keyword.steps());
        }
    });

    CHECK(holds.isApplied("neverBreaks"));
    CHECK_FALSE(holds.isOn("alwaysLegendary"));
    CHECK(keyword.log == Log{ "apply", "putBack", "apply" });
    CHECK(globals.log == Log{ "apply", "afterLoad" });
}

TEST_CASE("SaveHolds: a hold made while a load is handled, after a save no frame followed, has its change made")
{
    SaveHolds holds;
    FakeChange keyword;
    holds.gameSaving();

    load(holds, [&] {
        holds.hold("neverBreaks", keyword.steps());
    });

    CHECK(holds.isApplied("neverBreaks"));
}
