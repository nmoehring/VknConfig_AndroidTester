#include "include/VoxLand.hpp"

#include <algorithm>
#include <cmath>

namespace voxigen
{
    namespace
    {
        constexpr int STEP = 14, FLOOR = 6; // Height of a terrace, and of the lowest one
        constexpr int CREAM = 2, CELL = 2;  // Between layers, and the size of a rule's cells
        constexpr int CAKES = 512;          // Distance between cakes

        uint32_t scramble(int x, int z, uint32_t seed)
        {
            uint32_t h = static_cast<uint32_t>(x) * 0x9E3779B1u ^ static_cast<uint32_t>(z) * 0x85EBCA77u ^ seed * 0xC2B2AE3Du;
            h = (h ^ h >> 15) * 0x2C1B3C6Du;
            h = (h ^ h >> 12) * 0x297A2D39u;
            return h ^ h >> 15;
        }

        int divide(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

        // Smooth hills, between 0 and 1, about `wave` voxels across
        float hills(int x, int z, int wave, uint32_t seed)
        {
            const int cx = divide(x, wave), cz = divide(z, wave);
            float fx = static_cast<float>(x - cx * wave) / wave, fz = static_cast<float>(z - cz * wave) / wave;
            fx = fx * fx * (3 - 2 * fx);
            fz = fz * fz * (3 - 2 * fz);
            auto corner = [&](int i, int j)
            { return static_cast<float>(scramble(cx + i, cz + j, seed) & 0xFFFF) / 65535.0f; };
            return (corner(0, 0) * (1 - fx) + corner(1, 0) * fx) * (1 - fz) +
                   (corner(0, 1) * (1 - fx) + corner(1, 1) * fx) * fz;
        }

        // Distance to the nearest cake
        float toCake(int x, int z)
        {
            const float dx = static_cast<float>(x - divide(x + CAKES / 2, CAKES) * CAKES);
            const float dz = static_cast<float>(z - divide(z + CAKES / 2, CAKES) * CAKES);
            return std::sqrt(dx * dx + dz * dz);
        }
    }

    Land::Land(CakeRecipe recipe) : m_seed{recipe.seed}
    {
        std::vector<uint8_t> start(RING);
        for (int i = 0; i < RING; ++i)
            start[i] = scramble(i, 7, m_seed) >> 5 & 1;
        const uint8_t rules[3]{recipe.bottom, recipe.middle, recipe.top};
        for (int i = 0; i < 3; ++i)
            m_layers[i] = runRule(rules[i], start, (STEP - CREAM) / CELL);
    }

    int Land::height(int x, int z) const
    {
        float h = 0.72f * hills(x, z, 110, m_seed) + 0.28f * hills(x, z, 37, m_seed + 1);
        // Cakes stand on level ground
        const float level = std::clamp((toCake(x, z) - 185.0f) / 50.0f, 0.0f, 1.0f);
        h = 0.5f + (h - 0.5f) * level;
        const int terrace = std::clamp(static_cast<int>(std::floor((h - 0.5f) * 8.0f + 2.5f)), 0, 4);
        return FLOOR + terrace * STEP;
    }

    Material Land::at(int x, int y, int z) const
    {
        const int top = this->height(x, z);
        if (y >= top)
            return 0;
        if (y < 0)
            return BottomDark;
        const int terrace = (top - FLOOR) / STEP;
        if (y >= top - 2)
            return terrace == 0 ? Plate : terrace == 1 ? TopLight : terrace == 4 ? Cream : Icing;
        // Nobody can see inside, so keep it plain. Plain things take almost no memory.
        if (y < std::min({this->height(x - 1, z), this->height(x + 1, z), this->height(x, z - 1), this->height(x, z + 1)}))
            return BottomDark;
        if (y < FLOOR)
            return Plate;
        const int layer = (y - FLOOR) / STEP, up = (y - FLOOR) % STEP;
        if (up < CREAM)
            return Cream;
        const int row = (STEP - 1 - up) / CELL, along = divide(x + z, CELL);
        const bool full = m_layers[layer % 3][row][((along % RING) + RING) % RING];
        static constexpr Material dark[3]{BottomDark, MiddleDark, TopDark};
        return dark[layer % 3] + full;
    }

    const VoxDag &Land::piece(int px, int pz)
    {
        auto found = m_pieces.find({px, pz});
        if (found == m_pieces.end())
        {
            // The height decides most voxels, so ask for it once per column.
            constexpr int wide = PIECE + 2;
            std::vector<int> heights(wide * wide);
            for (int z = 0; z < wide; ++z)
                for (int x = 0; x < wide; ++x)
                    heights[z * wide + x] = this->height(px * PIECE + x - 1, pz * PIECE + z - 1);
            VoxDag tree{LEVELS};
            tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
                       {
                           const int *here = &heights[(z + 1) * wide + x + 1];
                           const int up = static_cast<int>(y);
                           if (up >= *here)
                               return 0;
                           if (up < *here - 2 && up < std::min({here[-1], here[1], here[-wide], here[wide]}))
                               return BottomDark;
                           return this->at(px * PIECE + static_cast<int>(x), up, pz * PIECE + static_cast<int>(z)); });
            const size_t bytes = tree.bytes();
            found = m_pieces.emplace(std::pair{px, pz}, std::pair{std::move(tree), bytes}).first;
        }
        return found->second.first;
    }

    std::vector<MeshVertex> Land::mesh(int px, int pz, uint32_t step)
    {
        // Coarser pieces keep their outer walls, which hide the gap where detail changes.
        // A block counts as full if any part of it is, so the coarser side is never lower.
        return meshTree(this->piece(px, pz), step, [&](int x, int y, int z)
                        { return y < 0 || (step == 1 && y < this->height(px * PIECE + x, pz * PIECE + z)); });
    }

    std::vector<Land::Thing> Land::things(int px, int pz) const
    {
        std::vector<Thing> things;
        if (px % (CAKES / PIECE) == 0 && pz % (CAKES / PIECE) == 0)
        {
            const int x = px * PIECE, z = pz * PIECE;
            things.push_back({static_cast<float>(x), static_cast<float>(this->height(x, z)), static_cast<float>(z), 0});
        }
        for (uint32_t i = 0; i < 4; ++i)
        {
            const uint32_t h = scramble(px * 4 + static_cast<int>(i), pz, m_seed + 9);
            const int x = px * PIECE + static_cast<int>(h & 63), z = pz * PIECE + static_cast<int>(h >> 6 & 63);
            const int top = this->height(x, z);
            // On dry, level ground, away from cakes
            if (top < WATER || toCake(x, z) < 205 || h >> 28 < 5 || this->height(x + 5, z) != top ||
                this->height(x - 5, z) != top || this->height(x, z + 5) != top || this->height(x, z - 5) != top)
                continue;
            things.push_back({static_cast<float>(x), static_cast<float>(top), static_cast<float>(z),
                              static_cast<float>(1 + (h >> 12 & 3))});
        }
        return things;
    }

    size_t Land::bytes() const
    {
        size_t total{0};
        for (const auto &[where, piece] : m_pieces)
            total += piece.second;
        return total;
    }

    VoxDag growTree(uint32_t kind)
    {
        static constexpr uint32_t codes[4]{686, 942, 614, 452};
        const VoxDag crown = growCrystal(5, GrowthRule::fromCode(codes[(kind - 1) & 3]));
        VoxDag tree{5};
        tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
                   {
                       if (y >= 11 && y < 27)
                           if (Material material = crown.get(x, y - 11, z))
                               return material;
                       return y < 20 && x - 15u < 3 && z - 15u < 3 ? Cream : 0; });
        return tree;
    }

    namespace
    {
        // The creature standing with its feet at the origin, facing +x
        Material creature(uint32_t kind, float x, float y, float z, float reach, bool tucked)
        {
            const float side = std::abs(z);
            const float legs = 3;
            if (y < 0)
                return 0;
            if (y < legs)
                return !tucked && side > 1 && side < 3.5f && std::abs(x - 0.5f - reach * (1 - y / legs)) < 1.6f ? Ink : 0;
            const float up = y - legs;
            const float front = kind ? 4.5f : 6.0f;
            const bool face = x > front - 1 && x < front;
            if (kind) // A seed with a dollop of cream on
            {
                if (up >= 9)
                    return (up - 9) * (up - 9) + x * x + z * z < 10 ? Cream : 0;
                if (std::abs(x) >= front || side >= 4.5f)
                    return 0;
                if (face && up >= 4 && up < 7 && side > 1.4f && side < 3)
                    return Ink;
                return face && up >= 2.6f && up < 4 && side > 3 ? Icing : SeedCube;
            }
            // A slice of cake. The crust is its face, and the point is behind it.
            if (up >= 12 || x >= front || x < -8 || side > 5.6f * (x + 9) / (front + 9))
                return 0;
            if (up >= 10)
                return Icing;
            if (face)
            {
                if (up >= 5 && up < 8 && side > 1.4f && side < 3)
                    return Ink;
                return up >= 3.6f && up < 5 && side > 3 ? Icing : Cream;
            }
            if (up < 3)
                return BottomLight;
            if (up < 4 || (up >= 7 && up < 8))
                return Cream;
            return up < 7 ? MiddleDark : TopLight;
        }
    }

    VoxDag drawHop(uint32_t kind, HopDrawing drawing, uint32_t step)
    {
        if (step >= 32)
        {
            VoxDag dot{1};
            dot.build([](uint32_t, uint32_t, uint32_t)
                      { return Ink; });
            return dot;
        }
        struct Pose
        {
            float tall;  // Against its height at rest
            float lean;  // How far up the nose is
            float reach; // How far forward the feet are
        };
        static constexpr Pose poses[HopDrawings]{
            {1.0f, 0, 0}, {0.72f, -0.05f, 0}, {1.16f, 0.28f, -3}, {1.0f, 0.06f, 0}, {1.08f, -0.2f, 2.5f}, {0.68f, 0, 0}, {1.07f, 0.04f, 0}};
        const Pose pose = poses[drawing % HopDrawings];
        const float wide = 1 / std::sqrt(pose.tall); // It keeps its volume, so shorter is also wider

        VoxDag world{static_cast<uint32_t>(5 - std::lround(std::log2(step)))};
        const float half = 16;
        world.build([&](uint32_t vx, uint32_t vy, uint32_t vz) -> Material
                    {
                        const float x = (vx + 0.5f) * step - half, z = (vz + 0.5f) * step - half;
                        const float y = (vy + 0.5f) * step - pose.lean * x;
                        return creature(kind, x / wide, y / pose.tall, z / wide, pose.reach, drawing == Float); });
        return world;
    }
}
