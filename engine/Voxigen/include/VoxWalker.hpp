/**
 * @file VoxWalker.hpp
 * @brief A creature with weight, joints and a sense of balance. Nothing about how it moves is drawn.
 *
 * It is nine rigid parts made of voxels, weighed by what they are made of, and joined by muscles
 * that are only so strong. Each frame, two things decide what every muscle aims for:
 *
 * 1. Rhythm. A clock that swings the legs, or folds and stretches them for a jump. It feels
 *    nothing, like muscle memory.
 * 2. Reflex. A tiny neural network that feels how the body tilts, turns and moves, and corrects the
 *    rhythm. There is one network for one leg. All four legs of every creature use the same one.
 *
 * What to do and where to go is decided somewhere else, much less often, with order() and jump().
 */
#pragma once

#include <array>
#include <cmath>
#include <functional>
#include <vector>

#include "VoxRig.hpp"

namespace voxigen
{
    /// The reflex: 18 senses, 12 neurons, 3 muscles
    struct LegNetwork : SmallNetwork<18, 12, 3>
    {
        /// The one that was trained
        static const LegNetwork &learned();
    };

    class Walker
    {
    public:
        static constexpr int PARTS = 9; ///< The trunk, then a thigh and a shin for each leg
        static constexpr double GRAVITY = 70, FRAME = 1.0 / 60;

        /// What the trunk is like
        enum Load : uint32_t
        {
            Whole,
            Bitten, ///< Someone ate a corner
            Stone,  ///< Carries a stone on one side
            Loads
        };

        /// The voxels of a part, in a tree 16 a side, facing +x
        static VoxDag growPart(int part, Load load = Whole);

        /// ground gives the height at any place, in voxels.
        explicit Walker(std::function<double(double x, double z)> ground, const LegNetwork &network = LegNetwork::learned());

        void place(double x, double z, double way);
        void setLoad(Load load);
        /// forward and turn are from -1 to 1.
        void order(double forward, double turn) { m_forward = forward, m_turn = turn; }
        void jump();
        /// Changes the trunk's speed at once, as a knock would, here or above its middle
        void push(Vec3 speed, double above = 0);
        /// Moves time on by one FRAME
        void step();

        Rig::Pose pose(int part) const { return {m_rig.parts[part].at, m_rig.parts[part].turn}; }
        /// Where the part balances, in voxels from the corner of its tree
        Vec3 center(int part) const { return m_rig.parts[part].center; }
        double mass() const;
        Vec3 speed() const { return m_rig.parts[0].speed; }
        Vec3 spin() const { return m_rig.parts[0].spin; }
        double speedOf(int part) const { return std::sqrt(m_rig.parts[part].speed.x * m_rig.parts[part].speed.x + m_rig.parts[part].speed.y * m_rig.parts[part].speed.y + m_rig.parts[part].speed.z * m_rig.parts[part].speed.z); }
        double upright() const; ///< 1 when level, 0 on its side, -1 on its back
        double height() const;  ///< Of its middle, above the ground
        double way() const;
        bool jumping() const { return m_jump >= 0; }
        bool fallen() const;
        bool touching(int leg) const { return m_touch[leg]; }
        double effort() const { return m_effort; } ///< How much the reflex is correcting

        /// For training: makes the trunk heavier and moves where it balances
        void unbalance(double heavier, Vec3 shift);
        bool reflexes{true};

    private:
        void decide();

        LegNetwork m_network;
        Rig m_rig;
        std::array<bool, 4> m_touch{};
        double m_forward{0}, m_turn{0}, m_going{0}, m_turning{0}, m_beat{0}, m_jump{-1}, m_gather{0}, m_effort{0};
    };
}
