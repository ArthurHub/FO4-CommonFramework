#include "BodyParts.h"

#include "GameText.h"

namespace f4cf::game
{
    namespace
    {
        constexpr auto PLACES = static_cast<std::int32_t>(std::extent_v<decltype(RE::BGSBodyPartData::partArray)>);

        // by Limb's order
        constexpr std::array<std::string_view, 7> LIMB_IDS{ "head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg", "other" };

        /**
         * The condition of a place's part: null where it has none, or no part.
         */
        const RE::ActorValueInfo* conditionOf(const RE::BGSBodyPartData& data, const std::int32_t part)
        {
            const auto record = bodyPartOf(data, part);
            return record ? record->data.actorValue : nullptr;
        }

        /**
         * The condition of the same limb on the other side of the body; null for one with no side, as the head's.
         */
        const RE::ActorValueInfo* oppositeCondition(const RE::ActorValueInfo* condition, const RE::ActorValue& values)
        {
            const auto limb = limbOfCondition(condition, values);
            if (!limb) {
                return nullptr;
            }
            switch (*limb) {
            case Limb::LeftArm:
                return values.rightAttackCondition;
            case Limb::RightArm:
                return values.leftAttackCondition;
            case Limb::LeftLeg:
                return values.rightMobilityCondition;
            case Limb::RightLeg:
                return values.leftMobiltyCondition;
            default:
                return nullptr;
            }
        }
    }

    /**
     * An actor's body part, from its race's body part data, else the game's default. Null for NO_BODY_PART and for one the
     * actor has not.
     */
    const RE::BGSBodyPart* getBodyPart(const RE::Actor& actor, const std::int32_t part)
    {
        const auto data = actor.GetBodyPartData();
        return data ? bodyPartOf(*data, part) : nullptr;
    }

    /**
     * A body part's name as VATS shows it, in the game's language and in UTF-8: "Left Arm", "Combat Inhibitor". A foot, which
     * VATS does not target, has its leg's. Empty for a part that is no limb, whose name is the editor's ("Headtracking").
     */
    std::string getBodyPartName(const RE::Actor& actor, const std::int32_t part)
    {
        const auto data = actor.GetBodyPartData();
        const auto named = data ? namedBodyPartOf(*data, part) : nullptr;
        return named && !named->partName.empty() ? gameTextToUtf8(named->partName) : std::string();
    }

    /**
     * What a hit on a body part multiplies its damage to health by, the race's for the part: a human's head 2, an Assaultron's
     * 0.33. A Hit's healthDamage has it in it and its totalDamage not. 1 for no part, and for one the race leaves at 0.
     */
    float getBodyPartDamageMult(const RE::Actor& actor, const std::int32_t part)
    {
        const auto data = actor.GetBodyPartData();
        return data ? bodyPartDamageMultOf(*data, part) : 1.0f;
    }

    /**
     * The limb a body part is of, by the condition a hit on it lowers: a human's LeftLeg1 and LeftFoot are its left leg.
     * Nothing for a part that is no limb, as the camera's, or one the actor has not.
     */
    std::optional<Limb> getLimb(const RE::Actor& actor, const std::int32_t part)
    {
        const auto record = getBodyPart(actor, part);
        const auto values = RE::ActorValue::GetSingleton();
        return record && values ? limbOfCondition(record->data.actorValue, *values) : std::nullopt;
    }

    /**
     * The same body part on the other side of an actor's body: the right arm's for the left arm's. NO_BODY_PART for one with
     * no side, as the head.
     */
    std::int32_t getOppositeBodyPart(const RE::Actor& actor, const std::int32_t part)
    {
        const auto data = actor.GetBodyPartData();
        const auto values = RE::ActorValue::GetSingleton();
        return data && values ? oppositeBodyPartOf(*data, part, *values) : NO_BODY_PART;
    }

    /**
     * A limb's ID, `leftArm`: for a file, a log or a text's key, not a text for the player.
     */
    std::string_view limbId(const Limb limb)
    {
        return LIMB_IDS[static_cast<std::size_t>(limb)];
    }

    /**
     * The part at a place of a race's body part data; null outside it or where it has none.
     */
    const RE::BGSBodyPart* bodyPartOf(const RE::BGSBodyPartData& data, const std::int32_t part)
    {
        return part >= 0 && part < PLACES ? data.partArray[part] : nullptr;
    }

    /**
     * The damage multiplier of the part at a place of a race's body part data; 1 for none, or for one at 0 or below.
     */
    float bodyPartDamageMultOf(const RE::BGSBodyPartData& data, const std::int32_t part)
    {
        const auto record = bodyPartOf(data, part);
        return record && record->data.damageMult > 0.0f ? record->data.damageMult : 1.0f;
    }

    /**
     * The part whose name a place goes by: a limb's own, but for a foot, whose name is the editor's ("RaiderLeftFoot"), the
     * first part with its condition, its leg. Null for a part that is no limb.
     */
    const RE::BGSBodyPart* namedBodyPartOf(const RE::BGSBodyPartData& data, const std::int32_t part)
    {
        const auto condition = conditionOf(data, part);
        if (!condition) {
            return nullptr;
        }
        auto named = part;
        if (part == RE::BGSBodyPartData::LeftFoot || part == RE::BGSBodyPartData::RightFoot) {
            named = 0;
            while (conditionOf(data, named) != condition) {
                ++named;
            }
        }
        return bodyPartOf(data, named);
    }

    /**
     * The place of the same part on the other side of the body: as a limb can be of several parts, the one in the same order
     * among the other side's, or its first where it has fewer. By the conditions, as the places' names do not tell the side
     * on every race. NO_BODY_PART for a part with no side.
     */
    std::int32_t oppositeBodyPartOf(const RE::BGSBodyPartData& data, const std::int32_t part, const RE::ActorValue& values)
    {
        const auto condition = conditionOf(data, part);
        const auto opposite = oppositeCondition(condition, values);
        if (!opposite) {
            return NO_BODY_PART;
        }
        int order = 0;
        for (std::int32_t i = 0; i < part; ++i) {
            order += conditionOf(data, i) == condition;
        }
        auto first = NO_BODY_PART;
        for (std::int32_t i = 0; i < PLACES; ++i) {
            if (conditionOf(data, i) != opposite) {
                continue;
            }
            if (order-- == 0) {
                return i;
            }
            if (first == NO_BODY_PART) {
                first = i;
            }
        }
        return first;
    }

    /**
     * The limb whose condition an actor value is, Other for a value that is none of the six's; nothing for no value, which
     * is how a part that is no limb is told.
     */
    std::optional<Limb> limbOfCondition(const RE::ActorValueInfo* condition, const RE::ActorValue& values)
    {
        if (!condition) {
            return std::nullopt;
        }
        // the game names the conditions by what a crippled limb hinders
        const std::array<std::pair<const RE::ActorValueInfo*, Limb>, 6> conditions{ {
            { values.perceptionCondition, Limb::Head },
            { values.enduranceCondition, Limb::Torso },
            { values.leftAttackCondition, Limb::LeftArm },
            { values.rightAttackCondition, Limb::RightArm },
            { values.leftMobiltyCondition, Limb::LeftLeg },
            { values.rightMobilityCondition, Limb::RightLeg },
        } };
        for (const auto& [value, limb] : conditions) {
            if (condition == value) {
                return limb;
            }
        }
        return Limb::Other;
    }
}
