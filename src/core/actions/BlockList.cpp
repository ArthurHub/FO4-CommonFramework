#include "BlockList.h"

#include <format>
#include <utility>

namespace f4cf::actions
{
    namespace
    {
        std::uint64_t bitOf(const GameAction action)
        {
            return std::uint64_t{ 1 } << static_cast<std::uint32_t>(action);
        }
    }

    ActionBlock::ActionBlock(std::string problem)
        : _problem(std::move(problem))
    {}

    /**
     * Ends the owner's block of the action, which is on the list already.
     */
    ActionBlock::ActionBlock(BlockList& list, std::string owner, const GameAction action)
        : _list(&list),
          _owner(std::move(owner)),
          _action(action)
    {}

    ActionBlock::~ActionBlock()
    {
        release();
    }

    ActionBlock::ActionBlock(ActionBlock&& other) noexcept
        : _list(std::exchange(other._list, nullptr)),
          _owner(std::move(other._owner)),
          _action(other._action),
          _problem(std::move(other._problem))
    {}

    /**
     * Ends the block this one has and takes the other's over. An action both block stays blocked throughout.
     */
    ActionBlock& ActionBlock::operator=(ActionBlock&& other) noexcept
    {
        if (this != &other) {
            release();
            _list = std::exchange(other._list, nullptr);
            _owner = std::move(other._owner);
            _action = other._action;
            _problem = std::move(other._problem);
        }
        return *this;
    }

    /**
     * Ends the block now. Nothing for one that is over or never was.
     */
    void ActionBlock::release()
    {
        if (auto* list = std::exchange(_list, nullptr)) {
            list->allow(_owner, _action);
        }
    }

    /**
     * A block of its own for each call, so two parts of a mod that block one action don't end each other's.
     */
    ActionBlock BlockList::take(const GameAction action)
    {
        auto owner = std::format("block {}", ++_taken);
        block(owner, action);
        return { *this, std::move(owner), action };
    }

    /**
     * Blocks an action for an owner. True when nobody blocked it before.
     */
    bool BlockList::block(const std::string_view owner, const GameAction action)
    {
        const bool wasBlocked = hasBlock(action);
        const auto found = _owners.find(owner);
        (found != _owners.end() ? found->second : _owners[std::string(owner)]) |= bitOf(action);
        publish();
        return !wasBlocked;
    }

    /**
     * Takes an owner's block of an action away. True when the action is blocked no more; another owner's block stays.
     */
    bool BlockList::allow(const std::string_view owner, const GameAction action)
    {
        const auto found = _owners.find(owner);
        if (found == _owners.end() || (found->second & bitOf(action)) == 0) {
            return false;
        }
        found->second &= ~bitOf(action);
        if (found->second == 0) {
            _owners.erase(found);
        }
        publish();
        return !hasBlock(action);
    }

    /**
     * Lets every action go on until it is taken back, with the blocks still on the list. Any thread.
     */
    void BlockList::suspend(const bool isSuspended)
    {
        _isSuspended.store(isSuspended, std::memory_order_release);
    }

    bool BlockList::isBlocked(const GameAction action) const
    {
        return !_isSuspended.load(std::memory_order_acquire) && hasBlock(action);
    }

    bool BlockList::hasBlock(const GameAction action) const
    {
        return (_blocked.load(std::memory_order_acquire) & bitOf(action)) != 0;
    }

    std::vector<std::string> BlockList::ownersOf(const GameAction action) const
    {
        std::vector<std::string> owners;
        for (const auto& [owner, actions] : _owners) {
            if ((actions & bitOf(action)) != 0) {
                owners.push_back(owner);
            }
        }
        return owners;
    }

    void BlockList::publish()
    {
        std::uint64_t all = 0;
        for (const auto& actions : _owners) {
            all |= actions.second;
        }
        _blocked.store(all, std::memory_order_release);
    }
}
