#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// An actor's body parts, by their place in its race's body part data (RE::BGSBodyPartData::PartType), which is what a Hit's
// damageLimb is (Hits.h). What a place holds is the race's: a Deathclaw's tail is at LeftLeg2, a dog's right legs are at
// RightArm1 and RightArm2, and beside the limbs are parts of the game's own, as the camera's. Game thread only.
namespace f4cf::game
{
    // no body part, as an explosion's damageLimb
    inline constexpr std::int32_t NO_BODY_PART = -1;

    /**
     * A limb that can be crippled, by the condition it has, so a Mister Handy's thruster, which has a left leg's, is a
     * LeftLeg. Other is one with a condition a human has not, as a robot's combat inhibitor or a tail.
     */
    enum class Limb : std::uint8_t
    {
        Head,
        Torso,
        LeftArm,
        RightArm,
        LeftLeg,
        RightLeg,
        Other,
    };

    const RE::BGSBodyPart* getBodyPart(const RE::Actor& actor, std::int32_t part);
    std::string getBodyPartName(const RE::Actor& actor, std::int32_t part);
    float getBodyPartDamageMult(const RE::Actor& actor, std::int32_t part);
    std::optional<Limb> getLimb(const RE::Actor& actor, std::int32_t part);
    std::int32_t getOppositeBodyPart(const RE::Actor& actor, std::int32_t part);
    std::string_view limbId(Limb limb);

    // Internal: what the functions above read off the records, for the unit tests, which have no actor
    const RE::BGSBodyPart* bodyPartOf(const RE::BGSBodyPartData& data, std::int32_t part);
    const RE::BGSBodyPart* namedBodyPartOf(const RE::BGSBodyPartData& data, std::int32_t part);
    float bodyPartDamageMultOf(const RE::BGSBodyPartData& data, std::int32_t part);
    std::int32_t oppositeBodyPartOf(const RE::BGSBodyPartData& data, std::int32_t part, const RE::ActorValue& values);
    std::optional<Limb> limbOfCondition(const RE::ActorValueInfo* condition, const RE::ActorValue& values);
}
