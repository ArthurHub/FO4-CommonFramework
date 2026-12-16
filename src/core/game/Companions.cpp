#include "Companions.h"

#include "GameUtils.h"
#include "PlayerNodes.h"

namespace
{
    // the Followers quest's aliases, by the plugin's alias IDs: Companion, and DogmeatCompanion
    constexpr std::uint32_t COMPANION_ALIAS = 0;
    constexpr std::uint32_t DOGMEAT_ALIAS = 5;

    /**
     * The actor a quest's alias holds, null for none.
     */
    RE::NiPointer<RE::Actor> aliasActor(RE::TESQuest& quest, const std::uint32_t aliasId)
    {
        RE::BSPointerHandle<RE::TESObjectREFR> handle;
        quest.GetAliasedRef(&handle, aliasId);
        const auto reference = handle.get();
        return RE::NiPointer<RE::Actor>(reference ? reference->As<RE::Actor>() : nullptr);
    }
}

namespace f4cf::game
{
    /**
     * Who is with the player: the companion and Dogmeat as the game's Followers quest has them, dead or alive, and where it
     * has neither, the living teammates among the actors near the player, as some mods' followers never fill the quest.
     * Nobody while no player is loaded.
     */
    Companions getCompanions()
    {
        Companions with;
        if (!getLoadedPlayer()) {
            return with;
        }
        if (const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(FOLLOWERS_QUEST_FORM_ID)) {
            with.companion = aliasActor(*quest, COMPANION_ALIAS);
            with.dogmeat = aliasActor(*quest, DOGMEAT_ALIAS);
        }
        if (with.companion || with.dogmeat) {
            return with;
        }
        if (const auto lists = RE::ProcessLists::GetSingleton()) {
            for (const auto& handle : lists->highActorHandles) {
                const auto actor = handle.get();
                if (actor && RE::IsPlayerTeammate(*actor) && !isDead(*actor)) {
                    with.teammates.push_back(actor);
                }
            }
        }
        if (!with.teammates.empty()) {
            with.companion = with.teammates.front();
        }
        return with;
    }
}
