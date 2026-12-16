#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "HitDelivery.h"

// The game's hits, copied on the worker thread the game raises each on and handed to the mod on the game thread once a
// frame.
namespace f4cf::game
{
    /**
     * One damage type of a hit and its amount: a form the weapon's or the explosion's record names (dtEnergy,
     * dtRadiationExposure), as the hit data lists them.
     */
    struct HitDamageType
    {
        const RE::TESForm* type = nullptr;
        float value = 0.0f;
    };

    /**
     * A hit as the game raised it, copied on the worker it was raised on into plain values safe to keep: references as
     * handles, which resolve to nothing once the reference is gone, records as pointers (load-order records live as long
     * as the game), the hit data's numbers by their CommonLib names. The target's health is read as the event came: it
     * is the health before the hit's damage lands.
     */
    struct Hit
    {
        // the actor hit; else the reference the event names, where the game had set it yet
        RE::ObjectRefHandle target;
        // the hit data's aggressor; else the event's cause, where the game had set it yet
        RE::ObjectRefHandle attacker;
        // their form IDs at the hit, for a log, 0 for none
        std::uint32_t targetId = 0;
        std::uint32_t attackerId = 0;
        // the hit data had a target: false for a hit on what is not an actor, a car, a sign
        bool targetIsActor = false;
        bool byPlayer = false;
        bool onPlayer = false;
        // false for a hit on what is not an actor, and for the copy an explosion raises for an actor it already reported
        bool usesHitData = false;
        float healthDamage = 0.0f;
        float totalDamage = 0.0f;
        float physicalDamage = 0.0f;
        float targetedLimbDamage = 0.0f;
        // the share of the damage a block took, 0 to 1
        float percentBlocked = 0.0f;
        float resistedPhysicalDamage = 0.0f;
        float resistedTypedDamage = 0.0f;
        float sneakAttackBonus = 0.0f;
        float criticalDamageMult = 0.0f;
        REX::EnumSet<RE::HitData::Flag, std::uint32_t> flags;
        // the body part type hit, -1 for none
        std::int32_t damageLimb = -1;
        std::vector<HitDamageType> damageTypes;
        // the weapon's record: the hit data carries no instance
        const RE::TESForm* weapon = nullptr;
        const RE::SpellItem* hitEffect = nullptr;
        const RE::SpellItem* criticalEffect = nullptr;
        // the event's own
        std::uint32_t sourceFormId = 0;
        std::uint32_t projectileFormId = 0;
        // where it struck; none where the game gives (0,0,0), as for an explosion
        std::optional<RE::NiPoint3> impact;
        // where the target stood
        RE::NiPoint3 targetPosition;
        // an actor target's Health as the event came: before the hit's damage
        std::optional<float> targetHealth;
        std::chrono::steady_clock::time_point time;
    };

    using HitsCallback = std::function<void(std::span<const Hit> hits)>;

    bool subscribeToHits(const std::string& key, HitFilter filter, HitsCallback callback);
    void unsubscribeFromHits(const std::string& key);
}
