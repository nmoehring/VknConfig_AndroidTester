/**
 * @file VoxWorkshop.hpp
 * @brief Tools that work on a whole model at once: making one from triangles, cutting it with
 * another shape, joining two, running a cellular automaton over it, and finding the words for it.
 *
 * Models here are up to 128 voxels a side.
 */
#pragma once

#include <string>
#include <array>
#include <vector>

#include "VoxMaterial.hpp"

namespace voxigen
{
    /// An ordinary 3D model
    struct TriangleModel
    {
        struct Picture
        {
            int wide{0}, tall{0};
            std::vector<uint32_t> pixels; ///< Red in the lowest byte, as a canvas gives them
        };
        std::vector<float> places;    ///< Nine for each triangle
        std::vector<float> onPicture; ///< Six for each triangle, 0 to 1 with 0 at the top, or none at all
        std::vector<uint32_t> colors; ///< One for each triangle, red in the lowest byte
        std::vector<int32_t> pictures; ///< One for each triangle, or -1
        std::vector<Picture> all;
    };
    struct Voxelize
    {
        int size{64};     ///< How many voxels its longest side becomes, up to 128
        bool solid{true}; ///< Fills whatever its surface closes in
        int up{1};        ///< Which way was up in it: 0 x, 1 y, 2 z
        int turn{0};      ///< Quarter turns after that
        bool numbered{false}; ///< The colours are numbers from 1 to 255, and not colours
    };
    /// Every voxel on the surface takes the material whose colour is closest to the model's there.
    VoxDag voxelize(const TriangleModel &model, const Voxelize &how, std::vector<std::array<double, 3>> *points = nullptr); ///< points go to where they are in it
    Material closestMaterial(uint32_t color); ///< Red in the lowest byte

    /// Something to cut with
    struct Cutter
    {
        enum Shape
        {
            Box,
            Ball,
            Tube,
            Cone,
            Wedge, ///< Half a box, from its low edge at the back to its high one in front
            Model
        } shape{Box};
        double at[3]{};      ///< Its middle, in voxels
        double size[3]{};    ///< Along its own x, y and z
        double turn{0}, tilt{0}; ///< In degrees: around y, and before that around z
        const VoxDag *model{nullptr};
        bool has(double x, double y, double z) const;
    };
    enum class Cut
    {
        Take, ///< What is inside goes
        Keep, ///< What is outside goes
        Split, ///< What is inside becomes a piece of its own
        Paint,
        Fill ///< Everything inside that is empty is filled
    };
    /// Returns the tree after it, and what came off if it is to be kept
    VoxDag cut(const VoxDag &tree, const Cutter &cutter, Cut how, Material material, VoxDag *off = nullptr);
    /// The tree with what the cutter would touch in another colour, and a hint of the rest of it
    VoxDag showCut(const VoxDag &tree, const Cutter &cutter);

    /// Puts one model into another, moved and turned a quarter at a time. Whatever does not fit is lost.
    VoxDag join(const VoxDag &a, const VoxDag &b, int x, int y, int z, int turn);
    /// The same model in a box of another size, still in the middle of its floor
    VoxDag inBox(const VoxDag &tree, uint32_t levels);
    /// The smallest box that holds all of it, standing in the middle of its floor
    VoxDag fitted(const VoxDag &tree, uint32_t least = 5);

    /// A cellular automaton of one's own
    struct Automaton
    {
        bool corners{true};          ///< Looks at all 26 around it, or only at the 6 at its sides
        uint32_t birth{0}, stay{0};  ///< Bit n set: with n full neighbours an empty voxel fills, or a full one stays
        int steps{1};
        int chance{100};             ///< The percent of those to be filled that are
        int material{0};             ///< What they are made of, 0 for whatever is most around them, or -1 for a new colour each step
        uint32_t seed{1};
    };
    VoxDag grow(const VoxDag &tree, const Automaton &rule);

    /// Looks for the shortest recipe it can find that gives exactly this model: boxes, rows of them
    /// that change by the same amount each time, and rows of those. as is "world" for a whole recipe,
    /// or the name of a shape, to be put in another one. Empty if there is none that is right.
    std::string describe(const VoxDag &tree, const std::string &name, bool asShape = false);
}
