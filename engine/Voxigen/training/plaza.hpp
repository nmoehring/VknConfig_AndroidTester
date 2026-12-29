// A town as a mind sees it: points on a map, and nothing of legs. Some troughs are dry. One of
// them all is a stranger, who in half of the lives shoves whoever comes near. Nobody is told.
#pragma once
#include <random>

#include "VoxMind.hpp"

struct Day
{
    double well{0}, thirsty{0}, lonely{0}, bored{0}, shoves{0}, tries{0}; ///< Per person: means, and how many
};
inline Day day(const voxigen::MindNetwork &network, uint32_t seed, bool remembers = true, int wanders = 0, int unkind = -1, int ticks = 480)
{
    using namespace voxigen;
    std::mt19937 random{seed};
    const auto between = [&](double a, double b) { return a + (b - a) * (random() % 100001) / 100000.0; };
    const double L = 395, W = 88;
    const int PEOPLE = 3 + random() % 4, WATERS = 2 + random() % 5, PLACES = 3 + random() % 5;
    std::vector<Mind::Thing> things;
    for (int i = 0; i <= PEOPLE; ++i) // The last is the stranger
        things.push_back({Mind::Someone, between(0, L), between(0, W)});
    const int wet = random() % WATERS, wet2 = random() % 2 ? wet : random() % WATERS;
    for (int i = 0; i < WATERS; ++i)
        things.push_back({Mind::Water, between(0, L), random() % 2 ? 4.0 : W - 4, i == wet || i == wet2});
    for (int i = 0; i < PLACES; ++i)
        things.push_back({Mind::Place, between(0, L), between(5, W - 5)});
    const bool mean = unkind < 0 ? random() % 2 : unkind;
    std::vector<Mind> minds(PEOPLE, Mind{network});
    std::vector<double> pain(PEOPLE), rests(PEOPLE);
    std::vector<int> goal(PEOPLE, -1);
    for (Mind &m : minds)
        m.remembers = remembers, m.needs() = {between(0, 0.7), between(0, 0.7), between(0, 0.7), 0};
    double toX = between(0, L), toZ = between(0, W), rest = 0;
    int after = -1; // Whoever they go up to
    Day out;
    for (int t = 0; t < ticks; ++t)
    {
        const auto before = things;
        for (int i = 0; i < PEOPLE; ++i)
        {
            Mind &m = minds[i];
            Mind::Thing &me = things[i];
            m.think(me.x, me.z, before, i, pain[i]);
            pain[i] = 0;
            int wants = m.wants();
            if (wanders) // What they did until now: somewhere, wait, somewhere else
            {
                if (goal[i] < 0 && (rests[i] -= Mind::TICK) < 0) goal[i] = PEOPLE + 1 + random() % (WATERS + PLACES);
                wants = goal[i];
            }
            double vx = 0, vz = 0;
            if (wants >= 0)
            {
                const double dx = before[wants].x - me.x, dz = before[wants].z - me.z, d = std::hypot(dx, dz) + 1e-9, stop = before[wants].kind == Mind::Someone ? 15 : 7;
                if (d > stop) vx = dx / d, vz = dz / d;
                else if (wanders) goal[i] = -1, rests[i] = between(4, 11);
            }
            for (int k = 0; k <= PEOPLE; ++k)
                if (k != i)
                {
                    const double dx = me.x - before[k].x, dz = me.z - before[k].z, d = std::hypot(dx, dz) + 1e-9;
                    const double off = std::max(0.0, 1 - d / 11) * 1.5 + (wanders ? 0 : m.wary(k) * std::max(0.0, 1 - d / 60) * 2);
                    vx += dx / d * off, vz += dz / d * off;
                }
            const double fast = std::hypot(vx, vz), k = fast > 1 ? 1 / fast : 1;
            me.x = std::clamp(me.x + vx * k * 11 * Mind::TICK, 0.0, L), me.z = std::clamp(me.z + vz * k * 11 * Mind::TICK, 0.0, W);
            const Mind::Needs &n = m.needs();
            out.well += 1 - 1.5 * n.thirst * n.thirst - n.lonely * n.lonely - 0.7 * n.bored * n.bored - 4 * n.sore - 0.05 * std::min(1.0, fast);
            out.thirsty += n.thirst, out.lonely += n.lonely, out.bored += n.bored;
        }
        Mind::Thing &stranger = things[PEOPLE];
        rest -= Mind::TICK;
        if (after >= 0) toX = things[after].x, toZ = things[after].z;
        const double dx = toX - stranger.x, dz = toZ - stranger.z, d = std::hypot(dx, dz) + 1e-9;
        if (d < 6) { if (rest < -6) rest = between(0, 8); if (rest <= 0) toX = between(0, L), toZ = between(0, W), after = random() % 2 ? random() % PEOPLE : -1; }
        else stranger.x += dx / d * 9 * Mind::TICK, stranger.z += dz / d * 9 * Mind::TICK;
        for (int i = 0; i < PEOPLE && mean; ++i)
            if (std::hypot(things[i].x - stranger.x, things[i].z - stranger.z) < 17 && random() % 3 == 0)
            {
                const double a = std::atan2(things[i].z - stranger.z, things[i].x - stranger.x);
                things[i].x = std::clamp(things[i].x + 6 * std::cos(a), 0.0, L), things[i].z = std::clamp(things[i].z + 6 * std::sin(a), 0.0, W);
                pain[i] += 0.5, ++out.shoves;
            }
    }
    const double all = static_cast<double>(ticks) * PEOPLE;
    out.well /= all, out.thirsty /= all, out.lonely /= all, out.bored /= all, out.shoves /= PEOPLE;
    return out;
}
