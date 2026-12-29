#include "include/VoxWorkshop.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <stdexcept>
#include <tuple>

#include "include/VoxRecipe.hpp"

namespace voxigen
{
    namespace
    {
        using Corner = VoxDag::Corner;
        // Part of a model as a plain block of voxels, x the fastest and z the slowest: only as much as there
        // is something in, or may be. Outside of that everything is empty.
        struct Grid
        {
            static constexpr double MOST = 9e7; // Voxels, one byte for each
            int n;
            Corner from, to;
            std::vector<uint8_t> v;
            Grid(int side, Corner a, Corner b) : n(side), from(a), to(b)
            {
                double all = 1;
                for (size_t k = 0; k < 3; ++k)
                    from[k] = std::clamp(from[k], 0, n), to[k] = std::clamp(to[k], from[k], n), all *= to[k] - from[k];
                if (all > MOST)
                    throw std::runtime_error("This is too large for that with voxels so small.");
                v.resize(static_cast<size_t>(all));
            }
            explicit Grid(int side) : Grid(side, {0, 0, 0}, {side, side, side}) {}
            /// The model, and this much room around it
            explicit Grid(const VoxDag &tree, int room = 0) : Grid(static_cast<int>(tree.size()), around(tree.box(), room)) { fill(tree); }
            Grid(const VoxDag &tree, Corner a, Corner b) : Grid(static_cast<int>(tree.size()), a, b) { fill(tree); }
            Grid(int side, std::pair<Corner, Corner> box) : Grid(side, box.first, box.second) {}
            static std::pair<Corner, Corner> around(VoxDag::Box b, int room)
            {
                if (b.empty())
                    return {{0, 0, 0}, {0, 0, 0}};
                for (size_t k = 0; k < 3; ++k)
                    b.from[k] -= room, b.to[k] += room;
                return {b.from, b.to};
            }
            void fill(const VoxDag &tree)
            {
                tree.each([this](uint32_t x, uint32_t y, uint32_t z, Material m)
                {
                    if (in(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)))
                        at(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)) = static_cast<uint8_t>(m);
                });
            }
            bool in(int x, int y, int z) const { return x >= from[0] && y >= from[1] && z >= from[2] && x < to[0] && y < to[1] && z < to[2]; }
            size_t place(int x, int y, int z) const { return (static_cast<size_t>(z - from[2]) * static_cast<size_t>(to[1] - from[1]) + static_cast<size_t>(y - from[1])) * static_cast<size_t>(to[0] - from[0]) + static_cast<size_t>(x - from[0]); }
            uint8_t &at(int x, int y, int z) { return v[place(x, y, z)]; }
            uint8_t at(int x, int y, int z) const { return v[place(x, y, z)]; }
            uint8_t get(int x, int y, int z) const { return in(x, y, z) ? at(x, y, z) : uint8_t{0}; }
            VoxDag tree() const
            {
                uint32_t levels = 0;
                while ((1 << levels) < n)
                    ++levels;
                VoxDag out{levels};
                out.buildIn(from, to, [this](uint32_t x, uint32_t y, uint32_t z) -> Material { return at(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)); });
                return out;
            }
        };
        template <class F>
        void each(const Grid &g, F f)
        {
            for (int z = g.from[2]; z < g.to[2]; ++z)
                for (int y = g.from[1]; y < g.to[1]; ++y)
                    for (int x = g.from[0]; x < g.to[0]; ++x)
                        f(x, y, z);
        }
        constexpr std::array<std::array<int, 3>, 6> SIDES{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
    }

    Material closestMaterial(uint32_t color)
    {
        const int r = color & 255, g = color >> 8 & 255, b = color >> 16 & 255;
        Material best = 1;
        int64_t least = INT64_MAX;
        for (Material m = 1; m < MaterialCount; ++m)
        {
            if (m == Glass) // Can be seen through
                continue;
            const uint32_t c = MATERIAL_COLORS[m];
            const int R = static_cast<int>(c >> 16), G = c >> 8 & 255, B = c & 255, mean = (r + R) / 2;
            const int64_t off = (512 + mean) * static_cast<int64_t>(r - R) * (r - R) / 256 + 4 * (g - G) * (g - G) + (767 - mean) * static_cast<int64_t>(b - B) * (b - B) / 256;
            if (off < least)
                least = off, best = m;
        }
        return best;
    }

    VoxDag voxelize(const TriangleModel &model, const Voxelize &how, std::vector<std::array<double, 3>> *points)
    {
        const size_t many = model.places.size() / 9;
        if (!many || model.colors.size() < many)
            throw std::runtime_error("There is nothing in this model.");
        const int size = std::clamp(how.size, 4, 512);
        // The way it was up, and then turned
        const auto stood = [&](const auto *p)
        {
            std::array<double, 3> v{p[0], p[1], p[2]};
            if (how.up == 0) v = {-v[1], v[0], v[2]};
            if (how.up == 2) v = {v[0], v[2], -v[1]};
            for (int i = 0; i < (how.turn & 3); ++i) v = {-v[2], v[1], v[0]};
            return v;
        };
        std::array<double, 3> low{1e300, 1e300, 1e300}, high{-1e300, -1e300, -1e300};
        for (size_t i = 0; i < many * 3; ++i)
        {
            const auto v = stood(&model.places[i * 3]);
            for (int a = 0; a < 3; ++a)
            {
                if (!std::isfinite(v[a]))
                    throw std::runtime_error("This model has numbers in it that are not numbers.");
                low[a] = std::min(low[a], v[a]), high[a] = std::max(high[a], v[a]);
            }
        }
        const double longest = std::max({high[0] - low[0], high[1] - low[1], high[2] - low[2], 1e-12});
        int n = 16;
        while (n < size) n *= 2;
        n = std::max(n, 32);
        const double scale = size / longest * (1 - 1e-9);
        // In the middle, and on the lines between voxels where it can be
        const auto middle = [&](int a) { const int wide = static_cast<int>(std::lround((high[a] - low[a]) * scale)); return n / 2 + (wide % 2) / 2.0 - (low[a] + high[a]) / 2 * scale; };
        const std::array<double, 3> shift{middle(0), -low[1] * scale, middle(2)};

        if (points)
            for (auto &p : *points)
            {
                p = stood(p.data());
                for (int a = 0; a < 3; ++a)
                    p[a] = p[a] * scale + shift[a];
            }
        Corner first_, last_;
        for (size_t a = 0; a < 3; ++a)
            first_[a] = static_cast<int>(std::floor(low[a] * scale + shift[a])) - 1, last_[a] = static_cast<int>(std::ceil(high[a] * scale + shift[a])) + 1;
        Grid out{n, first_, last_};
        std::vector<uint8_t> near(out.v.size(), 255); // How far the middle of each is from the triangle it took its colour from
        std::vector<uint8_t> sure; // What the first way found
        const auto mark = [&](size_t t, const std::array<double, 3> &p, double u, double v, bool only)
        {
            int c[3];
            for (int a = 0; a < 3; ++a)
                c[a] = std::clamp(static_cast<int>(std::floor(p[a])), 0, n - 1);
            for (size_t a = 0; a < 3; ++a)
                c[a] = std::clamp(c[a], out.from[a], out.to[a] - 1);
            const size_t at = out.place(c[0], c[1], c[2]);
            const double off = std::pow(p[0] - c[0] - 0.5, 2) + std::pow(p[1] - c[1] - 0.5, 2) + std::pow(p[2] - c[2] - 0.5, 2);
            if (only)
                for (int k = -1; k <= 1; ++k)
                    for (int j = -1; j <= 1; ++j)
                        for (int i = -1; i <= 1; ++i)
                            if (out.in(c[0] + i, c[1] + j, c[2] + k) && sure[out.place(c[0] + i, c[1] + j, c[2] + k)])
                                return; // Near enough to something
            const auto far = static_cast<uint8_t>(std::min(254.0, off * 254));
            if (far >= near[at])
                return;
            near[at] = far;
            uint32_t color = model.colors[t];
            if (how.numbered)
            {
                out.v[at] = static_cast<uint8_t>(color);
                return;
            }
            const int which = t < model.pictures.size() ? model.pictures[t] : -1;
            if (which >= 0 && which < static_cast<int>(model.all.size()) && model.onPicture.size() >= (t + 1) * 6)
            {
                const auto &picture = model.all[static_cast<size_t>(which)];
                const float *w = &model.onPicture[t * 6];
                double s = w[0] + (w[2] - w[0]) * u + (w[4] - w[0]) * v, r = w[1] + (w[3] - w[1]) * u + (w[5] - w[1]) * v;
                s -= std::floor(s), r -= std::floor(r);
                if (picture.wide > 0 && picture.tall > 0 && std::isfinite(s) && std::isfinite(r))
                {
                    const uint32_t pixel = picture.pixels[static_cast<size_t>(std::min(picture.tall - 1, static_cast<int>(r * picture.tall))) * picture.wide + std::min(picture.wide - 1, static_cast<int>(s * picture.wide))];
                    uint32_t both = 0;
                    for (int i = 0; i < 24; i += 8)
                        both |= ((pixel >> i & 255) * (color >> i & 255) / 255) << i;
                    color = both;
                }
            }
            out.v[at] = static_cast<uint8_t>(closestMaterial(color));
        };
        // Lines through the middles of all voxels, along each axis. Wherever one meets a triangle, that
        // voxel is part of the surface. So nothing can get from one side of it to the other unseen.
        const auto corners = [&](size_t t)
        {
            std::array<std::array<double, 3>, 3> p;
            for (size_t i = 0; i < 3; ++i)
            {
                p[i] = stood(&model.places[t * 9 + i * 3]);
                for (int a = 0; a < 3; ++a)
                    p[i][a] = p[i][a] * scale + shift[a];
            }
            return p;
        };
        for (size_t t = 0; t < many; ++t)
        {
            const auto p = corners(t);
            for (int a = 0; a < 3; ++a)
            {
                const int b = (a + 1) % 3, c = (a + 2) % 3;
                const double bx = p[1][b] - p[0][b], by = p[1][c] - p[0][c], cx = p[2][b] - p[0][b], cy = p[2][c] - p[0][c], area = bx * cy - by * cx;
                if (std::abs(area) < 1e-12)
                    continue;
                const auto first = [&](int axis) { return std::max(0, static_cast<int>(std::ceil(std::min({p[0][axis], p[1][axis], p[2][axis]}) - 0.5))); };
                const auto last = [&](int axis) { return std::min(n - 1, static_cast<int>(std::floor(std::max({p[0][axis], p[1][axis], p[2][axis]}) - 0.5))); };
                for (int j = first(c); j <= last(c); ++j)
                    for (int i = first(b); i <= last(b); ++i)
                    {
                        const double dx = i + 0.5 - p[0][b], dy = j + 0.5 - p[0][c], u = (dx * cy - dy * cx) / area, v = (bx * dy - by * dx) / area;
                        if (u < -1e-9 || v < -1e-9 || u + v > 1 + 1e-9)
                            continue;
                        std::array<double, 3> at;
                        at[b] = i + 0.5, at[c] = j + 0.5, at[a] = p[0][a] + (p[1][a] - p[0][a]) * u + (p[2][a] - p[0][a]) * v;
                        mark(t, at, u, v, false);
                    }
            }
        }
        sure = out.v;
        // What is thinner than a voxel can slip between all of the lines. Follow the edges for those.
        for (size_t t = 0; t < many; ++t)
        {
            const auto p = corners(t);
            for (int e = 0; e < 3; ++e)
            {
                const auto &a = p[static_cast<size_t>(e)], &b = p[static_cast<size_t>((e + 1) % 3)];
                const int steps = static_cast<int>(std::ceil(std::sqrt(std::pow(a[0] - b[0], 2) + std::pow(a[1] - b[1], 2) + std::pow(a[2] - b[2], 2)) / 0.9)) + 1;
                for (int i = 0; i <= steps; ++i)
                {
                    const double k = static_cast<double>(i) / steps;
                    const double u = e == 0 ? k : e == 1 ? 1 - k : 0, v = e == 0 ? 0 : e == 1 ? k : 1 - k;
                    mark(t, {a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k, a[2] + (b[2] - a[2]) * k}, u, v, true);
                }
            }
        }
        if (how.solid)
        {
            // Outside is whatever can be reached from the edge of the box
            const int mx = out.to[0] - out.from[0] + 2, my = out.to[1] - out.from[1] + 2, mz = out.to[2] - out.from[2] + 2;
            std::vector<uint8_t> outside(static_cast<size_t>(mx) * my * mz);
            std::vector<std::array<int16_t, 3>> go{{0, 0, 0}};
            const auto place = [&](int x, int y, int z) { return (static_cast<size_t>(z) * my + y) * mx + x; };
            outside[0] = 1;
            while (!go.empty())
            {
                const auto c = go.back();
                go.pop_back();
                for (const auto &s : SIDES)
                {
                    const int x = c[0] + s[0], y = c[1] + s[1], z = c[2] + s[2];
                    if (x < 0 || y < 0 || z < 0 || x >= mx || y >= my || z >= mz || outside[place(x, y, z)] || out.get(x - 1 + out.from[0], y - 1 + out.from[1], z - 1 + out.from[2]))
                        continue;
                    outside[place(x, y, z)] = 1;
                    go.push_back({static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(z)});
                }
            }
            // The inside takes after the surface, one layer after the other
            std::vector<std::array<int, 3>> layer, next;
            each(out, [&](int x, int y, int z) { if (out.at(x, y, z)) layer.push_back({x, y, z}); });
            while (!layer.empty())
            {
                next.clear();
                for (const auto &c : layer)
                    for (const auto &s : SIDES)
                    {
                        const int x = c[0] + s[0], y = c[1] + s[1], z = c[2] + s[2];
                        if (!out.in(x, y, z) || out.at(x, y, z) || outside[place(x + 1 - out.from[0], y + 1 - out.from[1], z + 1 - out.from[2])])
                            continue;
                        out.at(x, y, z) = out.at(c[0], c[1], c[2]);
                        next.push_back({x, y, z});
                    }
                std::swap(layer, next);
            }
        }
        return out.tree();
    }

    bool Cutter::has(double x, double y, double z) const
    {
        x -= at[0], y -= at[1], z -= at[2];
        if (turn != 0)
        {
            const double c = std::cos(turn * M_PI / 180), s = std::sin(turn * M_PI / 180), u = x * c + z * s;
            z = z * c - x * s, x = u;
        }
        if (tilt != 0)
        {
            const double c = std::cos(tilt * M_PI / 180), s = std::sin(tilt * M_PI / 180), u = x * c + y * s;
            y = y * c - x * s, x = u;
        }
        x /= size[0], y /= size[1], z /= size[2]; // Now it is one wide, from -0.5 to 0.5
        if (x < -0.5 || y < -0.5 || z < -0.5 || x >= 0.5 || y >= 0.5 || z >= 0.5)
            return false;
        switch (shape)
        {
        case Box: return true;
        case Ball: return x * x + y * y + z * z < 0.25;
        case Tube: return x * x + z * z < 0.25;
        case Cone: return std::sqrt(x * x + z * z) < (0.5 - y) / 2;
        case Wedge: return y < x;
        case Model:
        {
            const double n = model->size();
            return model->get(static_cast<uint32_t>((x + 0.5) * n), static_cast<uint32_t>((y + 0.5) * n), static_cast<uint32_t>((z + 0.5) * n)) != 0;
        }
        }
        return false;
    }

    namespace
    {
        // Where a cutter may reach
        VoxDag::Box reach(const Cutter &c, int n)
        {
            VoxDag::Box b;
            const double r = std::sqrt(c.size[0] * c.size[0] + c.size[1] * c.size[1] + c.size[2] * c.size[2]) / 2 + 1;
            for (size_t a = 0; a < 3; ++a)
                b.from[a] = std::clamp(static_cast<int>(std::floor(c.at[a] - r)), 0, n), b.to[a] = std::clamp(static_cast<int>(std::ceil(c.at[a] + r)), 0, n);
            return b;
        }
        // The voxels in a cutter, as a tree. All shapes but a model have no hollows, so a cube with all of its corners in one is in it.
        VoxDag within(const Cutter &c, uint32_t levels)
        {
            VoxDag out{levels};
            const VoxDag::Box b = reach(c, static_cast<int>(out.size()));
            const auto has = [&](double x, double y, double z) { return c.has(x + 0.5, y + 0.5, z + 0.5); };
            const auto fill = [&](const auto &self, int x, int y, int z, int size) -> void
            {
                const int at[3]{x, y, z};
                for (size_t a = 0; a < 3; ++a)
                    if (at[a] >= b.to[a] || at[a] + size <= b.from[a])
                        return;
                bool all = c.shape != Cutter::Model || size == 1;
                const int l = size - 1;
                for (int i = 0; all && i < 8; ++i)
                    all = has(x + (i & 1) * l, y + (i >> 1 & 1) * l, z + (i >> 2) * l);
                if (all)
                {
                    out.edit(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z), static_cast<uint32_t>(size), VoxDag::Edit::Add, 1);
                    return;
                }
                if (size == 1)
                    return;
                // A ball around the cube that doesn't reach the ball around the cutter has nothing of it
                const double h = size / 2.0, far = std::hypot(std::hypot(x + h - c.at[0], y + h - c.at[1]), z + h - c.at[2]);
                if (far > h * 1.7321 + std::sqrt(c.size[0] * c.size[0] + c.size[1] * c.size[1] + c.size[2] * c.size[2]) / 2 + 1)
                    return;
                for (int i = 0; i < 8; ++i)
                    self(self, x + (i & 1) * size / 2, y + (i >> 1 & 1) * size / 2, z + (i >> 2) * size / 2, size / 2);
            };
            fill(fill, 0, 0, 0, static_cast<int>(out.size()));
            out.compact();
            return out;
        }
        constexpr auto SOME = [](Material m) { return m != 0; };
        constexpr auto NONE = [](Material m) { return m == 0; };
    }

    VoxDag cut(const VoxDag &tree, const Cutter &cutter, Cut how, Material material, VoxDag *off)
    {
        const VoxDag in = within(cutter, tree.levels());
        if (how == Cut::Fill)
        {
            VoxDag out = tree;
            out.addUnder(in.allOf(material));
            return out;
        }
        if (how == Cut::Paint)
        {
            VoxDag out = tree.where(in, SOME).allOf(material);
            out.addUnder(tree);
            return out;
        }
        VoxDag inside = tree.where(in, SOME), rest = tree.where(in, NONE);
        if (how == Cut::Keep)
            std::swap(inside, rest);
        if (off)
            *off = inside;
        return rest;
    }
    VoxDag showCut(const VoxDag &tree, const Cutter &cutter)
    {
        const VoxDag in = within(cutter, tree.levels());
        VoxDag shown = tree.where(in, SOME).allOf(SeedCube);
        // Its skin, and most of that left out. The dots are as large as ever, however small the voxels are.
        const int big = std::max(1, static_cast<int>(tree.size()) / 128);
        const VoxDag::Box b = in.box();
        VoxDag skin{tree.levels()};
        const auto has = [&](int x, int y, int z) { return cutter.has(x + 0.5, y + 0.5, z + 0.5); };
        if (!b.empty())
            for (int z = b.from[2] / big * big; z < b.to[2]; z += big)
                for (int y = b.from[1] / big * big; y < b.to[1]; y += big)
                    for (int x = b.from[0] / big * big; x < b.to[0]; x += big)
                    {
                        if ((x + y * 2 + z * 3) / big % 5 || !has(x, y, z))
                            continue;
                        if (std::any_of(SIDES.begin(), SIDES.end(), [&](const auto &s) { return !has(x + s[0] * big, y + s[1] * big, z + s[2] * big); }))
                            skin.edit(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z), static_cast<uint32_t>(big), VoxDag::Edit::Add, Icing);
                    }
        shown.addUnder(tree);
        shown.addUnder(skin);
        return shown;
    }

    VoxDag join(const VoxDag &a, const VoxDag &b, int x, int y, int z, int turn)
    {
        const int n = static_cast<int>(a.size()), h = static_cast<int>(b.size());
        const auto moved = [&](int i, int k) // From its middle, in half voxels
        {
            int u = 2 * i + 1 - h, v = 2 * k + 1 - h;
            for (int t = 0; t < (turn & 3); ++t)
                std::tie(u, v) = std::pair{-v, u};
            return std::pair{(u + n - 1) / 2 + x, (v + n - 1) / 2 + z};
        };
        const VoxDag::Box box = b.box();
        VoxDag out = a;
        if (box.empty())
            return out;
        const auto one = moved(box.from[0], box.from[2]), two = moved(box.to[0] - 1, box.to[2] - 1);
        Grid g{n, {std::min(one.first, two.first), box.from[1] + y, std::min(one.second, two.second)}, {std::max(one.first, two.first) + 1, box.to[1] + y, std::max(one.second, two.second) + 1}};
        b.each([&](uint32_t i, uint32_t j, uint32_t k, Material m)
        {
            const auto [px, pz] = moved(static_cast<int>(i), static_cast<int>(k));
            if (const int py = static_cast<int>(j) + y; g.in(px, py, pz))
                g.at(px, py, pz) = static_cast<uint8_t>(m);
        });
        VoxDag over = g.tree();
        over.addUnder(out);
        return over;
    }
    VoxDag inBox(const VoxDag &tree, uint32_t levels)
    {
        if (levels == tree.levels())
            return tree;
        return join(VoxDag{levels}, tree, 0, 0, 0, 0);
    }
    VoxDag fitted(const VoxDag &tree, uint32_t least)
    {
        const VoxDag::Box b = tree.box();
        if (b.empty())
            return VoxDag{least};
        const int longest = std::max({b.to[0] - b.from[0], b.to[1] - b.from[1], b.to[2] - b.from[2]});
        while ((1 << least) < longest)
            ++least;
        const int n = 1 << least, sx = (n - (b.to[0] - b.from[0])) / 2 - b.from[0], sz = (n - (b.to[2] - b.from[2])) / 2 - b.from[2];
        const Grid g{tree};
        Grid out{n, {b.from[0] + sx, 0, b.from[2] + sz}, {b.to[0] + sx, b.to[1] - b.from[1], b.to[2] + sz}};
        out.v = g.v; // The same block, somewhere else
        return out.tree();
    }

    VoxDag grow(const VoxDag &tree, const Automaton &rule)
    {
        const int steps_ = std::clamp(rule.steps, 0, 200);
        Grid g = rule.birth & 1 ? Grid{tree, {0, 0, 0}, {static_cast<int>(tree.size()), static_cast<int>(tree.size()), static_cast<int>(tree.size())}} : Grid{tree, steps_ + 1};
        std::vector<uint8_t> around(g.v.size());
        std::vector<std::array<int, 3>> full;
        std::vector<std::pair<size_t, uint8_t>> changes;
        std::vector<std::array<int, 3>> beside;
        for (int k = -1; k <= 1; ++k)
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i)
                    if (const int off = i * i + j * j + k * k; off == 1 || (off && rule.corners))
                        beside.push_back({i, j, k});
        uint32_t chance = rule.seed * 2654435761u + 1;
        for (int step = 0; step < std::clamp(rule.steps, 0, 200); ++step)
        {
            full.clear();
            std::fill(around.begin(), around.end(), uint8_t{0});
            each(g, [&](int x, int y, int z) { if (g.at(x, y, z)) full.push_back({x, y, z}); });
            for (const auto &c : full)
                for (const auto &b : beside)
                    if (const int x = c[0] + b[0], y = c[1] + b[1], z = c[2] + b[2]; g.in(x, y, z))
                        ++around[g.place(x, y, z)];
            changes.clear();
            size_t at = 0;
            each(g, [&](int x, int y, int z)
            {
                const size_t i = at++;
                const bool on = g.v[i] != 0;
                if (!on && !around[i] && !(rule.birth & 1))
                    return;
                if (on)
                {
                    if (!(rule.stay >> around[i] & 1))
                        changes.emplace_back(i, uint8_t{0});
                    return;
                }
                if (!(rule.birth >> around[i] & 1))
                    return;
                if (rule.chance < 100)
                {
                    chance = chance * 1664525 + 1013904223;
                    if (static_cast<int>((chance >> 8) % 100) >= rule.chance)
                        return;
                }
                uint8_t m = static_cast<uint8_t>(rule.material);
                if (rule.material < 0)
                    m = static_cast<uint8_t>(CrystalFirst + step % 7);
                else if (!rule.material)
                { // Whatever there is most of
                    std::array<uint8_t, MaterialCount> count{};
                    int most = 0;
                    m = Cream;
                    for (const auto &b : beside)
                        if (const uint8_t k = g.get(x + b[0], y + b[1], z + b[2]); k && ++count[k] > most)
                            most = count[k], m = k;
                }
                changes.emplace_back(i, m);
            });
            if (changes.empty())
                break;
            for (const auto &[i, m] : changes)
                g.v[i] = m;
        }
        return g.tree();
    }

    // --- finding the words
    namespace
    {
        using Six = std::array<int, 6>; // x0 x1 y0 y1 z0 z1
        struct Row // So many boxes, each different from the last by the same amounts
        {
            int m;
            Six first, step{}, outer{};
            int count{1}, rows{1};
        };
        std::vector<Row> boxes(const Grid &g, std::array<int, 3> order)
        {
            std::vector<uint8_t> done(g.v.size());
            std::vector<Row> out;
            const int n = g.n;
            const auto place = [n](const std::array<int, 3> &p) { return (static_cast<size_t>(p[2]) * n + p[1]) * n + p[0]; };
            std::array<int, 3> p;
            for (p[order[2]] = 0; p[order[2]] < n; ++p[order[2]])
                for (p[order[1]] = 0; p[order[1]] < n; ++p[order[1]])
                    for (p[order[0]] = 0; p[order[0]] < n; ++p[order[0]])
                    {
                        const size_t at = place(p);
                        const uint8_t m = g.v[at];
                        if (!m || done[at])
                            continue;
                        std::array<int, 3> long_{1, 1, 1};
                        for (int a : order) // As far as it goes one way, then the next, then the last
                            for (;;)
                            {
                                if (p[a] + long_[a] >= n)
                                    break;
                                bool same = true;
                                std::array<int, 3> q;
                                const std::array<int, 3> from{a == 0 ? long_[0] : 0, a == 1 ? long_[1] : 0, a == 2 ? long_[2] : 0};
                                const std::array<int, 3> to{a == 0 ? long_[0] + 1 : long_[0], a == 1 ? long_[1] + 1 : long_[1], a == 2 ? long_[2] + 1 : long_[2]};
                                for (q[2] = from[2]; same && q[2] < to[2]; ++q[2])
                                    for (q[1] = from[1]; same && q[1] < to[1]; ++q[1])
                                        for (q[0] = from[0]; same && q[0] < to[0]; ++q[0])
                                        {
                                            const size_t k = place({p[0] + q[0], p[1] + q[1], p[2] + q[2]});
                                            same = g.v[k] == m && !done[k];
                                        }
                                if (!same)
                                    break;
                                ++long_[a];
                            }
                        for (int z = 0; z < long_[2]; ++z)
                            for (int y = 0; y < long_[1]; ++y)
                                for (int x = 0; x < long_[0]; ++x)
                                    done[place({p[0] + x, p[1] + y, p[2] + z})] = 1;
                        out.push_back({m, {p[0], p[0] + long_[0], p[1], p[1] + long_[1], p[2], p[2] + long_[2]}});
                        if (out.size() > 4000)
                            return {};
                    }
            return out;
        }
        // Finds those that follow each other in even steps. kind says which could belong together.
        template <class Key, class Kind, class Take>
        void follow(std::vector<Row> &all, Kind kind, Take take, int least)
        {
            std::map<Key, std::map<Six, size_t>> known;
            for (size_t i = 0; i < all.size(); ++i)
                known[kind(all[i])][all[i].first] = i;
            std::vector<char> used(all.size());
            std::vector<Row> out;
            for (auto &[key, some] : known)
                for (auto it = some.begin(); it != some.end(); ++it)
                {
                    if (used[it->second])
                        continue;
                    int best = 1;
                    Six step{};
                    int tries = 0;
                    for (auto other = std::next(it); other != some.end() && tries < 160; ++other)
                    {
                        if (used[other->second])
                            continue;
                        ++tries;
                        Six d, p = other->first;
                        for (int a = 0; a < 6; ++a)
                            d[a] = p[a] - it->first[a];
                        int count = 2;
                        for (;; ++count)
                        {
                            for (int a = 0; a < 6; ++a)
                                p[a] += d[a];
                            const auto next = some.find(p);
                            if (next == some.end() || used[next->second])
                                break;
                        }
                        if (count > best)
                            best = count, step = d;
                    }
                    Row row = all[it->second];
                    used[it->second] = 1;
                    if (best >= least)
                    {
                        Six p = it->first;
                        for (int i = 1; i < best; ++i)
                        {
                            for (int a = 0; a < 6; ++a)
                                p[a] += step[a];
                            used[some.at(p)] = 1;
                        }
                        take(row, step, best);
                    }
                    out.push_back(row);
                }
            all = std::move(out);
        }
        std::string words(std::vector<Row> all, int shift)
        {
            follow<int>(all, [](const Row &r) { return r.m; }, [](Row &r, const Six &d, int n) { r.step = d, r.count = n; }, 3);
            using Long = std::array<int, 8>;
            follow<Long>(all, [](const Row &r) { return Long{r.m, r.count, r.step[0], r.step[1], r.step[2], r.step[3], r.step[4], r.step[5]}; },
                         [](Row &r, const Six &d, int n) { r.outer = d, r.rows = n; }, 3);
            const auto &names = Recipe::materials();
            const auto line = [&](const Row &r)
            {
                std::string out = "box";
                for (int a = 0; a < 3; ++a)
                {
                    const auto side = [&](int k)
                    {
                        const int from = r.first[k] - (a == 1 ? 0 : shift);
                        std::string s;
                        const auto add = [&](int much, const char *what)
                        {
                            if (!much)
                                return;
                            if (much > 0 && !s.empty())
                                s += '+';
                            if (much < 0)
                                s += '-', much = -much;
                            s += what;
                            if (much != 1)
                                s += "*" + std::to_string(much);
                        };
                        if (from)
                            s = std::to_string(from);
                        add(r.outer[k], "j"), add(r.step[k], "i");
                        return s.empty() ? std::string("0") : s;
                    };
                    const int lo = a * 2, hi = lo + 1;
                    out += " " + side(lo);
                    if (r.first[hi] - r.first[lo] != 1 || r.step[hi] != r.step[lo] || r.outer[hi] != r.outer[lo])
                        out += ":" + side(hi);
                }
                return out + " " + names[static_cast<size_t>(r.m)] + "\n";
            };
            // Whatever is repeated the same number of times can share its repeat
            std::map<std::pair<int, int>, std::string> loops;
            for (const Row &r : all)
                loops[{r.rows, r.count}] += line(r);
            std::string out;
            for (const auto &[many, inside] : loops)
            {
                if (many.first > 1) out += "repeat j 0:" + std::to_string(many.first) + "\n";
                if (many.second > 1) out += "repeat i 0:" + std::to_string(many.second) + "\n";
                out += inside;
                if (many.second > 1) out += "end\n";
                if (many.first > 1) out += "end\n";
            }
            return out;
        }
    }

    std::string describe(const VoxDag &tree, const std::string &name, bool asShape)
    {
        if (tree.size() > 128)
            return ""; // Words are for voxels of one size
        const VoxDag own = tree.size() < 16 ? inBox(tree, 4) : tree;
        const Grid g{own, {0, 0, 0}, {static_cast<int>(own.size()), static_cast<int>(own.size()), static_cast<int>(own.size())}};
        std::string best;
        for (const std::array<int, 3> order : {std::array<int, 3>{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}})
        {
            const auto all = boxes(g, order);
            if (all.empty())
                continue;
            const std::string now = words(all, 0);
            if (best.empty() || now.size() < best.size())
                best = now;
        }
        const std::string whole = "name " + name + "\nworld " + std::to_string(g.n) + "\n" + best;
        if (best.empty() || whole.size() > Recipe::LONGEST)
            return {};
        // It only counts if it gives the same thing back, voxel for voxel
        Recipe again{whole, 0};
        again.grow(again.steps());
        if (!again.good())
            return {};
        bool same = true;
        each(g, [&](int x, int y, int z) { same = same && again.get(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z)) == g.at(x, y, z); });
        if (!same)
            return {};
        if (!asShape)
            return whole;
        // Around its own middle, to be put anywhere
        std::string shape;
        for (const std::array<int, 3> order : {std::array<int, 3>{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}})
            if (const std::string now = words(boxes(g, order), g.n / 2); shape.empty() || now.size() < shape.size())
                shape = now;
        return "make " + name + "\n" + shape + "end\n";
    }
}
