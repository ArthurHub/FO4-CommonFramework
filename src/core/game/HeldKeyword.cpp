#include "HeldKeyword.h"

#include <utility>

namespace f4cf::game
{
    /**
     * The steps of a hold that keeps a keyword on an actor. `actor` is asked at each step, null while there is none to
     * change: a keyword is on the actor's reference, which needs no 3D, so give the player whether it is loaded or not. A
     * keyword the actor had already is not the mod's, and is left on it as the hold ends. No keyword, as of a plugin not
     * loaded, changes nothing.
     */
    HoldSteps heldKeywordSteps(std::function<RE::Actor*()> actor, RE::BGSKeyword* const keyword)
    {
        return { .apply =
                     [actor, keyword] {
                         const auto on = keyword ? actor() : nullptr;
                         if (!on || static_cast<RE::IKeywordFormBase&>(*on).HasKeyword(keyword)) {
                             return false;
                         }
                         on->AddKeyword(keyword);
                         return true;
                     },
            .putBack =
                [actor = std::move(actor), keyword] {
                    if (const auto on = actor()) {
                        on->RemoveKeyword(keyword);
                    }
                } };
    }
}
