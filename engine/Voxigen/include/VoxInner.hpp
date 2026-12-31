/*
 * The inner sense: what an ear, a neck, a trunk and soles tell about up, turning, falling and being knocked, and how much of that was to be expected.
 *
 * Stones on hairs feel which way they are pulled, and can't tell leaning from being pushed along. Fluid in rings feels turning, and forgets it slowly.
 * Up is carried along by the turning that is felt, and only drawn slowly to where the stones say it is, and hardly at all while they are knocked
 * about or weigh nothing. So a jolt doesn't move it. The neck says how the head sits on the body, so looking down isn't falling.
 */
#pragma once
#include <array>
#include <cstddef>
#include <vector>
#include "VoxTurns.hpp"

namespace voxigen
{
    struct Inner
    {
        static constexpr size_t MANY = 24;
        /// Head: stones 0-2, turning 3-5, up 6-8. Neck 9-11. Trunk: pull 12-14, up 15-17. Weightless 18. Soles 19, 20. Knock 21. Falls 22, along 23
        std::array<float, MANY> feels{};
        Vec3 head, trunk, up{0, 1, 0}, before, drift; ///< Speeds a moment ago, up as the head has it, the pull a moment ago, and what the rings have got used to
        bool knows{false};
    };

    /// What it is like to do something: how each sense is on average in every moment of it, and how much that differs from one time to the next
    struct Expectation
    {
        std::vector<std::array<double, Inner::MANY>> sum, square;
        std::vector<double> many;
        void learns(size_t moment, const Inner &i);
        /// How far what is felt is from that, for each sense, next to how much it usually differs
        std::array<double, Inner::MANY> surprises(size_t moment, const Inner &i) const;
        static double all(const std::array<double, Inner::MANY> &s);
    };
}
