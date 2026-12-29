#include "include/VoxRuin.hpp"
#include "include/VoxMaterial.hpp"
#include "include/VoxShell.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <random>

namespace voxigen
{
    static constexpr double PULL = 140; // As for people

    // From -1 to 1, the same for the same place, and smooth in between: nothing breaks along a straight line
    static double uneven(double x, double y, double z)
    {
        const auto at = [](int a, int b, int c)
        {
            uint32_t h = static_cast<uint32_t>(a) * 73856093u ^ static_cast<uint32_t>(b) * 19349663u ^ static_cast<uint32_t>(c) * 83492791u;
            h = (h ^ h >> 13) * 1274126177u;
            return static_cast<double>((h ^ h >> 16) & 1023) / 511.5 - 1;
        };
        const double fx = std::floor(x), fy = std::floor(y), fz = std::floor(z), u = x - fx, v = y - fy, w = z - fz;
        const int a = static_cast<int>(fx), b = static_cast<int>(fy), c = static_cast<int>(fz);
        const auto mix = [](double p, double q, double t) { return p + (q - p) * t; };
        return mix(mix(mix(at(a, b, c), at(a + 1, b, c), u), mix(at(a, b + 1, c), at(a + 1, b + 1, c), u), v), mix(mix(at(a, b, c + 1), at(a + 1, b, c + 1), u), mix(at(a, b + 1, c + 1), at(a + 1, b + 1, c + 1), u), v), w);
    }

    double Ruin::strongOf(Material material)
    {
        switch (material)
        {
        case Glass: return 6;
        case Paper: case Icing: case Cream: case TopLight: case Canvas: return 12;
        case Brick: case Stone: case Plate: case Chocolate: return 22;
        case Steel: case Iron: case Brass: case Bronze: return 90;
        default: return 34; // Wood, mostly
        }
    }

    Ruin::Ruin(Recipe &place, double lift) : m_place(place), m_lift(lift), m_side(4 * place.fine())
    {
        m_wide = (static_cast<int>(place.size()) + m_side - 1) / m_side, m_tall = (static_cast<int>(place.tall()) + m_side - 1) / m_side;
        const auto &v = place.view();
        m_floor = std::max(1, place.floor(v[0], v[2]));
    }

    const Ruin::Cell &Ruin::cell(uint32_t which)
    {
        const auto [found, fresh] = m_cells.try_emplace(which);
        Cell &c = found->second;
        if (!fresh) return c;
        const int s = m_side, x0 = static_cast<int>(which) % m_wide * s, y0 = static_cast<int>(which) / m_wide % m_tall * s, z0 = static_cast<int>(which) / m_wide / m_tall * s;
        const auto n = static_cast<uint32_t>(m_place.size());
        std::vector<Material> all(static_cast<size_t>(s * s * s));
        bool any = false;
        for (int z = 0, i = 0; z < s; ++z)
            for (int y = 0; y < s; ++y)
                for (int x = 0; x < s; ++x, ++i)
                    if (static_cast<uint32_t>(x0 + x) < n && static_cast<uint32_t>(z0 + z) < n)
                        any |= (all[static_cast<size_t>(i)] = m_place.get(static_cast<uint32_t>(x0 + x), static_cast<uint32_t>(y0 + y), static_cast<uint32_t>(z0 + z))) != 0;
        if (!any) return c;
        c.block.assign(all.size(), 0);
        const double size = 1.0 / (m_place.fine() * m_place.fine() * m_place.fine());
        std::vector<int> open;
        for (int i = 0; i < s * s * s; ++i)
        {
            if (!all[static_cast<size_t>(i)] || c.block[static_cast<size_t>(i)] || c.weight.size() > 250) continue;
            const auto id = static_cast<uint8_t>(c.weight.size() + 1);
            double weight = 0;
            Vec3 middle;
            int count = 0;
            bool ground = false;
            open = {i}, c.block[static_cast<size_t>(i)] = id;
            while (!open.empty())
            {
                const int at = open.back(), x = at % s, y = at / s % s, z = at / s / s;
                open.pop_back();
                weight += densityOf(all[static_cast<size_t>(at)]) * size, middle = middle + Vec3{x + 0.5, y + 0.5, z + 0.5}, ++count;
                ground |= y0 + y < m_floor;
                const auto go = [&](int to) { if (all[static_cast<size_t>(to)] && !c.block[static_cast<size_t>(to)]) c.block[static_cast<size_t>(to)] = id, open.push_back(to); };
                if (x) go(at - 1);
                if (x + 1 < s) go(at + 1);
                if (y) go(at - s);
                if (y + 1 < s) go(at + s);
                if (z) go(at - s * s);
                if (z + 1 < s) go(at + s * s);
            }
            c.weight.push_back(weight), c.ground.push_back(ground), c.middle.push_back(Vec3{static_cast<double>(x0), static_cast<double>(y0), static_cast<double>(z0)} + middle * (1.0 / count));
        }
        return c;
    }
    void Ruin::put(int x, int y, int z, Material material)
    {
        m_place.put(x, y, z, material);
        const uint32_t which = static_cast<uint32_t>((z / m_side * m_tall + y / m_side) * m_wide + x / m_side);
        m_cells.erase(which);
        if (m_todo.empty() || m_todo.back() != which) m_todo.push_back(which);
        m_where = {std::min(m_where[0], x), std::min(m_where[1], z), std::max(m_where[2], x), std::max(m_where[3], z)};
    }
    bool Ruin::changed(std::array<int, 4> &where)
    {
        if (m_where[2] < 0) return false;
        where = m_where, m_where = {1 << 30, 1 << 30, -1, -1};
        return true;
    }

    // All that hangs together with what is in or beside these cells, up to the ground
    Ruin::Graph Ruin::around(const std::vector<uint32_t> &from)
    {
        Graph g;
        std::unordered_map<uint64_t, int> known;
        std::deque<int> open;
        const auto node = [&](uint32_t which, uint8_t block)
        {
            const auto [at, fresh] = known.try_emplace(static_cast<uint64_t>(which) << 8 | block, static_cast<int>(g.blocks.size()));
            if (fresh)
            {
                const Cell &c = this->cell(which);
                const size_t i = block - 1u;
                g.blocks.emplace_back(which, block), g.weight.push_back(c.weight[i]), g.middle.push_back(c.middle[i]), g.ground.push_back(c.ground[i]);
                open.push_back(at->second);
            }
            return at->second;
        };
        const int s = m_side, across = m_wide, up = m_wide * m_tall;
        for (uint32_t w : from)
        {
            const int x = static_cast<int>(w) % across, y = static_cast<int>(w) / across % m_tall, z = static_cast<int>(w) / up;
            for (int k = std::max(0, z - 1); k <= std::min(m_wide - 1, z + 1); ++k)
                for (int j = std::max(0, y - 1); j <= std::min(m_tall - 1, y + 1); ++j)
                    for (int i = std::max(0, x - 1); i <= std::min(m_wide - 1, x + 1); ++i)
                    {
                        const auto which = static_cast<uint32_t>((k * m_tall + j) * across + i);
                        const size_t many = this->cell(which).weight.size();
                        for (size_t b = 0; b < many; ++b) node(which, static_cast<uint8_t>(b + 1));
                    }
        }
        std::vector<std::array<double, 2>> touch(256);
        std::vector<uint8_t> seen;
        while (!open.empty() && g.blocks.size() < 60000)
        {
            const int a = open.front();
            open.pop_front();
            if (g.ground[static_cast<size_t>(a)]) continue; // The ground holds itself
            const auto [which, block] = g.blocks[static_cast<size_t>(a)];
            const int at[3]{static_cast<int>(which) % across, static_cast<int>(which) / across % m_tall, static_cast<int>(which) / up}, most[3]{m_wide, m_tall, m_wide}, jump[3]{1, across, up};
            for (int d = 0; d < 6; ++d)
            {
                const int way = d / 2, side = d % 2 ? 1 : -1;
                if (at[way] + side < 0 || at[way] + side >= most[way]) continue;
                const auto other = static_cast<uint32_t>(static_cast<int>(which) + side * jump[way]);
                const Cell &q = this->cell(other);
                if (q.block.empty()) continue;
                const Cell &p = this->cell(which);
                const uint64_t key = static_cast<uint64_t>(std::min(which, other)) * 3 + static_cast<uint64_t>(way);
                if (m_cracks.contains(key)) continue;
                const int one = way == 0 ? 1 : way == 1 ? s : s * s, u = way == 0 ? s : 1, v = way == 2 ? s : s * s;
                const int mine = side > 0 ? (s - 1) * one : 0, theirs = side > 0 ? 0 : (s - 1) * one;
                seen.clear();
                for (int j = 0; j < s; ++j)
                    for (int i = 0; i < s; ++i)
                    {
                        const int in = i * u + j * v;
                        if (p.block[static_cast<size_t>(mine + in)] != block) continue;
                        const uint8_t b = q.block[static_cast<size_t>(theirs + in)];
                        if (!b) continue;
                        if (touch[b][0] == 0) seen.push_back(b);
                        const int c = mine + in, x = c % s + at[0] * s, y = c / s % s + at[1] * s, z = c / s / s + at[2] * s;
                        const Material m = m_place.get(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z)), o = m_place.get(static_cast<uint32_t>(x + (way == 0) * side), static_cast<uint32_t>(y + (way == 1) * side), static_cast<uint32_t>(z + (way == 2) * side));
                        touch[b][0] += 1, touch[b][1] += std::min(strongOf(m) * densityOf(m), strongOf(o) * densityOf(o));
                    }
                const double face = 1.0 / (m_place.fine() * m_place.fine());
                for (uint8_t b : seen)
                {
                    const int c = node(other, b);
                    if (c > a || g.ground[static_cast<size_t>(c)]) g.links.push_back({a, c, touch[b][0] * face, touch[b][1] * face, way, key});
                    touch[b] = {};
                }
            }
        }
        // Those that were opened later have been seen from both sides: keep one of each
        std::sort(g.links.begin(), g.links.end(), [](const Link &a, const Link &b) { return std::pair{std::min(a.a, a.b), std::max(a.a, a.b)} < std::pair{std::min(b.a, b.b), std::max(b.a, b.b)}; });
        g.links.erase(std::unique(g.links.begin(), g.links.end(), [](const Link &a, const Link &b) { return a.key == b.key && std::min(a.a, a.b) == std::min(b.a, b.b) && std::max(a.a, a.b) == std::max(b.a, b.b); }), g.links.end());
        return g;
    }

    // Which of them hang together, and whether anything of each is on the ground
    std::vector<int> Ruin::parts(const Graph &g, std::vector<char> &held)
    {
        std::vector<int> up(g.blocks.size());
        for (size_t i = 0; i < up.size(); ++i) up[i] = static_cast<int>(i);
        const auto top = [&](int i) { while (up[static_cast<size_t>(i)] != i) i = up[static_cast<size_t>(i)] = up[static_cast<size_t>(up[static_cast<size_t>(i)])]; return i; };
        for (const Link &l : g.links) up[static_cast<size_t>(top(l.a))] = top(l.b);
        held.assign(up.size(), 0);
        for (size_t i = 0; i < up.size(); ++i) up[i] = top(static_cast<int>(i)), held[static_cast<size_t>(up[i])] |= g.ground[i];
        return up;
    }

    // How far each block sinks until all of its weight is carried on. What goes through a link is how much further one end sinks.
    Ruin::Sinking::Sinking(const Graph &g, int side) : stiff(g.links.size()), all(g.blocks.size(), 1e-9), x(all.size()), r(all.size()), p(all.size()), q(all.size()), z(all.size())
    {
        for (size_t l = 0; l < g.links.size(); ++l)
        {
            const Link &k = g.links[l];
            stiff[l] = k.area * (k.way == 1 ? 1.0 : 0.4) / std::max(0.3, length(g.middle[static_cast<size_t>(k.a)] - g.middle[static_cast<size_t>(k.b)]) / side);
            all[static_cast<size_t>(k.a)] += stiff[l], all[static_cast<size_t>(k.b)] += stiff[l];
        }
        for (size_t i = 0; i < all.size(); ++i)
        {
            r[i] = g.ground[i] ? 0 : g.weight[i];
            z[i] = r[i] / all[i], p[i] = z[i], much += r[i] * z[i];
        }
        enough = much * 1e-5; // Within a third of a percent
    }
    bool Ruin::Sinking::on(Graph &g, int rounds) // Conjugate gradients
    {
        const size_t n = all.size();
        for (; rounds > 0 && done < 1500 && much > enough; --rounds, ++done)
        {
            std::fill(q.begin(), q.end(), 0.0);
            for (size_t l = 0; l < g.links.size(); ++l)
            {
                const auto a = static_cast<size_t>(g.links[l].a), b = static_cast<size_t>(g.links[l].b);
                const double f = stiff[l] * (p[a] - p[b]);
                q[a] += f, q[b] -= f;
            }
            double by = 0;
            for (size_t i = 0; i < n; ++i) if (g.ground[i]) q[i] = 0; else by += p[i] * q[i];
            if (by <= 0) { done = 1500; break; }
            const double k = much / by, was = much;
            much = 0;
            for (size_t i = 0; i < n; ++i)
            {
                if (g.ground[i]) continue;
                x[i] += k * p[i], r[i] -= k * q[i], z[i] = r[i] / all[i], much += r[i] * z[i];
            }
            const double more = much / was;
            for (size_t i = 0; i < n; ++i) if (!g.ground[i]) p[i] = z[i] + more * p[i];
        }
        if (done < 1500 && much > enough) return false;
        for (size_t l = 0; l < g.links.size(); ++l) g.links[l].flow = stiff[l] * (x[static_cast<size_t>(g.links[l].a)] - x[static_cast<size_t>(g.links[l].b)]);
        return true;
    }
    void Ruin::solve(Graph &g) { Sinking{g, m_side}.on(g, 1 << 30); }
    // Pressed together, things hold four times as much as when they are torn apart or sheared off
    static double holds(double strong, bool pressed) { return pressed ? strong * 4 : strong; }
    void Ruin::remember(const Graph &g)
    {
        for (const Link &l : g.links)
        {
            m_used.try_emplace(l.key * 256 + (g.blocks[static_cast<size_t>(l.a)].second ^ g.blocks[static_cast<size_t>(l.b)].second), std::abs(l.flow));
        }
    }
    static bool pressed(double flow, double under, double over) { return (flow > 0) == (over > under); } // a is over b, and sinks further
    double Ruin::strained(std::array<int, 3> voxel)
    {
        Graph g = this->around({static_cast<uint32_t>((voxel[2] / m_side * m_tall + voxel[1] / m_side) * m_wide + voxel[0] / m_side)});
        this->solve(g);
        double most = 0;
        for (const Link &l : g.links) most = std::max(most, std::abs(l.flow) / m_firm / holds(l.holds, l.way == 1 && pressed(l.flow, g.middle[static_cast<size_t>(l.b)].y, g.middle[static_cast<size_t>(l.a)].y)));
        return most;
    }

    // One look at all that is different. What has no way to the ground falls at once.
    void Ruin::look()
    {
        std::vector<uint32_t> todo;
        todo.swap(m_todo);
        std::sort(todo.begin(), todo.end()), todo.erase(std::unique(todo.begin(), todo.end()), todo.end());
        m_graph = this->around(todo);
        Graph &g = m_graph;
        std::vector<char> held;
        const std::vector<int> part = parts(g, held);
        std::map<int, std::vector<std::pair<uint32_t, uint8_t>>> gone;
        for (size_t i = 0; i < part.size(); ++i)
            if (!held[static_cast<size_t>(part[i])]) gone[part[i]].push_back(g.blocks[i]), g.ground[i] = 1; // It isn't there any more, so it weighs on nobody
        std::erase_if(g.links, [&](const Link &l) { return !held[static_cast<size_t>(part[static_cast<size_t>(l.a)])]; });
        // All is divided first and taken out after that, as what falls together is torn off the same
        std::unordered_set<uint64_t> falls;
        for (const auto &[which, blocks] : gone)
            for (const auto &[w, block] : blocks) falls.insert(static_cast<uint64_t>(w) << 8 | block);
        std::vector<std::vector<std::array<int, 4>>> pieces;
        std::unordered_set<uint32_t> torn;
        for (const auto &[which, blocks] : gone) this->fall(blocks, falls, torn, pieces);
        for (const auto &voxels : pieces)
            for (const auto &v : voxels) this->put(v[0], v[1], v[2], 0);
        if (!torn.empty()) m_torn = m_todo;
        for (const auto &voxels : pieces) this->loose(voxels, {}, 1.5);
        m_todo.clear(); // What fell left nothing to look at, but it may have torn something along
        m_todo.swap(m_torn);
        m_sinking = std::make_unique<Sinking>(g, m_side);
    }
    // What has to hold too much cracks: the worst first. Then the others may hold, or not.
    void Ruin::crack()
    {
        const Graph &g = m_graph;
        const double settled = 1 + 0.2 * std::max(0.0, m_since - 5);
        double worst = 0;
        std::vector<double> how(g.links.size());
        for (size_t i = 0; i < g.links.size(); ++i)
        {
            const Link &l = g.links[i];
            const auto [a, one] = g.blocks[static_cast<size_t>(l.a)];
            const auto [b, two] = g.blocks[static_cast<size_t>(l.b)];
            const auto was = m_used.find(l.key * 256 + (one ^ two));
            double most = m_firm * holds(l.holds, l.way == 1 && pressed(l.flow, g.middle[static_cast<size_t>(l.b)].y, g.middle[static_cast<size_t>(l.a)].y));
            if (was != m_used.end()) most = std::max(most, was->second * 1.5);
            most *= settled;
            if (m_rubble.contains(a) || m_rubble.contains(b)) most *= 20; // It lies there because that holds it
            how[i] = std::abs(l.flow) / std::max(1e-9, most), worst = std::max(worst, how[i]);
        }
        m_rounds = worst > 1 ? m_rounds + 1 : 0;
        if (worst > 1)
            for (size_t i = 0; i < g.links.size(); ++i)
                if (how[i] > std::max(1.0, worst * (m_rounds > 25 ? 0.3 : 0.6))) m_cracks.insert(g.links[i].key), m_todo.push_back(g.blocks[static_cast<size_t>(g.links[i].a)].first);
        m_sinking.reset();
    }

    bool Ruin::solid(Vec3 at) const
    {
        const double f = m_place.fine();
        const int x = static_cast<int>(std::floor(at.x * f)), y = static_cast<int>(std::floor((at.y - m_lift) * f)), z = static_cast<int>(std::floor(at.z * f)), n = static_cast<int>(m_place.size());
        if (y < 0) return true;
        if (x < 0 || z < 0 || x >= n || z >= n) return y < m_floor;
        return y < static_cast<int>(m_place.tall()) && m_place.get(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z));
    }

    // Large things don't come down in one piece: they are divided where that takes the least
    void Ruin::fall(const std::vector<std::pair<uint32_t, uint8_t>> &blocks, const std::unordered_set<uint64_t> &gone, std::unordered_set<uint32_t> &torn, std::vector<std::vector<std::array<int, 4>>> &out)
    {
        const int s = m_side;
        std::vector<Vec3> seeds;
        std::vector<double> far(blocks.size(), 1e18), next2(blocks.size(), 1e18);
        std::vector<int> own(blocks.size(), 0);
        std::vector<Vec3> at(blocks.size());
        for (size_t i = 0; i < blocks.size(); ++i) at[i] = this->cell(blocks[i].first).middle[blocks[i].second - 1u];
        double tough = 0;
        size_t felt = 0;
        for (const Vec3 &m : at)
            if (const Material what = m_place.get(static_cast<uint32_t>(m.x), static_cast<uint32_t>(m.y), static_cast<uint32_t>(m.z))) tough += strongOf(what), ++felt;
        const double each = 45 * std::clamp(felt ? tough / static_cast<double>(felt) / 34 : 1, 0.7, 4.0); // Iron stays together
        const auto many = static_cast<size_t>(std::min(12.0, 1 + static_cast<double>(blocks.size()) / each));
        size_t next = blocks.size() / 3;
        for (size_t k = 0; k < many; ++k) // Each as far from the others as it can be
        {
            const Vec3 seed = at[next];
            seeds.push_back(seed);
            for (size_t i = 0; i < blocks.size(); ++i)
                if (const Vec3 d = at[i] - seed; dot(d, d) < far[i]) next2[i] = far[i], far[i] = dot(d, d), own[i] = static_cast<int>(k);
                else next2[i] = std::min(next2[i], dot(d, d));
            next = static_cast<size_t>(std::max_element(far.begin(), far.end()) - far.begin());
        }
        std::vector<std::vector<std::array<int, 4>>> all(many);
        const auto n = static_cast<uint32_t>(m_place.size());
        const double grain = 1.0 / (1.6 * m_place.fine());
        const auto take = [&](int k, int x, int y, int z) { all[static_cast<size_t>(k)].push_back({x, y, z, static_cast<int>(m_place.get(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z)))}); };
        const int jump[3]{1, m_wide, m_wide * m_tall}, most[3]{m_wide, m_tall, m_wide}, one[3]{1, s, s * s};
        for (size_t i = 0; i < blocks.size(); ++i)
        {
            const auto [which, block] = blocks[i];
            const int at_[3]{static_cast<int>(which) % m_wide, static_cast<int>(which) / m_wide % m_tall, static_cast<int>(which) / m_wide / m_tall};
            const int x0 = at_[0] * s, y0 = at_[1] * s, z0 = at_[2] * s;
            const Cell c = this->cell(which); // Its own, as others are looked at meanwhile
            const bool edge = many > 1 && std::sqrt(next2[i]) - std::sqrt(far[i]) < 2.5 * s; // Two pieces part near here
            for (int v = 0; v < s * s * s; ++v)
            {
                if (c.block[static_cast<size_t>(v)] != block) continue;
                const int x = x0 + v % s, y = y0 + v / s % s, z = z0 + v / s / s;
                int k = own[i];
                if (edge)
                {
                    const double a = uneven(x * grain, y * grain, z * grain) * s * 0.8, b = uneven(z * grain + 40, x * grain, y * grain) * s * 0.8;
                    const Vec3 q{x + a, y + b, z + a - b};
                    double least = 1e18;
                    for (size_t j = 0; j < seeds.size(); ++j)
                        if (const Vec3 d = q - seeds[j]; dot(d, d) < least) least = dot(d, d), k = static_cast<int>(j);
                }
                take(k, x, y, z);
            }
            // Where it was torn off something that stays, it takes some of that along, more here and less there
            for (int d = 0; d < 6; ++d)
            {
                const int way = d / 2, side = d % 2 ? 1 : -1;
                if (at_[way] + side < 0 || at_[way] + side >= most[way]) continue;
                const auto other = static_cast<uint32_t>(static_cast<int>(which) + side * jump[way]);
                const Cell &q = this->cell(other);
                if (q.block.empty()) continue;
                const int u = one[(way + 1) % 3], w = one[(way + 2) % 3], mine = side > 0 ? (s - 1) * one[way] : 0, theirs = side > 0 ? 0 : (s - 1) * one[way];
                for (int e = 0; e < s; ++e)
                    for (int f = 0; f < s; ++f)
                    {
                        const int in = e * u + f * w;
                        const uint8_t b = q.block[static_cast<size_t>(theirs + in)];
                        if (c.block[static_cast<size_t>(mine + in)] != block || !b || gone.contains(static_cast<uint64_t>(other) << 8 | b)) continue;
                        int p[3]{x0 + (mine + in) % s, y0 + (mine + in) / s % s, z0 + (mine + in) / s / s};
                        const int deep = static_cast<int>((0.45 + 0.55 * uneven(p[0] * grain, p[1] * grain, p[2] * grain)) * s * 0.8);
                        for (int g = 0; g < deep; ++g)
                        {
                            p[way] += side;
                            if (p[1] < m_floor || p[1] >= static_cast<int>(m_place.tall()) || static_cast<uint32_t>(p[0]) >= n || static_cast<uint32_t>(p[2]) >= n) break;
                            if (!m_place.get(static_cast<uint32_t>(p[0]), static_cast<uint32_t>(p[1]), static_cast<uint32_t>(p[2]))) break;
                            if (torn.insert((static_cast<uint32_t>(p[2]) * m_place.tall() + static_cast<uint32_t>(p[1])) * n + static_cast<uint32_t>(p[0])).second) take(own[i], p[0], p[1], p[2]);
                        }
                    }
            }
        }
        for (auto &voxels : all) out.push_back(std::move(voxels));
    }

    Ruin::Piece *Ruin::make(const std::vector<std::array<int, 4>> &voxels, std::array<int, 3> &from)
    {
        const int f = m_place.fine();
        if (static_cast<int>(voxels.size()) < 5 * f * f * f) return nullptr; // Dust
        from = {1 << 30, 1 << 30, 1 << 30};
        std::array<int, 3> to{-(1 << 30), -(1 << 30), -(1 << 30)};
        double tough = 0;
        for (const auto &v : voxels)
        {
            tough += strongOf(static_cast<Material>(v[3]));
            for (size_t d = 0; d < 3; ++d) from[d] = std::min(from[d], v[d]), to[d] = std::max(to[d], v[d] + 1);
        }
        const int wide = std::max({to[0] - from[0], to[1] - from[1], to[2] - from[2]});
        uint32_t levels = 2;
        while (1 << levels < wide) ++levels;
        if (levels > 8) return nullptr;
        const auto a = static_cast<size_t>(to[0] - from[0]), b = static_cast<size_t>(to[1] - from[1]), c = static_cast<size_t>(to[2] - from[2]);
        std::vector<uint8_t> grid(a * b * c);
        for (const auto &v : voxels) grid[(static_cast<size_t>(v[2] - from[2]) * b + static_cast<size_t>(v[1] - from[1])) * a + static_cast<size_t>(v[0] - from[0])] = static_cast<uint8_t>(v[3]);
        auto piece = std::make_unique<Piece>();
        piece->tree = VoxDag{levels};
        piece->tree.buildIn({0, 0, 0}, {to[0] - from[0], to[1] - from[1], to[2] - from[2]}, [&](uint32_t x, uint32_t y, uint32_t z) -> Material { return x < a && y < b && z < c ? grid[(z * b + y) * a + x] : 0u; });
        piece->voxels = voxels.size(), piece->tough = tough / static_cast<double>(voxels.size());
        piece->rig = std::make_unique<Rig>();
        Rig &r = *piece->rig;
        r.parts.resize(1), r.joints.resize(1);
        r.weigh(0, piece->tree, 1.0 / f);
        // Something as thin as a wall would be too hard to turn gently
        const double least = 0.5 / r.parts[0].lighter;
        for (size_t d = 0; d < 3; ++d) r.parts[0].inertia[d] += least;
        r.unbalance(0, 1, {});
        r.shells = {Shell::of(piece->tree, 1.0 / f, 24)};
        if (!r.shells[0]) return nullptr;
        r.reach = r.shells[0]->reach + length(r.shells[0]->middle - r.parts[0].center) + 0.5;
        r.gravity = PULL * m_place.gravity() / 100.0;
        r.ground = [](double, double) { return -1e6; };
        r.solid = [this](Vec3 at) { return this->solid(at); };
        r.grain = 1.0 / f, r.walled = true;
        piece->id = ++m_ids;
        m_pieces.push_back(std::move(piece));
        return m_pieces.back().get();
    }
    void Ruin::loose(const std::vector<std::array<int, 4>> &voxels, Vec3 speed, double spread)
    {
        std::array<int, 3> from{};
        Piece *piece = this->make(voxels, from);
        if (!piece) return;
        std::minstd_rand random{static_cast<uint32_t>(piece->id) * 977u + 3u};
        const auto some = [&] { return (static_cast<double>(random() % 2001) / 1000 - 1) * spread; };
        Rig::Part &p = piece->rig->parts[0];
        p.at = p.oldAt = Vec3{static_cast<double>(from[0]), static_cast<double>(from[1]), static_cast<double>(from[2])} * (1.0 / m_place.fine()) + Vec3{0, m_lift, 0} + p.center;
        p.speed = speed + Vec3{some(), some() * 0.3, some()}, p.spin = Vec3{some(), some(), some()} * 0.15;
        this->few();
    }
    void Ruin::few()
    {
        while (m_pieces.size() > MOST)
            m_pieces.erase(std::min_element(m_pieces.begin(), m_pieces.end(), [](const auto &a, const auto &b) { return (a->ball ? 1u << 30 : a->voxels) < (b->ball ? 1u << 30 : b->voxels); }));
    }
    void Ruin::shatter(size_t which, Vec3 push)
    {
        const std::unique_ptr<Piece> old = std::move(m_pieces[which]);
        m_pieces.erase(m_pieces.begin() + static_cast<std::ptrdiff_t>(which));
        const Rig::Part was = old->rig->parts[0];
        const Shell &s = *old->rig->shells[0];
        const double f = m_place.fine(), hard = length(push);
        const size_t small = static_cast<size_t>(70 * f * f * f), many = std::clamp<size_t>(static_cast<size_t>(1.5 + hard / 45), 2, std::max<size_t>(2, std::min<size_t>(6, old->voxels / small)));
        // The first part is where it was hit, and the others are anywhere
        const Vec3 way = turned(back(was.turn), push * (1 / hard));
        std::vector<Vec3> seeds{*std::min_element(s.points.begin(), s.points.end(), [&](Vec3 a, Vec3 b) { return dot(a, way) < dot(b, way); }) * f};
        std::minstd_rand random{static_cast<uint32_t>(old->id) * 7919u + 11u};
        while (seeds.size() < many) seeds.push_back(s.points[random() % s.points.size()] * f);
        const double grain = 1.0 / (1.6 * f), rough = 3.2 * f;
        std::vector<std::vector<std::array<int, 4>>> all(many);
        const double salt = old->id * 3.7;
        old->tree.each([&](uint32_t x, uint32_t y, uint32_t z, Material m)
        {
            const double a = uneven(x * grain + salt, y * grain, z * grain) * rough, b = uneven(z * grain + 40, x * grain + salt, y * grain) * rough;
            const Vec3 q{x + a, y + b, z + a - b};
            size_t k = 0;
            double least = 1e18;
            for (size_t j = 0; j < many; ++j)
                if (const Vec3 d = q - seeds[j]; dot(d, d) < least) least = dot(d, d), k = j;
            all[k].push_back({static_cast<int>(x), static_cast<int>(y), static_cast<int>(z), static_cast<int>(m)});
        });
        for (const auto &voxels : all)
        {
            std::array<int, 3> from{};
            Piece *piece = this->make(voxels, from);
            if (!piece) continue;
            Rig::Part &p = piece->rig->parts[0];
            const Vec3 off = turned(was.turn, Vec3{static_cast<double>(from[0]), static_cast<double>(from[1]), static_cast<double>(from[2])} * (1 / f) + p.center - was.center);
            p.at = p.oldAt = was.at + off, p.turn = p.oldTurn = was.turn;
            const double far = length(off);
            p.speed = was.speed + cross(was.spin, off) + (far > 0.1 ? off * (hard * 0.12 / far) : Vec3{}); // And a little apart
            p.spin = was.spin + cross(push, off) * (0.02 / std::max(1.0, far));
        }
        this->few();
    }

    bool Ruin::hit(Vec3 at, double radius, Vec3 way)
    {
        const double f = m_place.fine(), r = radius * f;
        const Vec3 c{at.x * f, (at.y - m_lift) * f, at.z * f};
        const int n = static_cast<int>(m_place.size()), t = static_cast<int>(m_place.tall());
        const auto each = [&](auto what)
        {
            for (int z = std::max(0, static_cast<int>(c.z - r)); z <= std::min(n - 1, static_cast<int>(c.z + r)); ++z)
                for (int y = std::max(m_floor, static_cast<int>(c.y - r)); y <= std::min(t - 1, static_cast<int>(c.y + r)); ++y)
                    for (int x = std::max(0, static_cast<int>(c.x - r)); x <= std::min(n - 1, static_cast<int>(c.x + r)); ++x)
                        if (const Material m = m_place.get(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z)))
                        {
                            const double far = length(Vec3{x + 0.5, y + 0.5, z + 0.5} - c), rough = 0.85 + 0.3 * static_cast<double>((static_cast<uint32_t>(x / 2) * 73856093u ^ static_cast<uint32_t>(y / 2) * 19349663u ^ static_cast<uint32_t>(z / 2) * 83492791u) % 101) / 100;
                            if (far * rough < r * std::clamp(std::cbrt(34 / strongOf(m) / densityOf(m)), 0.35, 1.2)) what(x, y, z, m);
                        }
        };
        std::vector<std::array<int, 4>> out;
        each([&](int x, int y, int z, Material m) { out.push_back({x, y, z, static_cast<int>(m)}); });
        if (out.empty()) return false;
        { // What it holds as it is now, it can always hold
            std::vector<uint32_t> near;
            for (const auto &v : out)
                if (const auto w = static_cast<uint32_t>((v[2] / m_side * m_tall + v[1] / m_side) * m_wide + v[0] / m_side); near.empty() || near.back() != w) near.push_back(w);
            std::sort(near.begin(), near.end()), near.erase(std::unique(near.begin(), near.end()), near.end());
            if (std::any_of(near.begin(), near.end(), [&](uint32_t w) { return !m_known.contains(w); }))
            {
            Graph g = this->around(near);
            this->solve(g), this->remember(g);
            for (const auto &[w, block] : g.blocks) m_known.insert(w);
            if (m_cracks.empty() && !g.links.empty())
            {
                std::vector<double> how;
                for (const Link &l : g.links) how.push_back(std::abs(l.flow) / holds(l.holds, l.way == 1 && pressed(l.flow, g.middle[static_cast<size_t>(l.b)].y, g.middle[static_cast<size_t>(l.a)].y)));
                const auto most = how.begin() + static_cast<std::ptrdiff_t>(how.size() * 90 / 100);
                std::nth_element(how.begin(), most, how.end());
                m_firm = std::max(m_firm, *most / 0.4);
            }
            }
        }
        for (const auto &v : out) this->put(v[0], v[1], v[2], 0);
        // A few splinters fly on
        std::array<std::vector<std::array<int, 4>>, 4> bits;
        for (const auto &v : out)
            if (length(Vec3{v[0] + 0.5, v[1] + 0.5, v[2] + 0.5} - c) < r * 0.62) // The rest is dust, or they would fit back into the hole
                bits[static_cast<size_t>((v[1] + 0.5 > c.y) * 2 + (std::abs(way.x) > std::abs(way.z) ? v[2] + 0.5 > c.z : v[0] + 0.5 > c.x))].push_back(v);
        for (const auto &b : bits) this->loose(b, way, 9);
        m_wait = 0, m_rounds = 0, m_since = 0;
        return true;
    }

    void Ruin::ball(Vec3 from, Vec3 speed)
    {
        const int f = m_place.fine(), wide = 5 * f;
        std::vector<std::array<int, 4>> voxels;
        for (int z = 0; z < wide; ++z)
            for (int y = 0; y < wide; ++y)
                for (int x = 0; x < wide; ++x)
                    if (length(Vec3{x + 0.5 - wide / 2.0, y + 0.5 - wide / 2.0, z + 0.5 - wide / 2.0}) < wide / 2.0) voxels.push_back({x, y, z, Iron});
        const size_t was = static_cast<size_t>(m_ids);
        this->loose(voxels, speed, 0);
        if (static_cast<size_t>(m_ids) == was || m_pieces.empty()) return;
        Piece &p = *m_pieces.back();
        p.ball = true, p.rig->parts[0].at = p.rig->parts[0].oldAt = from;
        p.rig->unbalance(0, 4, {}); // Solid iron
    }

    // It has come to rest, and is part of the place from now on
    void Ruin::rest(Piece &p)
    {
        const double f = m_place.fine();
        const Rig::Part &part = p.rig->parts[0];
        const Shell &s = *p.rig->shells[0];
        const Vec3 middle = part.at + turned(part.turn, s.middle - part.center);
        const int n = static_cast<int>(m_place.size()), t = static_cast<int>(m_place.tall()), side = static_cast<int>(p.tree.size());
        const auto low = [&](double v) { return std::max(0, static_cast<int>(std::floor((v - s.reach) * f))); };
        const auto high = [&](double v, int most) { return std::min(most - 1, static_cast<int>(std::ceil((v + s.reach) * f))); };
        const Quat home = back(part.turn);
        const auto axis = [&](Vec3 d) { return turned(home, d) ; };
        const Vec3 dx = axis({1, 0, 0}), start = turned(home, Vec3{} - part.at) * f + part.center * f;
        std::vector<uint32_t> todo;
        todo.swap(m_todo);
        for (int z = low(middle.z); z <= high(middle.z, n); ++z)
            for (int y = low(middle.y - m_lift); y <= high(middle.y - m_lift, t); ++y)
            {
                Vec3 q = start + turned(home, Vec3{0.5, y + 0.5 + m_lift * f, z + 0.5});
                const int x0 = low(middle.x);
                q = q + dx * x0;
                for (int x = x0; x <= high(middle.x, n); ++x, q = q + dx)
                {
                    const int a = static_cast<int>(std::floor(q.x)), b = static_cast<int>(std::floor(q.y)), c = static_cast<int>(std::floor(q.z));
                    if (a < 0 || b < 0 || c < 0 || a >= side || b >= side || c >= side) continue;
                    if (const Material m = p.tree.get(static_cast<uint32_t>(a), static_cast<uint32_t>(b), static_cast<uint32_t>(c)); m && !m_place.get(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z)))
                        this->put(x, y, z, m);
                }
            }
        // Whatever is under it has more to carry now
        std::vector<uint32_t> fresh;
        fresh.swap(m_todo);
        for (uint32_t w : fresh)
        {
            m_rubble.insert(w);
            for (uint64_t way = 0; way < 3; ++way) m_cracks.erase(static_cast<uint64_t>(w) * 3 + way);
        }
        m_todo = std::move(todo);
        m_todo.insert(m_todo.end(), fresh.begin(), fresh.end());
    }

    void Ruin::step(const std::vector<const Rig *> &others, const std::vector<Rig::Post> &posts)
    {
        constexpr double FRAME = 1.0 / 60;
        m_since += FRAME;
        // It can be seen coming down bit by bit, and a large house is thought about over a few frames
        if (m_sinking) { if (m_sinking->on(m_graph, std::max(12, static_cast<int>(400000 / (m_graph.links.size() + 1))))) this->crack(), m_wait = 2; }
        else if (!m_todo.empty() && --m_wait <= 0) this->look();
        if (m_pieces.empty()) return;
        // Whatever is fast and heavy breaks what it runs into
        for (size_t i = 0; i < m_pieces.size(); ++i)
        {
            Rig::Part &b = m_pieces[i]->rig->parts[0];
            const double fast = length(b.speed);
            if (!m_pieces[i]->ball || fast < 45) continue;
            const Vec3 way = b.speed * (1 / fast);
            for (double far = 0; far <= fast * FRAME + 2.5; far += 0.5)
                if (const Vec3 at = b.at + way * far; this->solid(at) && at.y > m_lift + m_floor / static_cast<double>(m_place.fine()))
                {
                    if (this->hit(at + way * 1.5, 3.6 + fast * 0.03, b.speed * 0.25)) m_pieces[i]->rig->parts[0].speed = m_pieces[i]->rig->parts[0].speed * 0.6;
                    break;
                }
        }
        std::vector<Rig *> rigs;
        for (auto &p : m_pieces) p->rig->others = others, rigs.push_back(p->rig.get());
        std::vector<std::pair<int, Vec3>> before; // Whose, as some may come and go
        for (auto &p : m_pieces) before.emplace_back(p->id, p->rig->parts[0].speed - Vec3{0, p->rig->gravity * FRAME, 0});
        Rig::step(rigs, std::vector<char>(rigs.size(), 0), posts, FRAME, 8);
        // A ball that only grazed something breaks that, too
        for (size_t i = 0; i < before.size() && i < m_pieces.size(); ++i)
            if (const Rig::Part &b = m_pieces[i]->rig->parts[0]; m_pieces[i]->ball && m_pieces[i]->id == before[i].first)
                if (const Vec3 d = b.speed - before[i].second; length(d) > 22)
                {
                    const double hard = length(d);
                    const Vec3 at = b.at - d * (3.2 / hard);
                    if (at.y > m_lift + m_floor / static_cast<double>(m_place.fine()) + 1 && this->solid(at)) this->hit(at, 3 + hard * 0.03, d * -0.3);
                    break; // It adds pieces
                }
        // What lands too hard for what it is made of doesn't stay in one piece. The hardest of them, one in each frame.
        size_t worst = m_pieces.size();
        double most = 1;
        Vec3 push;
        for (size_t i = 0; i < std::min(before.size(), m_pieces.size()); ++i)
        {
            const Piece &p = *m_pieces[i];
            if (p.ball || p.id != before[i].first || p.age < 0.1 || static_cast<double>(p.voxels) < 150.0 * std::pow(m_place.fine(), 3)) continue;
            const Vec3 d = p.rig->parts[0].speed - before[i].second;
            // Metal hardly ever does
            if (const double how = length(d) / (16 + p.tough * (p.tough > 70 ? 3 : 1)); how > most) most = how, worst = i, push = d;
        }
        for (auto &p : m_pieces)
        {
            Rig::Part &b = p->rig->parts[0];
            p->age += FRAME;
            // The air slows it a little, and lying on something it soon tires of rocking
            const double fast = length(b.speed) + length(b.spin) * p->rig->reach * 0.5;
            const double calm = fast < 6 ? 0.96 : 0.9985;
            b.speed = b.speed * calm, b.spin = b.spin * (fast < 6 ? 0.93 : 0.995);
            p->still = fast < 3.2 ? p->still + FRAME : 0;
        }
        if (worst < m_pieces.size()) this->shatter(worst, push);
        const double n = m_place.size() / static_cast<double>(m_place.fine());
        bool rested = false; // One in each frame is enough to do
        for (size_t i = 0; i < m_pieces.size();)
        {
            Piece &p = *m_pieces[i];
            const Vec3 at = p.rig->parts[0].at;
            const bool lost = at.y < m_lift - 20 || at.x < -40 || at.z < -40 || at.x > n + 40 || at.z > n + 40 || !std::isfinite(at.x + at.y + at.z);
            const bool done = p.still > (p.ball ? 3 : 0.5) || p.age > 14;
            if (!lost && (!done || (rested && !p.ball))) { ++i; continue; }
            if (!lost && !p.ball) this->rest(p), rested = true;
            m_pieces.erase(m_pieces.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }
}
