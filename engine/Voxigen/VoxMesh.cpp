#include "include/VoxMesh.hpp"

#include <stdexcept>

namespace voxigen
{
    namespace
    {
        // Faces of the same material side by side become one rectangle. seen(d, side, slice, mask) fills
        // the mask with the faces of a slice that can be seen, n by n, and says whether there are any.
        template <class M, class Seen>
        std::vector<MeshVertex> rectangles(int n, uint32_t step, std::vector<M> &mask, Seen seen)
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
                                while (a + width < n && mask[b * n + a + width] == material)
                                    ++width;
                                for (bool same{true}; b + height < n; ++height)
                                {
                                    for (int i = 0; same && i < width; ++i)
                                        same = mask[(b + height) * n + a + i] == material;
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
                                     const std::function<bool(int, int, int)> &hidden)
    {
        if (tree.size() > 128)
            throw std::invalid_argument("A mesh vertex can only reach 128 voxels.");
        const std::vector<Material> grid = tree.grid(step);
        const int n = static_cast<int>(tree.size() / step);
        const int stride[3]{1, n, n * n};
        std::vector<Material> mask(static_cast<size_t>(n) * n);
        return rectangles(n, step, mask, [&](int d, int side, int slice)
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
        });
    }

    std::vector<MeshVertex> meshGrid(const std::vector<uint8_t> &grid, int n)
    {
        const int m = n + 2;
        const int stride[3]{1, m, m * m};
        std::vector<uint8_t> mask(static_cast<size_t>(n) * n);
        return rectangles(n, 1, mask, [&](int d, int side, int slice)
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
        });
    }
}
