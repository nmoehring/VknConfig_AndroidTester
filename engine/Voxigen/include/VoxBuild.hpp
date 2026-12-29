/**
 * @file VoxBuild.hpp
 * @brief A model made of pieces, let go: pieces with weight, and joints that bend, hold or break.
 *
 * All pieces are trees of the same size, each with its own part of the whole in it, so where they
 * join needs no more than a place in that cube.
 */
#pragma once

#include <memory>
#include <vector>

#include "VoxRig.hpp"

namespace voxigen
{
    class Build
    {
    public:
        struct Link
        {
            int a{0}, b{0};  ///< Which pieces
            Vec3 at;         ///< Where, in voxels
            double holds{5}; ///< How many times the weight of everything it can hold up. 0 never breaks.
            double stiff{1}; ///< 0 turns freely, like a hinge or a chain. 1 is as good as glued.
        };
        /// scale is how long a voxel is. Everything is held in the air above x, z until the first step.
        Build(std::vector<VoxDag> pieces, std::vector<Link> links, double scale, std::function<double(double, double)> ground, double x, double z, double above, double much = 1); ///< much: how strong gravity is, next to here
        Build(const Build &) = delete;
        Build &operator=(const Build &) = delete;

        /// Moves everything on by a sixtieth of a second
        void step(const std::vector<Rig::Post> &posts = {});
        void push(int piece, Vec3 speed);
        /// The voxels of the world around it, each that long
        void in(std::function<bool(Vec3)> solid, double grain);
        void among(std::vector<const Rig *> others) { m_others = std::move(others); } ///< Whoever else it may touch, in every step from now on
        std::vector<const Rig *> rigs() const;

        size_t pieces() const { return m_trees.size(); }
        const VoxDag &tree(int piece) const { return m_trees[static_cast<size_t>(piece)]; }
        Rig::Pose pose(int piece) const;
        Vec3 center(int piece) const { return m_parts[static_cast<size_t>(piece)].center; } ///< Where it balances, from its corner
        bool holds(size_t link) const { return !m_broken[link]; }
        double pull(size_t link) const { return m_pulls[link]; } ///< On that joint, in weights of everything
        double weight() const { return m_weight; }

        /// Where two pieces touch: the middle of it, and how many voxels of the one lie against the other
        static std::pair<Vec3, int> contact(const VoxDag &a, const VoxDag &b);

    private:
        struct Body // Whatever still hangs together
        {
            std::unique_ptr<Rig> rig;
            std::vector<int> pieces; // In the order of its parts
            std::vector<int> links;  // The joint of each, -1 for the first
        };
        void gather();

        std::vector<VoxDag> m_trees;
        std::vector<Link> m_links;
        double m_scale;
        std::function<double(double, double)> m_ground;
        std::vector<Rig::Part> m_parts; // How each is now
        std::vector<std::vector<Vec3>> m_corners;
        std::vector<std::vector<Rig::Flesh>> m_flesh;
        std::vector<std::shared_ptr<const Shell>> m_shells;
        std::vector<const Rig *> m_others;
        std::function<bool(Vec3)> m_solid;
        double m_grain{0};
        std::vector<char> m_broken;
        std::vector<double> m_pulls;
        std::vector<Body> m_bodies;
        double m_weight{0}, m_gravity{140};
    };
}
