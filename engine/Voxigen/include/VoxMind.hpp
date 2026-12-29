/**
 * @file VoxMind.hpp
 * @brief What someone wants, notices and remembers, and what they do about it.
 *
 * One very small network looks at every thing around them in turn: a person, a trough, a corner of
 * the town, you. It is the same network for every thing and for every person. What differs is what
 * they remember. Each person keeps a few numbers about each thing, and whatever happens near it
 * changes them: a drink, company, a shove. Then the network says how much the thing appeals to
 * them now, and how wide a berth they would give it.
 *
 * So nothing here says "water is in the trough" or "keep away from whoever shoves you". Which
 * trough is dry and who is unkind is different in every life, and has to be found out in it. That
 * they can find out is what was learned beforehand (see training/train_mind.cpp).
 */
#pragma once

#include <vector>

#include "VoxRig.hpp"

namespace voxigen
{
    struct MindNetwork : SmallNetwork<22, 14, 14>
    {
        static const MindNetwork &learned();
    };

    class Mind
    {
    public:
        static constexpr double TICK = 0.5; ///< How often they think, in seconds
        static constexpr int MEMORY = 6;    ///< Numbers about each thing
        enum Kind { Water, Someone, Place };
        struct Thing
        {
            Kind kind{Place};
            double x{0}, z{0};
            bool wet{true};  ///< Water: whether there is any. They only find out by trying.
            bool down{false}; ///< Someone: whether they lie on the ground
        };
        struct Needs
        {
            double thirst{0}, lonely{0}, bored{0}, sore{0}; ///< 0 none to 1 as bad as it gets
        };

        explicit Mind(const MindNetwork &network = MindNetwork::learned()) : m_network(&network) {}
        /// Thinks once. They are at x, z; self is their own place in the list, or -1. pain is what
        /// they have felt since the last time.
        void think(double x, double z, const std::vector<Thing> &things, int self, double pain);

        int wants() const { return m_wants; }                                              ///< The thing they are after, or -1 to stay where they are
        double wary(int thing) const { return thing < static_cast<int>(m_wary.size()) ? m_wary[thing] : 0; } ///< 0 to 1
        const Needs &needs() const { return m_needs; }
        Needs &needs() { return m_needs; }
        bool remembers{true}; ///< To see what it is worth

    private:
        const MindNetwork *m_network;
        Needs m_needs{0.3, 0.3, 0.3, 0};
        std::vector<std::array<double, MEMORY>> m_memory;
        std::vector<double> m_wary, m_stale; // stale: how lately they have been at a place
        int m_wants{-1};
    };
}
