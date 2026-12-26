#include "GameEvents.h"

#include <array>

#include "core/ModBase.h"

namespace f4cf::game
{
    namespace
    {
        using enum GameEventKind;

        GameEventQueue& queue()
        {
            static GameEventQueue instance;
            return instance;
        }

        GameEventsCallback& watcher()
        {
            static GameEventsCallback instance;
            return instance;
        }

        std::uint32_t idOf(const RE::TESForm* form)
        {
            return form ? form->GetFormID() : 0;
        }

        std::uint32_t idOf(const RE::NiPointer<RE::TESObjectREFR>& reference)
        {
            return idOf(reference.get());
        }

        /**
         * What a GameEvent has of each of the game's events, read on the thread it comes on: form IDs and numbers alone.
         * The game raises a hit's event before it fills its own target and cause, so the hit data's come first.
         */
        GameEvent read(const RE::TESHitEvent& event)
        {
            const auto& data = event.hitData;
            const auto target = data.target.get();
            const auto aggressor = data.aggressor.get();
            return { .kind = Hit,
                .subject = target ? target->GetFormID() : idOf(event.target),
                .object = aggressor ? aggressor->GetFormID() : idOf(event.cause),
                .form = event.sourceFormID,
                .amount = data.healthDamage };
        }

        GameEvent read(const RE::TESDeathEvent& event)
        {
            return { .kind = Death, .subject = idOf(event.actorDying), .object = idOf(event.actorKiller), .flag = event.dead };
        }

        GameEvent read(const RE::TESCombatEvent& event)
        {
            return { .kind = Combat, .subject = idOf(event.actor), .object = idOf(event.target), .number = event.combatState.underlying() };
        }

        GameEvent read(const RE::TESEnterBleedoutEvent& event)
        {
            return { .kind = Bleedout, .subject = idOf(event.ref) };
        }

        GameEvent read(const RE::TESLimbCrippleEvent& event)
        {
            return { .kind = LimbCrippled, .subject = idOf(event.ref), .form = idOf(event.actorValue) };
        }

        GameEvent read(const RE::TESActivateEvent& event)
        {
            return { .kind = Activate, .subject = idOf(event.objectActivated), .object = idOf(event.actionRef) };
        }

        GameEvent read(const RE::TESOpenCloseEvent& event)
        {
            return { .kind = OpenClose, .subject = idOf(event.ref), .object = idOf(event.activeRef), .flag = event.opened };
        }

        GameEvent read(const RE::TESLockChangedEvent& event)
        {
            const auto lock = event.ref ? event.ref->GetLock() : nullptr;
            const bool locked = lock && (lock->flags & std::to_underlying(RE::REFR_LOCK::Flags::kLocked)) != 0;
            return { .kind = Lock, .subject = idOf(event.ref), .flag = locked };
        }

        GameEvent read(const RE::TESFurnitureEvent& event)
        {
            return { .kind = Furniture, .subject = idOf(event.actor), .object = idOf(event.targetFurniture), .flag = event.IsEnter() };
        }

        GameEvent read(const RE::TESTriggerEnterEvent& event)
        {
            return { .kind = Trigger, .subject = idOf(event.triggerRef), .object = idOf(event.actionRef), .flag = true };
        }

        GameEvent read(const RE::TESTriggerLeaveEvent& event)
        {
            return { .kind = Trigger, .subject = idOf(event.triggerRef), .object = idOf(event.actionRef) };
        }

        GameEvent read(const RE::TESGrabReleaseEvent& event)
        {
            return { .kind = Grab, .subject = idOf(event.ref), .flag = event.grabbed };
        }

        GameEvent read(const RE::TESEquipEvent& event)
        {
            return { .kind = Equip, .subject = idOf(event.actor), .form = event.baseObject, .flag = event.equipped };
        }

        GameEvent read(const RE::TESContainerChangedEvent& event)
        {
            return { .kind = ItemMoved, .subject = event.newContainerFormID, .object = event.oldContainerFormID, .form = event.baseObjectFormID, .number = event.itemCount };
        }

        GameEvent read(const RE::CellAttachDetachEvent& event)
        {
            return { .kind = CellAttach, .form = idOf(event.cell), .number = event.type.underlying() };
        }

        GameEvent read(const RE::TESCellFullyLoadedEvent& event)
        {
            return { .kind = CellLoaded, .form = idOf(event.cell) };
        }

        GameEvent read(const RE::TESActorLocationChangeEvent& event)
        {
            return { .kind = Location, .subject = idOf(event.ref), .form = idOf(event.newLoc), .number = static_cast<std::int32_t>(idOf(event.oldLoc)) };
        }

        GameEvent read(const RE::TESLoadGameEvent&)
        {
            return { .kind = SaveLoaded };
        }

        GameEvent read(const RE::TESResetEvent& event)
        {
            return { .kind = Reset, .subject = idOf(event.ref) };
        }

        GameEvent read(const RE::TESQuestStartStopEvent& event)
        {
            return { .kind = QuestStartStop, .form = event.formID, .flag = event.started };
        }

        GameEvent read(const RE::TESQuestStageEvent& event)
        {
            return { .kind = QuestStage, .form = event.formID, .number = event.stage };
        }

        GameEvent read(const RE::TESSceneEvent& event)
        {
            return { .kind = Scene, .form = event.sceneID, .number = static_cast<std::int32_t>(event.type.underlying()) };
        }

        GameEvent read(const RE::TESTopicInfoEvent& event)
        {
            return { .kind = Line, .subject = idOf(event.ref), .form = event.topicInfoID, .number = static_cast<std::int32_t>(event.type.underlying()) };
        }

        GameEvent read(const RE::TESPackageEvent& event)
        {
            return { .kind = Package, .subject = idOf(event.ref), .form = event.packageID, .number = static_cast<std::int32_t>(event.type.underlying()) };
        }

        GameEvent read(const RE::TESActiveEffectApplyRemoveEvent& event)
        {
            return { .kind = Effect, .subject = idOf(event.targetRef), .object = idOf(event.casterRef), .number = event.activeEffectUniqueID, .flag = event.applied };
        }

        GameEvent read(const RE::TESSpellCastEvent& event)
        {
            return { .kind = SpellCast, .subject = idOf(event.ref), .form = event.spellFormID };
        }

        GameEvent read(const RE::MenuOpenCloseEvent& event)
        {
            return { .kind = Menu, .flag = event.opening, .text = event.menuName.c_str() };
        }

        /**
         * The one sink of one of the game's event types, on whatever thread it is raised: copies an event of a kind wanted.
         */
        template <class Event, GameEventKind KIND>
        class Sink final : public RE::BSTEventSink<Event>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const Event& event, RE::BSTEventSource<Event>*) override
            {
                if (queue().wants(KIND)) {
                    auto copied = read(event);
                    copied.time = std::chrono::steady_clock::now();
                    queue().push(std::move(copied));
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        /**
         * Registers the sink of an event type, once. It is never removed, as a worker may be inside it at any moment.
         * False where the game has no such source yet.
         */
        template <class Event, GameEventKind KIND>
        bool registerSink(RE::BSTEventSource<Event>* source)
        {
            static Sink<Event, KIND> s_sink;
            if (!source) {
                return false;
            }
            source->RegisterSink(&s_sink);
            return true;
        }

        template <class Event, GameEventKind KIND>
        bool registerSink()
        {
            return registerSink<Event, KIND>(Event::GetEventSource());
        }

        /**
         * How the sinks of a kind are registered, and whether they were.
         */
        struct KindSource
        {
            GameEventKind kind;
            bool (*connect)();
            bool connected = false;
        };

        std::array<KindSource, GAME_EVENT_KINDS> g_sources{ {
            { Hit, registerSink<RE::TESHitEvent, Hit> },
            { Death, registerSink<RE::TESDeathEvent, Death> },
            { Combat, registerSink<RE::TESCombatEvent, Combat> },
            { Bleedout, registerSink<RE::TESEnterBleedoutEvent, Bleedout> },
            { LimbCrippled, registerSink<RE::TESLimbCrippleEvent, LimbCrippled> },
            { Activate, registerSink<RE::TESActivateEvent, Activate> },
            { OpenClose, registerSink<RE::TESOpenCloseEvent, OpenClose> },
            { Lock, registerSink<RE::TESLockChangedEvent, Lock> },
            { Furniture, registerSink<RE::TESFurnitureEvent, Furniture> },
            { Trigger,
                [] {
                    return registerSink<RE::TESTriggerEnterEvent, Trigger>() && registerSink<RE::TESTriggerLeaveEvent, Trigger>();
                } },
            { Grab, registerSink<RE::TESGrabReleaseEvent, Grab> },
            { Equip, registerSink<RE::TESEquipEvent, Equip> },
            { ItemMoved, registerSink<RE::TESContainerChangedEvent, ItemMoved> },
            { CellAttach,
                [] {
                    return registerSink<RE::CellAttachDetachEvent, CellAttach>(&RE::CellAttachDetachEventSource::CellAttachDetachEventSourceSingleton::GetSingleton().source);
                } },
            { CellLoaded, registerSink<RE::TESCellFullyLoadedEvent, CellLoaded> },
            { Location, registerSink<RE::TESActorLocationChangeEvent, Location> },
            { SaveLoaded, registerSink<RE::TESLoadGameEvent, SaveLoaded> },
            { Reset, registerSink<RE::TESResetEvent, Reset> },
            { QuestStartStop, registerSink<RE::TESQuestStartStopEvent, QuestStartStop> },
            { QuestStage, registerSink<RE::TESQuestStageEvent, QuestStage> },
            { Scene, registerSink<RE::TESSceneEvent, Scene> },
            { Line, registerSink<RE::TESTopicInfoEvent, Line> },
            { Package, registerSink<RE::TESPackageEvent, Package> },
            { Effect, registerSink<RE::TESActiveEffectApplyRemoveEvent, Effect> },
            { SpellCast, registerSink<RE::TESSpellCastEvent, SpellCast> },
            { Menu,
                [] {
                    return registerSink<RE::MenuOpenCloseEvent, Menu>(RE::UI::GetSingleton());
                } },
        } };

        /**
         * Each frame before the mod's onFrameUpdate: the events since the frame before handed to the watcher.
         */
        void deliverEvents()
        {
            const auto events = queue().take();
            if (events.empty()) {
                return;
            }
            // held for the call, as the callback may stop the watch or start another
            if (const auto callback = watcher()) {
                callback(events);
            }
            static std::uint64_t s_logged = 0;
            if (const auto dropped = queue().dropped(); dropped != s_logged) {
                s_logged = dropped;
                logger::sampleWarn(5000, "Game events: {} dropped in all, more than {} waited for a frame", dropped, GameEventQueue::DEFAULT_CAPACITY);
            }
        }
    }

    /**
     * Calls `callback` on the game thread once a frame, before the mod's onFrameUpdate, with the events of the kinds given
     * since the call before, in the order raised; not in a frame with none. One watch at a time: another replaces it. A
     * kind's sink is registered the first time it is watched, so a game nobody watches pays nothing. Game thread, from
     * onGameLoaded on; the mod needs the frame hook.
     */
    void watchGameEvents(const GameEventKinds kinds, GameEventsCallback callback)
    {
        static bool s_delivering = false;
        if (!s_delivering) {
            registerFrameStartCallback(&deliverEvents);
            s_delivering = true;
        }
        for (auto& source : g_sources) {
            if (kinds.has(source.kind) && !source.connected) {
                source.connected = source.connect();
                if (!source.connected) {
                    logger::warn("Game events: no source of kind {} yet", static_cast<int>(source.kind));
                }
            }
        }
        watcher() = std::move(callback);
        queue().want(kinds);
    }

    /**
     * Ends the watch; the events waiting are dropped and the sinks copy nothing. The callback may call it.
     */
    void stopWatchingGameEvents()
    {
        queue().want({});
        watcher() = nullptr;
    }
}
