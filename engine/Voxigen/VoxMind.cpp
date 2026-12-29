#include "include/VoxMind.hpp"

#include <algorithm>
#include <cmath>

#include "include/VoxMindNetwork.hpp"

namespace voxigen
{
    const MindNetwork &MindNetwork::learned()
    {
        static const MindNetwork network = []
        {
            MindNetwork n;
            std::copy_n(LEARNED_MIND.begin(), SIZE, n.weights.begin());
            return n;
        }();
        return network;
    }

    void Mind::think(double x, double z, const std::vector<Thing> &things, int self, double pain)
    {
        const size_t many = things.size();
        m_memory.resize(many), m_wary.resize(many), m_stale.resize(many);
        // What being here does for them
        const Needs before = m_needs;
        const auto far = [&](const Thing &t) { return std::hypot(t.x - x, t.z - z); };
        m_needs.thirst = std::min(1.0, m_needs.thirst + TICK / 90);
        m_needs.lonely = std::min(1.0, m_needs.lonely + TICK / 80);
        m_needs.bored = std::min(1.0, m_needs.bored + TICK / 70);
        m_needs.sore = std::min(1.0, m_needs.sore * std::exp(-TICK / 15) + pain);
        for (size_t i = 0; i < many; ++i)
        {
            const Thing &t = things[i];
            const double d = far(t);
            if (static_cast<int>(i) == self)
                continue;
            if (t.kind == Water && t.wet && d < 13)
                m_needs.thirst = std::max(0.0, m_needs.thirst - TICK / 3);
            if (t.kind == Someone && !t.down && d < 26)
                m_needs.lonely = std::max(0.0, m_needs.lonely - TICK / 16);
            m_stale[i] = std::max(0.0, m_stale[i] - TICK / 110);
            if (t.kind == Place && d < 15)
                m_needs.bored = std::max(0.0, m_needs.bored - (1 - m_stale[i]) * 0.7), m_stale[i] = 1;
        }
        const double drank = std::max(0.0, before.thirst - m_needs.thirst) * 5, met = std::max(0.0, before.lonely - m_needs.lonely) * 20, saw = std::max(0.0, before.bored - m_needs.bored) * 2;

        double best = 0; // To stay appeals this much
        int wants = -1;
        for (size_t i = 0; i < many; ++i)
        {
            if (static_cast<int>(i) == self)
                continue;
            const Thing &t = things[i];
            std::array<double, MEMORY> &m = m_memory[i];
            if (!remembers)
                m = {};
            const double d = far(t), near = std::exp(-d / 12);
            const auto out = m_network->think({t.kind == Water ? 1.0 : 0.0, t.kind == Someone ? 1.0 : 0.0, t.kind == Place ? 1.0 : 0.0, near * 2, std::exp(-d / 60), std::min(2.0, d / 200),
                                              m_needs.thirst * 2 - 1, m_needs.lonely * 2 - 1, m_needs.bored * 2 - 1, m_needs.sore, std::min(2.0, drank) * near * 2, met * near * 2, saw * near * 2, std::min(1.0, pain * 3) * near * 3,
                                              static_cast<int>(i) == m_wants ? 1.0 : 0.0, t.down ? 1.0 : 0.0, m[0], m[1], m[2], m[3], m[4], m[5]});
            for (int k = 0; k < MEMORY; ++k)
            { // How much of the old they keep is also theirs to say
                const double keeps = 0.5 - 0.5 * out[MEMORY + k];
                m[k] = keeps * m[k] + (1 - keeps) * out[k];
            }
            m_wary[i] = 0.5 + 0.5 * out[13]; // Never quite nothing, or it could not be taught
            if (out[12] > best)
                best = out[12], wants = static_cast<int>(i);
        }
        m_wants = wants;
    }
}
