#pragma once

#include <atomic>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "ActionTable.h"

// Plain std: which actions are blocked, and by whom.
namespace f4cf::actions
{
    class BlockList;

    /**
     * A block of one action, which ends with it: destroyed, assigned over or released. It can be moved and not copied. An empty one blocks
     * nothing, and one that couldn't be had says why. Game thread, as the list it is on.
     */
    class ActionBlock
    {
    public:
        ActionBlock() = default;
        explicit ActionBlock(std::string problem);
        ActionBlock(BlockList& list, std::string owner, GameAction action);
        ~ActionBlock();
        ActionBlock(ActionBlock&& other) noexcept;
        ActionBlock& operator=(ActionBlock&& other) noexcept;
        ActionBlock(const ActionBlock&) = delete;
        ActionBlock& operator=(const ActionBlock&) = delete;

        void release();

        // whether it blocks its action
        [[nodiscard]] explicit operator bool() const
        {
            return _list != nullptr;
        }

        // why it blocks nothing; empty for one that blocks, was released, or was never asked for
        [[nodiscard]] const std::string& problem() const
        {
            return _problem;
        }

    private:
        BlockList* _list = nullptr;
        std::string _owner;
        GameAction _action = GameAction::Count;
        std::string _problem;
    };

    /**
     * The blocked actions. Every block has an owner, and an action is blocked while one owner blocks it, so two of them never undo
     * each other's. Blocks are changed on the game thread; isBlocked is for any thread, as the game's menus take their input on another.
     * While it is suspended nothing is blocked, and the blocks are kept.
     */
    class BlockList
    {
    public:
        [[nodiscard]] ActionBlock take(GameAction action);
        bool block(std::string_view owner, GameAction action);
        bool allow(std::string_view owner, GameAction action);

        void suspend(bool isSuspended);

        [[nodiscard]] bool isBlocked(GameAction action) const;
        [[nodiscard]] std::vector<std::string> ownersOf(GameAction action) const;

    private:
        void publish();
        [[nodiscard]] bool hasBlock(GameAction action) const;

        std::map<std::string, std::uint64_t, std::less<>> _owners;
        // how many blocks take() gave, the number in the name of the next one's owner
        std::uint64_t _taken = 0;
        std::atomic<std::uint64_t> _blocked{ 0 };
        std::atomic<bool> _isSuspended{ false };
    };
}
