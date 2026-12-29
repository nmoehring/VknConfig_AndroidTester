/**
 * @file VoxMaterial.hpp
 * @brief What a voxel can be made of. There is one list, so a voxel means the same thing in
 * every tree, however it was made and however it is drawn.
 *
 * Saved trees hold these numbers. Add new ones at the end, and never change what one means.
 */
#pragma once

#include <array>

#include "VoxDag.hpp"

namespace voxigen
{
    enum MaterialName : Material
    {
        TopDark = 1,
        TopLight,
        MiddleDark,
        MiddleLight,
        BottomDark,
        BottomLight,
        Cream,
        Icing,
        SeedCube,
        Plate,
        Ink,
        Matcha,
        Chocolate,
        Stone,
        Paper,
        CrystalFirst, ///< Seven in a row, from the oldest growth to the newest
        CrystalLast = CrystalFirst + 6,
        Skin = CrystalLast + 1,
        Hair,
        Denim,
        Steel,
        Wood,
        Glass,
        Umber, ///< Two more colours of skin
        Bronze,
        Leather,
        Canvas,
        Timber,
        Plank,
        Shingle,
        Brick,
        Brass,
        Iron,
        White,
        MaterialCount
    };

    /// Red, green and blue as on a screen, 0xRRGGBB
    constexpr std::array<uint32_t, MaterialCount> MATERIAL_COLORS{
        0x000000, 0xf2a93b, 0xffd66b, 0xb8365a, 0xf0647a, 0x176b7c, 0x3fb6b0, 0xfff1ea,
        0xffa9c0, 0xe8394f, 0xcfdcf0, 0x3a1530, 0x8fbf5a, 0x6b4030, 0x9a97a8, 0xe9f0dc,
        0xffe08a, 0xffc05a, 0xf58a5b, 0xe85d75, 0xb8478f, 0x6f4aa8, 0x2f7fa3,
        0xe0a07c, 0x4a2c2a, 0x3d5a94, 0xb4bccb, 0xb9794c, 0x9fd0e6, 0x7a4630, 0xc98a5e, 0x8a4f32,
        0xe3cfa4, 0x7d6a5c, 0xc9a06e, 0x5c5470, 0xb5533c, 0xe0b040, 0x4c4a5e, 0xe4e0da};

    /// How heavy each is, next to the same amount of water. A voxel has no weight of its own, only
    /// what it is made of does.
    constexpr std::array<double, MaterialCount> MATERIAL_DENSITY{
        0.0, 0.45, 0.35, 0.6, 0.5, 0.8, 0.7, 0.3,
        0.6, 0.65, 2.3, 1.0, 0.4, 1.3, 2.6, 0.8,
        2.2, 2.2, 2.2, 2.2, 2.2, 2.2, 2.2,
        1.0, 0.4, 1.0, 3.0, 0.7, 2.5, 1.0, 1.0, 0.9,
        0.5, 0.7, 0.6, 1.5, 1.9, 3.0, 3.0, 0.5};
    inline double densityOf(Material material) { return material < MATERIAL_DENSITY.size() ? MATERIAL_DENSITY[material] : 1.0; }
}
