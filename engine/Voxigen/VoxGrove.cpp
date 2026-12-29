#include "include/VoxGrove.hpp"

#include <algorithm>
#include <cstdlib>

namespace voxigen
{
    namespace
    {
        int root(int64_t v) // Whole square root
        {
            int64_t r = 0;
            for (int64_t bit = int64_t{1} << 30; bit; bit >>= 1)
                if ((r + bit) * (r + bit) <= v)
                    r += bit;
            return static_cast<int>(r);
        }
        int sine(int degrees) // In 1024ths. Bhaskara's formula, 1400 years old and never off by more than 2.
        {
            degrees = ((degrees % 360) + 360) % 360;
            const int sign = degrees > 180 ? -1 : 1, d = degrees > 180 ? degrees - 180 : degrees, p = d * (180 - d);
            return sign * 4096 * p / (40500 - p);
        }
        int cosine(int degrees) { return sine(degrees + 90); }
    }

    uint32_t Grove::chance()
    {
        m_seed = m_seed * 1664525 + 1013904223;
        return m_seed >> 12;
    }
    Grove::Way Grove::unit(Way v)
    {
        const int far = std::max(1, root(static_cast<int64_t>(v[0]) * v[0] + static_cast<int64_t>(v[1]) * v[1] + static_cast<int64_t>(v[2]) * v[2]));
        for (int &a : v)
            a = static_cast<int>(static_cast<int64_t>(a) * ONE / far);
        return v;
    }

    void Grove::plant(int x, int y, int z, const Genes &genes)
    {
        if (x < 0 || y < 0 || z < 0 || x >= m_size || y >= m_size || z >= m_size || m_genes.size() >= 400)
            return;
        m_genes.push_back(genes);
        const int g = static_cast<int>(m_genes.size()) - 1, a = static_cast<int>(chance() % 360);
        m_knots.push_back({-1, x, y, z, 0, 0, g});
        m_tips.push_back({{x * ONE + ONE / 2, y * ONE + ONE / 2, z * ONE + ONE / 2}, {0, ONE, 0}, {cosine(a), 0, sine(a)}, static_cast<int>(m_knots.size()) - 1, genes.life, genes.bare, 0, g});
        m_longest = std::max(m_longest, genes.life + 1);
    }

    // Shade falls down, and spreads as it does
    void Grove::cast(int x, int y, int z, int by)
    {
        x /= CELL, y /= CELL, z /= CELL;
        for (int down = 1; down <= 5 && y - down >= 0; ++down)
        {
            const int r = down / 2;
            for (int j = -r; j <= r; ++j)
                for (int i = -r; i <= r; ++i)
                    if (x + i >= 0 && x + i < m_wide && z + j >= 0 && z + j < m_wide)
                        shade(x + i, y - down, z + j) += by * (6 - down);
        }
    }

    // One more tip lives on this voxel and all those before it, which get thicker: as much wood goes
    // into a fork as comes out of it
    void Grove::feed(int knot, const Get &get, const Set &set)
    {
        for (; knot >= 0; knot = m_knots[knot].before)
        {
            Knot &k = m_knots[knot];
            const Genes &g = m_genes[k.genes];
            ++k.fed, ++m_work;
            const int wide = std::min(200, g.thick * root(static_cast<int64_t>(k.fed) * 10000) / 100); // Tenths of a voxel
            if (wide / 5 == k.wide / 5 && k.fed > 1)
                continue;
            k.wide = wide;
            const int r = wide / 20 + 1;
            m_work += (2 * r + 1) * (2 * r + 1) * (2 * r + 1);
            for (int dz = -r; dz <= r; ++dz)
                for (int dy = -r; dy <= r; ++dy)
                    for (int dx = -r; dx <= r; ++dx)
                        if ((dx * dx + dy * dy + dz * dz) * 400 <= wide * wide)
                        {
                            const int there = get(k.x + dx, k.y + dy, k.z + dz);
                            if (there == 0 || there == g.leaf)
                                set(k.x + dx, k.y + dy, k.z + dz, g.wood);
                        }
        }
    }
    void Grove::leaf(const Tip &tip, const Get &get, const Set &set)
    {
        const Genes &g = m_genes[tip.genes];
        if (g.leaves <= 0 || g.leaf <= 0)
            return;
        // All along the twig that feeds only this tip
        int knot = tip.knot;
        for (int i = 0; i < 12 && knot >= 0 && m_knots[knot].fed <= 1; ++i, knot = m_knots[knot].before)
        {
            if (i % 3)
                continue;
            const Knot k = m_knots[knot];
            const int wide = i ? g.leaves * 3 / 4 : g.leaves, r = wide / 2 + 1;
            m_work += 4 * (2 * r + 1) * (2 * r + 1) * (2 * r + 1);
            for (int dz = -r; dz <= r; ++dz)
                for (int dy = -r; dy <= r; ++dy)
                    for (int dx = -r; dx <= r; ++dx)
                        if (4 * (dx * dx + dy * dy + dz * dz) < wide * wide + static_cast<int>(chance() % 7) - 3 && chance() % 100 < 88 && get(k.x + dx, k.y + dy, k.z + dz) == 0)
                            set(k.x + dx, k.y + dy, k.z + dz, g.leaf);
            cast(k.x, k.y, k.z, 2);
        }
    }

    bool Grove::grow(const Get &get, const Set &set)
    {
        if (!m_started)
        {
            m_started = true;
            m_shade.assign(static_cast<size_t>(m_wide) * m_wide * m_wide, 0);
            // Whatever is already there takes light as well
            for (int z = CELL / 2; z < m_size; z += CELL)
                for (int y = CELL / 2; y < m_size; y += CELL)
                    for (int x = CELL / 2; x < m_size; x += CELL)
                        if (get(x, y, z) > 0)
                            cast(x, y, z, 2);
        }
        const size_t now = m_tips.size(); // Buds made in this step wait for the next
        for (size_t t = 0; t < now; ++t)
        {
            Tip tip = m_tips[t];
            const Genes g = m_genes[tip.genes];
            if (m_work > MOST_WORK)
                m_tips[t].left = 0;
            if (m_tips[t].left <= 0)
                continue;
            const int cx = std::clamp(tip.at[0] / ONE / CELL, 0, m_wide - 1), cy = std::clamp(tip.at[1] / ONE / CELL, 0, m_wide - 1), cz = std::clamp(tip.at[2] / ONE / CELL, 0, m_wide - 1);

            // Which way is it lighter?
            const auto dark = [&](int x, int y, int z) { return shade(std::clamp(x, 0, m_wide - 1), std::clamp(y, 0, m_wide - 1), std::clamp(z, 0, m_wide - 1)); };
            Way lighter{dark(cx - 1, cy, cz) - dark(cx + 1, cy, cz), dark(cx, cy - 1, cz) - dark(cx, cy + 1, cz), dark(cx, cy, cz - 1) - dark(cx, cy, cz + 1)};
            if (lighter[0] || lighter[1] || lighter[2])
                lighter = unit(lighter);
            Way way = tip.way;
            for (int a = 0; a < 3; ++a)
                way[a] += lighter[a] * g.light / 40 + (static_cast<int>(chance() % 2049) - 1024) * g.wander / 40;
            way[1] += (tip.order ? g.up : std::max(6, g.up)) * ONE / 40; // The first stem always knows where up is
            tip.way = way = unit(way);
            tip.side = unit({tip.side[0], tip.side[1], tip.side[2]});

            // A tip in the dark for long gives up, as the lower branches in a wood do
            tip.dark = dark(cx, cy, cz) > 60 && tip.order ? tip.dark + 1 : 0;
            --tip.left;
            const Way at{tip.at[0] + way[0], tip.at[1] + way[1], tip.at[2] + way[2]};
            const int x = at[0] / ONE, y = at[1] / ONE, z = at[2] / ONE;
            const int there = at[0] < 0 || at[1] < 0 || at[2] < 0 || x >= m_size || y >= m_size || z >= m_size ? -1 : get(x, y, z);
            if (tip.dark > 6 || (there != 0 && there != g.wood && there != g.leaf)) // Or against something
            {
                tip.left = 0;
                if (tip.dark <= 6)
                    leaf(tip, get, set);
                m_tips[t] = tip;
                continue;
            }
            tip.at = at;
            const Knot &last = m_knots[tip.knot];
            if (x != last.x || y != last.y || z != last.z)
            {
                m_knots.push_back({tip.knot, x, y, z, 0, 0, tip.genes});
                tip.knot = static_cast<int>(m_knots.size()) - 1;
                // Its own first voxel; those before it have counted this tip already
                Knot &k = m_knots.back();
                const int before = k.before;
                k.before = -1;
                feed(tip.knot, get, set);
                m_knots[tip.knot].before = before;
                if (y % CELL == 0 || x % CELL == 0)
                    cast(x, y, z, 1);
            }
            if (--tip.next <= 0 && tip.left > 3 && tip.order < 5 && m_tips.size() < MOST_TIPS)
            {
                tip.next = std::max(1, g.split);
                // The bud points away from the stem by the angle, and each goes further round
                const auto flat = [&](Way v) // The part of it that is across the stem
                {
                    const int64_t along = (static_cast<int64_t>(v[0]) * way[0] + static_cast<int64_t>(v[1]) * way[1] + static_cast<int64_t>(v[2]) * way[2]) / ONE;
                    for (int a = 0; a < 3; ++a)
                        v[a] -= static_cast<int>(along * way[a] / ONE);
                    return v;
                };
                Way side = flat(tip.side);
                if (std::abs(side[0]) + std::abs(side[1]) + std::abs(side[2]) < 200)
                    side = flat({way[1], way[2], way[0]});
                side = unit(side);
                const Way other{(way[1] * side[2] - way[2] * side[1]) / ONE, (way[2] * side[0] - way[0] * side[2]) / ONE, (way[0] * side[1] - way[1] * side[0]) / ONE};
                const int c = cosine(g.around), s = sine(g.around);
                for (int a = 0; a < 3; ++a)
                    tip.side[a] = (side[a] * c + other[a] * s) / ONE;
                Tip bud = tip;
                const int ca = cosine(g.angle), sa = sine(g.angle);
                for (int a = 0; a < 3; ++a)
                    bud.way[a] = (way[a] * ca + tip.side[a] * sa) / ONE;
                bud.way = unit(bud.way);
                bud.left = tip.left * g.share / 100 + static_cast<int>(chance() % 3) - 1;
                bud.next = std::max(2, g.split);
                bud.order = tip.order + 1;
                bud.dark = 0;
                if (bud.left > 1)
                {
                    m_tips.push_back(bud);
                    feed(tip.knot, get, set);
                }
            }
            if (tip.left <= 0)
                leaf(tip, get, set);
            m_tips[t] = tip;
        }
        m_tips.erase(std::remove_if(m_tips.begin(), m_tips.end(), [](const Tip &t) { return t.left <= 0; }), m_tips.end());
        return !m_tips.empty();
    }
}
