#include "NpcTemplates.h"

#include <algorithm>
#include <bit>

namespace
{
    using UseFlag = RE::ACTOR_BASE_DATA::TEMPLATE_USE_FLAG;

    // a template chain is followed this deep at most, as a mod's chain may loop
    constexpr int MAX_TEMPLATE_DEPTH = 16;

    /**
     * The template an NPC takes a part from, as the engine's TESActorBaseData::GetTemplateForm (VR 0x14014F4C0) finds it:
     * none where the part's use flag is off, else the part's own template (templateForms, the record's TPTA, 13 slots by the
     * flag's bit, from SetTemplateForm at VR 0x14014F520) where it has one, else baseTemplateForm (TPLT).
     */
    const RE::TESForm* templateFor(const RE::TESNPC& npc, const UseFlag part)
    {
        if (!npc.actorData.templateUseFlags.all(part)) {
            return nullptr;
        }
        const auto slot = std::countr_zero(static_cast<unsigned>(part));
        const auto own = npc.templateForms ? npc.templateForms[slot] : nullptr;
        return own ? own : npc.baseTemplateForm;
    }

    /**
     * A template form as an NPC: itself, or a leveled list's first NPC, lists followed into lists.
     */
    const RE::TESNPC* firstNpcOf(const RE::TESForm* form, const int depth = 0)
    {
        if (!form || depth >= MAX_TEMPLATE_DEPTH) {
            return nullptr;
        }
        if (const auto npc = form->As<RE::TESNPC>()) {
            return npc;
        }
        if (!form->Is(RE::ENUM_FORM_ID::kLVLN)) {
            return nullptr;
        }
        const auto list = static_cast<const RE::TESLevCharacter*>(form);
        for (std::int32_t i = 0; list->leveledLists && i < list->baseListCount; ++i) {
            if (const auto npc = firstNpcOf(list->leveledLists[i].form, depth + 1)) {
                return npc;
            }
        }
        return nullptr;
    }

    /**
     * Adds the factions of a record and of the templates it takes its factions from, each once.
     */
    void collectFactions(const RE::TESForm* form, std::vector<RE::TESFaction*>& factions, std::vector<const RE::TESForm*>& visited, const int depth = 0)
    {
        if (!form || depth >= MAX_TEMPLATE_DEPTH || std::ranges::contains(visited, form)) {
            return;
        }
        visited.push_back(form);
        if (form->Is(RE::ENUM_FORM_ID::kLVLN)) {
            const auto list = static_cast<const RE::TESLevCharacter*>(form);
            for (std::int32_t i = 0; list->leveledLists && i < list->baseListCount; ++i) {
                collectFactions(list->leveledLists[i].form, factions, visited, depth + 1);
            }
            return;
        }
        const auto npc = form->As<RE::TESNPC>();
        if (!npc) {
            return;
        }
        for (const auto& rank : npc->factions) {
            if (rank.faction && !std::ranges::contains(factions, rank.faction)) {
                factions.push_back(rank.faction);
            }
        }
        collectFactions(templateFor(*npc, UseFlag::kFactions), factions, visited, depth + 1);
    }
}

namespace f4cf::game
{
    /**
     * Whether an NPC is leveled, and its race: the record's own, or that of the template it takes its traits from, followed
     * while each record takes them from the next, as the record's own race is then not the one the actor has. A record may
     * take its traits from another template than the rest (a ghoul of a human's list): it is leveled where either chain
     * reaches a leveled list.
     */
    NpcTemplateFacts getNpcTemplateFacts(const RE::TESNPC& npc)
    {
        NpcTemplateFacts facts{ .race = npc.formRace };
        const RE::TESNPC* current = &npc;
        for (int depth = 0; depth < MAX_TEMPLATE_DEPTH && current; ++depth) {
            const auto next = templateFor(*current, UseFlag::kTraits);
            if (!next) {
                break;
            }
            facts.leveled = facts.leveled || next->Is(RE::ENUM_FORM_ID::kLVLN);
            current = firstNpcOf(next);
            if (current && current->formRace) {
                facts.race = current->formRace;
            }
        }
        current = &npc;
        for (int depth = 0; depth < MAX_TEMPLATE_DEPTH && current && !facts.leveled; ++depth) {
            const auto next = current->baseTemplateForm;
            if (!next || current->actorData.templateUseFlags.underlying() == 0) {
                break;
            }
            facts.leveled = next->Is(RE::ENUM_FORM_ID::kLVLN);
            current = firstNpcOf(next);
        }
        return facts;
    }

    /**
     * Every faction a record may give its actors, of an NPC or a leveled list of them: its own, and while it takes its
     * factions from its template, the template's, with those of every NPC of a leveled list, as any may be the one picked.
     * For an actor, of its GetObjectReference().
     */
    std::vector<RE::TESFaction*> getNpcFactions(const RE::TESForm& record)
    {
        std::vector<RE::TESFaction*> factions;
        std::vector<const RE::TESForm*> visited;
        collectFactions(&record, factions, visited);
        return factions;
    }
}
