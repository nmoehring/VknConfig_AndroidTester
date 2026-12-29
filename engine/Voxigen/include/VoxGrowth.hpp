/**
 * @file VoxGrowth.hpp
 * @brief Grows voxel structures from small rules, using cellular automata.
 *
 * Nothing here is modelled by hand except the outline of the cake. The patterns inside
 * are what the rules produce, with each step of the automaton one row further down.
 */
#pragma once

#include <vector>

#include "VoxMaterial.hpp"

namespace voxigen
{
    struct GrowthRule
    {
        /// Bit n set: an empty cell fills in when exactly n of its four neighbours are full.
        uint32_t birth{1u << 1};
        /// Bit n set: a full cell survives with n full neighbours.
        uint32_t survive{0x1Fu};

        /// Reads the numbering in Wolfram's "A New Kind of Science" for rules that look at
        /// a cell and the total of its four neighbours, from 0 to 1023. The default is 686.
        static GrowthRule fromCode(uint32_t code);
    };

    /// Starts from one full cell at the top and grows downwards. The crystal materials mark the step.
    VoxDag growCrystal(uint32_t levels, GrowthRule rule = {});

    /// One of the 256 elementary rules, run on a ring of cells. Row 0 is the start.
    std::vector<std::vector<uint8_t>> runRule(uint8_t rule, std::vector<uint8_t> start, uint32_t rows);

    /// An elementary rule grown from one cell, laid flat: full cells stand up from a base.
    /// The base is cream, and the crystal materials change with each sixth of the steps.
    VoxDag growRule(uint32_t levels, uint8_t rule);

    /// The Chaos Cake. Each layer is a rule spun around the centre, so a cut shows it.
    struct CakeRecipe
    {
        uint8_t top{30};     ///< Starts from a scrambled row
        uint8_t middle{90};  ///< Starts from evenly spaced cells
        uint8_t bottom{170}; ///< Starts from stripes
        uint32_t eaten{1};   ///< Quarters already gone, 0 to 4
        uint32_t seed{0};    ///< Changes the starting rows
    };

    /// Looks right from 6 levels up; 7 (128 voxels a side) is the intended size.
    VoxDag growCake(uint32_t levels, CakeRecipe recipe = {});

    /// One step of a crystal in three dimensions, starting from whatever is there: an empty
    /// voxel fills in when exactly one of its six neighbours is full, and takes after it.
    /// Returns how many voxels appeared.
    size_t growOnce(VoxDag &tree);

    /// The Graphilator, 128 voxels a side, facing +z.
    VoxDag growGraphilator();
}
