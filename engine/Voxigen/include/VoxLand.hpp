/**
 * @file VoxLand.hpp
 * @brief A land without edges, made of cake, and the creatures that live on it.
 *
 * The land is not one great tree. It is made of pieces, each a tree and a position like any
 * other object, grown when someone comes near and forgotten when they leave. The same
 * numbers always grow the same piece, so nothing needs to be saved.
 */
#pragma once

#include <map>
#include <utility>
#include <vector>

#include "VoxGrowth.hpp"
#include "VoxMesh.hpp"

namespace voxigen
{
    class Land
    {
    public:
        static constexpr uint32_t LEVELS = 6; ///< Pieces are 64 voxels a side
        static constexpr int PIECE = 1 << LEVELS;
        static constexpr int WATER = 14; ///< Everything lower than this is under water

        /// Something standing on the land. kind 0 is a cake, 1 to 4 are crystal trees.
        struct Thing
        {
            float x, y, z, kind;
        };

        /// The rules of the cake's three layers show in the cliffs. Its other parts are ignored.
        explicit Land(CakeRecipe recipe = {});

        /// How many voxels are full in the column at x, z. From 6 to 62.
        int height(int x, int z) const;
        Material at(int x, int y, int z) const;

        /// The tree for one piece, grown now if it isn't here already.
        const VoxDag &piece(int px, int pz);
        void forget(int px, int pz) { m_pieces.erase({px, pz}); }
        std::vector<MeshVertex> mesh(int px, int pz, uint32_t step);
        std::vector<Thing> things(int px, int pz) const;

        size_t pieces() const { return m_pieces.size(); }
        size_t bytes() const;

    private:
        static constexpr int RING = 256;
        std::vector<std::vector<uint8_t>> m_layers[3];
        uint32_t m_seed;
        std::map<std::pair<int, int>, std::pair<VoxDag, size_t>> m_pieces; // With its size in bytes
    };

    /// A crystal on a stalk, 32 voxels a side. kind is 1 to 4.
    VoxDag growTree(uint32_t kind);

    /// The seven drawings that make up a hop. How long each is held is up to the animator.
    enum HopDrawing : uint32_t
    {
        Rest,
        Crouch,
        Leap,  ///< Stretched, nose up, legs trailing
        Float, ///< At the top of the arc, legs tucked in
        Fall,  ///< Nose down, legs reaching for the ground
        Squash,
        Settle, ///< Springs up a little too far, before resting
        HopDrawings
    };

    /**
     * A creature facing +x, in a box 32 voxels a side with its feet at the middle of the floor.
     * kind 0 is a slice of cake, 1 is a seed. With a step of 2, 4 or 8 it is drawn again
     * from scratch with blocks that size, like a smaller sprite, so it keeps its proportions.
     * With a step of 32 it is only a dark dot, two blocks a side.
     */
    VoxDag drawHop(uint32_t kind, HopDrawing drawing, uint32_t step = 1);
}
