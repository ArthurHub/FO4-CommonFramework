#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ConditionLines.h"

// The Story Manager: which of its events starts a quest, and the nodes the event goes through to reach it.
namespace f4cf::game
{
    /**
     * A node of the Story Manager's tree: an event's, a branch, or the one that holds quests. An event goes down through
     * the nodes whose conditions hold.
     */
    struct StoryNode
    {
        std::uint32_t formId = 0;
        // empty where the game does not keep it
        std::string editorId;
        // how many quests the node holds, 0 for one that holds nodes
        std::size_t quests = 0;
        // it starts one of its nodes or quests at random, not the first whose conditions hold
        bool random = false;
        std::vector<ConditionLine> conditions;
    };

    /**
     * A way an event starts a quest: the event's name as the game has it ("Script Event"), and the nodes from the one
     * that holds the quest up to the event's.
     */
    struct StoryStart
    {
        std::string event;
        std::vector<StoryNode> nodes;
    };

    std::string getStoryEventName(std::uint32_t event);
    std::vector<StoryStart> getStoryStarts(const RE::TESQuest& quest);
}
