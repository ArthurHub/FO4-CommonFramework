#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    /**
     * The hits one worker thread has seen whose loss of health is still to come: the game raises a hit's event, then takes
     * its health on the same thread. A loss is told to be a hit's by its target and its amount, else by its target alone:
     * the game stops a dead actor's health at -30, and a perk or a mod may change the amount after the event. Each hit has
     * one loss. A hit whose loss never comes is forgotten after a frame. Trivial, so it can be thread_local.
     */
    class PendingHits
    {
    public:
        // the pellets of a shotgun's blast all fit; a full list forgets its oldest
        static constexpr std::size_t CAPACITY = 32;

        /**
         * Keeps a hit until its loss comes, with the health it is expected to take and the number of the frame now.
         */
        void add(const std::uint32_t target, const std::uint64_t hitId, const float amount, const std::uint64_t frame)
        {
            forgetOld(frame);
            if (_count == CAPACITY) {
                remove(0);
            }
            _hits[_count++] = { .target = target, .amount = amount, .id = hitId, .frame = frame };
        }

        /**
         * The ID of the hit a target's loss of health comes from, which is then no longer pending; 0 for none.
         */
        std::uint64_t take(const std::uint32_t target, const float amount, const std::uint64_t frame)
        {
            forgetOld(frame);
            std::size_t found = _count;
            for (std::size_t i = 0; i < _count; ++i) {
                if (_hits[i].target != target) {
                    continue;
                }
                if (isSameAmount(_hits[i].amount, amount)) {
                    found = i;
                    break;
                }
                // the oldest of the target's, should none have the amount
                found = (std::min)(found, i);
            }
            if (found == _count) {
                return 0;
            }
            const auto id = _hits[found].id;
            remove(found);
            return id;
        }

    private:
        struct PendingHit
        {
            std::uint32_t target = 0;
            float amount = 0.0f;
            std::uint64_t id = 0;
            std::uint64_t frame = 0;
        };

        /**
         * Equal but for the rounding of the difficulty's multiplication, which the game does on its own.
         */
        static bool isSameAmount(const float a, const float b)
        {
            return std::abs(a - b) <= 1e-4f * (std::max)(1.0f, (std::max)(std::abs(a), std::abs(b)));
        }

        void remove(const std::size_t index)
        {
            std::copy(_hits.begin() + index + 1, _hits.begin() + _count, _hits.begin() + index);
            --_count;
        }

        /**
         * Forgets the hits from before the previous frame: the frame's number, the game thread's, may advance between a
         * hit's event and its loss on a worker.
         */
        void forgetOld(const std::uint64_t frame)
        {
            const auto end = std::remove_if(_hits.begin(), _hits.begin() + _count, [frame](const PendingHit& hit) {
                return hit.frame + 1 < frame;
            });
            _count = static_cast<std::size_t>(end - _hits.begin());
        }

        std::array<PendingHit, CAPACITY> _hits{};
        std::size_t _count = 0;
    };
}
