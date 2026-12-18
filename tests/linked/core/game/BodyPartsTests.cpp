#include <catch2/catch_test_macros.hpp>

#include "ZeroedObject.h"
#include "core/game/BodyParts.h"

using namespace f4cf::game;
using f4cf::tests::ZeroedObject;
using Data = RE::BGSBodyPartData;

namespace
{
    /**
     * The game's condition actor values, each an object of its own.
     */
    struct Conditions
    {
        ZeroedObject<RE::ActorValueInfo> head, torso, leftArm, rightArm, leftLeg, rightLeg, brain;
        ZeroedObject<RE::ActorValue> values;

        Conditions()
        {
            values.get().perceptionCondition = &head.get();
            values.get().enduranceCondition = &torso.get();
            values.get().leftAttackCondition = &leftArm.get();
            values.get().rightAttackCondition = &rightArm.get();
            values.get().leftMobiltyCondition = &leftLeg.get();
            values.get().rightMobilityCondition = &rightLeg.get();
            values.get().brainCondition = &brain.get();
        }

        std::optional<Limb> limbOf(const RE::ActorValueInfo* condition)
        {
            return limbOfCondition(condition, values.get());
        }

        RE::ActorValueInfo* of(const Limb limb)
        {
            ZeroedObject<RE::ActorValueInfo>* const byLimb[] = { &head, &torso, &leftArm, &rightArm, &leftLeg, &rightLeg, &brain };
            return &byLimb[static_cast<std::size_t>(limb)]->get();
        }
    };

    /**
     * A race's body part data with a part of a limb at each of some places.
     */
    class Race
    {
    public:
        Race(Conditions& conditions, const std::initializer_list<std::pair<std::int32_t, Limb>> limbs)
            : _conditions(conditions)
        {
            for (const auto& [place, limb] : limbs) {
                _parts[place].get().data.actorValue = conditions.of(limb);
                _data.get().partArray[place] = &_parts[place].get();
            }
        }

        // the place of the part whose name a place goes by
        std::int32_t namedPlace(const std::int32_t place)
        {
            const auto named = namedBodyPartOf(_data.get(), place);
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(_parts.size()); ++i) {
                if (named && named == _data.get().partArray[i]) {
                    return i;
                }
            }
            return NO_BODY_PART;
        }

        std::int32_t opposite(const std::int32_t place)
        {
            return oppositeBodyPartOf(_data.get(), place, _conditions.values.get());
        }

        void checkOpposites(const std::int32_t left, const std::int32_t right)
        {
            CHECK(opposite(left) == right);
            CHECK(opposite(right) == left);
        }

    private:
        Conditions& _conditions;
        ZeroedObject<Data> _data;
        std::array<ZeroedObject<RE::BGSBodyPart>, std::extent_v<decltype(Data::partArray)>> _parts;
    };
}

TEST_CASE("BodyParts: a limb is told by its condition")
{
    Conditions conditions;
    CHECK(conditions.limbOf(&conditions.head.get()) == Limb::Head);
    CHECK(conditions.limbOf(&conditions.torso.get()) == Limb::Torso);
    CHECK(conditions.limbOf(&conditions.leftArm.get()) == Limb::LeftArm);
    CHECK(conditions.limbOf(&conditions.rightArm.get()) == Limb::RightArm);
    CHECK(conditions.limbOf(&conditions.leftLeg.get()) == Limb::LeftLeg);
    CHECK(conditions.limbOf(&conditions.rightLeg.get()) == Limb::RightLeg);
}

TEST_CASE("BodyParts: a condition of none of the six is another limb's, and no condition no limb's")
{
    Conditions conditions;
    CHECK(conditions.limbOf(&conditions.brain.get()) == Limb::Other);
    CHECK_FALSE(conditions.limbOf(nullptr));
    // a value the game has not set is none of them either
    conditions.values.get().perceptionCondition = nullptr;
    CHECK_FALSE(conditions.limbOf(nullptr));
}

TEST_CASE("BodyParts: each limb has its ID")
{
    CHECK(limbId(Limb::Head) == "head");
    CHECK(limbId(Limb::LeftArm) == "leftArm");
    CHECK(limbId(Limb::RightLeg) == "rightLeg");
    CHECK(limbId(Limb::Other) == "other");
}

TEST_CASE("BodyParts: a place outside the data, or an empty one, has no part")
{
    ZeroedObject<Data> data;
    ZeroedObject<RE::BGSBodyPart> torso, last;
    data.get().partArray[Data::Torso] = &torso.get();
    data.get().partArray[Data::FaceTargetSource] = &last.get();

    CHECK(bodyPartOf(data.get(), Data::Torso) == &torso.get());
    CHECK(bodyPartOf(data.get(), Data::FaceTargetSource) == &last.get());
    for (const std::int32_t part : { NO_BODY_PART, -2, static_cast<std::int32_t>(Data::Head1), Data::FaceTargetSource + 1, 1000 }) {
        CHECK(bodyPartOf(data.get(), part) == nullptr);
    }
}

TEST_CASE("BodyParts: a limb goes by its own name, and a part with no condition by none")
{
    Conditions conditions;
    ZeroedObject<Data> data;
    ZeroedObject<RE::BGSBodyPart> arm, camera;
    arm.get().data.actorValue = &conditions.leftArm.get();
    data.get().partArray[Data::LeftArm1] = &arm.get();
    data.get().partArray[Data::Camera] = &camera.get();

    CHECK(namedBodyPartOf(data.get(), Data::LeftArm1) == &arm.get());
    CHECK(namedBodyPartOf(data.get(), Data::Camera) == nullptr);
    CHECK(namedBodyPartOf(data.get(), Data::RightArm1) == nullptr);
    CHECK(namedBodyPartOf(data.get(), NO_BODY_PART) == nullptr);
}

TEST_CASE("BodyParts: a foot goes by the name of its leg, the first part with its condition")
{
    Conditions conditions;
    Race human(conditions, { { Data::LeftLeg1, Limb::LeftLeg }, { Data::RightLeg1, Limb::RightLeg }, { Data::LeftFoot, Limb::LeftLeg }, { Data::RightFoot, Limb::RightLeg } });
    CHECK(human.namedPlace(Data::LeftFoot) == Data::LeftLeg1);
    CHECK(human.namedPlace(Data::RightFoot) == Data::RightLeg1);

    // a dog's right legs are in the right arm's places
    Race dog(conditions,
        { { Data::RightArm1, Limb::RightLeg },
            { Data::RightArm2, Limb::RightLeg },
            { Data::LeftLeg1, Limb::LeftLeg },
            { Data::LeftLeg2, Limb::LeftLeg },
            { Data::LeftFoot, Limb::LeftLeg },
            { Data::RightFoot, Limb::RightLeg } });
    CHECK(dog.namedPlace(Data::LeftFoot) == Data::LeftLeg1);
    CHECK(dog.namedPlace(Data::RightFoot) == Data::RightArm1);

    // with no leg of its condition a foot is its own
    Race footOnly(conditions, { { Data::LeftLeg1, Limb::LeftLeg }, { Data::RightFoot, Limb::RightLeg } });
    CHECK(footOnly.namedPlace(Data::RightFoot) == Data::RightFoot);
}

TEST_CASE("BodyParts: two parts with one condition, neither a foot, each keep their name")
{
    // a Deathclaw's belly and body
    Conditions conditions;
    Race deathclaw(conditions, { { Data::Torso, Limb::Torso }, { Data::Pelvis, Limb::Torso } });
    CHECK(deathclaw.namedPlace(Data::Torso) == Data::Torso);
    CHECK(deathclaw.namedPlace(Data::Pelvis) == Data::Pelvis);
}

TEST_CASE("BodyParts: a part's opposite is the same one of the other side's limb, both ways")
{
    Conditions conditions;
    Race human(conditions,
        { { Data::LeftArm1, Limb::LeftArm },
            { Data::LeftArm2, Limb::LeftArm },
            { Data::RightArm1, Limb::RightArm },
            { Data::RightArm2, Limb::RightArm },
            { Data::LeftLeg1, Limb::LeftLeg },
            { Data::RightLeg1, Limb::RightLeg },
            { Data::LeftFoot, Limb::LeftLeg },
            { Data::RightFoot, Limb::RightLeg } });
    human.checkOpposites(Data::LeftArm1, Data::RightArm1);
    human.checkOpposites(Data::LeftArm2, Data::RightArm2);
    human.checkOpposites(Data::LeftLeg1, Data::RightLeg1);
    human.checkOpposites(Data::LeftFoot, Data::RightFoot);

    Race dog(conditions,
        { { Data::RightArm1, Limb::RightLeg },
            { Data::RightArm2, Limb::RightLeg },
            { Data::LeftLeg1, Limb::LeftLeg },
            { Data::LeftLeg2, Limb::LeftLeg },
            { Data::LeftFoot, Limb::LeftLeg },
            { Data::RightFoot, Limb::RightLeg } });
    dog.checkOpposites(Data::LeftLeg1, Data::RightArm1);
    dog.checkOpposites(Data::LeftLeg2, Data::RightArm2);
    dog.checkOpposites(Data::LeftFoot, Data::RightFoot);
}

TEST_CASE("BodyParts: the other side's first part is the opposite of one it has no match for")
{
    Conditions conditions;
    Race race(conditions, { { Data::LeftLeg1, Limb::LeftLeg }, { Data::LeftLeg2, Limb::LeftLeg }, { Data::RightLeg1, Limb::RightLeg } });
    CHECK(race.opposite(Data::LeftLeg2) == Data::RightLeg1);
    CHECK(race.opposite(Data::RightLeg1) == Data::LeftLeg1);
}

TEST_CASE("BodyParts: a part with no side, or whose other side the race has not, has no opposite")
{
    Conditions conditions;
    // the last is a tail, in a leg's place
    Race race(conditions, { { Data::Torso, Limb::Torso }, { Data::Head1, Limb::Head }, { Data::LeftArm1, Limb::LeftArm }, { Data::LeftLeg2, Limb::Other } });
    for (const std::int32_t part : { NO_BODY_PART,
             static_cast<std::int32_t>(Data::Torso),
             static_cast<std::int32_t>(Data::Head1),
             static_cast<std::int32_t>(Data::LeftArm1),
             static_cast<std::int32_t>(Data::LeftLeg2),
             static_cast<std::int32_t>(Data::Camera) }) {
        CHECK(race.opposite(part) == NO_BODY_PART);
    }
}

TEST_CASE("BodyParts: a part's damage multiplier is its race's, and 1 for no part or one left at 0")
{
    ZeroedObject<Data> data;
    ZeroedObject<RE::BGSBodyPart> head;
    ZeroedObject<RE::BGSBodyPart> torso;
    head.get().data.damageMult = 0.33f;
    data.get().partArray[Data::Head1] = &head.get();
    data.get().partArray[Data::Torso] = &torso.get();

    CHECK(bodyPartDamageMultOf(data.get(), Data::Head1) > 0.32f);
    CHECK(bodyPartDamageMultOf(data.get(), Data::Head1) < 0.34f);
    CHECK(bodyPartDamageMultOf(data.get(), Data::Torso) > 0.99f);
    CHECK(bodyPartDamageMultOf(data.get(), Data::Torso) < 1.01f);
    CHECK(bodyPartDamageMultOf(data.get(), Data::LeftArm1) > 0.99f);
    CHECK(bodyPartDamageMultOf(data.get(), NO_BODY_PART) < 1.01f);
    CHECK(bodyPartDamageMultOf(data.get(), NO_BODY_PART) > 0.99f);
}
