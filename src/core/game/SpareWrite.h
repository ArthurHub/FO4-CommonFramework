#pragma once

// Internal to core/game: the writes that split a copy off an equipped stack.
namespace f4cf::game
{
    /**
     * A write to one copy of an equipped stack of more than one that is to be a spare: the engine's write, with the equipped
     * flags taken off the copy first. BGSInventoryItem::WriteStackData (224388, VR 0x1B0690) copies the stack's flags to the
     * copy it splits off, then has the functor write to that copy, so without this two stacks read as equipped. Done in the
     * write and not after it, as the engine merges stacks alike once it is done, which can give the mark to another. Not for
     * a stack of one copy, which is not split: it would lose its own.
     */
    class SpareWrite : public RE::BGSInventoryItem::StackDataWriteFunctor
    {
    public:
        explicit SpareWrite(RE::BGSInventoryItem::StackDataWriteFunctor& write)
            : _write(write)
        {}

        void WriteDataImpl(RE::TESBoundObject& object, RE::BGSInventoryItem::Stack& stack) override
        {
            using Flag = RE::BGSInventoryItem::Stack::Flag;
            stack.flags.reset(Flag::kSlotMask, Flag::kInvShouldEquip);
            _write.WriteDataImpl(object, stack);
        }

    private:
        RE::BGSInventoryItem::StackDataWriteFunctor& _write;
    };
}
