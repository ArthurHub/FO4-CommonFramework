#include "BodyParts.h"

#include "GameText.h"

namespace f4cf::game
{
    /**
     * An actor's body part by its limb (RE::BGSBodyPartData::PartType), from its race's body part data, else the game's
     * default. Null for no limb (an explosion's -1) and for one the actor has not. Some are no limb a hit cripples, as
     * the camera's or the root's: those have no data.actorValue, the limb's condition.
     */
    const RE::BGSBodyPart* getBodyPart(const RE::Actor& actor, const std::int32_t limb)
    {
        if (limb < 0 || limb >= static_cast<std::int32_t>(std::extent_v<decltype(RE::BGSBodyPartData::partArray)>)) {
            return nullptr;
        }
        const auto data = actor.GetBodyPartData();
        return data ? data->partArray[limb] : nullptr;
    }

    /**
     * A body part's name as VATS shows it, in the game's language and in UTF-8: "Left Arm". Empty where the actor
     * has no such part, or the part no name.
     */
    std::string getBodyPartName(const RE::Actor& actor, const std::int32_t limb)
    {
        const auto part = getBodyPart(actor, limb);
        return part && !part->partName.empty() ? gameTextToUtf8(part->partName) : std::string();
    }
}
