/**
 * @file VoxShell.hpp
 * @brief What a part made of voxels feels like from outside: how deep each place is in it, and
 * places all over its surface to feel others with. With this, two parts touch where their voxels do.
 */
#pragma once

#include <memory>
#include <vector>

#include "VoxRig.hpp"

namespace voxigen
{
    struct Shell
    {
        static constexpr int MOST = 40;    ///< Cells across. Larger parts are felt a little coarser.
        static constexpr size_t POINTS = 72;
        Vec3 low;                          ///< The middle of the first cell, from the corner of the tree
        double cell{1};                    ///< How long a cell is
        std::array<int, 3> many{};         ///< How many cells there are
        std::vector<float> deep;           ///< How far inside the middle of each cell is, or below 0 how far outside
        std::vector<Vec3> points;          ///< On the surface, from the corner of its tree
        double round{0.5};                 ///< How much there is around a point: half of a voxel
        Vec3 middle;                       ///< All of it is within reach of here
        double reach{0};

        /// scale is how long a voxel is. Nothing if there are no voxels.
        static std::shared_ptr<const Shell> of(const VoxDag &voxels, double scale, int most = MOST); ///< most cells across
        /// The same where every length is that many times as long
        std::shared_ptr<const Shell> times(double k) const;
        /// How deep that place is, from the corner of the tree. out gets the way out of there.
        double feel(Vec3 at, Vec3 *out = nullptr) const;
    };
}
