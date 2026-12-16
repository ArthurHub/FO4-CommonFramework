#include <catch2/catch_test_macros.hpp>

#include <array>
#include <bit>
#include <cstring>

#include "ZeroedObject.h"
#include "core/game/NpcTemplates.h"

using f4cf::game::getNpcFactions;
using f4cf::game::getNpcTemplateFacts;
using f4cf::tests::ZeroedObject;
using UseFlag = RE::ACTOR_BASE_DATA::TEMPLATE_USE_FLAG;

namespace
{
    /**
     * An NPC's record, with no template and no factions. Its factions are up to 4 in memory of the test's own, put in the
     * record's array as they lie in it (the data at 00, the size at 10): adding to a BSTArray asks the game for memory. Its
     * templates by part are the test's own 13 slots, as the game allocates them.
     */
    class TestNpc
    {
    public:
        explicit TestNpc(RE::TESRace* race = nullptr)
        {
            get().formType = RE::ENUM_FORM_ID::kNPC_;
            get().formRace = race;
        }

        RE::TESNPC& get()
        {
            return _npc.get();
        }

        void useTemplate(RE::TESForm& form, const UseFlag flag)
        {
            get().baseTemplateForm = &form;
            get().actorData.templateUseFlags.set(flag);
        }

        /**
         * Takes a part from a template of its own, in the part's slot of templateForms, beside baseTemplateForm.
         */
        void usePartTemplate(RE::TESForm& form, const UseFlag part)
        {
            get().templateForms = _templates.data();
            _templates.at(static_cast<std::size_t>(std::countr_zero(static_cast<unsigned>(part)))) = &form;
            get().actorData.templateUseFlags.set(part);
        }

        void addFaction(RE::TESFaction& faction)
        {
            _factions.at(_factionCount++).faction = &faction;
            const RE::FACTION_RANK* data = _factions.data();
            const auto array = reinterpret_cast<std::byte*>(&get().factions);
            std::memcpy(array, &data, sizeof(data));
            std::memcpy(array + 0x10, &_factionCount, sizeof(_factionCount));
        }

    private:
        ZeroedObject<RE::TESNPC> _npc;
        std::array<RE::FACTION_RANK, 4> _factions{};
        std::uint32_t _factionCount = 0;
        std::array<RE::TESForm*, 13> _templates{};
    };

    /**
     * A leveled list of up to 4 forms.
     */
    class TestList
    {
    public:
        explicit TestList(const std::initializer_list<RE::TESForm*> forms)
        {
            list().formType = RE::ENUM_FORM_ID::kLVLN;
            list().leveledLists = _entries.data();
            for (const auto form : forms) {
                _entries.at(static_cast<std::size_t>(list().baseListCount++)).form = form;
            }
        }

        RE::TESLevCharacter& list()
        {
            return _list.get();
        }

    private:
        ZeroedObject<RE::TESLevCharacter> _list;
        std::array<RE::LEVELED_OBJECT, 4> _entries{};
    };
}

TEST_CASE("NpcTemplates: an NPC with no template is itself, of its record's race")
{
    ZeroedObject<RE::TESRace> human;
    TestNpc npc(&human.get());

    const auto facts = getNpcTemplateFacts(npc.get());

    REQUIRE_FALSE(facts.leveled);
    REQUIRE(facts.race == &human.get());
}

TEST_CASE("NpcTemplates: a leveled NPC has the race of the list's first NPC, lists followed into lists")
{
    ZeroedObject<RE::TESRace> human;
    ZeroedObject<RE::TESRace> ghoul;
    TestNpc variant(&ghoul.get());
    TestNpc other(&human.get());
    TestList inner({ &variant.get() });
    TestList outer({ nullptr, &inner.list(), &other.get() });
    TestNpc npc(&human.get());
    npc.useTemplate(outer.list(), UseFlag::kTraits);

    const auto facts = getNpcTemplateFacts(npc.get());

    REQUIRE(facts.leveled);
    REQUIRE(facts.race == &ghoul.get());
}

TEST_CASE("NpcTemplates: the race is the template's only while every record takes its traits from the next")
{
    ZeroedObject<RE::TESRace> human;
    ZeroedObject<RE::TESRace> synth;
    ZeroedObject<RE::TESRace> ghoul;
    TestNpc last(&ghoul.get());
    TestNpc middle(&synth.get());
    TestNpc npc(&human.get());
    middle.useTemplate(last.get(), UseFlag::kStats);
    npc.useTemplate(middle.get(), UseFlag::kTraits);
    REQUIRE(getNpcTemplateFacts(npc.get()).race == &synth.get());

    TestNpc statsOnly(&human.get());
    statsOnly.useTemplate(middle.get(), UseFlag::kStats);
    REQUIRE(getNpcTemplateFacts(statsOnly.get()).race == &human.get());
}

TEST_CASE("NpcTemplates: the race is that of the template the record takes its traits from, where it has one of its own")
{
    ZeroedObject<RE::TESRace> human;
    ZeroedObject<RE::TESRace> ghoul;
    TestNpc ghoulVariant(&ghoul.get());
    TestNpc humanVariant(&human.get());
    TestList ghouls({ &ghoulVariant.get() });
    TestNpc npc(&human.get());
    npc.useTemplate(humanVariant.get(), UseFlag::kStats);
    npc.usePartTemplate(ghouls.list(), UseFlag::kTraits);

    const auto facts = getNpcTemplateFacts(npc.get());

    REQUIRE(facts.race == &ghoul.get());
    REQUIRE(facts.leveled);
}

TEST_CASE("NpcTemplates: a part with no template of its own takes the record's template, and one not used none")
{
    ZeroedObject<RE::TESRace> human;
    ZeroedObject<RE::TESRace> synth;
    ZeroedObject<RE::TESRace> ghoul;
    TestNpc base(&synth.get());
    TestNpc unused(&ghoul.get());
    TestNpc npc(&human.get());
    npc.useTemplate(base.get(), UseFlag::kTraits);
    npc.usePartTemplate(unused.get(), UseFlag::kStats);
    REQUIRE(getNpcTemplateFacts(npc.get()).race == &synth.get());

    TestNpc statsOnly(&human.get());
    statsOnly.usePartTemplate(base.get(), UseFlag::kStats);
    statsOnly.get().templateForms[0] = &unused.get();
    REQUIRE(getNpcTemplateFacts(statsOnly.get()).race == &human.get());
}

TEST_CASE("NpcTemplates: a template none of whose parts is used is not followed")
{
    ZeroedObject<RE::TESRace> human;
    TestList list({});
    TestNpc npc(&human.get());
    npc.get().baseTemplateForm = &list.list();

    REQUIRE_FALSE(getNpcTemplateFacts(npc.get()).leveled);
}

TEST_CASE("NpcTemplates: templates and lists that loop end")
{
    ZeroedObject<RE::TESRace> human;
    ZeroedObject<RE::TESFaction> raiders;
    TestNpc npc(&human.get());
    npc.addFaction(raiders.get());
    npc.useTemplate(npc.get(), UseFlag::kTraits);
    npc.useTemplate(npc.get(), UseFlag::kFactions);
    REQUIRE(getNpcTemplateFacts(npc.get()).race == &human.get());
    REQUIRE(getNpcFactions(npc.get()).size() == 1);

    TestList list({ nullptr });
    list.list().leveledLists[0].form = &list.list();
    npc.get().baseTemplateForm = &list.list();
    REQUIRE(getNpcTemplateFacts(npc.get()).leveled);
    REQUIRE(getNpcFactions(npc.get()).size() == 1);
}

TEST_CASE("NpcTemplates: the factions are the record's own, the template's only where it takes them from it")
{
    ZeroedObject<RE::TESFaction> own;
    ZeroedObject<RE::TESFaction> given;
    TestNpc source;
    source.addFaction(given.get());
    TestNpc npc;
    npc.addFaction(own.get());

    npc.useTemplate(source.get(), UseFlag::kTraits);
    REQUIRE(getNpcFactions(npc.get()) == std::vector<RE::TESFaction*>{ &own.get() });

    npc.useTemplate(source.get(), UseFlag::kFactions);
    REQUIRE(getNpcFactions(npc.get()) == std::vector<RE::TESFaction*>{ &own.get(), &given.get() });
}

TEST_CASE("NpcTemplates: the factions are those of the template the record takes them from, where it has one of its own")
{
    ZeroedObject<RE::TESFaction> settlers;
    ZeroedObject<RE::TESFaction> triggermen;
    TestNpc base;
    base.addFaction(settlers.get());
    TestNpc gang;
    gang.addFaction(triggermen.get());
    TestList gangs({ &gang.get() });
    TestNpc npc;
    npc.useTemplate(base.get(), UseFlag::kTraits);
    npc.usePartTemplate(gangs.list(), UseFlag::kFactions);

    REQUIRE(getNpcFactions(npc.get()) == std::vector<RE::TESFaction*>{ &triggermen.get() });
}

TEST_CASE("NpcTemplates: a leveled list gives the factions of every NPC of it, each once")
{
    ZeroedObject<RE::TESFaction> raiders;
    ZeroedObject<RE::TESFaction> gunners;
    TestNpc first;
    TestNpc second;
    first.addFaction(raiders.get());
    second.addFaction(raiders.get());
    second.addFaction(gunners.get());
    TestList list({ &first.get(), &second.get() });

    REQUIRE(getNpcFactions(list.list()) == std::vector<RE::TESFaction*>{ &raiders.get(), &gunners.get() });
}

TEST_CASE("NpcTemplates: a record that is no NPC has no factions")
{
    ZeroedObject<RE::TESObjectMISC> misc;
    misc.get().formType = RE::ENUM_FORM_ID::kMISC;

    REQUIRE(getNpcFactions(misc.get()).empty());
}
