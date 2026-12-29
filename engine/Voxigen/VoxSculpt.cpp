#include "include/VoxSculpt.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <set>
#include <stdexcept>

#include "include/VoxGrowth.hpp"

namespace voxigen
{
    void startBlock(VoxDag &tree, StartBlock block, Material material)
    {
        const int size = static_cast<int>(tree.size()), quarter = size / 4;
        tree.remake([&](uint32_t vx, uint32_t vy, uint32_t vz) -> Material
                    {
                        const int x = static_cast<int>(vx), y = static_cast<int>(vy), z = static_cast<int>(vz);
                        const float dx = x + 0.5f - size / 2, dy = y + 0.5f - size / 2, dz = z + 0.5f - size / 2;
                        const bool within = x >= quarter && x < size - quarter && z >= quarter && z < size - quarter;
                        bool full{false};
                        switch (block)
                        {
                        case StartBlock::Cell: full = x == size / 2 && y == 0 && z == size / 2; break;
                        case StartBlock::Cube: full = within && y < size / 2; break;
                        case StartBlock::Slab: full = y < std::max(1, size / 8); break;
                        case StartBlock::Ball: full = dx * dx + dy * dy + dz * dz < size * size * 0.2f; break;
                        case StartBlock::Column: full = dx * dx + dz * dz < size * size * 0.045f && y < size - size / 8; break;
                        case StartBlock::Whole: full = true; break;
                        }
                        return full ? material : 0; });
    }

    size_t chisel(VoxDag &tree, int x, int y, int z, uint32_t face, const Chisel &chisel, uint32_t seed)
    {
        using Cell = std::array<int, 3>;
        static constexpr int sides[6][3]{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        const int s = static_cast<int>(chisel.size), across = static_cast<int>(tree.size()) / s;
        const bool adding = chisel.how == VoxDag::Edit::Add;
        auto inside = [&](const Cell &c)
        { return c[0] >= 0 && c[1] >= 0 && c[2] >= 0 && c[0] < across && c[1] < across && c[2] < across; };
        const VoxDag &now = tree;
        auto full = [&](const Cell &c)
        { return inside(c) && !now.isEmpty(c[0] * s, c[1] * s, c[2] * s, s); };

        Cell first{x, y, z};
        if (adding) // On the outside of the face
            for (int k = 0; k < 3; ++k)
                first[k] += sides[face][k];
        for (int &k : first)
            k = k < 0 ? -1 : k / s;
        if (!inside(first))
            return 0;

        // Choose all the blocks before touching any, so that what was there decides where they go.
        std::mt19937 random{seed};
        std::set<Cell> chosen{first}, near;
        auto surface = [&](const Cell &c)
        {
            for (const auto &side : sides)
            {
                const Cell next{c[0] + side[0], c[1] + side[1], c[2] + side[2]};
                if (adding ? full(next) || next[1] < 0 : !full(next) && next[1] >= 0)
                    return true;
            }
            return false;
        };
        auto spread = [&](const Cell &c)
        {
            for (const auto &side : sides)
            {
                const Cell next{c[0] + side[0], c[1] + side[1], c[2] + side[2]};
                if (inside(next) && full(next) != adding && !chosen.count(next))
                    near.insert(next);
            }
        };
        spread(first);
        while (chosen.size() < chisel.count && !near.empty())
        {
            // Mostly along the surface, and now and then further out or deeper in
            std::vector<Cell> along;
            for (const Cell &c : near)
                if (surface(c))
                    along.push_back(c);
            const std::vector<Cell> all(near.begin(), near.end());
            const bool deep = along.empty() || (chisel.how != VoxDag::Edit::Paint && random() % 5 == 0);
            const std::vector<Cell> &from = deep ? all : along;
            const Cell next = from[random() % from.size()];
            near.erase(next);
            chosen.insert(next);
            spread(next);
        }

        for (const Cell &c : chosen)
        {
            tree.edit(c[0] * s, c[1] * s, c[2] * s, s, chisel.how, chisel.material);
            if (chisel.mirror)
                tree.edit((across - 1 - c[0]) * s, c[1] * s, c[2] * s, s, chisel.how, chisel.material);
        }
        return chosen.size();
    }

    std::optional<Shaver::Spot> Shaver::aim(std::array<float, 3> from, std::array<float, 3> dir, VoxDag::Edit how, int size, int depth, int grain) const
    {
        std::optional<VoxDag::Hit> hit;
        float least{1e30f};
        for (const VoxDag &tree : m_before)
            if (const auto h = tree.trace(from, dir))
            {
                const float far = std::hypot(static_cast<float>(h->x) + 0.5f - from[0], static_cast<float>(h->y) + 0.5f - from[1], static_cast<float>(h->z) + 0.5f - from[2]);
                if (far < least)
                    least = far, hit = h;
            }
        Spot spot;
        spot.size = size;
        size_t axis{1};
        bool up{true}; // The face looks along the axis, and not against it
        float t{0};
        int plane{0};
        if (hit)
        {
            const VoxDag::Corner at{static_cast<int>(hit->x), static_cast<int>(hit->y), static_cast<int>(hit->z)};
            axis = hit->face / 2, up = hit->face % 2 == 0;
            plane = at[axis] + (up ? 1 : 0);
            spot.before = at;
            spot.before[axis] += up ? 1 : -1;
            t = std::abs(dir[axis]) < 1e-6f ? least : (static_cast<float>(plane) - from[axis]) / dir[axis];
        }
        else
        {
            if (how != VoxDag::Edit::Add || dir[1] >= 0)
                return std::nullopt;
            t = -from[1] / dir[1];
            const int n = static_cast<int>(m_before[0].size());
            spot.before = {static_cast<int>(std::floor(from[0] + dir[0] * t)), 0, static_cast<int>(std::floor(from[2] + dir[2] * t))};
            if (spot.before[0] < 0 || spot.before[2] < 0 || spot.before[0] >= n || spot.before[2] >= n)
                return std::nullopt;
            spot.floor = true;
        }
        for (size_t a = 0; a < 3; ++a)
            spot.at[a] = a == axis ? static_cast<float>(plane) : std::clamp(from[a] + dir[a] * t, static_cast<float>(spot.before[a]), static_cast<float>(spot.before[a] + 1));
        // Half of it is on either side of the surface, or more of it if the layer is thicker than that
        const int into = std::max(size / 2, std::min(depth, size)), below = how == VoxDag::Edit::Add ? size - into : into;
        for (size_t a = 0; a < 3; ++a)
            if (a == axis)
                spot.from[a] = up ? plane - below : plane - (size - below);
            else
            {
                spot.from[a] = static_cast<int>(std::floor((spot.at[a] - static_cast<float>(size) / 2) / static_cast<float>(grain) + 0.5f)) * grain;
                spot.from[a] = std::clamp(spot.from[a], spot.before[a] - size + 1, spot.before[a]); // It always reaches what was touched
            }
        return spot;
    }

    size_t Shaver::work(const Spot &spot, VoxDag::Edit how, int depth, Material material, bool mirror, size_t floorTree)
    {
        size_t changed = this->once(spot, how, depth, material, floorTree);
        if (mirror)
        {
            const int n = static_cast<int>(m_now[0].size());
            Spot other = spot;
            other.from[0] = n - spot.from[0] - spot.size;
            other.before[0] = n - 1 - spot.before[0];
            changed += this->once(other, how, depth, material, floorTree);
        }
        return changed;
    }

    size_t Shaver::once(const Spot &spot, VoxDag::Edit how, int depth, Material material, size_t floorTree)
    {
        // The surface around the cube, with room for whatever of it is within reach
        const bool adding = how == VoxDag::Edit::Add;
        const int n = static_cast<int>(m_now[0].size()), side = spot.size + 2 * depth + 2, start = depth + 1;
        const VoxDag::Corner low{spot.from[0] - start, spot.from[1] - start, spot.from[2] - start}, high{low[0] + side, low[1] + side, low[2] + side};
        const size_t row = static_cast<size_t>(side), all = row * row * row;
        enum : uint8_t { Air, Full, Outside };
        std::vector<uint8_t> what(all, Air), owner(adding ? all : 0, 0);
        const auto place = [&](int x, int y, int z) { return (static_cast<size_t>(z - low[2]) * row + static_cast<size_t>(y - low[1])) * row + static_cast<size_t>(x - low[0]); };
        for (size_t i = 0; i < m_before.size(); ++i)
            m_before[i].eachIn(low, high, [&](uint32_t x, uint32_t y, uint32_t z, Material)
            {
                const size_t at = place(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z));
                what[at] = Full;
                if (adding) owner[at] = static_cast<uint8_t>(i);
            });
        // What is under the floor is never outside. Something can stand on it, but only if that is what was touched.
        for (int y = low[1]; y < std::min(0, high[1]); ++y)
            for (int z = low[2]; z < high[2]; ++z)
                std::fill_n(what.begin() + static_cast<std::ptrdiff_t>(place(low[0], y, z)), side, static_cast<uint8_t>(Full));

        // Only from the outside: what is hollow stays as it is
        const auto border = [&](size_t at) { const size_t x = at % row, y = at / row % row, z = at / row / row; return x == 0 || y == 0 || z == 0 || x == row - 1 || y == row - 1 || z == row - 1; };
        const std::ptrdiff_t by[6]{1, -1, side, -side, static_cast<std::ptrdiff_t>(side) * side, -static_cast<std::ptrdiff_t>(side) * side};
        const auto open = [&](size_t at, int d) { const size_t k = d < 2 ? at % row : d < 4 ? at / row % row : at / row / row; return d % 2 ? k > 0 : k < row - 1; };
        std::vector<uint32_t> line, next;
        bool inside{true};
        for (size_t a = 0; a < 3; ++a)
            inside = inside && spot.before[a] >= low[a] && spot.before[a] < high[a];
        if (inside && what[place(spot.before[0], spot.before[1], spot.before[2])] == Air)
            line.push_back(static_cast<uint32_t>(place(spot.before[0], spot.before[1], spot.before[2])));
        else // The mirrored side need not be the same
            for (size_t at = 0; at < all; ++at)
                if (what[at] == Air && border(at))
                    line.push_back(static_cast<uint32_t>(at));
        for (uint32_t at : line)
            what[at] = Outside;
        for (size_t i = 0; i < line.size(); ++i)
            for (int d = 0; d < 6; ++d)
                if (open(line[i], d))
                    if (const auto to = static_cast<uint32_t>(line[i] + by[d]); what[to] == Air)
                        what[to] = Outside, line.push_back(to);

        // Layer by layer, away from the surface. Every other layer goes across corners too, so that it stays round.
        const uint8_t source = adding ? Full : Outside, target = adding ? Outside : Full;
        std::vector<uint8_t> marked(all, 0);
        line.clear();
        const int floorFrom = low[1] < 0 ? -low[1] : 0;
        const auto counts = [&](size_t at) // As a surface to grow from
        { return what[at] == source && (!adding || spot.floor || static_cast<int>(at / row % row) >= floorFrom); };
        for (size_t at = 0; at < all; ++at)
            if (counts(at))
                for (int d = 0; d < 6; ++d)
                    if (open(at, d) && what[at + by[d]] == target)
                    {
                        line.push_back(static_cast<uint32_t>(at));
                        break;
                    }
        for (int layer = 0; layer < depth; ++layer, line.swap(next))
        {
            next.clear();
            const bool corners = layer % 2 == 1;
            for (uint32_t at : line)
                for (int k = -1; k <= 1; ++k)
                    for (int j = -1; j <= 1; ++j)
                        for (int i = -1; i <= 1; ++i)
                        {
                            const int steps = std::abs(i) + std::abs(j) + std::abs(k);
                            if (steps == 0 || (steps > 1 && !corners) || steps > 2 || (i && !open(at, i > 0 ? 0 : 1)) || (j && !open(at, j > 0 ? 2 : 3)) || (k && !open(at, k > 0 ? 4 : 5)))
                                continue;
                            const auto to = static_cast<size_t>(static_cast<std::ptrdiff_t>(at) + i + j * by[2] + k * by[4]);
                            if (what[to] != target || marked[to] || static_cast<int>(to / row % row) < floorFrom)
                                continue;
                            marked[to] = 1;
                            if (adding)
                                owner[to] = static_cast<int>(at / row % row) < floorFrom ? static_cast<uint8_t>(floorTree) : owner[at];
                            next.push_back(static_cast<uint32_t>(to));
                        }
        }

        const VoxDag::Corner to{std::min(n, spot.from[0] + spot.size), std::min(n, spot.from[1] + spot.size), std::min(n, spot.from[2] + spot.size)};
        size_t changed{0};
        for (size_t i = 0; i < m_now.size(); ++i)
            m_now[i].changeIn(spot.from, to, [&](uint32_t x, uint32_t y, uint32_t z, Material now) -> Material
            {
                const size_t at = place(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z));
                if (!marked[at] || (adding ? now != 0 || owner[at] != i : now == 0))
                    return now;
                const Material then = how == VoxDag::Edit::Take ? 0 : material;
                changed += then != now;
                return then;
            });
        return changed;
    }

    size_t morph(VoxDag &tree, Morph how, uint32_t seed)
    {
        if (how == Morph::Crystal && tree.size() <= 128)
            return growOnce(tree);
        // Only as much as there is something in, and one voxel around it
        VoxDag::Box b = tree.box();
        if (b.empty())
            return 0;
        const int n = static_cast<int>(tree.size());
        double all = 1;
        for (size_t a = 0; a < 3; ++a)
            b.from[a] = std::max(0, b.from[a] - 1), b.to[a] = std::min(n, b.to[a] + 1), all *= b.to[a] - b.from[a];
        if (all > 9e7)
            throw std::runtime_error("This is too large for that with voxels so small.");
        const int wx = b.to[0] - b.from[0], wy = b.to[1] - b.from[1];
        std::vector<uint8_t> grid(static_cast<size_t>(all));
        const auto place = [&](int x, int y, int z) { return (static_cast<size_t>(z - b.from[2]) * wy + (y - b.from[1])) * wx + (x - b.from[0]); };
        tree.each([&](uint32_t x, uint32_t y, uint32_t z, Material m) { grid[place(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z))] = static_cast<uint8_t>(m); });
        auto at = [&](int x, int y, int z) -> Material
        { return x < b.from[0] || y < b.from[1] || z < b.from[2] || x >= b.to[0] || y >= b.to[1] || z >= b.to[2] ? 0u : grid[place(x, y, z)]; };
        size_t changed{0};
        tree.remakeIn(b.from, b.to, [&](uint32_t vx, uint32_t vy, uint32_t vz) -> Material
                    {
                        const int x = static_cast<int>(vx), y = static_cast<int>(vy), z = static_cast<int>(vz);
                        const Material here = at(x, y, z);
                        const Material sides[6]{at(x - 1, y, z), at(x + 1, y, z), y ? at(x, y - 1, z) : here, at(x, y + 1, z), at(x, y, z - 1), at(x, y, z + 1)};
                        const Material parent = *std::max_element(sides, sides + 6);
                        const bool bare = std::find(sides, sides + 6, 0u) != sides + 6;
                        Material next = here;
                        if (how == Morph::Crystal)
                        {
                            const auto beside = std::count_if(sides, sides + 6, [](Material m) { return m != 0; });
                            next = here ? here : beside == 1 ? parent : 0;
                        }
                        else if (how == Morph::Swell)
                            next = here ? here : parent;
                        else if (how == Morph::Thin)
                            next = bare ? 0 : here;
                        else if (how == Morph::Crumble)
                        {
                            uint32_t h = (vx * 0x9E3779B1u ^ vy * 0x85EBCA77u ^ vz * 0xC2B2AE3Du) + seed * 0x27D4EB2Fu;
                            h = (h ^ h >> 15) * 0x2C1B3C6Du;
                            h ^= h >> 13;
                            next = here && bare && h % 3 == 0 ? 0 : here;
                        }
                        else
                        {
                            int full{0};
                            Material some{here};
                            for (int k = -1; k <= 1; ++k)
                                for (int j = -1; j <= 1; ++j)
                                    for (int i = -1; i <= 1; ++i)
                                    {
                                        const Material m = at(x + i, std::max(0, y + j), z + k); // The floor carries on below
                                        full += m != 0;
                                        some = some ? some : m;
                                    }
                            next = full >= 14 ? some : 0;
                        }
                        changed += !next != !here;
                        return next; });
        return changed;
    }
}
