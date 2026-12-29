#include "include/VoxGrowth.hpp"

#include <algorithm>
#include <cmath>

namespace voxigen
{
    GrowthRule GrowthRule::fromCode(uint32_t code)
    {
        GrowthRule rule{0, 0};
        for (uint32_t neighbours = 0; neighbours <= 4; ++neighbours)
        {
            rule.birth |= (code >> (2 * neighbours) & 1u) << neighbours;
            rule.survive |= (code >> (2 * neighbours + 1) & 1u) << neighbours;
        }
        return rule;
    }

    VoxDag growCrystal(uint32_t levels, GrowthRule rule)
    {
        VoxDag world{levels};
        const uint32_t size = world.size();
        const uint32_t steps = size / 2; // One cell of growth per step reaches the edge
        const uint32_t stride = size + 2; // A border of empty cells saves bounds checks
        std::vector<uint8_t> layers(static_cast<size_t>(stride) * stride * steps, 0);
        auto cell = [&](uint32_t step, uint32_t x, uint32_t z) -> uint8_t &
        { return layers[(static_cast<size_t>(step) * stride + z + 1) * stride + x + 1]; };

        cell(0, size / 2, size / 2) = 1;
        for (uint32_t step = 1; step < steps; ++step)
            for (uint32_t z = 0; z < size; ++z)
                for (uint32_t x = 0; x < size; ++x)
                {
                    const uint8_t *here = &cell(step - 1, x, z);
                    uint32_t neighbours = here[-1] + here[1] +
                                          here[-static_cast<int64_t>(stride)] + here[stride];
                    cell(step, x, z) = ((*here ? rule.survive : rule.birth) >> neighbours) & 1u;
                }

        world.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
                    {
                        if (y >= steps)
                            return 0;
                        uint32_t step = steps - 1 - y; // The seed is the topmost layer
                        return cell(step, x, z) ? CrystalFirst + step * 7 / steps : 0; });
        return world;
    }

    std::vector<std::vector<uint8_t>> runRule(uint8_t rule, std::vector<uint8_t> start, uint32_t rows)
    {
        const size_t width = start.size();
        std::vector<std::vector<uint8_t>> history{std::move(start)};
        while (history.size() < rows)
        {
            const std::vector<uint8_t> &now = history.back();
            std::vector<uint8_t> next(width);
            for (size_t i = 0; i < width; ++i)
            {
                uint32_t left = now[(i + width - 1) % width], right = now[(i + 1) % width];
                next[i] = rule >> (left << 2 | static_cast<uint32_t>(now[i]) << 1 | right) & 1u;
            }
            history.push_back(std::move(next));
        }
        return history;
    }

    VoxDag growRule(uint32_t levels, uint8_t rule)
    {
        VoxDag world{levels};
        const uint32_t size = world.size();
        const uint32_t height = std::max(1u, size / 64); // Low, so rows do not hide each other
        // Patterns spread one cell a step, so a ring this wide can't wrap round into view.
        const uint32_t margin = size;
        std::vector<uint8_t> start(size + 2 * margin, 0);
        start[margin + size / 2] = 1;
        const auto history = runRule(rule, start, size);
        world.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
                    {
                        if (y == 0)
                            return Cream;
                        return y <= height && history[z][margin + x] ? CrystalFirst + 1 + z * 6 / size : 0; });
        return world;
    }

    VoxDag growCake(uint32_t levels, CakeRecipe recipe)
    {
        VoxDag world{levels};
        const int size = static_cast<int>(world.size());
        // Everything is measured in a 128-voxel cake and scaled to the world.
        const double scale = 128.0 / size;
        constexpr int cell = 3, rows = 6, columns = 18, ring = 64;
        constexpr int layer = cell * rows, cream = 2, icing = 3, plate = 3;
        constexpr int body = 3 * layer + 2 * cream;
        constexpr double radius = columns * cell, coat = 2.5;

        // Where each layer starts. Only the rules decide what happens after that.
        std::vector<uint8_t> scrambled(ring, 0), spaced(ring, 0), striped(ring, 0);
        scrambled[ring / 2] = 1;
        scrambled = runRule(30, scrambled, 64 + recipe.seed * 7 % 512).back();
        const uint32_t gap = 12 + recipe.seed % 5;
        for (uint32_t i = 0; i < ring; ++i)
        {
            spaced[i] = i % gap == (9 + recipe.seed * 5) % gap;
            striped[i] = (i + recipe.seed) / 2 % 2;
        }
        const std::vector<std::vector<uint8_t>> layers[3]{
            runRule(recipe.top, scrambled, rows), runRule(recipe.middle, spaced, rows),
            runRule(recipe.bottom, striped, rows)};
        // The icing runs down the side as far as another row of Rule 30 says.
        const auto drips = runRule(30, scrambled, 6);

        world.build([&](uint32_t vx, uint32_t vy, uint32_t vz) -> Material
                    {
            const double x = (vx + 0.5) * scale - 64, z = (vz + 0.5) * scale - 64;
            const double y = (vy + 0.5) * scale;
            const double r = std::sqrt(x * x + z * z);
            if (y < plate)
                return r < 63 - (plate - y) * 1.5 ? Plate : 0;

            // Quarters disappear in turn, starting with the one facing the camera.
            const uint32_t quarter = x > 0 ? (z > 0 ? 0u : 3u) : (z > 0 ? 1u : 2u);
            if (quarter < recipe.eaten)
                return 0;

            const double up = y - plate;
            if (up >= body + icing)
            {
                const double above = up - body - icing;
                // The seed: one cell, where everything started. It sits on the last slice.
                if (std::abs(x - 24) < 5.5 && std::abs(z + 24) < 5.5 && above < 11)
                    return SeedCube;
                // Dollops of cream around the edge
                const double turn = std::atan2(z, x) / 6.283185307179586 * 12;
                const double off = (turn - std::floor(turn) - 0.5) * 6.283185307179586 / 12 * 47;
                const double out = r - 47;
                return above * above * 0.8 + off * off + out * out < 27 ? Cream : 0;
            }
            if (r >= radius + coat)
                return 0;
            if (up >= body)
                return Icing;
            if (r >= radius)
            {
                const int around = static_cast<int>((std::atan2(z, x) / 6.283185307179586 + 0.5) * 48) % 48;
                int length = 3;
                for (const auto &row : drips)
                    length += row[around] * 3;
                return body - up < length ? Icing : Cream;
            }

            const int down = static_cast<int>(body - up); // Time runs downwards
            const int which = std::min(2, down / (layer + cream));
            const int into = down - which * (layer + cream);
            if (into >= layer)
                return Cream;
            const bool full = layers[which][into / cell][static_cast<int>(r / cell)];
            return TopDark + which * 2 + full; });
        return world;
    }

    size_t growOnce(VoxDag &tree)
    {
        const std::vector<Material> grid = tree.grid();
        const int n = static_cast<int>(tree.size());
        auto at = [&](int x, int y, int z) -> Material
        { return x < 0 || y < 0 || z < 0 || x >= n || y >= n || z >= n ? 0 : grid[(static_cast<size_t>(z) * n + y) * n + x]; };
        size_t born{0};
        for (int z = 0; z < n; ++z)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    if (at(x, y, z))
                        continue;
                    const Material near[6]{at(x - 1, y, z), at(x + 1, y, z), at(x, y - 1, z), at(x, y + 1, z), at(x, y, z - 1), at(x, y, z + 1)};
                    int full{0};
                    Material parent{0};
                    for (Material material : near)
                        if (material)
                        {
                            ++full;
                            parent = material;
                        }
                    if (full != 1)
                        continue;
                    // Crystals show their age: each step takes the next colour round
                    if (parent >= CrystalFirst && parent <= CrystalLast)
                        parent = CrystalFirst + (parent - CrystalFirst + 1) % 7;
                    tree.set(x, y, z, parent);
                    ++born;
                }
        return born;
    }

    VoxDag growGraphilator()
    {
        struct Key
        {
            int left, top, right, bottom; // Voxels from the top left corner, not including the last
            Material material;
        };
        std::vector<Key> keys;
        constexpr int columns[5][2]{{2, 13}, {14, 25}, {27, 38}, {39, 50}, {51, 62}};
        for (const auto &c : columns)
            keys.push_back({c[0], 63, c[1], 67, MiddleDark}); // F1 to F5
        for (int left : {2, 46})
            for (int top : {69, 77})
                keys.push_back({left, top, left + 16, top + 6, MiddleDark});
        keys.push_back({28, 69, 36, 83, MiddleDark}); // The arrows
        keys.push_back({21, 73, 43, 79, MiddleDark});
        for (int row = 0; row < 4; ++row)
            for (int c = 0; c < 5; ++c)
                keys.push_back({columns[c][0], 86 + row * 9, columns[c][1], 93 + row * 9,
                                row == 3 && c == 4 ? BottomDark : (row == 1 || row == 2) && c > 2 ? TopLight : Cream});

        // What is on the screen: a cake, of course
        auto screen = [](int u, int v) -> Material
        {
            if (v < 13 || (v >= 54 && u % 11 != 5))
                return Ink;
            const double x = u - 32, r = 18, face = 25 + 5 * std::sqrt(std::max(0.0, 1 - x * x / (r * r)));
            if (std::abs(x) >= r)
                return Paper;
            if (std::abs(x - 9) < 2 && v >= 20 && v < 25)
                return SeedCube;
            if (v < 50 - face || v >= face + 20)
                return Paper;
            if (v < face)
                return Icing;
            const int down = static_cast<int>(v - face);
            static constexpr Material layers[3]{TopLight, MiddleDark, BottomLight};
            return down % 7 == 0 || down >= 19 ? Cream : layers[std::min(2, down / 7)];
        };

        VoxDag world{7};
        constexpr int left = 32, height = 122, back = 58, front = 70;
        world.build([&](uint32_t vx, uint32_t vy, uint32_t vz) -> Material
                    {
                        const int u = static_cast<int>(vx) - left, v = height - 1 - static_cast<int>(vy), z = static_cast<int>(vz);
                        if (u < 0 || u >= 64 || v < 0 || z < back || z >= front + 3)
                            return 0;
                        // Rounded corners
                        const int cu = std::min(u, 63 - u), cv = std::min(v, height - 1 - v);
                        if (cu < 6 && cv < 6 && (6 - cu) * (6 - cu) + (6 - cv) * (6 - cv) > 40)
                            return 0;
                        if (u >= 2 && u < 62 && v >= 7 && v < 61) // The glass is set in, inside a dark rim
                        {
                            const bool rim = u < 4 || u >= 60 || v < 9 || v >= 59;
                            if (z >= front + rim)
                                return 0;
                            return rim ? Ink : z == front - 1 ? screen(u, v) : Icing;
                        }
                        if (z < front)
                            return z < back + 2 ? MiddleDark : Icing;
                        for (const Key &key : keys)
                            if (u >= key.left && u < key.right && v >= key.top && v < key.bottom)
                            {
                                // The top of a key is a little smaller than its foot
                                const int in = z == front + 2;
                                return u >= key.left + in && u < key.right - in && v >= key.top + in && v < key.bottom - in ? key.material : 0;
                            }
                        return 0; });
        return world;
    }
}
