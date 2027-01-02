#include <set>
#include <string>
#include <iostream>
#include <chrono>
#include <sstream>
#include <fstream>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <map>
#include <random>
#include <vector>

#include "../Voxigen/include/VoxAlgebra.hpp"
#include "../Voxigen/include/VoxDag.hpp"
#include "../Voxigen/include/VoxGrowth.hpp"
#include "../Voxigen/include/VoxLand.hpp"
#include "../Voxigen/include/VoxMesh.hpp"
#include "../Voxigen/include/VoxSculpt.hpp"
#include "../Voxigen/include/VoxMaterial.hpp"
#include "../Voxigen/include/VoxMind.hpp"
#include "../Voxigen/include/VoxPerson.hpp"
#include "../Voxigen/include/VoxRecipe.hpp"
#include "../Voxigen/include/VoxMaterial.hpp"
#include "../Voxigen/include/VoxWalker.hpp"

using namespace voxigen;

TEST(VoxDagTest, StartsEmpty)
{
    VoxDag world{4};
    EXPECT_EQ(world.size(), 16u);
    EXPECT_EQ(world.get(3, 4, 5), 0u);
    EXPECT_EQ(world.reachableNodes(), 0u);
}

TEST(VoxDagTest, MatchesADenseGridThroughRandomEdits)
{
    VoxDag world{4};
    std::vector<Material> dense(16 * 16 * 16, 0);
    std::mt19937 random{1234};
    for (int i = 0; i < 20000; ++i)
    {
        uint32_t x = random() % 16, y = random() % 16, z = random() % 16;
        Material material = random() % 4;
        world.set(x, y, z, material);
        dense[(z * 16 + y) * 16 + x] = material;
        if (i % 5000 == 4999)
            world.compact();
    }
    for (uint32_t z = 0; z < 16; ++z)
        for (uint32_t y = 0; y < 16; ++y)
            for (uint32_t x = 0; x < 16; ++x)
                ASSERT_EQ(world.get(x, y, z), dense[(z * 16 + y) * 16 + x]);
}

TEST(VoxDagTest, SolidWorldNeedsNoNodes)
{
    VoxDag world{6};
    world.build([](uint32_t, uint32_t, uint32_t)
                { return 5u; });
    EXPECT_EQ(world.reachableNodes(), 0u);
    EXPECT_EQ(world.get(63, 0, 12), 5u);
}

TEST(VoxDagTest, RepeatedBlocksAreStoredOnce)
{
    VoxDag world{6};
    world.build([](uint32_t x, uint32_t y, uint32_t z)
                { return (x + y + z) % 2; });
    EXPECT_EQ(world.reachableNodes(), 6u); // One node per level
}

TEST(VoxDagTest, UndoingAnEditRestoresTheSameRoot)
{
    VoxDag world = growCrystal(5);
    Ref before = world.root();
    Material old = world.get(9, 3, 7);
    world.set(9, 3, 7, 6);
    EXPECT_NE(world.root(), before);
    world.set(9, 3, 7, old);
    EXPECT_EQ(world.root(), before);
}

TEST(VoxDagTest, OutOfBoundsThrows)
{
    VoxDag world{3};
    EXPECT_THROW(world.get(8, 0, 0), std::out_of_range);
    EXPECT_THROW(world.set(0, 8, 0, 1), std::out_of_range);
}

TEST(VoxDagTest, CoarseReadsUseTheMostCommonMaterial)
{
    VoxDag world{3};
    world.build([](uint32_t x, uint32_t, uint32_t)
                { return x < 6 ? 2u : 3u; });
    EXPECT_EQ(world.getCoarse(7, 0, 0, 0), 2u);
    EXPECT_EQ(world.getCoarse(7, 0, 0, 3), 3u);
}

TEST(VoxDagTest, FlattenedNodesPointOnlyToLaterOrSharedNodes)
{
    std::vector<uint32_t> words = growCrystal(6).flatten();
    ASSERT_EQ(words.size() % 8, 0u);
    EXPECT_EQ(words[0], 1u); // The root comes first
    for (uint32_t word : words)
        if (isNode(word))
            EXPECT_LT(word, words.size() / 8);
}

TEST(VoxDagTest, CrystalCompressesWell)
{
    VoxDag world = growCrystal(6);
    RecordProperty("nodes", static_cast<int>(world.reachableNodes()));
    std::cout << "64^3 crystal: " << world.reachableNodes() << " nodes, " << world.bytes()
              << " bytes, against 262144 bytes at one byte per voxel\n";
    EXPECT_LT(world.bytes(), 262144u / 4);
}

TEST(VoxGrowthTest, RuleNumbersMatchTheirDefinitions)
{
    // Rule 90 is "left xor right", so from one cell it draws Pascal's triangle modulo 2.
    std::vector<uint8_t> start(33, 0);
    start[16] = 1;
    auto rows = runRule(90, start, 9);
    EXPECT_EQ(std::count(rows[7].begin(), rows[7].end(), 1), 8);
    EXPECT_EQ(std::count(rows[8].begin(), rows[8].end(), 1), 2);
    // Rule 170 copies the cell on the right, so the pattern moves left.
    EXPECT_EQ(runRule(170, start, 4)[3][13], 1);
    // Rule 30 grows 1, 3, 3, 6, 4 full cells.
    rows = runRule(30, start, 5);
    std::vector<long> counts;
    for (const auto &row : rows)
        counts.push_back(std::count(row.begin(), row.end(), 1));
    EXPECT_EQ(counts, (std::vector<long>{1, 3, 3, 6, 4}));
}

TEST(VoxGrowthTest, CrystalCodes)
{
    GrowthRule rule = GrowthRule::fromCode(686);
    EXPECT_EQ(rule.birth, GrowthRule{}.birth);
    EXPECT_EQ(rule.survive, GrowthRule{}.survive);
    rule = GrowthRule::fromCode(942); // Fills with one or all four neighbours
    EXPECT_EQ(rule.birth, 0b10010u);
    EXPECT_EQ(rule.survive, 0b11111u);
}

TEST(VoxGrowthTest, EatingTheCakeRemovesQuartersButNotThePlate)
{
    size_t before = SIZE_MAX;
    for (uint32_t eaten = 0; eaten <= 4; ++eaten)
    {
        VoxDag cake = growCake(6, {30, 90, 170, eaten, 0});
        size_t food = 0, plate = 0;
        for (uint32_t z = 0; z < 64; ++z)
            for (uint32_t y = 0; y < 64; ++y)
                for (uint32_t x = 0; x < 64; ++x)
                {
                    Material material = cake.get(x, y, z);
                    food += material && material != Plate;
                    plate += material == Plate;
                }
        EXPECT_LT(food, before);
        EXPECT_GT(plate, 0u);
        before = food;
    }
    EXPECT_EQ(before, 0u);
}

TEST(VoxGrowthTest, RulesDoNotWrapRoundTheEdge)
{
    // On an endless row, Rule 90 has 2^(ones in the step number) full cells. By step 96
    // the pattern is wider than the world, so count only what should still be inside it.
    VoxDag world = growRule(7, 90);
    int full = 0;
    for (uint32_t x = 0; x < 128; ++x)
        full += world.get(x, 1, 96) != 0;
    EXPECT_EQ(full, 2); // At -32 and +32. Those at -96 and +96 are out of view.
}

// Puts every rectangle back as single faces, so meshes can be compared with the voxels.
static std::map<std::array<int, 4>, Material> unfold(const std::vector<MeshVertex> &mesh, int step)
{
    std::map<std::array<int, 4>, Material> faces;
    for (size_t i = 0; i < mesh.size(); i += 4)
    {
        int low[3]{255, 255, 255}, high[3]{0, 0, 0};
        for (size_t c = i; c < i + 4; ++c)
        {
            const int at[3]{mesh[c].x, mesh[c].y, mesh[c].z};
            for (int k = 0; k < 3; ++k)
            {
                low[k] = std::min(low[k], at[k]);
                high[k] = std::max(high[k], at[k]);
            }
        }
        const int d = mesh[i].face / 2;
        EXPECT_EQ(low[d], high[d]);
        // The corners go anticlockwise seen from outside.
        const int a[3]{mesh[i + 1].x - mesh[i].x, mesh[i + 1].y - mesh[i].y, mesh[i + 1].z - mesh[i].z};
        const int b[3]{mesh[i + 2].x - mesh[i].x, mesh[i + 2].y - mesh[i].y, mesh[i + 2].z - mesh[i].z};
        const int normal = a[(d + 1) % 3] * b[(d + 2) % 3] - a[(d + 2) % 3] * b[(d + 1) % 3];
        EXPECT_EQ(normal > 0, mesh[i].face % 2 == 0);
        low[d] -= mesh[i].face % 2 ? 0 : step; // The voxel behind the face
        high[d] = low[d] + step;
        for (int z = low[2]; z < high[2]; z += step)
            for (int y = low[1]; y < high[1]; y += step)
                for (int x = low[0]; x < high[0]; x += step)
                    EXPECT_TRUE((faces.emplace(std::array<int, 4>{x, y, z, mesh[i].face}, mesh[i].material).second));
    }
    return faces;
}

TEST(VoxMeshTest, HasExactlyTheFacesThatCanBeSeen)
{
    const VoxDag cake = growCake(6);
    for (int step : {1, 4})
    {
        const auto faces = unfold(meshTree(cake, step), step);
        const auto grid = cake.grid(step);
        const int n = 64 / step;
        auto at = [&](int x, int y, int z) -> Material
        { return x < 0 || y < 0 || z < 0 || x >= n || y >= n || z >= n ? 0 : grid[(z * n + y) * n + x]; };
        size_t expected = 0;
        for (int z = 0; z < n; ++z)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    if (step == 1)
                    {
                        ASSERT_EQ(at(x, y, z), cake.get(x, y, z));
                    }
                    const Material seen[6]{at(x + 1, y, z), at(x - 1, y, z), at(x, y + 1, z), at(x, y - 1, z), at(x, y, z + 1), at(x, y, z - 1)};
                    for (int f = 0; at(x, y, z) && f < 6; ++f)
                        if (!seen[f])
                        {
                            ++expected;
                            auto face = faces.find({x * step, y * step, z * step, f});
                            ASSERT_NE(face, faces.end());
                            EXPECT_EQ(face->second, at(x, y, z));
                        }
                }
        EXPECT_EQ(faces.size(), expected);
    }
}

TEST(VoxMeshTest, JoinsAFlatSideIntoOneRectangle)
{
    VoxDag world{4};
    world.build([](uint32_t, uint32_t y, uint32_t)
                { return y < 5 ? 3u : 0u; });
    EXPECT_EQ(meshTree(world).size(), 6u * 4u);
    EXPECT_TRUE(meshTree(VoxDag{4}).empty());
}

// Corners that can move: the same surface, flat where it is flat, and the same corner for all who share it
TEST(VoxMeshTest, SoftMeshesHaveTheSameSurfaceAndAgreeOnCorners)
{
    VoxDag ball{5}, block{4};
    ball.build([](uint32_t x, uint32_t y, uint32_t z) -> Material { const double a = x - 15.5, b = y - 15.5, c = z - 15.5; return a * a + b * b + c * c < 150 ? 3 : 0; });
    block.build([](uint32_t x, uint32_t y, uint32_t z) -> Material { return x > 2 && x < 13 && y > 2 && y < 13 && z > 2 && z < 13 ? 3 : 0; });
    const auto size = [](const std::vector<MeshVertex> &mesh)
    {
        int sum{0};
        for (size_t i = 0; i < mesh.size(); i += 4) sum += (std::abs(mesh[i].x - mesh[i + 2].x) + (mesh[i].face < 2)) * (std::abs(mesh[i].y - mesh[i + 2].y) + (mesh[i].face / 2 == 1)) * (std::abs(mesh[i].z - mesh[i + 2].z) + (mesh[i].face > 3));
        return sum;
    };
    const auto plain = meshTree(ball);
    softMeshes(true);
    const auto soft = meshTree(ball), cube = meshTree(block);
    softMeshes(false);
    EXPECT_EQ(size(plain), size(soft));
    for (const auto &v : plain) EXPECT_EQ(v.soft[0], 0);
    std::map<std::array<int, 3>, std::array<int, 3>> known;
    for (const auto &v : soft)
    {
        EXPECT_NE(v.soft[0], 0);
        const auto [it, fresh] = known.insert({{v.x, v.y, v.z}, {v.soft[0], v.soft[1], v.soft[2]}});
        EXPECT_EQ(it->second, (std::array<int, 3>{v.soft[0], v.soft[1], v.soft[2]}));
    }
    EXPECT_LT(cube.size() / 4, 6u * 100u); // The middle of each side is joined
}

TEST(VoxLandTest, PiecesFitTogetherAndEmptySpaceIsFree)
{
    Land land{{30, 90, 170, 1, 3}};
    size_t border = 0;
    for (int px = 2; px <= 5; ++px) // Between cakes, where there are hills
        for (int pz = 2; pz <= 5; ++pz)
        {
            const VoxDag &piece = land.piece(px, pz);
            for (int i = 0; i < 64; i += 7)
                for (int y = 0; y < 64; ++y)
                    ASSERT_EQ(piece.get(i, y, 63 - i), land.at(px * 64 + i, y, pz * 64 + 63 - i));
            // At full detail there are no faces between two pieces of ground.
            for (const auto &[face, material] : unfold(land.mesh(px, pz, 1), 1))
                if (face[3] == 0 && face[0] == 63)
                {
                    ++border;
                    ASSERT_GE(face[1], land.height(px * 64 + 64, pz * 64 + face[2]));
                }
        }
    EXPECT_GT(border, 0u);
    EXPECT_EQ(land.pieces(), 16u);
    EXPECT_LT(land.bytes(), 16u * 64 * 64 * 64 / 4); // Against one byte a voxel
    const size_t before = land.bytes();
    land.forget(3, 3);
    EXPECT_LT(land.bytes(), before);
    land.piece(3, 3);
    EXPECT_EQ(land.bytes(), before); // It grows back the same
}

TEST(VoxLandTest, DrawingsFitTheirBoxAndKeepTheirSize)
{
    auto measure = [](const VoxDag &world, uint32_t step)
    {
        uint32_t top = 0, volume = 0;
        for (uint32_t z = 0; z < world.size(); ++z)
            for (uint32_t y = 0; y < world.size(); ++y)
                for (uint32_t x = 0; x < world.size(); ++x)
                    if (world.get(x, y, z))
                    {
                        top = std::max(top, (y + 1) * step);
                        volume += step * step * step;
                    }
        return std::pair{top, volume};
    };
    for (uint32_t kind : {0u, 1u})
    {
        for (uint32_t i = 0; i < HopDrawings; ++i)
        {
            const VoxDag world = drawHop(kind, static_cast<HopDrawing>(i));
            for (uint32_t a = 0; a < 32; ++a)
                for (uint32_t b = 0; b < 32; ++b)
                    ASSERT_FALSE(world.get(31, a, b) || world.get(0, a, b) || world.get(a, 31, b) || world.get(a, b, 31) || world.get(a, b, 0)) << kind << ' ' << i;
            // Drawn with blocks of two, it still has about the same volume. A seed is an odd
            // number of voxels wide, so its sides round up by one.
            const double fine = measure(world, 1).second, coarse = measure(drawHop(kind, static_cast<HopDrawing>(i), 2), 2).second;
            EXPECT_NEAR(coarse / fine, 1.0, kind ? 0.4 : 0.25) << kind << ' ' << i;
            EXPECT_GT(measure(drawHop(kind, static_cast<HopDrawing>(i), 8), 8).second, 0u);
        }
        EXPECT_LT(measure(drawHop(kind, Crouch), 1).first, measure(drawHop(kind, Rest), 1).first);
        EXPECT_GT(measure(drawHop(kind, Leap), 1).first, measure(drawHop(kind, Rest), 1).first);
    }
}

TEST(VoxDagTest, LoadsWhatItWroteAndNothingElse)
{
    const VoxDag cake = growCake(6);
    std::vector<uint32_t> words = cake.flatten();
    VoxDag copy{2};
    ASSERT_TRUE(copy.load(6, words));
    EXPECT_EQ(copy.grid(), cake.grid());
    EXPECT_EQ(copy.reachableNodes(), cake.reachableNodes());
    copy.set(1, 2, 3, Ink); // It can still be edited
    EXPECT_EQ(copy.get(1, 2, 3), Ink);

    const std::vector<uint32_t> before = copy.flatten();
    EXPECT_FALSE(copy.load(3, words)); // Deeper than it says
    EXPECT_FALSE(copy.load(6, {}));
    EXPECT_FALSE(copy.load(6, {1, 0, 0, 0, 0, 0, 0, 0})); // Points outside
    EXPECT_FALSE(copy.load(6, {1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0})); // Contains itself
    std::mt19937 random{4};
    for (int i = 0; i < 300; ++i) // Damage must be refused or load safely
    {
        std::vector<uint32_t> bad = words;
        bad[random() % bad.size()] = random() >> random() % 32;
        VoxDag world{1};
        if (world.load(6, bad))
            EXPECT_EQ(world.grid().size(), 64u * 64 * 64);
    }
    EXPECT_EQ(copy.flatten(), before);
    for (uint32_t levels : {1u, 7u})
    {
        VoxDag dot{levels};
        dot.set(1, 0, 1, Ink);
        ASSERT_TRUE(copy.load(levels, dot.flatten()));
        EXPECT_EQ(copy.get(1, 0, 1), Ink);
        ASSERT_TRUE(copy.load(levels, VoxDag{levels}.flatten()));
        EXPECT_EQ(copy.reachableNodes(), 0u);
    }
}

TEST(VoxDagTest, OldRootsAreOldWorlds)
{
    VoxDag world{5};
    world.set(3, 4, 5, Cream);
    const Ref before = world.root();
    world.set(3, 4, 5, 0);
    world.set(9, 9, 9, Ink);
    world.restore(before);
    EXPECT_EQ(world.get(3, 4, 5), Cream);
    EXPECT_EQ(world.get(9, 9, 9), 0u);
}

TEST(VoxDagTest, RaysFindTheFaceTheyHit)
{
    VoxDag world{5};
    world.set(10, 11, 12, Ink);
    auto hit = world.trace({10.5f, 60, 12.5f}, {0, -1, 0});
    ASSERT_TRUE(hit);
    EXPECT_EQ(hit->y, 11u);
    EXPECT_EQ(hit->face, 2u);
    hit = world.trace({-20, 11.5f, 12.5f}, {1, 0, 0});
    ASSERT_TRUE(hit);
    EXPECT_EQ(hit->face, 1u);
    EXPECT_FALSE(world.trace({-20, 11.5f, 14.5f}, {1, 0, 0}));
    EXPECT_FALSE(world.trace({10.5f, 60, 12.5f}, {0, 1, 0}));
    // Slanted rays land on a voxel that is full, with nothing in front of the face
    const VoxDag cake = growCake(6);
    std::mt19937 random{1};
    std::uniform_real_distribution<float> spread(-0.4f, 0.4f);
    int hits = 0;
    for (int i = 0; i < 500; ++i)
        if (auto found = cake.trace({90, 80, 100}, {-0.6f + spread(random), -0.5f + spread(random), -0.7f + spread(random)}))
        {
            ++hits;
            EXPECT_NE(cake.get(found->x, found->y, found->z), 0u);
            int at[3]{static_cast<int>(found->x), static_cast<int>(found->y), static_cast<int>(found->z)};
            at[found->face / 2] += found->face % 2 ? -1 : 1;
            if (at[0] >= 0 && at[1] >= 0 && at[2] >= 0 && at[0] < 64 && at[1] < 64 && at[2] < 64)
                EXPECT_EQ(cake.get(at[0], at[1], at[2]), 0u);
        }
    EXPECT_GT(hits, 50);
}

TEST(VoxGrowthTest, OneCellGrowsIntoACrystal)
{
    VoxDag world{4};
    world.set(8, 8, 8, CrystalFirst);
    EXPECT_EQ(growOnce(world), 6u);
    EXPECT_EQ(world.get(9, 8, 8), CrystalFirst + 1);
    EXPECT_EQ(growOnce(world), 6u); // Only the tips have exactly one neighbour
    EXPECT_EQ(world.get(9, 9, 8), 0u);
}

TEST(VoxGrowthTest, EveryMaterialUsedHasAColor)
{
    for (const VoxDag &tree : {growCake(6), growCrystal(5), growRule(5, 30), growTree(1), growGraphilator()})
        for (Material material : tree.grid())
            ASSERT_TRUE(material == 0 || (material < MaterialCount && MATERIAL_COLORS[material]));
}

static size_t volume(const VoxDag &tree)
{
    const auto grid = tree.grid();
    return grid.size() - std::count(grid.begin(), grid.end(), 0u);
}

TEST(VoxDagTest, CubeEditsMatchVoxelEdits)
{
    std::mt19937 random{2};
    VoxDag quick = growCake(5), slow = growCake(5);
    for (int i = 0; i < 60; ++i)
    {
        const uint32_t size = 1u << random() % 5, x = random() % 32 / size * size, y = random() % 32 / size * size, z = random() % 32 / size * size;
        const auto how = static_cast<VoxDag::Edit>(random() % 3);
        bool empty{true};
        for (uint32_t k = 0; k < size; ++k)
            for (uint32_t j = 0; j < size; ++j)
                for (uint32_t a = 0; a < size; ++a)
                {
                    const bool full = slow.get(x + a, y + j, z + k);
                    empty = empty && !full;
                    if (how == VoxDag::Edit::Take)
                        slow.set(x + a, y + j, z + k, 0);
                    else if (full == (how == VoxDag::Edit::Paint))
                        slow.set(x + a, y + j, z + k, Ink);
                }
        EXPECT_EQ(quick.isEmpty(x, y, z, size), empty);
        quick.edit(x, y, z, size, how, Ink);
        ASSERT_EQ(quick.grid(), slow.grid()) << i;
    }
    EXPECT_EQ(quick.flatten(), slow.flatten()); // The same tree, not only the same voxels
    EXPECT_THROW(quick.edit(1, 0, 0, 2, VoxDag::Edit::Take), std::invalid_argument);
}

TEST(VoxSculptTest, ChiselsTheAskedNumberOfBlocksAndUndoes)
{
    for (uint32_t size : {1u, 2u, 4u})
        for (uint32_t count : {1u, 3u, 10u})
        {
            VoxDag tree{5};
            startBlock(tree, StartBlock::Cube, Stone);
            const size_t before = volume(tree);
            EXPECT_EQ(before, 16u * 16 * 16);
            const Ref root = tree.root();
            // The top of the cube, in the middle
            EXPECT_EQ(chisel(tree, 16, 15, 16, 2, {VoxDag::Edit::Take, size, count}, 7), count);
            EXPECT_EQ(volume(tree), before - count * size * size * size);
            tree.restore(root);
            EXPECT_EQ(volume(tree), before);
            EXPECT_EQ(chisel(tree, 16, 15, 16, 2, {VoxDag::Edit::Add, size, count, Ink}, 7), count);
            EXPECT_EQ(volume(tree), before + count * size * size * size);
            tree.restore(root);
            chisel(tree, 16, 15, 16, 2, {VoxDag::Edit::Paint, size, count, Ink}, 7);
            EXPECT_EQ(volume(tree), before);
        }
    VoxDag empty{5};
    EXPECT_EQ(chisel(empty, 3, -1, 4, 2, {VoxDag::Edit::Add, 2, 1, Ink, true}, 1), 1u);
    EXPECT_EQ(volume(empty), 16u); // Two blocks, one on each side
    EXPECT_EQ(empty.get(2, 0, 4), Ink);
    EXPECT_EQ(empty.get(29, 1, 5), Ink);
    EXPECT_EQ(chisel(empty, 31, 0, 4, 0, {VoxDag::Edit::Add, 1, 1, Ink}, 1), 0u); // Off the edge
}

TEST(VoxSculptTest, MorphsDoWhatTheySay)
{
    VoxDag tree{5};
    startBlock(tree, StartBlock::Cube, Stone);
    const Ref root = tree.root();
    morph(tree, Morph::Swell, 1);
    EXPECT_EQ(volume(tree), 16u * 16 * 16 + 5 * 16 * 16); // Not through the floor
    tree.restore(root);
    morph(tree, Morph::Thin, 1);
    EXPECT_EQ(volume(tree), 14u * 15 * 14);
    tree.restore(root);
    EXPECT_GT(morph(tree, Morph::Round, 1), 0u);
    EXPECT_EQ(tree.get(8, 15, 8), 0u);
    EXPECT_EQ(tree.get(16, 15, 16), Stone);
    tree.restore(root);
    const size_t gone = morph(tree, Morph::Crumble, 1), skin = 16u * 16 * 16 - 14 * 15 * 14;
    EXPECT_NEAR(static_cast<double>(gone) / skin, 1.0 / 3, 0.05);
    tree.restore(root);
    EXPECT_EQ(volume(tree), 16u * 16 * 16);
    for (uint32_t i = 0; i < 6; ++i)
    {
        startBlock(tree, static_cast<StartBlock>(i), Matcha);
        EXPECT_GT(volume(tree), 0u);
    }
}

static std::string tidy(const std::string &text)
{
    const auto f = Algebra::read(text);
    return f ? f->write() : "?";
}
static std::string d(const std::string &text, char by = 'x') { return Algebra::read(text)->derivative(by).write(); }
static std::string integral(const std::string &text, char by = 'x') { return Algebra::read(text)->integral(by).write(); }

TEST(VoxAlgebraTest, ReadsAndTidies)
{
    EXPECT_EQ(tidy("x+x"), "2x");
    EXPECT_EQ(tidy("x*x^2"), "x^3");
    EXPECT_EQ(tidy("x+-1x"), "0");
    EXPECT_EQ(tidy("2(x+1)"), "2x+2");
    EXPECT_EQ(tidy("6*4^-1"), "3*2^-1"); // Never a fraction
    EXPECT_EQ(tidy("-x^2"), "-x^2");
    EXPECT_LT(Algebra::read("-x^2")->at(3, 0), 0);
    EXPECT_EQ(tidy("x^(2^-1)"), "x^(2^-1)");
    EXPECT_EQ(tidy("(x^2)^(2^-1)"), "(x^2)^(2^-1)"); // Not x, which can be below zero
    EXPECT_EQ(tidy("(x+z"), "x+z");
    for (const char *bad : {"", "+", "x+", "2^", "x)", "y", "2x-1", "()", "x^^2", "99999999999", "log(", "S(x)", "Sx"})
        EXPECT_EQ(tidy(bad), "?") << bad;
    EXPECT_EQ(tidy(std::string(500, '(')), "?");
    EXPECT_NEAR(Algebra::read("x^(3^-1)")->at(-8, 0), -2, 1e-12);
    EXPECT_TRUE(std::isnan(Algebra::read("x^(2^-1)")->at(-1, 0)));
}

TEST(VoxAlgebraTest, KnownDerivativesAndIntegrals)
{
    EXPECT_EQ(d("x^3"), "3x^2");
    EXPECT_EQ(d("5"), "0");
    EXPECT_EQ(d("x^2*z^3", 'z'), "3x^2z^2");
    EXPECT_EQ(d("x^-1"), "-x^-2");
    EXPECT_EQ(d("2^x"), "2^xlog(2)");
    EXPECT_EQ(integral("x^2"), "3^-1x^3");
    EXPECT_EQ(integral("z"), "xz");
    EXPECT_EQ(integral("x^-1"), "log(x)");
    EXPECT_EQ(integral("0"), "0");
    EXPECT_EQ(integral("2x(x^2+1)^5"), "6^-1(x^2+1)^6");
    EXPECT_TRUE(Algebra::read("(1+x^4)^(2^-1)")->integral('x').unfinished());
    EXPECT_EQ(Algebra::read("(1+x^4)^(2^-1)")->integral('x').derivative('x').write(), tidy("(1+x^4)^(2^-1)"));
}

TEST(VoxAlgebraTest, SlopesAndSumsAgreeWithTheGraph)
{
    // Made-up expressions, checked against slopes measured on the graph
    std::mt19937 random{11};
    const std::function<std::string(int)> make = [&](int deep) -> std::string
    {
        static const char *leaves[]{"x", "z", "2", "3", "x", "-1", "2^-1", "x^2"};
        if (deep == 0)
            return leaves[random() % 8];
        switch (random() % 5)
        {
        case 0:
        case 1: return "(" + make(deep - 1) + "+" + make(deep - 1) + ")";
        case 2: return "(" + make(deep - 1) + ")(" + make(deep - 1) + ")";
        case 3: return "(" + make(deep - 1) + ")^" + std::to_string(random() % 4);
        default: return "(1+(" + make(deep - 1) + ")^2)^(-1*2^-1)";
        }
    };
    int slopes = 0, sums = 0, finished = 0;
    for (int i = 0; i < 600; ++i)
    {
        const std::string text = make(1 + i % 3);
        const auto f = Algebra::read(text);
        if (!f)
            continue; // Numbers too big
        const auto again = Algebra::read(f->write());
        ASSERT_TRUE(again) << f->write();
        EXPECT_EQ(again->write(), f->write()) << text;
        const auto shown = Algebra::read(f->show());
        ASSERT_TRUE(shown) << f->show();
        EXPECT_EQ(shown->write(), f->write()) << f->show();
        const double x = 0.3 + (random() % 100) * 0.007, z = 0.4 + (random() % 100) * 0.006, h = 1e-5;
        for (char by : {'x', 'z'})
        {
            auto slope = [&](const Algebra &g)
            { return by == 'x' ? (g.at(x + h, z) - g.at(x - h, z)) / (2 * h) : (g.at(x, z + h) - g.at(x, z - h)) / (2 * h); };
            const double measured = slope(*f), size = std::max(1.0, std::abs(measured));
            if (std::isfinite(measured) && size < 1e6)
            {
                ++slopes;
                EXPECT_NEAR(f->derivative(by).at(x, z) / size, measured / size, 1e-4) << text << " by " << by << " is " << f->derivative(by).write();
            }
            // Undoing an integral gives back what it was made from
            std::optional<Algebra> whole;
            try
            {
                whole = f->integral(by);
            }
            catch (const std::runtime_error &)
            {
                continue;
            }
            const double here = f->at(x, z), back = slope(*whole), much = std::max(1.0, std::abs(here));
            if (std::isfinite(back) && much < 1e5)
            {
                ++sums;
                finished += !whole->unfinished();
                EXPECT_NEAR(back / much, here / much, 2e-3) << text << " by " << by << " is " << whole->write();
            }
        }
    }
    EXPECT_GT(slopes, 900);
    EXPECT_GT(sums, 900);
    EXPECT_GT(finished, sums / 2);
}

TEST(VoxAlgebraTest, DrawsWhereTheFunctionIs)
{
    const VoxDag graph = growGraph(6, *Algebra::read("x"), 4, false);
    EXPECT_NE(graph.get(48, 48, 32), 0u);
    EXPECT_EQ(graph.get(48, 40, 32), 0u);
    EXPECT_EQ(graph.get(48, 48, 5), 0u); // Only a band, because there is no z in it
    EXPECT_EQ(graph.get(32, 60, 32), Ink);
    EXPECT_NE(growGraph(6, *Algebra::read("x"), 4, true).get(48, 40, 32), 0u);
    EXPECT_NE(growGraph(6, *Algebra::read("z"), 4, false).get(5, 48, 48), 0u);
    // The two halves of x^-1 are not joined up
    const VoxDag broken = growGraph(6, *Algebra::read("x^-1"), 4, false);
    EXPECT_EQ(broken.get(31, 60, 33), 0u);
    EXPECT_NE(broken.get(34, 60, 33), 0u);
    growGraph(6, *Algebra::read("9^(9^x)"), 4, true); // Off the top, and past all numbers
}

TEST(VoxAlgebraTest, ShowsFractionsOnlyInExponents)
{
    auto show = [](const std::string &text)
    { return Algebra::read(text)->show(); };
    EXPECT_EQ(show("x^(2^-1)"), "x^([1|2])");
    EXPECT_EQ(show("x^(3*2^-1)"), "x^([3|2])");
    EXPECT_EQ(show("x^(-1*2^-1)"), "x^(-[1|2])");
    EXPECT_EQ(show("2^-1x^3"), "2^(-1)x^(3)");
    EXPECT_EQ(show("3*2^-1x"), "3*2^(-1)x");
    EXPECT_EQ(show("-2^-1x"), "-2^(-1)x");
    EXPECT_EQ(show("2^(x*z^-2+1)"), "2^(1+[x|z^(2)])");
    EXPECT_EQ(show("2^(x^-1)"), "2^([1|x])");
    EXPECT_EQ(show("-1"), "-1");
    EXPECT_EQ(Algebra::read("x^([1|3])")->write(), "x^(3^-1)");
    EXPECT_EQ(Algebra::read("x^([z+1|2])")->write(), "x^(2^-1z+2^-1)");
    for (const char *bad : {"[1]", "[1|", "[|2]", "[1|2", "x^()"})
        EXPECT_FALSE(Algebra::read(bad)) << bad;
}

TEST(VoxWalkerTest, WeighsTheSameAsEveryVoxelAddedUp)
{
    const VoxDag tree = Walker::growPart(0, Walker::Stone);
    const Moments m = tree.weigh(densityOf);
    double mass = 0, first[3]{}, spin = 0, product = 0;
    for (uint32_t z = 0; z < 16; ++z)
        for (uint32_t y = 0; y < 16; ++y)
            for (uint32_t x = 0; x < 16; ++x)
            {
                const double d = densityOf(tree.get(x, y, z));
                mass += d, first[0] += d * (x + 0.5), first[1] += d * (y + 0.5), first[2] += d * (z + 0.5);
            }
    const auto c = m.center();
    for (uint32_t z = 0; z < 16; ++z)
        for (uint32_t y = 0; y < 16; ++y)
            for (uint32_t x = 0; x < 16; ++x)
            {
                const double d = densityOf(tree.get(x, y, z)), a = y + 0.5 - c[1], b = z + 0.5 - c[2];
                spin += d * (a * a + b * b + 1.0 / 6), product -= d * a * b;
            }
    EXPECT_NEAR(m.mass, mass, 1e-6);
    for (int i = 0; i < 3; ++i)
        EXPECT_NEAR(c[i], first[i] / mass, 1e-9);
    EXPECT_NEAR(m.inertia()[0], spin, 1e-6);
    EXPECT_NEAR(m.inertia()[4], product, 1e-6);
    EXPECT_GT(c[2], 9); // The stone pulls it over to its side
}

TEST(VoxWalkerTest, StaysOnItsFeetByItsReflexes)
{
    int with = 0, without = 0, lives = 0;
    for (int load = 0; load < Walker::Loads; ++load)
        for (int i = 0; i < 12; ++i, ++lives)
            for (bool reflexes : {true, false})
            {
                Walker w{[](double, double) { return 0.0; }};
                w.reflexes = reflexes;
                w.setLoad(static_cast<Walker::Load>(load));
                w.place(0, 0, i);
                const double a = i * 0.55;
                bool fell = false;
                for (int t = 0; t < 300 && !fell; ++t)
                {
                    w.order(t > 60 ? 0.8 : 0, 0);
                    if (t == 90)
                        w.push({14 * std::cos(a), 0, 14 * std::sin(a)}, 1);
                    w.step();
                    fell = w.fallen();
                    ASSERT_TRUE(std::isfinite(w.height()));
                }
                (reflexes ? with : without) += !fell;
            }
    std::cout << with << " of " << lives << " stand with reflexes, " << without << " without\n";
    EXPECT_GE(with, lives * 8 / 10);
    EXPECT_LE(without, lives / 4);
}

TEST(VoxWalkerTest, WalksWhereItIsToldAndJumps)
{
    Walker w{[](double, double) { return 0.0; }};
    w.order(1, 0);
    for (int t = 0; t < 240; ++t)
        w.step();
    const double far = std::hypot(w.pose(0).at.x, w.pose(0).at.z);
    std::cout << "walked " << far << " voxels in 4 seconds\n";
    EXPECT_GT(far, 30);
    // One jump says little: about four in five land well, whatever is changed
    int landed = 0;
    double top = 0;
    for (int i = 0; i < 40; ++i)
    {
        Walker j{[](double, double) { return 0.0; }};
        j.order(1, (i % 7 - 3) * 0.1);
        for (int t = 0; t < 200 + i; ++t) j.step();
        j.order(0, 0);
        for (int t = 0; t < 60 + i % 13; ++t) j.step();
        j.jump();
        double high = 0;
        for (int t = 0; t < 180; ++t) j.step(), high = std::max(high, j.height());
        landed += !j.fallen(), top += high / 40;
    }
    std::cout << landed << " of 40 land on their feet, " << top << " high\n";
    EXPECT_GT(top, 12); // It stands at about 9
    EXPECT_GE(landed, 26);
}

TEST(VoxPersonTest, RestsOnOneLegAndThenTheOther)
{
    Person p{[](double, double) { return 0.0; }};
    double left = 0, right = 0;
    for (int t = 0; t < 1800; ++t) // Half a minute
    {
        p.step();
        ASSERT_FALSE(p.fallen());
        left = std::max(left, p.weightOn(0));
        right = std::max(right, p.weightOn(1));
    }
    EXPECT_GT(left, 0.6);
    EXPECT_GT(right, 0.6);
    EXPECT_NEAR(p.weightOn(0) + p.weightOn(1), 1, 0.3); // All of it is on the ground
}

TEST(VoxPersonTest, WalksAndCatchesThemselvesByReflex)
{
    int with = 0, without = 0, lives = 0;
    double far = 0;
    for (int look = 0; look < Person::Looks; ++look)
        for (int i = 0; i < 12; ++i, ++lives)
            for (bool reflexes : {true, false})
            {
                Person p{[](double, double) { return 0.0; }, static_cast<Person::Look>(look)};
                p.reflexes = reflexes;
                p.place(0, 0, i);
                const double a = i * 0.55;
                bool fell = false;
                for (int t = 0; t < 300 && !fell; ++t)
                {
                    p.order(t > 30 ? 0.7 : 0, 0);
                    if (t == 150)
                        p.push({12 * std::cos(a), 0, 12 * std::sin(a)}, 1);
                    p.step();
                    fell = p.fallen();
                    ASSERT_TRUE(std::isfinite(p.height()));
                }
                if (reflexes && !fell)
                    far += std::hypot(p.pose(0).at.x, p.pose(0).at.z);
                (reflexes ? with : without) += !fell;
            }
    std::cout << with << " of " << lives << " people stand with reflexes, " << without << " without, " << far / std::max(1, with) << " voxels walked\n";
    EXPECT_GE(with, lives * 7 / 10);
    EXPECT_GT(far / std::max(1, with), 20);
}

// --- Recipes: places grown from a short text

static std::string recipe(const std::string &name)
{
    const std::string here = __FILE__;
    std::ifstream file(here.substr(0, here.find_last_of("/\\") + 1) + "../Voxigen/recipes/" + name);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}
static Recipe grown(const std::string &text, uint32_t seed = 3)
{
    Recipe r(text, seed);
    EXPECT_TRUE(r.good()) << "line " << r.line() << ": " << r.error();
    r.grow(r.steps());
    return r;
}
static std::string wrong(const std::string &text) // "line: why"
{
    const Recipe r(text, 1);
    return r.good() ? "" : std::to_string(r.line()) + ": " + r.error();
}

TEST(VoxRecipeTest, GrowsTheSameShopThatWasOnceWrittenByHand)
{
    // The sum was taken from the shop as it was in C++, from seed 3
    uint64_t sum = 1469598103934665603u;
    const Recipe shop = grown(recipe("shop.txt"));
    for (uint32_t z = 0; z < 128; ++z)
        for (uint32_t y = 0; y < 128; ++y)
            for (uint32_t x = 0; x < 128; ++x)
                sum = (sum ^ shop.get(x, y, z)) * 1099511628211u;
    EXPECT_EQ(sum, 350775346007759490u);
}
TEST(VoxRecipeTest, PlacesHaveRoomForThePeopleInThem)
{
    for (const char *name : {"shop.txt", "town.txt", "woods.txt"})
        for (uint32_t seed : {1u, 5u, 99u})
        {
            const Recipe place = grown(recipe(name), seed);
            for (const auto &p : place.people())
                for (int x = p.fromX; x < p.toX; ++x)
                    for (int z = p.fromZ; z < p.toZ; ++z)
                        ASSERT_TRUE(place.floor(x, z) >= 4 * place.fine() && place.floor(x, z) < 8 * place.fine()) << name << " at " << x << ", " << z;
        }
}
TEST(VoxRecipeTest, GrowingInPiecesGivesTheSame)
{
    const Recipe whole = grown(recipe("town.txt"));
    Recipe pieces(recipe("town.txt"), 3);
    for (size_t i = 0; i <= pieces.steps(); i += 7)
        pieces.grow(i);
    pieces.grow(pieces.steps());
    EXPECT_EQ(whole.tree().flatten(), pieces.tree().flatten());
    EXPECT_NE(whole.tree().flatten(), grown(recipe("town.txt"), 4).tree().flatten());
}
TEST(VoxRecipeTest, TheGuideTellsTheTruth)
{
    const std::string guide = recipe("LANGUAGE.md");
    grown(guide.substr(guide.find("## A whole one") + 15));
    for (const std::string &name : Recipe::materials())
        if (name.rfind("crystal", 0) != 0)
            EXPECT_NE(guide.find(name), std::string::npos) << name;
    for (const std::string &name : Recipe::looks())
        EXPECT_NE(guide.find(name), std::string::npos) << name;
}
TEST(VoxRecipeTest, WorksThingsOutTheUsualWay)
{
    const auto at = [](const std::string &what) { return grown("world 16\nbox 5 7 9 " + what).get(5, 7, 9); };
    EXPECT_EQ(at("1+2*3"), 7u);
    EXPECT_EQ(at("(1+2)*3"), 9u);
    EXPECT_EQ(at("9-2-3"), 4u);
    EXPECT_EQ(at("-7/2+8"), 4u); // Down, not towards 0
    EXPECT_EQ(at("-7%5"), 3u);
    EXPECT_EQ(at("4/0"), 0u);
    EXPECT_EQ(at("x+z-y"), 7u);
    EXPECT_EQ(at("1<2 & 3>=3 | 0"), 1u);
    EXPECT_EQ(at("pick(5, amber, butter, berry)"), 3u);
    EXPECT_EQ(at("pick(-1, 7, 8, 9)"), 9u);
    EXPECT_EQ(at("min(3, 9) + abs(-4) - max(1, 2)"), 5u);
    EXPECT_EQ(at("1000"), 0u); // No such material
    EXPECT_EQ(grown("world 16\nlet a 9\nbox a-3 (a - 2) 5 red").get(6, 7, 5), static_cast<Material>(SeedCube));
    EXPECT_EQ(grown("world 16\norigin 4 4 4\nbox 1 -2 -3 red").get(5, 2, 1), static_cast<Material>(SeedCube));
}
TEST(VoxRecipeTest, RoundThingsAreAsWideAsTheySay)
{
    for (int wide = 1; wide <= 9; ++wide)
    {
        const Recipe r = grown("world 32\nball 16 16 16 " + std::to_string(wide) + " red");
        int across = 0;
        for (uint32_t x = 0; x < 32; ++x)
            across += r.get(x, 16 - (wide % 2 == 0), 16) != 0;
        EXPECT_EQ(across, wide);
    }
}
TEST(VoxRecipeTest, SaysWhatIsWrongAndWhere)
{
    EXPECT_EQ(wrong("box 0:4 0:4 0:4 red\nbix 0"), "2: I don't know how to bix.");
    EXPECT_EQ(wrong("box 0:4 0:4 0:4 rde"), "1: I don't know what rde is.");
    EXPECT_EQ(wrong("box 0:4 0:4 0:4"), "1: Something is missing at the end of this line.");
    EXPECT_EQ(wrong("\nrepeat i 0:4\nbox i 0 0 red"), "2: This repeat needs an end.");
    EXPECT_EQ(wrong("end"), "1: This end has nothing to end.");
    EXPECT_EQ(wrong("put tree 0 0 0"), "1: No shape called tree has been made yet.");
    EXPECT_EQ(wrong("box 0 0 0 (1+2"), "1: A bracket is still open here.");
    EXPECT_EQ(wrong("let red 5"), "1: red already means something. Choose another name.");
    EXPECT_NE(wrong(""), "");
}
TEST(VoxRecipeTest, StopsWhatWouldNeverEnd)
{
    using Clock = std::chrono::steady_clock;
    std::string deep = "box 0 0 0 ", nest;
    for (int i = 0; i < 5000; ++i)
        deep += "(";
    for (int i = 0; i < 10; ++i)
        nest += "repeat a" + std::to_string(i) + " 0:99999\n";
    nest += "box 0 0 0 red\n";
    for (int i = 0; i < 10; ++i)
        nest += "end\n";
    std::string heavy;
    for (int i = 0; i < 500; ++i)
        heavy += "box 0:128 0:128 0:128 x*y*z+x*y*z\n";
    for (const std::string &text : {std::string("make a\nput a 0 0 0\nput a 0 0 0\nput a 0 0 0\nput a 0 0 0\nput a 0 0 0\nend\nput a 0 0 0"),
                                    std::string("repeat i 0:99999\nend\nrepeat i 0:99999\nrepeat j 0:99999\nend\nend"), nest, deep, heavy, std::string(30000, 'x'),
                                    std::string("repeat i 0:99999\ngrow a 50 1 40\nend"), std::string("kind a life 200 split 1 share 100\nrepeat i 0:999\nsprout i%128 0 i/128 a\nend")})
    {
        const auto began = Clock::now();
        EXPECT_NE(wrong(text), "");
        EXPECT_LT(std::chrono::duration<double>(Clock::now() - began).count(), 3);
    }
}
TEST(VoxRecipeTest, NonsenseNeverBreaksIt)
{
    // Pieces of real recipes in the wrong order. Most can't be read. Those that can must grow.
    std::mt19937 random{7};
    const std::string all = recipe("town.txt") + recipe("woods.txt") + recipe("shop.txt") + recipe("LANGUAGE.md");
    std::vector<std::string> words;
    std::stringstream in(all);
    for (std::string w; in >> w;)
        words.push_back(w);
    std::vector<std::string> lines;
    std::stringstream again(all);
    for (std::string l; std::getline(again, l);)
        lines.push_back(l);
    int good = 0;
    for (int i = 0; i < 3000; ++i)
    {
        std::string text = "world 16\n";
        for (int l = random() % 12; l >= 0; --l)
        {
            std::string line = lines[random() % lines.size()];
            for (int n = random() % 3; n > 0 && !line.empty(); --n)
                if (random() % 2)
                    line[random() % line.size()] = "0123456789-+*/%()<>&|!,:= xyzaoif\t#"[random() % 35];
                else
                    line += " " + words[random() % words.size()];
            text += line + "\n";
        }
        Recipe r(text, i);
        r.grow(r.steps());
        good += r.good();
        for (const auto &p : r.people())
            EXPECT_GE(r.floor(p.x, p.z), -1);
    }
    std::cout << good << " of 3000 pieces of nonsense could be read\n";
}
TEST(VoxRecipeTest, TheHeaviestLivesEndInTime)
{
    // All that one recipe may ask for, from things that never rest
    for (const std::string text : {"box 0:128 0:128 0:128 pick(any(2,x,y,z),wood,air)\nlive 0:128 0:128 0:128 400\nbecome wood if here==air & near(wood)>5+step%3\nbecome air if near(wood)>8\nend",
                                   "kind a life 200 split 1 share 100 leaves 15 thick 60 wander 40\nrepeat i 0:400\nsprout i%20*6 0 i/20*6 a\nend"})
    {
        const auto began = std::chrono::steady_clock::now();
        grown(text);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        std::cout << "heavy: " << took << " seconds\n";
        EXPECT_LT(took, 6);
    }
}
TEST(VoxRecipeTest, AutomataFollowTheirRules)
{
    // Parity: a voxel fills when an odd number of its sides are full. Known to copy its seed.
    const Recipe copies = grown("world 32\nbox 16 16 16 wood\nlive 0:32 0:32 0:32 8\nbecome wood if side(wood)%2==1\nbecome air\nend");
    int count = 0;
    for (uint32_t z = 0; z < 32; ++z) for (uint32_t y = 0; y < 32; ++y) for (uint32_t x = 0; x < 32; ++x)
        count += copies.get(x, y, z) != 0;
    EXPECT_EQ(count, 6);
    EXPECT_NE(copies.get(24, 16, 16), 0u);
    // A wall rises one board a step, from the ground
    const Recipe wall = grown("world 32\nbox 4:20 0 7 stone\nlive 0:32 0:32 0:32 9\nbecome stone if here==air & at(0,-1,0)==stone\nend");
    EXPECT_EQ(wall.get(10, 9, 7), static_cast<Material>(Stone));
    EXPECT_EQ(wall.get(10, 10, 7), 0u);
    EXPECT_EQ(wall.get(10, 5, 8), 0u);
}
TEST(VoxRecipeTest, RoomsNeverShareAndStaySquare)
{
    // Paints each room in its own colour, and looks at it from above
    const Recipe r = grown("world 64\nrooms lots 0:64 0:64 20 11\nbox 0:64 0 0:64 on(lots,x,z)");
    std::map<Material, std::array<uint32_t, 5>> all;
    for (uint32_t z = 0; z < 64; ++z) for (uint32_t x = 0; x < 64; ++x)
        if (const Material m = r.get(x, 0, z))
        {
            auto &a = all.try_emplace(m, std::array<uint32_t, 5>{x, x, z, z, 0}).first->second;
            a = {std::min(a[0], x), std::max(a[1], x), std::min(a[2], z), std::max(a[3], z), a[4] + 1};
        }
    EXPECT_EQ(all.size(), 20u);
    for (const auto &[m, a] : all)
    {
        EXPECT_EQ((a[1] - a[0] + 1) * (a[3] - a[2] + 1), a[4]);
        EXPECT_LE(std::max(a[1] - a[0], a[3] - a[2]) + 1, 11u);
    }
}
// Where one can get to from the start, as wide as shoulders, up low steps: for every place, the
// highest floor reached, or -1. Up to three floors lie over one another.
static std::vector<int> reached(const Recipe &r)
{
    const int n = static_cast<int>(r.size()), wide = 3 * r.fine(), high = 7 * r.fine() / 2;
    std::vector<std::array<int, 3>> floors(static_cast<size_t>(n) * n);
    for (int z = 0; z < n; ++z) for (int x = 0; x < n; ++x)
        for (int k = 0, y = 0; k < 3; ++k)
        {
            y = y < 0 ? -1 : r.floor(x, z, y);
            floors[z * n + x][k] = y;
            y = y < 0 ? -1 : y + 1;
        }
    // The floor someone at this height would stand on, as the app decides it
    const auto under = [&](int x, int z, int from)
    {
        const auto &f = floors[z * n + x];
        int best = 0;
        for (int k = 1; k < 3; ++k)
            if (f[k] > 0 && f[k] <= from + high)
                best = k;
        return best;
    };
    std::vector<uint8_t> seen(static_cast<size_t>(n) * n * 3);
    std::vector<int> open{(r.view()[2] * n + r.view()[0]) * 3}, out(static_cast<size_t>(n) * n, -1);
    seen[open[0]] = 1;
    while (!open.empty())
    {
        const int at = open.back(), x = at / 3 % n, z = at / 3 / n, y = floors[at / 3][at % 3];
        open.pop_back();
        out[at / 3] = std::max(out[at / 3], y);
        for (auto [i, k] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}})
        {
            const int u = x + i, w = z + k;
            if (u < wide || w < wide || u >= n - wide || w >= n - wide)
                continue;
            const int next = (w * n + u) * 3 + under(u, w, y);
            if (seen[next])
                continue;
            const int here = floors[next / 3][next % 3];
            bool free = here >= 0 && here - y <= high;
            for (auto [a, b] : {std::pair{-wide, -wide}, std::pair{wide, -wide}, std::pair{-wide, wide}, std::pair{wide, wide}})
            {
                const int g = floors[(w + b) * n + u + a][under(u + a, w + b, here)];
                free &= g >= 0 && g - here <= high;
            }
            if (free)
                seen[next] = 1, open.push_back(next);
        }
    }
    return out;
}
TEST(VoxRecipeTest, EveryHouseInTownCanBeWalkedThrough)
{
    for (uint32_t seed = 1; seed < 7; ++seed)
    {
        const Recipe town = grown(recipe("town.txt"), seed);
        const int n = 1024;
        const std::vector<int> up = reached(town);
        const auto at = [&](int x, int z) { return up[z * n + x]; };
        // Where each house begins, its width and depth, and which way it faces
        struct House { int x, w, d, way; };
        int above = 0;
for (const House h : {House{40, 176, 156, -1}, House{276, 136, 116, -1}, House{470, 196, 164, -1}, House{726, 150, 124, -1},
                              House{36, 152, 156, 1}, House{246, 176, 156, 1}, House{488, 156, 140, 1}, House{704, 186, 160, 1}})
        {
            const int door = h.way < 0 ? 372 : 652, c = h.x + h.w / 2;
            EXPECT_GE(at(c, door - h.way * 10), 14) << "seed " << seed << ", the porch at " << c;
            EXPECT_GE(at(c, door + h.way * 10), 14) << "seed " << seed << ", the room at " << c;
            EXPECT_GE(at(c, door + h.way * (h.d + 16)), 14) << "seed " << seed << ", the room behind at " << c;
            EXPECT_GE(std::max({at(c, door + h.way * (h.d + 52)), at(c - 24, door + h.way * (h.d + 52)), at(c + 24, door + h.way * (h.d + 52))}), 8) << "seed " << seed << ", the yard at " << c;
            const int second = town.floor(c + h.way * 20, door + h.way * 24, 80);
            if (second > 80 && second < 130) // It has a floor above
            {
                ++above;
                EXPECT_EQ(at(c, door + h.way * 24), 110) << "seed " << seed << ", upstairs at " << c;
                EXPECT_EQ(at(c, door - h.way * 12), 110) << "seed " << seed << ", the balcony at " << c;
            }
        }
        EXPECT_GE(above, 3) << "seed " << seed;
    }
}
TEST(VoxRecipeTest, FindsTheSameFloorsAllAtOnce)
{
    for (const char *name : {"town.txt", "woods.txt", "shop.txt"})
    {
        const Recipe r = grown(recipe(name));
        const auto all = r.floors(3);
        const int n = static_cast<int>(r.size());
        for (int z = 0; z < n; z += 3) for (int x = 0; x < n; ++x)
            for (int k = 0, y = 0; k < 3; ++k)
            {
                y = y < 0 ? -1 : r.floor(x, z, y);
                ASSERT_EQ(all[(z * n + x) * 3 + k], y) << name << " at " << x << ", " << z << ", floor " << k;
                y = y < 0 ? -1 : y + 1;
            }
    }
}
TEST(VoxRecipeTest, TurnedShapesAreTheSameShapes)
{
    // A lopsided thing, put four ways, and then read back by turning the world instead
    const std::string make = "world 32\nmake a\nbox 0:5 0:2 0:3 red\nbox 4 2 0 wood\nbox 0:2 0 3:6 pick(x+2*z, teal, mint, amber)\nput b 1 0 6\nend\n", b = "make b\nbox 0 0:3 0:2 stone\nend\n";
    std::array<Recipe, 4> four{grown(b + make + "put a 16 0 16"), grown(b + make + "put a 16 0 16 turn 1"), grown(b + make + "put a 16 0 16 turn 2"), grown(b + make + "put a 16 0 16 turn 3")};
    int filled = 0;
    for (uint32_t z = 0; z < 32; ++z) for (uint32_t y = 0; y < 4; ++y) for (uint32_t x = 0; x < 32; ++x)
    {
        const Material m = four[0].get(x, y, z);
        filled += m != 0;
        ASSERT_EQ(four[1].get(31 - z, y, x), m);
        ASSERT_EQ(four[2].get(31 - x, y, 31 - z), m);
        ASSERT_EQ(four[3].get(z, y, 31 - x), m);
    }
    EXPECT_GT(filled, 30);
}
TEST(VoxRecipeTest, ChunksShowTheSameFacesAsTheWhole)
{
    Recipe r = grown(recipe("woods.txt"));
    size_t faces = 0;
    const auto area = [](const std::vector<MeshVertex> &mesh)
    {
        size_t sum = 0;
        for (size_t i = 0; i + 3 < mesh.size(); i += 4)
            sum += static_cast<size_t>(std::abs(mesh[i].x - mesh[i + 2].x) + (mesh[i].x == mesh[i + 2].x)) * (std::abs(mesh[i].y - mesh[i + 2].y) + (mesh[i].y == mesh[i + 2].y)) * (std::abs(mesh[i].z - mesh[i + 2].z) + (mesh[i].z == mesh[i + 2].z));
        return sum;
    };
    for (int c : r.changes())
        faces += area(r.chunk(c, 1));
    EXPECT_EQ(faces, area(meshTree(r.tree(), 1)));
    EXPECT_TRUE(r.changes().empty());
}
TEST(VoxRecipeTest, WritesSoThatItCanBeRead)
{
    // From in front, x runs to the left
    const Recipe r = grown("world 32\nwrite 16 4 5 1 ink l");
    EXPECT_EQ(r.get(16, 8, 5), static_cast<Material>(Ink)); // Its stem, on the reader's left
    EXPECT_EQ(r.get(14, 4, 5), static_cast<Material>(Ink)); // And its foot, to the right
    EXPECT_EQ(r.get(14, 8, 5), 0u);
}
TEST(VoxGroveTest, TreesReachForTheLightAndHoldTogether)
{
    const std::string kind = "kind t life 40 bare 6 split 4 angle 60 share 90 light 12 leaves 5\n", ground = "box 0:128 0 0:128 stone\n";
    const auto leans = [](const Recipe &r)
    {
        double sum = 0, count = 0;
        for (uint32_t z = 0; z < 128; ++z) for (uint32_t y = 1; y < 128; ++y) for (uint32_t x = 0; x < 128; ++x)
            if (r.get(x, y, z) == Matcha)
                sum += x, ++count;
        return sum / count - 64;
    };
    double alone = 0, beside = 0;
    for (uint32_t seed = 1; seed < 9; ++seed)
    {
        alone += leans(grown(ground + kind + "sprout 64 1 64 t", seed)) / 8;
        beside += leans(grown(ground + "box 40:62 40:44 0:128 stone\n" + kind + "sprout 64 1 64 t", seed)) / 8; // A roof on one side
    }
    std::cout << "leans " << alone << " alone, " << beside << " beside a roof\n";
    EXPECT_GT(beside, alone + 1);
    // Everything of a tree hangs together, wood and leaves
    const Recipe r = grown(ground + kind + "sprout 64 1 64 t", 5);
    std::vector<std::array<int, 3>> open{{64, 1, 64}};
    std::set<std::array<int, 3>> seen{open[0]};
    size_t all = 0, wood = 0, found = 0;
    for (uint32_t z = 0; z < 128; ++z) for (uint32_t y = 1; y < 128; ++y) for (uint32_t x = 0; x < 128; ++x)
        all += r.get(x, y, z) != 0, wood += r.get(x, y, z) == Wood;
    while (!open.empty())
    {
        const auto [x, y, z] = open.back();
        open.pop_back();
        ++found;
        for (int k = -1; k <= 1; ++k) for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i)
            if (y + j > 0 && r.get(x + i, y + j, z + k) && seen.insert({x + i, y + j, z + k}).second)
                open.push_back({x + i, y + j, z + k});
    }
    EXPECT_EQ(found, all);
    EXPECT_GT(wood, 100u);
}
TEST(VoxPersonTest, BodiesTouchAndDontPassThroughEachOther)
{
    Person a{[](double, double) { return 0.0; }}, b{[](double, double) { return 0.0; }, Person::Cowboy};
    a.place(-14, 0.5, 0);
    b.place(14, -0.5, 3.14159);
    double nearest = 99, bumped = 0;
    for (int i = 0; i < 420; ++i)
    {
        a.order(i > 30 ? 0.6 : 0, 0), b.order(i > 30 ? 0.6 : 0, 0);
        Person::step({&a, &b});
        const Vec3 p = a.pose(Person::Chest).at, q = b.pose(Person::Chest).at;
        nearest = std::min(nearest, length(p - q));
        bumped = std::max(bumped, a.rig().bumped);
        ASSERT_LT(length(p), 200) << "thrown away";
    }
    EXPECT_GT(nearest, 2.2);
    EXPECT_GT(bumped, 0.05);
    // And whoever stands in the way of a post is moved by it
    Person c{[](double, double) { return 0.0; }};
    c.place(0, 0, 0);
    for (int i = 0; i < 90; ++i)
        Person::step({&c}, {{{-10 + i * 0.25, 0, 0}, {15, 0, 0}, 26, 2.6}});
    EXPECT_GT(c.pose(Person::Pelvis).at.x, 5);
}
TEST(VoxPersonTest, LandsOnTheirHandsAndNotOnTheirHead)
{
    double head[2]{};
    int falls = 0, hands = 0;
    for (int lands = 0; lands < 2; ++lands)
        for (int i = 0; i < 48; ++i)
        {
            Person p{[](double, double) { return 0.0; }, static_cast<Person::Look>(i % 4)};
            p.braces = lands;
            p.place(0, 0, i);
            const double a = i * 0.55;
            for (int t = 0; t < 30; ++t) p.step();
            p.push({42 * std::cos(a), 0, 42 * std::sin(a)}, 4);
            double hit = 0;
            bool hand = false, body = false;
            for (int t = 0; t < 150 && !(p.down() && p.downFor() > Person::LANDS); ++t)
            {
                const double fast = length(p.rig().parts[Person::Head].speed);
                p.step();
                for (const Rig::Corner &c : p.rig().rest)
                    if (c.press > 0)
                    {
                        if (c.part == Person::Head && c.pressed == 0) hit = std::max(hit, fast);
                        if (!body && (c.part == Person::LeftHand || c.part == Person::RightHand)) hand = true;
                        if (c.part == Person::Head || c.part == Person::Chest) body = true;
                    }
            }
            head[lands] += hit;
            if (lands && p.down()) ++falls, hands += hand;
        }
    std::printf("the head comes down at %.0f, and %.0f without; hands first in %d of %d falls\n", head[1] / 48, head[0] / 48, hands, falls);
    EXPECT_LT(head[1], 0.7 * head[0]);
    EXPECT_GT(hands, falls * 3 / 4);
}
TEST(VoxPersonTest, GetsUpAgain)
{
    int falls = 0, up = 0;
    for (int i = 0; i < 48; ++i)
    {
        Person p{[](double, double) { return 0.0; }, static_cast<Person::Look>(i % 4)};
        p.place(0, 0, i);
        const double a = i * 0.77;
        p.push({50 * std::cos(a), 0, 50 * std::sin(a)}, 4);
        for (int t = 0; t < 200 && !p.down(); ++t) p.step();
        if (!p.down()) continue;
        ++falls;
        double stood = 0;
        for (int t = 0; t < 900 && stood < 1; ++t)
            p.step(), stood = p.down() ? 0 : stood + Person::FRAME;
        up += stood >= 1;
    }
    std::printf("%d of %d got up by themselves in 15 seconds\n", up, falls);
    EXPECT_GT(up, falls * 2 / 3);
}
// Which trough has water is only known by trying. Someone who remembers goes back to that one.
TEST(VoxMindTest, FindsWaterAndRemembersWhere)
{
    double thirst[2]{};
    for (int remembers = 0; remembers < 2; ++remembers)
        for (int life = 0; life < 24; ++life)
        {
            Mind m;
            m.remembers = remembers;
            std::vector<Mind::Thing> things{{Mind::Someone, 100, 40}};
            for (int i = 0; i < 5; ++i)
                things.push_back({Mind::Water, 30.0 + 70 * i, i % 2 ? 10.0 : 70.0, i == life % 5});
            things.push_back({Mind::Someone, 200, 40});
            for (int t = 0; t < 720; ++t)
            {
                Mind::Thing &me = things[0];
                m.think(me.x, me.z, things, 0, 0);
                if (const int w = m.wants(); w >= 0)
                    if (const double dx = things[w].x - me.x, dz = things[w].z - me.z, d = std::hypot(dx, dz); d > 7)
                        me.x += dx / d * 5.5, me.z += dz / d * 5.5;
                if (t > 240)
                    thirst[remembers] += m.needs().thirst / (24 * 479);
            }
        }
    std::printf("thirst %.2f, and %.2f for those who forget\n", thirst[1], thirst[0]);
    EXPECT_LT(thirst[1], 0.35);
    EXPECT_LT(thirst[1], 0.7 * thirst[0]);
}
TEST(VoxPersonTest, FeetThatCarryStayWhereTheyArePut)
{
    double slid = 0, went = 0;
    for (int i = 0; i < 8; ++i)
    {
        Person p{[](double, double) { return 0.0; }, static_cast<Person::Look>(i % Person::Looks)};
        p.place(0, 0, i);
        p.order(0.6, 0);
        std::array<Vec3, 2> last{};
        std::array<bool, 2> carried{};
        for (int f = 0; f < 480; ++f)
        {
            const Vec3 before = p.pose(Person::Pelvis).at;
            p.step();
            ASSERT_FALSE(p.fallen());
            for (int l = 0; l < 2; ++l)
            {
                const int part = Person::LeftFoot + Person::LEG * l;
                const Vec3 sole = p.pose(part).at + turned(p.pose(part).turn, p.rig().feet[Person::CORNERS * l + 1].at - p.center(part));
                double load = 0;
                for (int c = 0; c < Person::CORNERS; ++c)
                    load += p.rig().feet[Person::CORNERS * l + c].press;
                const bool carries = load > 0.2 * p.rig().mass() * Person::GRAVITY;
                if (carries && carried[l] && f > 90)
                    slid += std::hypot(sole.x - last[l].x, sole.z - last[l].z);
                carried[l] = carries, last[l] = sole;
            }
            if (f > 90)
                went += std::hypot(p.pose(Person::Pelvis).at.x - before.x, p.pose(Person::Pelvis).at.z - before.z);
        }
    }
    std::cout << "feet slide " << slid / went << " of the way walked\n"; // It was 1.5 before the ground remembered them
    EXPECT_LT(slid / went, 0.45);
}

// --- Voxels of several sizes in one tree
namespace
{
    VoxDag bumpy(uint32_t levels)
    {
        VoxDag t{levels};
        const int n = static_cast<int>(t.size());
        t.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
        {
            const int dx = static_cast<int>(x) - n / 2, dy = static_cast<int>(y) - n / 3, dz = static_cast<int>(z) - n / 2;
            return dx * dx + dy * dy + dz * dz < n * n / 12 ? (x * 7 + y * 3 + z) % 11 ? Cream : Icing : 0;
        });
        return t;
    }
    bool same(const VoxDag &a, const VoxDag &b) { return a.levels() == b.levels() && a.flatten() == b.flatten(); }
}

TEST(MixedSizesTest, FinerCostsNothingAndGoesBack)
{
    const VoxDag t = bumpy(5), f = t.finer(2);
    EXPECT_EQ(f.size(), 128u);
    EXPECT_EQ(f.bytes(), t.bytes());
    for (uint32_t i = 0; i < 128; i += 5)
        EXPECT_EQ(f.get(i, 40, 64), t.get(i / 4, 10, 16));
    EXPECT_TRUE(same(f.coarser(2), t));
    const auto b = t.box(), c = f.box();
    for (size_t a = 0; a < 3; ++a)
    {
        EXPECT_EQ(c.from[a], b.from[a] * 4);
        EXPECT_EQ(c.to[a], b.to[a] * 4);
    }
    // Something small on it is the only thing that costs more
    VoxDag g = f;
    g.set(64, 100, 64, Stone);
    EXPECT_LT(g.bytes(), t.bytes() + 600);
    EXPECT_TRUE(same(g.coarser(2), t));
    EXPECT_EQ(g.coarser(2, [](uint32_t, uint32_t y, uint32_t) { return y > 20; }).get(64, 100, 64), Stone);
    EXPECT_EQ(g.coarser(2, [](uint32_t, uint32_t y, uint32_t) { return y < 20; }).get(64, 100, 64), 0u);
}

TEST(MixedSizesTest, WholeTreesAreTheSameAsVoxelByVoxel)
{
    const VoxDag a = bumpy(5);
    VoxDag b{5};
    b.build([](uint32_t x, uint32_t y, uint32_t z) -> Material { return x > 9 && y > 3 && y < 20 && (x + z) % 7 ? Stone : 0; });
    VoxDag both = a;
    both.addUnder(b);
    const VoxDag in = a.where(b, [](Material m) { return m != 0; }), out = a.where(b, [](Material m) { return m == 0; }), one = a.allOf(Stone), part = a.part(16, 8, 8, 3);
    VoxDag copy{5};
    a.each([&](uint32_t x, uint32_t y, uint32_t z, Material m) { copy.set(x, y, z, m); });
    EXPECT_TRUE(same(copy, a));
    for (uint32_t z = 0; z < 32; ++z)
        for (uint32_t y = 0; y < 32; ++y)
            for (uint32_t x = 0; x < 32; ++x)
            {
                const Material p = a.get(x, y, z), q = b.get(x, y, z);
                ASSERT_EQ(both.get(x, y, z), p ? p : q);
                ASSERT_EQ(in.get(x, y, z), q ? p : 0u);
                ASSERT_EQ(out.get(x, y, z), q ? 0u : p);
                ASSERT_EQ(one.get(x, y, z), p ? Stone : 0u);
                if (x < 8 && y < 8 && z < 8)
                    ASSERT_EQ(part.get(x, y, z), a.get(x + 16, y + 8, z + 8));
            }
}

TEST(ShaverTest, TakesOneLayerForEachStrokeThroughEveryTree)
{
    // A block of two trees, side by side, standing on the floor
    VoxDag left{6}, right{6};
    left.build([](uint32_t x, uint32_t y, uint32_t z) -> Material { return x >= 16 && x < 32 && y < 20 && z >= 16 && z < 48 ? Stone : 0; });
    right.build([](uint32_t x, uint32_t y, uint32_t z) -> Material { return x >= 32 && x < 48 && y < 20 && z >= 16 && z < 48 ? Ink : 0; });
    Shaver shaver{{left, right}};
    const auto spot = shaver.aim({32.2f, 60, 32.2f}, {0, -1, 0}, VoxDag::Edit::Take, 8, 2, 1);
    ASSERT_TRUE(spot);
    EXPECT_EQ(spot->from, (VoxDag::Corner{28, 16, 28}));
    EXPECT_EQ(shaver.work(*spot, VoxDag::Edit::Take, 2, 0, false), 8u * 8 * 2);
    EXPECT_EQ(shaver.trees()[0].get(29, 18, 30), 0u); // From both of them
    EXPECT_EQ(shaver.trees()[1].get(34, 18, 30), 0u);
    EXPECT_EQ(shaver.trees()[1].get(34, 17, 30), Ink);
    EXPECT_EQ(shaver.work(*spot, VoxDag::Edit::Take, 2, 0, false), 0u); // No more of it in the same stroke
    shaver.again();
    EXPECT_EQ(shaver.work(*spot, VoxDag::Edit::Take, 2, 0, false), 8u * 8 * 2);

    // Adding grows each tree by itself, only on the outside, and never on the floor beside it
    Shaver adder{{left, right}};
    const auto corner = adder.aim({64, 1.5f, 32.2f}, {-1, 0, 0}, VoxDag::Edit::Add, 8, 1, 1);
    ASSERT_TRUE(corner);
    adder.work(*corner, VoxDag::Edit::Add, 1, SeedCube, false);
    EXPECT_EQ(volume(adder.trees()[0]), volume(left));
    EXPECT_GT(volume(adder.trees()[1]), volume(right));
    EXPECT_EQ(adder.trees()[1].get(48, 1, 32), SeedCube);
    EXPECT_EQ(adder.trees()[1].get(49, 0, 32), 0u);

    // Both sides alike
    Shaver both{{left, right}};
    const auto side = both.aim({20.2f, 60, 20.2f}, {0, -1, 0}, VoxDag::Edit::Take, 4, 1, 1);
    EXPECT_EQ(both.work(*side, VoxDag::Edit::Take, 1, 0, true), 32u);
    for (uint32_t x = 16; x < 32; ++x)
        EXPECT_EQ(both.trees()[0].get(x, 19, 20) == 0, both.trees()[1].get(63 - x, 19, 20) == 0);

    // On the bare floor
    Shaver floor{{VoxDag{5}}};
    EXPECT_FALSE(floor.aim({8.5f, 20, 8.5f}, {0, -1, 0}, VoxDag::Edit::Take, 4, 1, 1));
    const auto bare = floor.aim({8.5f, 20, 8.5f}, {0, -1, 0}, VoxDag::Edit::Add, 4, 1, 1);
    ASSERT_TRUE(bare);
    EXPECT_EQ(floor.work(*bare, VoxDag::Edit::Add, 1, Ink, false), 16u);
}

TEST(ShaverTest, LeavesHollowsAloneAndIsQuick)
{
    VoxDag shell{8};
    shell.build([](uint32_t x, uint32_t y, uint32_t z) -> Material { const double r = std::hypot(x - 127.5, y - 127.5, z - 127.5); return r < 100 && r > 80 ? Stone : 0; });
    Shaver shaver{{shell}};
    const auto spot = shaver.aim({128, 250, 128}, {0, -1, 0}, VoxDag::Edit::Add, 128, 16, 1);
    ASSERT_TRUE(spot);
    const auto began = std::chrono::steady_clock::now();
    EXPECT_GT(shaver.work(*spot, VoxDag::Edit::Add, 16, Ink, false), 10000u);
    std::cout << "largest: " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
    EXPECT_EQ(shaver.trees()[0].get(128, 200, 128), 0u); // Inside
    EXPECT_EQ(shaver.trees()[0].get(128, 229, 128), Ink);
    const auto small = shaver.aim({128, 250, 128}, {0, -1, 0}, VoxDag::Edit::Take, 16, 4, 1);
    const auto then = std::chrono::steady_clock::now();
    shaver.work(*small, VoxDag::Edit::Take, 4, 0, false);
    std::cout << "usual: " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - then).count() << " ms\n";
}
