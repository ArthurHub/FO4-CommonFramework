#include "StoryManager.h"

#include <algorithm>
#include <cstddef>

#include "Conditions.h"
#include "GameText.h"

namespace
{
    // the node's flag for one started at random (SMBN's and SMQN's DNAM)
    constexpr std::uint32_t RANDOM = 1u << 0;
    // the nodes read from a quest's up, which a damaged tree would have no end of
    constexpr std::size_t MOST_NODES = 64;

    /**
     * An event the Story Manager knows, 0x28 bytes, which FO4-CommonLib only names (BGSRegisteredStoryEvent): the
     * layout Fusion Tools reads on flat 1.10.163 and 1.11.x (DevToolsService.cpp, RegisteredStoryEventView), checked on
     * VR in the game.
     */
    struct RegisteredStoryEvent
    {
        std::uint32_t uniqueId; // 00, four letters ("AOBJ")
        void* members; // 08
        RE::BSStringT<char> name; // 10
        bool immediate; // 20
    };

    static_assert(sizeof(RegisteredStoryEvent) == 0x28);
    static_assert(offsetof(RegisteredStoryEvent, name) == 0x10);

    std::string textOf(const char* text)
    {
        return text ? f4cf::game::gameTextToUtf8(text) : std::string{};
    }

    std::string nameOf(const RE::BGSRegisteredStoryEvent* event)
    {
        return event ? textOf(reinterpret_cast<const RegisteredStoryEvent*>(event)->name.c_str()) : std::string{};
    }

    f4cf::game::StoryNode readNode(const RE::BGSStoryManagerNodeBase& node)
    {
        const bool holdsQuests = node.GetFormType() == RE::ENUM_FORM_ID::kSMQN;
        return { .formId = node.GetFormID(),
            .editorId = textOf(node.GetFormEditorID()),
            .quests = holdsQuests ? static_cast<const RE::BGSStoryManagerQuestNode&>(node).children.size() : 0,
            .random = (node.flags & RANDOM) != 0,
            .conditions = f4cf::game::readConditions(node.conditions) };
    }
}

namespace f4cf::game
{
    /**
     * An event's name as the game registered it, by its place among the registered ones, which a quest keeps
     * (TESQuest::eventID, 0xFFFFFFFF for a quest no event starts); empty past them. Once the game's data is loaded.
     */
    std::string getStoryEventName(const std::uint32_t event)
    {
        const auto manager = RE::BGSStoryEventManager::GetSingleton();
        if (!manager) {
            return {};
        }
        // the array's element is a type CommonLib has no size of, so it is walked as what it is
        const auto& events = reinterpret_cast<const RE::BSTArray<RegisteredStoryEvent>&>(manager->registeredEventArray);
        return event < events.size() ? textOf(events[event].name.c_str()) : std::string{};
    }

    /**
     * Each node of the Story Manager that holds a quest, with the event it answers and the nodes between, their
     * conditions read. Empty for a quest no event starts. It walks every node of the load order that holds quests: read it
     * once, not each frame. Game thread only.
     */
    std::vector<StoryStart> getStoryStarts(const RE::TESQuest& quest)
    {
        std::vector<StoryStart> starts;
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return starts;
        }
        for (const auto holder : dataHandler->GetFormArray<RE::BGSStoryManagerQuestNode>()) {
            if (!holder || std::ranges::find(holder->children, &quest) == holder->children.end()) {
                continue;
            }
            StoryStart start;
            for (const RE::BGSStoryManagerNodeBase* node = holder; node && start.nodes.size() < MOST_NODES; node = node->parent) {
                start.nodes.push_back(readNode(*node));
                if (node->GetFormType() == RE::ENUM_FORM_ID::kSMEN) {
                    start.event = nameOf(static_cast<const RE::BGSStoryManagerEventNode*>(node)->event);
                }
            }
            starts.push_back(std::move(start));
        }
        return starts;
    }
}
