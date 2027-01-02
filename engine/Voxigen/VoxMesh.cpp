#include "include/VoxMesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace voxigen
{
    static bool g_soft{false};
    void softMeshes(bool soft) { g_soft = soft; }
    bool softMeshes() { return g_soft; }

    namespace
    {
        // Knows for every corner the way the surface faces there, and how far it is from where the surface would be if it
        // were smooth. full(x, y, z) says whether there is something in a cell, from -1 to n. At the sides of a block only
        // the cells right next to a corner count, because its neighbour can't see further. So both find the same.
        template <class Full>
        struct Corners
        {
            int n, step;
            bool block; ///< Part of something larger, or whole
            Full full;
            std::vector<std::array<uint8_t, 4>> known = std::vector<std::array<uint8_t, 4>>(g_soft ? static_cast<size_t>(n + 1) * (n + 1) * (n + 1) : 0);

            // What goes into a vertex, and 1 if it is in the middle of something flat
            const std::array<uint8_t, 4> &at(const int p[3])
            {
                auto &k = known[(static_cast<size_t>(p[2]) * (n + 1) + p[1]) * (n + 1) + p[0]];
                if (k[0]) return k;
                double w[3][4];
                for (int a = 0; a < 3; ++a)
                {
                    const bool edge = block && (p[a] == 0 || p[a] == n);
                    w[a][0] = w[a][3] = edge ? 0 : 0.125, w[a][1] = w[a][2] = edge ? 0.5 : 0.375;
                }
                double in{0}, g[3]{};
                for (int z = 0; z < 4; ++z)
                    for (int y = 0; y < 4; ++y)
                        for (int x = 0; x < 4; ++x)
                        {
                            const double much = w[0][x] * w[1][y] * w[2][z];
                            if (much == 0 || !full(p[0] + x - 2, p[1] + y - 2, p[2] + z - 2)) continue;
                            in += much;
                            g[0] += much * (x < 2 ? 1 : -1) * (x == 0 || x == 3 ? 1.5 : 1);
                            g[1] += much * (y < 2 ? 1 : -1) * (y == 0 || y == 3 ? 1.5 : 1);
                            g[2] += much * (z < 2 ? 1 : -1) * (z == 0 || z == 3 ? 1.5 : 1);
                        }
                const double long_ = std::sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
                k = {128, 128, 128, 0};
                if (long_ <= 0.08) return k;
                const double off = std::clamp((in - 0.5) / std::max(0.35, long_), -0.6, 0.5);
                const bool level = in == 0.5 && (g[0] != 0) + (g[1] != 0) + (g[2] != 0) == 1;
                // Bodies are round over more than a few voxels, so which way they face is looked at from a little further away
                if (!block && !level)
                {
                    double far[3]{};
                    for (int z = -4; z < 4; ++z)
                        for (int y = -4; y < 4; ++y)
                            for (int x = -4; x < 4; ++x)
                            {
                                const double at[3]{x + 0.5, y + 0.5, z + 0.5}, d = at[0] * at[0] + at[1] * at[1] + at[2] * at[2];
                                if (d > 17 || !full(p[0] + x, p[1] + y, p[2] + z)) continue;
                                for (int c = 0; c < 3; ++c) far[c] -= at[c] * (18 - d);
                            }
                    const double l = std::sqrt(far[0] * far[0] + far[1] * far[1] + far[2] * far[2]);
                    // Something thin has two sides, which only a close look can tell apart
                    if (l > 60 && far[0] * g[0] + far[1] * g[1] + far[2] * g[2] > 0.5 * l * long_) for (int c = 0; c < 3; ++c) g[c] = far[c];
                }
                const double all = std::abs(g[0]) + std::abs(g[1]) + std::abs(g[2]);
                double a = g[0] / all, b = g[1] / all;
                if (g[2] < 0)
                {
                    const double c = (1 - std::abs(b)) * (a < 0 ? -1 : 1);
                    b = (1 - std::abs(a)) * (b < 0 ? -1 : 1), a = c;
                }
                k = {static_cast<uint8_t>(std::clamp(128.0 + std::round(off * step * 12), 1.0, 255.0)),
                     static_cast<uint8_t>(std::round((a + 1) * 127.0) + 1), static_cast<uint8_t>(std::round((b + 1) * 127.0) + 1),
                     static_cast<uint8_t>(level)};
                return k;
            }
            // Whether none of the corners of a face move. Such faces can still be joined
            bool flat(int d, int side, int slice, int a, int b)
            {
                int p[3];
                p[d] = slice + 1 - side;
                for (int c = 0; c < 4; ++c)
                {
                    p[(d + 1) % 3] = a + (c & 1), p[(d + 2) % 3] = b + (c >> 1);
                    if (!at(p)[3]) return false;
                }
                return true;
            }
            void write(std::vector<MeshVertex> &vertices)
            {
                for (auto &v : vertices)
                {
                    const int p[3]{v.x / step, v.y / step, v.z / step};
                    const auto &k = at(p);
                    v.soft[0] = k[0], v.soft[1] = k[1], v.soft[2] = k[2];
                }
            }
        };

        // Faces of the same material side by side become one rectangle. seen(d, side, slice, mask) fills
        // the mask with the faces of a slice that can be seen, n by n, and says whether there are any.
        // If corners can move, only flat ones are joined.
        template <class M, class Seen, class Soft>
        std::vector<MeshVertex> rectangles(int n, uint32_t step, std::vector<M> &mask, Seen seen, Soft &soft)
        {
            std::vector<MeshVertex> vertices;
            for (int d = 0; d < 3; ++d)
            {
                const int u = (d + 1) % 3, v = (d + 2) % 3; // u cross v points along +d
                for (int side = 0; side < 2; ++side)
                    for (int slice = 0; slice < n; ++slice)
                    {
                        if (!seen(d, side, slice))
                            continue;
                        for (int b = 0; b < n; ++b)
                            for (int a = 0; a < n;)
                            {
                                const Material material = mask[b * n + a];
                                if (!material)
                                {
                                    ++a;
                                    continue;
                                }
                                int width{1}, height{1};
                                const auto joins = [&](int i, int j) { return !g_soft || soft.flat(d, side, slice, i, j); };
                                const bool whole = joins(a, b);
                                while (whole && a + width < n && mask[b * n + a + width] == material && joins(a + width, b))
                                    ++width;
                                for (bool same{whole}; same && b + height < n; ++height)
                                {
                                    for (int i = 0; same && i < width; ++i)
                                        same = mask[(b + height) * n + a + i] == material && joins(a + i, b + height);
                                    if (!same)
                                        break;
                                }
                                for (int j = 0; j < height; ++j)
                                    for (int i = 0; i < width; ++i)
                                        mask[(b + j) * n + a + i] = 0;

                                const int corners[4][2]{{0, 0}, {width, 0}, {width, height}, {0, height}};
                                for (int c = 0; c < 4; ++c)
                                {
                                    const int *corner = corners[side ? 3 - c : c];
                                    uint8_t at[3];
                                    at[d] = static_cast<uint8_t>((slice + 1 - side) * step);
                                    at[u] = static_cast<uint8_t>((a + corner[0]) * step);
                                    at[v] = static_cast<uint8_t>((b + corner[1]) * step);
                                    vertices.push_back({at[0], at[1], at[2], static_cast<uint8_t>(d * 2 + side),
                                                        static_cast<uint8_t>(material), {}});
                                }
                                a += width;
                            }
                    }
            }
            return vertices;
        }
    }

    std::vector<MeshVertex> meshTree(const VoxDag &tree, uint32_t step,
                                     const std::function<bool(int, int, int)> &hidden, bool block)
    {
        if (tree.size() > 128)
            throw std::invalid_argument("A mesh vertex can only reach 128 voxels.");
        const std::vector<Material> grid = tree.grid(step);
        const int n = static_cast<int>(tree.size() / step);
        const int stride[3]{1, n, n * n};
        std::vector<Material> mask(static_cast<size_t>(n) * n);
        auto full = [&](int x, int y, int z)
        {
            if (x >= 0 && y >= 0 && z >= 0 && x < n && y < n && z < n) return grid[x + y * stride[1] + z * stride[2]] != 0;
            if (block) x = std::clamp(x, 0, n - 1), y = std::clamp(y, 0, n - 1), z = std::clamp(z, 0, n - 1); // As if it went on like that
            else return hidden && hidden(x * static_cast<int>(step), y * static_cast<int>(step), z * static_cast<int>(step));
            return grid[x + y * stride[1] + z * stride[2]] != 0;
        };
        Corners<decltype(full)> soft{n, static_cast<int>(step), block, full};
        auto out = rectangles(n, step, mask, [&](int d, int side, int slice)
        {
            const int u = (d + 1) % 3, v = (d + 2) % 3, next = side ? slice - 1 : slice + 1;
            const bool inside = next >= 0 && next < n;
            bool any{false};
            for (int b = 0; b < n; ++b)
                for (int a = 0; a < n; ++a)
                {
                    const int flat = a * stride[u] + b * stride[v];
                    Material material = grid[flat + slice * stride[d]];
                    if (material && inside && grid[flat + next * stride[d]])
                        material = 0;
                    else if (material && !inside && hidden)
                    {
                        int at[3];
                        at[d] = next * static_cast<int>(step);
                        at[u] = a * static_cast<int>(step);
                        at[v] = b * static_cast<int>(step);
                        if (hidden(at[0], at[1], at[2]))
                            material = 0;
                    }
                    mask[b * n + a] = material;
                    any = any || material;
                }
            return any;
        }, soft);
        if (g_soft) soft.write(out);
        return out;
    }

    std::vector<MeshVertex> meshGrid(const std::vector<uint8_t> &grid, int n)
    {
        const int m = n + 2;
        const int stride[3]{1, m, m * m};
        std::vector<uint8_t> mask(static_cast<size_t>(n) * n);
        auto full = [&](int x, int y, int z) { return grid[static_cast<size_t>((z + 1) * m + y + 1) * m + x + 1] != 0; };
        Corners<decltype(full)> soft{n, 1, true, full};
        auto out = rectangles(n, 1, mask, [&](int d, int side, int slice)
        {
            const int su = stride[(d + 1) % 3], sv = stride[(d + 2) % 3], there = side ? -stride[d] : stride[d];
            const uint8_t *corner = grid.data() + stride[0] + stride[1] + stride[2] + slice * stride[d];
            unsigned any{0};
            for (int b = 0; b < n; ++b)
            {
                const uint8_t *at = corner + b * sv;
                uint8_t *to = mask.data() + b * n;
                for (int a = 0; a < n; ++a, at += su)
                    any |= to[a] = at[there] ? uint8_t{0} : *at;
            }
            return any != 0;
        }, soft);
        if (g_soft) soft.write(out);
        return out;
    }
}
