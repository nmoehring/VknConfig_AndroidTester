/**
 * @file VoxGrove.hpp
 * @brief Plants, grown tip by tip.
 *
 * Nobody says what a tree looks like. A tree is a number of living tips. Each step every tip grows
 * one voxel onwards, bent a little by what it feels: the light, the pull of the ground, and chance.
 * Now and then it leaves a bud behind, which becomes a tip of its own with part of the strength.
 * Wood and leaves cast shade below them, and a tip that is left in the dark dies. A stem gets
 * thicker with every tip that it feeds. The genes are the numbers for all this, and different
 * numbers give different trees. Plants in one grove grow together, and take each other's light.
 *
 * It uses whole numbers only, so a grove is the same on every device.
 */
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace voxigen
{
    struct Genes
    {
        int wood{0}, leaf{0}; ///< Materials
        int life{50};         ///< How many voxels the first stem can grow
        int bare{14};         ///< How far it goes before the first bud
        int split{7};         ///< Voxels from one bud to the next
        int angle{50};        ///< Degrees between a stem and its bud
        int around{137};      ///< Degrees round the stem from one bud to the next
        int share{60};        ///< Percent of the strength a stem has left that a bud gets
        int up{4};            ///< How strongly branches bend upwards, or if negative, down
        int light{8};         ///< How strongly tips bend to the light
        int wander{6};        ///< How much chance bends them
        int leaves{5};        ///< How wide a bunch of leaves is. 0 for none.
        int thick{10};        ///< Tenths of a voxel across, for a twig
    };

    class Grove
    {
    public:
        using Get = std::function<int(int, int, int)>;
        using Set = std::function<void(int, int, int, int)>;
        Grove(int size, uint32_t seed) : m_size(size), m_wide((size + CELL - 1) / CELL), m_seed(seed) {}
        static constexpr size_t MOST_TIPS = 6000;
        static constexpr int64_t MOST_WORK = 60000000; ///< Voxels it may look at before it stops growing

        void plant(int x, int y, int z, const Genes &genes);
        /// One step for every tip. Says whether any is still alive.
        bool grow(const Get &get, const Set &set);
        /// The most steps that it can take
        int longest() const { return m_longest; }

    private:
        static constexpr int CELL = 4, ONE = 1024;
        using Way = std::array<int, 3>;
        struct Knot // One voxel of a stem
        {
            int before, x, y, z, fed{0}, wide{0}, genes;
        };
        struct Tip
        {
            Way at, way, side; // side points out where the next bud goes
            int knot, left, next, order, genes, dark{0};
        };
        uint32_t chance();
        static Way unit(Way v);
        int &shade(int x, int y, int z) { return m_shade[static_cast<size_t>(z * m_wide + y) * m_wide + x]; }
        void cast(int x, int y, int z, int by);
        void feed(int knot, const Get &get, const Set &set);
        void leaf(const Tip &tip, const Get &get, const Set &set);

        int m_size, m_wide, m_longest{0};
        int64_t m_work{0};
        uint32_t m_seed;
        bool m_started{false};
        std::vector<Genes> m_genes;
        std::vector<Knot> m_knots;
        std::vector<Tip> m_tips;
        std::vector<int> m_shade;
    };
}
