/**
 * @file VoxRuin.hpp
 * @brief What stands in a place carries its own weight. It can be hit, and what can't hold any more breaks, falls, and
 * lies where it came to rest, as voxels of the place again.
 *
 * Whatever is built is looked at in small cubes. In each, voxels that touch are one block, and blocks lean on their
 * neighbours with as many voxels as touch there. Every block passes its weight on, down through some and sideways through
 * others, until it gets to the ground. Where more has to go through than the material can hold, it cracks, and then the
 * others have to hold it. Whatever has no way left to the ground falls, with physics.
 *
 * Buildings stand as they were built: a place that holds something from the start can always hold that much and some more.
 */
#pragma once

#include <map>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "VoxRecipe.hpp"
#include "VoxRig.hpp"

namespace voxigen
{
    class Ruin
    {
    public:
        static constexpr size_t MOST = 56; ///< Pieces that move at once. The smallest vanish if there are more.
        /// lift is how high the place is over 0. Lengths are those of the world, of which the place's voxels may be a half.
        Ruin(Recipe &place, double lift);

        struct Piece
        {
            int id{0};
            std::unique_ptr<Rig> rig;
            VoxDag tree{1};
            size_t voxels{0};
            bool ball{false};
            double still{0}, age{0};
            double tough{34}; ///< What it is made of, as strongOf has it
        };
        /// Throws an iron ball
        void ball(Vec3 from, Vec3 speed);
        /// Breaks out everything this close. Softer things break further. It flies off that way.
        bool hit(Vec3 at, double radius, Vec3 way);
        /// A sixtieth of a second. others are moved by someone else, and touch the pieces.
        void step(const std::vector<const Rig *> &others = {}, const std::vector<Rig::Post> &posts = {});
        const std::vector<std::unique_ptr<Piece>> &pieces() const { return m_pieces; }
        bool busy() const { return !m_pieces.empty() || !m_todo.empty() || m_sinking; }
        /// Where the ground may be another now, in voxels: from x, z to x, z. Only once for each change.
        bool changed(std::array<int, 4> &where);
        /// Someone else has changed the place
        void renew() { m_cells.clear(), m_known.clear(), m_sinking.reset(); }
        size_t cracks() const { return m_cracks.size(); }
        /// The most that anything standing on what is at that voxel has to hold, next to what it can. Above 1 it would break.
        double strained(std::array<int, 3> voxel);
        /// What a voxel of it can hold up, in how long a bar of it could stick out of a wall
        static double strongOf(Material material);

    private:
        struct Cell
        {
            std::vector<uint8_t> block; ///< Of each voxel, from 1
            std::vector<double> weight;
            std::vector<char> ground;
            std::vector<Vec3> middle;
        };
        struct Link
        {
            int a, b;
            double area, holds;
            int way; ///< 0 x, 1 up, 2 z
            uint64_t key;
            double flow{0};
        };
        struct Graph
        {
            std::vector<std::pair<uint32_t, uint8_t>> blocks; ///< Which cell, and which one in it
            std::vector<double> weight;
            std::vector<Vec3> middle;
            std::vector<char> ground;
            std::vector<Link> links;
        };
        Recipe &m_place;
        double m_lift;
        int m_side, m_wide, m_tall, m_floor; // Of a cell in voxels, how many there are, and below which voxel all is ground
        std::unordered_map<uint32_t, Cell> m_cells;
        std::unordered_set<uint64_t> m_cracks;
        std::unordered_map<uint64_t, double> m_used; // What each has held from the start
        std::vector<uint32_t> m_todo;                // Where something is different, and has to be looked at
        std::vector<uint32_t> m_torn;                // The same, from what was torn along by what fell
        std::vector<std::unique_ptr<Piece>> m_pieces;
        std::array<int, 4> m_where{1 << 30, 1 << 30, -1, -1};
        int m_wait{0}, m_ids{0}, m_rounds{0};
        double m_since{0}; ///< Since the last hit. What is left some time after it has settled, and gets firmer and firmer.
        double m_firm{1}; ///< Large houses are built of firmer stuff: nine tenths of it hold less than four tenths of what they could

        const Cell &cell(uint32_t which);
        void put(int x, int y, int z, Material material);
        Graph around(const std::vector<uint32_t> &from);
        static std::vector<int> parts(const Graph &g, std::vector<char> &held);
        struct Sinking ///< Finds how much goes through every link, a few rounds at a time
        {
            std::vector<double> stiff, all, x, r, p, q, z;
            double much{0}, enough{0};
            int done{0};
            Sinking(const Graph &g, int side);
            bool on(Graph &g, int rounds); ///< Whether it is done
        };
        Graph m_graph;
        std::unique_ptr<Sinking> m_sinking;
        std::unordered_set<uint32_t> m_rubble, m_known; // Cells with something that fell there, and those that were looked at before anything broke
        void solve(Graph &g);
        void remember(const Graph &g); ///< Only the first time counts, or what is damaged would get used to it
        void look();
        void crack();
        /// Divides what falls into pieces. gone is all that falls now, and torn are the voxels of others that were taken along.
        void fall(const std::vector<std::pair<uint32_t, uint8_t>> &blocks, const std::unordered_set<uint64_t> &gone, std::unordered_set<uint32_t> &torn, std::vector<std::vector<std::array<int, 4>>> &out);
        /// A piece in that place of the grid, as it lies there, or nothing if there is hardly any of it
        Piece *make(const std::vector<std::array<int, 4>> &voxels, std::array<int, 3> &from);
        /// It hit something that hard, and goes to pieces. push is how its speed changed.
        void shatter(size_t which, Vec3 push);
        void loose(const std::vector<std::array<int, 4>> &voxels, Vec3 speed, double spread);
        void rest(Piece &p);
        void few();
        bool solid(Vec3 at) const;
    };
}
