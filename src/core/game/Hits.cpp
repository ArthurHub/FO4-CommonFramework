#include "Hits.h"

#include <atomic>
#include <utility>

#include "PendingHits.h"
#include "core/ModBase.h"
#include "core/common/CallSiteHook.h"

namespace f4cf::game
{
    namespace
    {
        // below this squared length an impact location is the (0,0,0) the game gives an explosion's hit
        constexpr float NO_IMPACT_SQUARED = 1e-4f;

        HitDelivery<Hit>& hitDelivery()
        {
            static HitDelivery<Hit> instance;
            return instance;
        }

        HitDelivery<HealthLoss>& healthLossDelivery()
        {
            static HitDelivery<HealthLoss> instance;
            return instance;
        }

        // the last hit's ID, and the deliveries so far, which number the frames for the hits pending
        std::atomic<std::uint64_t> g_lastHitId = 0;
        std::atomic<std::uint64_t> g_frame = 0;

        // this worker's hits whose loss of health comes next on it
        thread_local PendingHits t_pendingHits;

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
         * What the difficulty multiplies damage by, by the game's own rule (Actor::DoDamage): the player's damage taken,
         * else the player's dealt, 1 for any other, a companion's too.
         */
        float difficultyMultOf(const bool byPlayer, const bool onPlayer)
        {
            const auto player = RE::PlayerCharacter::GetSingleton();
            const auto values = RE::ActorValue::GetSingleton();
            if ((!byPlayer && !onPlayer) || !player || !values || !values->health) {
                return 1.0f;
            }
            return RE::GamePlayFormulas::GetDifficultyMultiplier(player->GetDifficultyLevel(), *values->health, onPlayer);
        }

        /**
         * The one sink of the game's hits, on the worker threads the game raises them on: copies a hit some subscriber
         * wants, notes one whose loss of health a subscriber wants, and returns. The game raises the event before it fills the event's own target and cause, so the hit data's
         * target and aggressor are read first; the event's only where those are empty, and they may not be set yet.
         * Reads nothing a worker must not but the target's health.
         */
        class HitSink final : public RE::BSTEventSink<RE::TESHitEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent& event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                auto& hits = hitDelivery();
                auto& losses = healthLossDelivery();
                // no subscriber: two loads
                if (!hits.wants(true, true) && !losses.wants(true, true)) {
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
                const bool takesHealth = event.usesHitData && actorTarget && data.healthDamage > 0.0f;
                const bool lossWanted = takesHealth && losses.wants(byPlayer, onPlayer);
                const bool hitWanted = hits.wants(byPlayer, onPlayer);
                if (!hitWanted && !lossWanted) {
                    return RE::BSEventNotifyControl::kContinue;
                }

                const auto id = g_lastHitId.fetch_add(1, std::memory_order_relaxed) + 1;
                const float difficultyMult = actorTarget ? difficultyMultOf(byPlayer, onPlayer) : 1.0f;
                if (lossWanted) {
                    t_pendingHits.add(actorTarget->formID, id, data.healthDamage * difficultyMult, g_frame.load(std::memory_order_relaxed));
                }
                if (!hitWanted) {
                    return RE::BSEventNotifyControl::kContinue;
                }

                const auto& at = data.impactData.location;
                Hit hit{ .id = id,
                    .target = target ? target->GetHandle() : RE::ObjectRefHandle(),
                    .attacker = attacker ? attacker->GetHandle() : RE::ObjectRefHandle(),
                    .targetId = target ? target->formID : 0,
                    .attackerId = attacker ? attacker->formID : 0,
                    .targetIsActor = actorTarget != nullptr,
                    .byPlayer = byPlayer,
                    .onPlayer = onPlayer,
                    .usesHitData = event.usesHitData,
                    .healthDamage = data.healthDamage,
                    .difficultyMult = difficultyMult,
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
         * Copies a loss of health some subscriber wants, on the worker it comes on. The game calls HandleHealthDamage after
         * the actor's Health dropped, with the amount negative.
         */
        void recordHealthLoss(RE::Actor* target, RE::Actor* attacker, const float change)
        {
            auto& losses = healthLossDelivery();
            if (!target || !(change < 0.0f) || !losses.wants(true, true)) {
                return;
            }
            const auto player = RE::PlayerCharacter::GetSingleton();
            const bool byPlayer = player && attacker == player;
            const bool onPlayer = player && target == player;
            if (!losses.wants(byPlayer, onPlayer)) {
                return;
            }
            const float amount = -change;
            losses.push({ .target = target->GetHandle(),
                .attacker = attacker ? attacker->GetHandle() : RE::ObjectRefHandle(),
                .targetId = target->formID,
                .attackerId = attacker ? attacker->formID : 0,
                .byPlayer = byPlayer,
                .onPlayer = onPlayer,
                .amount = amount,
                .healthAfter = healthOf(target).value_or(0.0f),
                .hitId = t_pendingHits.take(target->formID, amount, g_frame.load(std::memory_order_relaxed)),
                .time = std::chrono::steady_clock::now() });
        }

        /**
         * Actor::HandleHealthDamage in one class's vtable. Each class has its own hook, as another plugin may have replaced
         * the function in one of them alone.
         */
        template <class T>
        struct HealthDamageHook
        {
            static void hook(RE::Actor* self, RE::Actor* attacker, const float change)
            {
                recordHealthLoss(self, attacker, change);
                s_original(self, attacker, change);
            }

            /**
             * Puts the hook in the class's vtable, chained onto what the slot holds. Workers may call through the slot as it
             * is written, so what the hook calls on to is set first.
             */
            static void install(const std::string_view className)
            {
                REL::Relocation<std::uintptr_t> vtable{ T::VTABLE[0] };
                const auto slot = RE::Actor::HandleHealthDamageSlot();
                const auto held = reinterpret_cast<const std::uintptr_t*>(vtable.address())[slot];
                s_original = reinterpret_cast<decltype(&hook)>(held);
                vtable.write_vfunc(slot, &hook);
                if (common::detail::isInsideGameImage(held)) {
                    logger::info("Health loss: hooked {}::HandleHealthDamage", className);
                } else {
                    logger::info("Health loss: hooked {}::HandleHealthDamage, chained onto {}", className, common::describeHookOwner(held));
                }
            }

            static inline decltype(&hook) s_original = nullptr;
        };

        /**
         * Logs, sampled, what a delivery dropped past its capacity since the last time.
         */
        template <class T>
        void logDropped(const HitDelivery<T>& delivery, const std::string_view what, std::uint64_t& logged)
        {
            if (const auto dropped = delivery.dropped(); dropped != logged) {
                logged = dropped;
                logger::sampleWarn(5000, "{}: {} dropped in all, more than {} waited for a frame", what, dropped, HitDelivery<T>::DEFAULT_CAPACITY);
            }
        }

        /**
         * Each frame before the mod's onFrameUpdate: the hits and the losses of health since the frame before handed to
         * their subscribers. The losses are taken first and handed last, so a loss never comes before its hit.
         */
        void deliverHits()
        {
            g_frame.fetch_add(1, std::memory_order_relaxed);
            const auto losses = healthLossDelivery().take();
            hitDelivery().deliver();
            healthLossDelivery().deliver(losses);

            static std::uint64_t s_hitsLogged = 0;
            static std::uint64_t s_lossesLogged = 0;
            logDropped(hitDelivery(), "Hits", s_hitsLogged);
            logDropped(healthLossDelivery(), "Health loss", s_lossesLogged);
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
            registerFrameStartCallback(&deliverHits);
            s_registered = true;
            return true;
        }

        /**
         * Hooks HandleHealthDamage, once, for every actor and for the player, whose class has a vtable of its own.
         */
        void hookHealthDamage()
        {
            static bool s_hooked = false;
            if (s_hooked) {
                return;
            }
            s_hooked = true;
            HealthDamageHook<RE::Actor>::install("Actor");
            HealthDamageHook<RE::PlayerCharacter>::install("PlayerCharacter");
        }
    }

    /**
     * Calls `callback` on the game thread once a frame, before the mod's onFrameUpdate, with the hits since the call before
     * that pass `filter`, in the order raised; not in a frame with none. The same key replaces the callback and filter.
     * The first subscription registers the framework's one TESHitEvent sink, so a game no mod asks pays nothing. Game
     * thread, from onGameLoaded on; the mod needs the frame hook. False where the sink could not register.
     */
    bool subscribeToHits(const std::string& key, const HitFilter filter, HitsCallback callback)
    {
        if (!registerHitSink()) {
            return false;
        }
        return hitDelivery().subscribe(key, filter, std::move(callback));
    }

    /**
     * Stops the key's callback. With no subscriber left, the hits waiting are dropped and the sink copies nothing. Game
     * thread; a callback may call it.
     */
    void unsubscribeFromHits(const std::string& key)
    {
        hitDelivery().unsubscribe(key);
    }

    /**
     * Calls `callback` as subscribeToHits does, with the losses of health since the call before, a hit's and any other's.
     * A frame's hits are handed first, so a mod subscribed to both knows a loss's Hit. The first subscription hooks
     * Actor::HandleHealthDamage, which stays.
     */
    bool subscribeToHealthLoss(const std::string& key, const HitFilter filter, HealthLossCallback callback)
    {
        if (!callback || !registerHitSink()) {
            return false;
        }
        hookHealthDamage();
        return healthLossDelivery().subscribe(key, filter, std::move(callback));
    }

    /**
     * Stops the key's callback, as unsubscribeFromHits does.
     */
    void unsubscribeFromHealthLoss(const std::string& key)
    {
        healthLossDelivery().unsubscribe(key);
    }
}
