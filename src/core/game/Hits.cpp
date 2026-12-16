#include "Hits.h"

#include <utility>

#include "core/ModBase.h"

namespace f4cf::game
{
    namespace
    {
        // below this squared length an impact location is the (0,0,0) the game gives an explosion's hit
        constexpr float NO_IMPACT_SQUARED = 1e-4f;

        HitDelivery<Hit>& delivery()
        {
            static HitDelivery<Hit> instance;
            return instance;
        }

        /**
         * An actor's Health now, none for what is not an actor. In the sink it is the health before the hit: the game
         * raises the event before the damage lands.
         */
        std::optional<float> healthOf(RE::TESObjectREFR* reference)
        {
            const auto actor = reference ? reference->As<RE::Actor>() : nullptr;
            const auto values = RE::ActorValue::GetSingleton();
            if (!actor || !values || !values->health) {
                return std::nullopt;
            }
            return actor->GetActorValue(*values->health);
        }

        /**
         * The one sink of the game's hits, on the worker threads the game raises them on: copies a hit some subscriber
         * wants and returns. The game raises the event before it fills the event's own target and cause, so the hit data's
         * target and aggressor are read first; the event's only where those are empty, and they may not be set yet.
         * Reads nothing a worker must not but the target's health.
         */
        class HitSink final : public RE::BSTEventSink<RE::TESHitEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent& event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                auto& hits = delivery();
                // no subscriber: one load
                if (!hits.wants(true, true)) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto& data = event.hitData;
                const auto actorTarget = data.target.get();
                const auto aggressor = data.aggressor.get();
                RE::TESObjectREFR* const target = actorTarget ? actorTarget.get() : event.target.get();
                RE::TESObjectREFR* const attacker = aggressor ? aggressor.get() : event.cause.get();
                const auto player = RE::PlayerCharacter::GetSingleton();
                const bool byPlayer = player && attacker == player;
                const bool onPlayer = player && target == player;
                if (!hits.wants(byPlayer, onPlayer)) {
                    return RE::BSEventNotifyControl::kContinue;
                }

                const auto& at = data.impactData.location;
                Hit hit{ .target = target ? target->GetHandle() : RE::ObjectRefHandle(),
                    .attacker = attacker ? attacker->GetHandle() : RE::ObjectRefHandle(),
                    .targetId = target ? target->formID : 0,
                    .attackerId = attacker ? attacker->formID : 0,
                    .targetIsActor = actorTarget != nullptr,
                    .byPlayer = byPlayer,
                    .onPlayer = onPlayer,
                    .usesHitData = event.usesHitData,
                    .healthDamage = data.healthDamage,
                    .totalDamage = data.totalDamage,
                    .physicalDamage = data.physicalDamage,
                    .targetedLimbDamage = data.targetedLimbDamage,
                    .percentBlocked = data.percentBlocked,
                    .resistedPhysicalDamage = data.resistedPhysicalDamage,
                    .resistedTypedDamage = data.resistedTypedDamage,
                    .sneakAttackBonus = data.sneakAttackBonus,
                    .criticalDamageMult = data.criticalDamageMult,
                    .flags = data.flags,
                    .damageLimb = static_cast<std::int32_t>(data.damageLimb.underlying()),
                    .weapon = data.weapon.object,
                    .hitEffect = data.hitEffect,
                    .criticalEffect = data.criticalEffect,
                    .sourceFormId = event.sourceFormID,
                    .projectileFormId = event.projectileFormID,
                    .impact = at.SqrLength() > NO_IMPACT_SQUARED ? std::optional(RE::NiPoint3(at.x, at.y, at.z)) : std::nullopt,
                    .targetPosition = target ? RE::NiPoint3(target->data.location.x, target->data.location.y, target->data.location.z) : RE::NiPoint3(),
                    .targetHealth = healthOf(target),
                    .time = std::chrono::steady_clock::now() };
                if (data.damageTypes) {
                    for (const auto& [type, value] : *data.damageTypes) {
                        if (type) {
                            hit.damageTypes.push_back({ .type = type, .value = value.f });
                        }
                    }
                }
                hits.push(std::move(hit));
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        /**
         * At the end of each frame, after the mod's onFrameUpdate: the hits since the frame before handed to the
         * subscribers. One relaxed load while none waits. Drops past the capacity are logged, sampled.
         */
        void deliverHits()
        {
            auto& hits = delivery();
            if (!hits.hasWaiting()) {
                return;
            }
            hits.deliver();
            static std::uint64_t s_droppedLogged = 0;
            if (const auto dropped = hits.dropped(); dropped != s_droppedLogged) {
                s_droppedLogged = dropped;
                logger::sampleWarn(5000, "Hits: {} dropped in all, more than {} waited for a frame", dropped, HitDelivery<Hit>::DEFAULT_CAPACITY);
            }
        }

        /**
         * Registers the sink and the delivery, once. False, to be tried again, where the game has no hit event source yet.
         */
        bool registerHitSink()
        {
            static bool s_registered = false;
            if (s_registered) {
                return true;
            }
            const auto source = RE::TESHitEvent::GetEventSource();
            if (!source) {
                logger::warn("Hits: the game's hit event source is not there yet");
                return false;
            }
            // never removed: a worker may be inside it at any moment
            static HitSink s_sink;
            source->RegisterSink(&s_sink);
            registerFrameEndCallback(&deliverHits);
            s_registered = true;
            return true;
        }
    }

    /**
     * Calls `callback` on the game thread once a frame, after the mod's onFrameUpdate, with the hits since the call before
     * that pass `filter`, in the order raised; not in a frame with none. The same key replaces the callback and filter.
     * The first subscription registers the framework's one TESHitEvent sink, so a game no mod asks pays nothing. Game
     * thread, from onGameLoaded on; the mod needs the frame hook. False where the sink could not register.
     */
    bool subscribeToHits(const std::string& key, const HitFilter filter, HitsCallback callback)
    {
        if (!registerHitSink()) {
            return false;
        }
        return delivery().subscribe(key, filter, std::move(callback));
    }

    /**
     * Stops the key's callback. With no subscriber left, the hits waiting are dropped and the sink copies nothing. Game
     * thread; a callback may call it.
     */
    void unsubscribeFromHits(const std::string& key)
    {
        delivery().unsubscribe(key);
    }
}
