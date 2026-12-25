#pragma once

#include <optional>

// An actor as the player's enemy or ally, and at peace with the player again. Game thread only.
namespace f4cf::game
{
    /**
     * Has an actor attack the player, as makePlayerEnemy() gives it: combat needs the actor's AI process, which a newly placed
     * actor gets on a later frame. poll() it once a frame.
     */
    class DelayedAttack
    {
    public:
        explicit DelayedAttack(const RE::ObjectRefHandle& attacker)
            : _attacker(attacker)
        {}

        bool poll();

    private:
        RE::ObjectRefHandle _attacker;
    };

    bool isHostileToPlayer(RE::Actor& actor);

    [[nodiscard]] std::optional<DelayedAttack> makePlayerEnemy(RE::Actor& actor);
    bool makePlayerAlly(RE::Actor& actor);
    void makePeaceWithPlayer(RE::Actor& actor);
    bool isPacified(RE::Actor& actor);
    void pacify(RE::Actor& actor);
}
