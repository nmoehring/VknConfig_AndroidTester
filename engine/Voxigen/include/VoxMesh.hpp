/**
 * @file VoxMesh.hpp
 * @brief Turns the surface of a voxel tree into rectangles for the GPU to draw as triangles.
 *
 * Only faces between a full voxel and an empty one are kept, and neighbouring faces of the
 * same material are joined into the largest rectangle that fits ("greedy meshing").
 */
#pragma once

#include <functional>
#include <vector>

#include "VoxDag.hpp"

namespace voxigen
{
    /// Four of these, anticlockwise seen from outside, make one rectangle.
    struct MeshVertex
    {
        uint8_t x, y, z;  ///< In voxels from the corner of the tree
        uint8_t face;     ///< 0 to 5: +x, -x, +y, -y, +z, -z
        uint8_t material;
        uint8_t soft[3]; ///< See softMeshes(). All 0 without it
    };
    static_assert(sizeof(MeshVertex) == 8);

    /**
     * step is the size of the cubes to draw: 1 for full detail, or 2, 4, 8... for something
     * further away. Trees of up to 128 voxels a side fit in a vertex.
     * hidden() is asked about places just outside the tree, and says whether something solid
     * there covers the face. Without it, nothing does.
     * block: this is a part of something that goes on outside (only matters with softMeshes).
     */
    std::vector<MeshVertex> meshTree(const VoxDag &tree, uint32_t step = 1,
                                     const std::function<bool(int x, int y, int z)> &hidden = {}, bool block = false);

    /**
     * From now on only faces in the middle of something flat are joined. All others stay squares, and their corners know how to be drawn round:
     * soft[0] is how far a corner moves, in twelfths of a voxel, plus 128, and soft[1] and soft[2] are the way it
     * moves, which is also the way the surface faces there, folded onto a square (an octahedral normal).
     * Whoever draws them can leave them where they are, or round them off, or move them some other way.
     * Without this, which is how it starts, there are as few rectangles as possible.
     */
    void softMeshes(bool soft);
    bool softMeshes();

    /// The same for a plain block of voxels, n a side, with one more all around it that only hides
    /// faces: n + 2 a side in all, x the fastest, then y. Much quicker than by way of a tree.
    std::vector<MeshVertex> meshGrid(const std::vector<uint8_t> &grid, int n);
}
