// The workshop: importing, cutting, joining, automata, finding words, and letting pieces go
#include <gtest/gtest.h>

#include <cmath>
#include <fstream>
#include <sstream>

#include "../Voxigen/include/VoxBuild.hpp"
#include "../Voxigen/include/VoxRecipe.hpp"
#include "../Voxigen/include/VoxWorkshop.hpp"

using namespace voxigen;

namespace
{
    std::string folder()
    {
        const std::string here = __FILE__;
        return here.substr(0, here.find_last_of("/\\") + 1);
    }
    size_t count(const VoxDag &t)
    {
        size_t n = 0;
        for (Material m : t.grid())
            n += m != 0;
        return n;
    }
    VoxDag from(const std::string &text)
    {
        Recipe r{text, 1};
        r.grow(r.steps());
        EXPECT_TRUE(r.good()) << r.line() << ": " << r.error();
        return r.tree();
    }
    TriangleModel cube(uint32_t color)
    {
        TriangleModel m;
        const float c[8][3]{{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
        for (auto f : {std::array<int, 4>{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {3, 2, 6, 7}, {0, 3, 7, 4}, {1, 2, 6, 5}})
            for (auto t : {std::array<int, 3>{0, 1, 2}, {0, 2, 3}})
            {
                for (int k : t)
                    m.places.insert(m.places.end(), c[f[k]], c[f[k]] + 3);
                m.colors.push_back(color);
            }
        return m;
    }
}

TEST(WorkshopTest, ImportsAModelAtAnyResolution)
{
    for (int size : {8, 20, 33, 100, 128})
    {
        const VoxDag full = voxelize(cube(0xff4f39e8), {size, true}), hollow = voxelize(cube(0xff4f39e8), {size, false});
        EXPECT_EQ(count(full), static_cast<size_t>(size) * size * size);
        EXPECT_EQ(count(full) - count(hollow), static_cast<size_t>(size - 2) * (size - 2) * (size - 2));
        const uint32_t half = full.size() / 2;
        EXPECT_EQ(full.get(half, 0, half), SeedCube);
    }
    // A ball of triangles, closed everywhere however it lies
    TriangleModel ball;
    const auto on = [](int i, int j) { const double a = j * M_PI / 12, b = i * M_PI / 12; return std::array<float, 3>{static_cast<float>(std::sin(a) * std::cos(b)), static_cast<float>(std::cos(a) + 0.13), static_cast<float>(std::sin(a) * std::sin(b))}; };
    for (int i = 0; i < 24; ++i)
        for (int j = 0; j < 12; ++j)
            for (auto t : {std::array<std::array<float, 3>, 3>{on(i, j), on(i + 1, j), on(i + 1, j + 1)}, {on(i, j), on(i + 1, j + 1), on(i, j + 1)}})
            {
                for (const auto &p : t)
                    ball.places.insert(ball.places.end(), p.begin(), p.end());
                ball.colors.push_back(0xffffffff);
            }
    const double full = static_cast<double>(count(voxelize(ball, {64, true})));
    EXPECT_NEAR(full / (4.0 / 3 * M_PI * 32 * 32 * 32), 1, 0.07);
    // A stick much thinner than a voxel is still there
    TriangleModel stick = cube(0xff808080);
    for (size_t i = 0; i < stick.places.size(); ++i)
        if (i % 3 != 1)
            stick.places[i] *= 0.003f;
    EXPECT_GE(count(voxelize(stick, {40, true})), 38u);
}
TEST(WorkshopTest, WhatIsCutOffAndWhatIsLeftMakeTheWhole)
{
    const VoxDag ball = from("world 32\nball 16 16 16 14 wood\n");
    for (int shape = 0; shape < 5; ++shape)
    {
        Cutter c;
        c.shape = static_cast<Cutter::Shape>(shape);
        c.at[0] = 18, c.at[1] = 18, c.at[2] = 14;
        c.size[0] = 20, c.size[1] = 16, c.size[2] = 20;
        c.turn = 30, c.tilt = 20;
        VoxDag off{1};
        const VoxDag left = cut(ball, c, Cut::Split, 0, &off);
        EXPECT_GT(count(off), 100u);
        EXPECT_EQ(count(left) + count(off), count(ball));
        EXPECT_EQ(join(left, off, 0, 0, 0, 0).grid(), ball.grid());
        EXPECT_EQ(cut(ball, c, Cut::Keep, 0).grid(), off.grid());
        EXPECT_EQ(cut(ball, c, Cut::Take, 0).grid(), left.grid());
        const auto [at, much] = Build::contact(left, off);
        EXPECT_GT(much, 20);
        EXPECT_LT(std::abs(at.x - 16) + std::abs(at.y - 16) + std::abs(at.z - 16), 30);
    }
    // One model cut with another, and turned four times it is itself
    Cutter by;
    const VoxDag tool = from("world 16\nbox 0:16 0:16 4:12 red\n");
    by.shape = Cutter::Model, by.model = &tool;
    by.at[0] = by.at[1] = by.at[2] = 16, by.size[0] = by.size[1] = by.size[2] = 32;
    EXPECT_EQ(count(cut(ball, by, Cut::Keep, 0)), count(cut(from("world 32\nball 16 16 16 14 wood\ncarve 0:32 0:32 0:8\ncarve 0:32 0:32 24:32\n"), by, Cut::Keep, 0)));
    const VoxDag odd = from("world 32\nbox 3:20 0:9 5:8 wood\nbox 4 9 6 red\n");
    VoxDag turned = odd;
    for (int i = 0; i < 4; ++i)
        turned = join(VoxDag{5}, turned, 0, 0, 0, 1);
    EXPECT_EQ(turned.grid(), odd.grid());
}
TEST(WorkshopTest, AnAutomatonOfOnesOwnIsTheSameInWords)
{
    const VoxDag start = from("world 32\nbox 14:18 0:4 14:18 wood\nbox 20 8 20 wood\n");
    Automaton rule;
    rule.birth = 1u << 4 | 1u << 5 | 1u << 1, rule.stay = 0x7ffffff & ~(1u << 2), rule.steps = 9, rule.material = SeedCube;
    const VoxDag a = grow(start, rule);
    const VoxDag b = from("world 32\nbox 14:18 0:4 14:18 wood\nbox 20 8 20 wood\nlive 0:32 0:32 0:32 9\n"
                          "become red if here==air & (26-near(air)==1 | 26-near(air)==4 | 26-near(air)==5)\nbecome air if here!=air & 26-near(air)==2\nend\n");
    size_t same = 0;
    const auto g = a.grid(), h = b.grid();
    for (size_t i = 0; i < g.size(); ++i)
    { // Past its edges a recipe has nothing, which counts as air there too
        same += (g[i] != 0) == (h[i] != 0);
    }
    EXPECT_EQ(same, g.size());
    EXPECT_GT(count(a), count(start) * 5);
}
TEST(WorkshopTest, FindsTheRowsInAModelAndGivesItBackExactly)
{
    const VoxDag stairs = from("world 64\nrepeat i 0:12\nbox 4+i*4:8+i*4 i*3:i*3+3 20:44 wood\nend\n");
    const std::string text = describe(stairs, "Stairs");
    EXPECT_NE(text.find("repeat i 0:12"), std::string::npos) << text;
    EXPECT_LT(text.size(), 90u) << text;
    EXPECT_EQ(from(text).grid(), stairs.grid());
    // Rows of rows
    const VoxDag towers = from("world 64\nrepeat i 0:6\nrepeat j 0:5\nbox 2+i*9:6+i*9 0:5+i 3+j*11:9+j*11 brick\nend\nend\n");
    const std::string rows = describe(towers, "Towers");
    EXPECT_LT(rows.size(), 130u) << rows;
    EXPECT_EQ(from(rows).grid(), towers.grid());
    // As a shape, it can be put in the middle of another place
    const std::string shape = describe(stairs, "climb", true);
    EXPECT_EQ(from("world 64\n" + shape + "put climb 32 0 32\n").grid(), stairs.grid());
    for (const char *part : {"stairs", "spiral", "wall", "roof", "column", "dome", "table", "tree"})
    {
        std::ifstream in{folder() + "../Voxigen/recipes/parts/" + part + ".txt"};
        std::stringstream all;
        all << in.rdbuf();
        const VoxDag t = from(all.str());
        EXPECT_GT(count(t), 500u) << part;
        EXPECT_LT(all.str().size(), 1100u);
        if (const std::string found = describe(t, "it"); !found.empty())
        {
            EXPECT_EQ(from(found).grid(), t.grid()) << part;
        }
    }
}
TEST(WorkshopTest, CirclesAndSliders)
{
    EXPECT_EQ(from("world 16\nbox 0 0:sin(90,10) 0 wood\nbox 1 0:cos(60,20) 0 wood\nbox 2 0:0-sin(210,20) 0 wood\nbox 3 0:far(3,4) 0 wood\nbox 4 0:bearing(0-5,5)/9 0 wood\n").get(0, 9, 0), 27u);
    const VoxDag t = from("world 16\nslider a 5 1:9   # It's a height, isn't it?\nbox 0 0:a 0 wood\nbox 1 0:bearing(0-5,5)/9 0 wood\nbox 2 0:bearing(5,0-5)/45 0 wood\n");
    EXPECT_EQ(count(t), 5u + 15u + 7u);
    EXPECT_FALSE(Recipe("world 16\nslider a 12 1:9\n", 1).good());
    EXPECT_FALSE(Recipe("world 16\nslider a 1\n", 1).good());
}
TEST(WorkshopTest, JointsHoldBendOrBreak)
{
    const auto flat = [](double, double) { return 0.0; };
    const auto pieces = []
    { // An arm that sticks out of a heavy post
        return std::vector<VoxDag>{from("world 32\nbox 4:12 0:28 10:22 stone\n"), from("world 32\nbox 12:28 22:26 13:19 wood\n")};
    };
    const auto [at, much] = Build::contact(pieces()[0], pieces()[1]);
    EXPECT_EQ(much, 24);
    const auto after = [&](double holds, double stiff, double above, int frames, bool *still = nullptr)
    {
        Build b{pieces(), {{0, 1, at, holds, stiff}}, 1, flat, 0, 0, above};
        for (int i = 0; i < frames; ++i)
            b.step();
        if (still)
            *still = b.holds(0);
        return b.pose(1).at.y;
    };
    bool holds = false;
    EXPECT_NEAR(after(0, 1, 0.1, 240, &holds), 24, 1.2); // Glued on
    EXPECT_TRUE(holds);
    EXPECT_LT(after(0, 0, 0.1, 400, &holds), 20); // Hangs from it
    EXPECT_TRUE(holds);
    EXPECT_LT(after(0.02, 1, 0.1, 400, &holds), 4); // Too weak: it lies on the ground
    EXPECT_FALSE(holds);
}

TEST(WorkshopTest, ToolsAreTheSameOnFinerVoxels)
{
    // A tool that is used on a model of voxels half as long has to do the same to it, if it is as large
    VoxDag t{6};
    t.build([](uint32_t x, uint32_t y, uint32_t z) -> Material { return x > 12 && x < 50 && y < 40 && z > 20 && z < 45 ? 1 + (x / 9 + z / 7) % 5 : 0; });
    Cutter c;
    c.shape = Cutter::Box, c.at[0] = 32, c.at[1] = 24, c.at[2] = 32, c.size[0] = 20, c.size[1] = 16, c.size[2] = 60;
    Cutter d = c;
    for (int a = 0; a < 3; ++a) d.at[a] *= 4, d.size[a] *= 4;
    for (Cut how : {Cut::Take, Cut::Keep, Cut::Split, Cut::Paint, Cut::Fill})
    {
        VoxDag off{1}, fineOff{1};
        const VoxDag a = cut(t, c, how, 9, &off), b = cut(t.finer(2), d, how, 9, &fineOff);
        EXPECT_EQ(a.finer(2).flatten(), b.flatten()) << static_cast<int>(how);
        EXPECT_EQ(b.bytes(), a.bytes());
    }
    c.shape = d.shape = Cutter::Ball; // Rounder now, so not the same, but as large
    size_t large = 0, small = 0;
    cut(t, c, Cut::Take, 9, nullptr).each([&](uint32_t, uint32_t, uint32_t, Material) { ++large; });
    cut(t.finer(2), d, Cut::Take, 9, nullptr).each([&](uint32_t, uint32_t, uint32_t, Material) { ++small; });
    EXPECT_NEAR(static_cast<double>(small) / 64, static_cast<double>(large), large * 0.02);
    EXPECT_EQ(join(t.finer(1), t.finer(1), 0, 80, 0, 1).flatten(), join(t, t, 0, 40, 0, 1).finer(1).flatten());
}
