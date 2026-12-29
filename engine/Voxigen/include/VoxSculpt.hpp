/**
 * @file VoxSculpt.hpp
 * @brief Shaping voxel trees by hand: choose a block, then add to it, shave it down, or morph it.
 *
 * Everything here leaves old nodes alone, so root() before and restore() after undo it.
 */
#pragma once

#include <optional>
#include <vector>

#include "VoxMaterial.hpp"

namespace voxigen
{
    enum class StartBlock : uint32_t
    {
        Cell, ///< One voxel in the middle of the floor
        Cube, ///< Half as wide as the world
        Slab,
        Ball,
        Column,
        Whole ///< The world, full
    };
    void startBlock(VoxDag &tree, StartBlock block, Material material);

    struct Chisel
    {
        VoxDag::Edit how{VoxDag::Edit::Add};
        uint32_t size{1};  ///< Of each block: 1, 2, 4, 8 or 16
        uint32_t count{1}; ///< How many blocks one touch adds or takes, spreading from where it lands
        Material material{SeedCube};
        bool mirror{false}; ///< Do the same on the other side
    };
    /// Works on the surface at a voxel and one of its faces, as trace() gives them. To add on bare
    /// floor, give the voxel under it: y is -1 and the face is 2. Returns how many blocks it did.
    size_t chisel(VoxDag &tree, int x, int y, int z, uint32_t face, const Chisel &chisel, uint32_t seed);

    /// A cube that works on the surface it is drawn along, like an eraser. Everything that it reaches into
    /// loses, gains or is painted one layer, of whichever tree it is. The layer is measured from where the
    /// surface was when the stroke began, so going over a place twice does no more, until again() is called.
    class Shaver
    {
    public:
        explicit Shaver(std::vector<VoxDag> trees) : m_now(std::move(trees)) { again(); }

        struct Spot
        {
            VoxDag::Corner from{};   ///< The corner of the cube
            VoxDag::Corner before{}; ///< The empty voxel in front of the surface
            std::array<float, 3> at{}; ///< Where the ray met the surface
            int size{0};
            bool floor{false};       ///< It rests on the bare floor, not on anything
        };
        /// Where the cube goes for a ray. It holds the middle of its face to the surface, and reaches as deep
        /// as the layer is thick. All lengths are in voxels, and its corners are multiples of grain.
        std::optional<Spot> aim(std::array<float, 3> from, std::array<float, 3> dir, VoxDag::Edit how, int size, int depth, int grain) const;
        /// Does it. Returns how many voxels changed. A voxel that is added belongs to the tree that it grows on.
        size_t work(const Spot &spot, VoxDag::Edit how, int depth, Material material, bool mirror, size_t floorTree = 0);
        void again() { m_before = m_now; } ///< From here on, the surface is where it is now

        const std::vector<VoxDag> &trees() const { return m_now; }

    private:
        size_t once(const Spot &spot, VoxDag::Edit how, int depth, Material material, size_t floorTree);
        std::vector<VoxDag> m_now, m_before;
    };

    /// Each is one step of a cellular automaton, so using it again takes it further.
    enum class Morph : uint32_t
    {
        Swell,   ///< Fills in next to anything full
        Thin,    ///< Removes everything on the surface, except where it stands on the floor
        Round,   ///< Each voxel does what most of the 27 around it do
        Crumble, ///< Removes about a third of the surface
        Crystal  ///< growOnce(), for the same reason
    };
    /// Returns how many voxels changed between full and empty.
    size_t morph(VoxDag &tree, Morph how, uint32_t seed);
}
