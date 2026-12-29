#include "include/VoxShell.hpp"

#include <algorithm>
#include <map>

namespace voxigen
{
    namespace
    {
        // How far it is to the nearest place that is 0, squared, along one line (Felzenszwalb and Huttenlocher)
        void nearest(float *f, int n, int stride, std::vector<double> &g, std::vector<int> &v, std::vector<double> &z)
        {
            g.resize(static_cast<size_t>(n)), v.resize(static_cast<size_t>(n)), z.resize(static_cast<size_t>(n) + 1);
            for (int i = 0; i < n; ++i) g[static_cast<size_t>(i)] = f[i * stride];
            int k = 0;
            v[0] = 0, z[0] = -1e20, z[1] = 1e20;
            const auto at = [&](int q) { return g[static_cast<size_t>(q)] + static_cast<double>(q) * q; };
            for (int q = 1; q < n; ++q)
            {
                double s = (at(q) - at(v[static_cast<size_t>(k)])) / (2.0 * (q - v[static_cast<size_t>(k)]));
                while (s <= z[static_cast<size_t>(k)])
                    --k, s = (at(q) - at(v[static_cast<size_t>(k)])) / (2.0 * (q - v[static_cast<size_t>(k)]));
                ++k, v[static_cast<size_t>(k)] = q, z[static_cast<size_t>(k)] = s, z[static_cast<size_t>(k) + 1] = 1e20;
            }
            k = 0;
            for (int q = 0; q < n; ++q)
            {
                while (z[static_cast<size_t>(k) + 1] < q) ++k;
                const double d = q - v[static_cast<size_t>(k)];
                f[q * stride] = static_cast<float>(d * d + g[static_cast<size_t>(v[static_cast<size_t>(k)])]);
            }
        }
        void nearest(std::vector<float> &f, const std::array<int, 3> &n)
        {
            std::vector<double> g, z;
            std::vector<int> v;
            for (int c = 0; c < n[2]; ++c)
                for (int b = 0; b < n[1]; ++b) nearest(&f[static_cast<size_t>((c * n[1] + b) * n[0])], n[0], 1, g, v, z);
            for (int c = 0; c < n[2]; ++c)
                for (int a = 0; a < n[0]; ++a) nearest(&f[static_cast<size_t>(c * n[1] * n[0] + a)], n[1], n[0], g, v, z);
            for (int b = 0; b < n[1]; ++b)
                for (int a = 0; a < n[0]; ++a) nearest(&f[static_cast<size_t>(b * n[0] + a)], n[2], n[0] * n[1], g, v, z);
        }
    }

    std::shared_ptr<const Shell> Shell::of(const VoxDag &voxels, double scale, int most)
    {
        const auto box = voxels.box();
        if (box.empty()) return nullptr;
        auto out = std::make_shared<Shell>();
        std::array<int, 3> from{}, wide{};
        for (size_t d = 0; d < 3; ++d) from[d] = static_cast<int>(box.from[d]), wide[d] = static_cast<int>(box.to[d]) - from[d];
        const int step = (std::max({wide[0], wide[1], wide[2]}) + most - 1) / most;
        out->cell = step * scale, out->round = scale / 2;
        const int pad = std::max(2, static_cast<int>(std::ceil(1.5 / out->cell)) + 1); // Room around it, to know the way out before anything is in
        for (size_t d = 0; d < 3; ++d) out->many[d] = (wide[d] + step - 1) / step + 2 * pad;
        const auto &n = out->many;
        const auto cell = [&](int a, int b, int c) { return static_cast<size_t>((c * n[1] + b) * n[0] + a); };
        std::vector<int> count(static_cast<size_t>(n[0] * n[1] * n[2]));
        const int side = static_cast<int>(voxels.size());
        std::vector<std::array<int, 3>> shell; // Voxels that can be seen
        const auto full = [&](int x, int y, int z) { return x >= 0 && y >= 0 && z >= 0 && x < side && y < side && z < side && voxels.get(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z)); };
        Vec3 sum;
        size_t all = 0;
        voxels.each([&](uint32_t x_, uint32_t y_, uint32_t z_, Material)
        {
            const int x = static_cast<int>(x_), y = static_cast<int>(y_), z = static_cast<int>(z_);
            ++count[cell((x - from[0]) / step + pad, (y - from[1]) / step + pad, (z - from[2]) / step + pad)];
            if (!full(x + 1, y, z) || !full(x - 1, y, z) || !full(x, y + 1, z) || !full(x, y - 1, z) || !full(x, y, z + 1) || !full(x, y, z - 1)) shell.push_back({x, y, z});
            sum = sum + Vec3{x + 0.5, y + 0.5, z + 0.5}, ++all;
        });
        out->low = Vec3{from[0] + (0.5 - pad) * step, from[1] + (0.5 - pad) * step, from[2] + (0.5 - pad) * step} * scale;
        std::vector<float> in(count.size()), off(count.size());
        for (size_t i = 0; i < count.size(); ++i)
        {
            const bool is = count[i] * 4 >= step * step * step;
            in[i] = is ? 1e9f : 0, off[i] = is ? 0 : 1e9f;
        }
        nearest(in, n), nearest(off, n);
        out->deep.resize(count.size());
        for (size_t i = 0; i < count.size(); ++i)
            out->deep[i] = static_cast<float>((in[i] > 0 ? std::sqrt(in[i]) - 0.5 : 0.5 - std::sqrt(std::min(off[i], 1e6f))) * out->cell);
        // Of the voxels in each cube the one that sticks out the most, with cubes as small as there may be points
        out->middle = sum * (scale / static_cast<double>(all));
        for (const auto &s : shell) out->reach = std::max(out->reach, length(Vec3{s[0] + 0.5, s[1] + 0.5, s[2] + 0.5} * scale - out->middle) + scale);
        std::map<std::array<int, 3>, std::pair<double, Vec3>> best;
        for (int cube = 1; best.empty() || best.size() > POINTS; cube += 1 + cube / 6)
        {
            best.clear();
            for (const auto &s : shell)
            {
                const Vec3 at = Vec3{s[0] + 0.5, s[1] + 0.5, s[2] + 0.5} * scale;
                const Vec3 d = at - out->middle;
                const double far = std::abs(d.x) + std::abs(d.y) + std::abs(d.z);
                auto &b = best[{(s[0] - from[0]) / cube, (s[1] - from[1]) / cube, (s[2] - from[2]) / cube}];
                if (b.first <= far) b = {far, at};
            }
        }
        for (const auto &[where, b] : best) out->points.push_back(b.second);
        return out;
    }

    std::shared_ptr<const Shell> Shell::times(double k) const
    {
        auto out = std::make_shared<Shell>(*this);
        out->low = low * k, out->cell *= k, out->round *= k, out->middle = middle * k, out->reach *= k;
        for (float &d : out->deep) d *= static_cast<float>(k);
        for (Vec3 &p : out->points) p = p * k;
        return out;
    }
    double Shell::feel(Vec3 at, Vec3 *way) const
    {
        const double x = (at.x - low.x) / cell, y = (at.y - low.y) / cell, z = (at.z - low.z) / cell;
        if (!(x >= 0 && y >= 0 && z >= 0 && x < many[0] - 1 && y < many[1] - 1 && z < many[2] - 1)) return -1e9;
        const int a = static_cast<int>(x), b = static_cast<int>(y), c = static_cast<int>(z);
        const double u = x - a, v = y - b, w = z - c;
        const float *f = &deep[static_cast<size_t>((c * many[1] + b) * many[0] + a)];
        const int up = many[0], in = many[0] * many[1];
        const double f00 = f[0] + (f[1] - f[0]) * u, f10 = f[up] + (f[up + 1] - f[up]) * u, f01 = f[in] + (f[in + 1] - f[in]) * u, f11 = f[in + up] + (f[in + up + 1] - f[in + up]) * u;
        const double g0 = f00 + (f10 - f00) * v, g1 = f01 + (f11 - f01) * v;
        if (way)
        {
            const auto mix = [&](double p, double q, double r, double s) { return (p + (q - p) * v) * (1 - w) + (r + (s - r) * v) * w; };
            const Vec3 g{mix(f[1] - f[0], f[up + 1] - f[up], f[in + 1] - f[in], f[in + up + 1] - f[in + up]), (f10 - f00) * (1 - w) + (f11 - f01) * w, g1 - g0};
            const double far = length(g);
            *way = far > 1e-9 ? g * (-1 / far) : Vec3{0, 1, 0};
        }
        return g0 + (g1 - g0) * w;
    }
}
