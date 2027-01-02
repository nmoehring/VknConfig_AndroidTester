// Programs: recipes that say what keys do, and what happens when
#include <gtest/gtest.h>

#include <fstream>
#include <sstream>

#include "../Voxigen/include/VoxGrowth.hpp"
#include "../Voxigen/include/VoxMotion.hpp"
#include "../Voxigen/include/VoxRecipe.hpp"
#include "../Voxigen/include/VoxRuin.hpp"

using namespace voxigen;

namespace
{
    std::string written(const std::string &name)
    {
        const std::string here = __FILE__;
        std::ifstream in{here.substr(0, here.find_last_of("/\\") + 1) + "../Voxigen/recipes/" + name + ".txt"};
        std::stringstream s;
        s << in.rdbuf();
        return s.str();
    }
    Recipe grown(const std::string &text, Recipe::State state = {})
    {
        Recipe r{text, 1, std::move(state)};
        EXPECT_TRUE(r.good()) << r.line() << ": " << r.error();
        r.grow(r.steps());
        return r;
    }
    size_t different(const Recipe &r, const VoxDag &t)
    {
        size_t n = 0;
        for (uint32_t z = 0; z < t.size(); ++z)
            for (uint32_t y = 0; y < t.size(); ++y)
                for (uint32_t x = 0; x < t.size(); ++x)
                    n += r.get(x, y, z) != t.get(x, y, z);
        return n;
    }
    size_t count(const Recipe &r, Material m)
    {
        size_t n = 0;
        for (uint32_t z = 0; z < r.size(); ++z)
            for (uint32_t y = 0; y < r.tall(); ++y)
                for (uint32_t x = 0; x < r.size(); ++x)
                    n += r.get(x, y, z) == m;
        return n;
    }
    const std::string FLOOR = "world 32\nbox 0:32 0 0:32 cream\n";
}

TEST(ProgramTest, CrystalAndRuleAreTheSameAsText)
{
    for (int code : {686, 942, 4, 1023})
        EXPECT_EQ(different(grown(written("programs/crystal"), {{"code", code}}), growCrystal(7, GrowthRule::fromCode(static_cast<uint32_t>(code)))), 0u) << code;
    for (int code : {30, 110, 73})
        EXPECT_EQ(different(grown(written("programs/rule"), {{"code", code}}), growRule(7, static_cast<uint8_t>(code))), 0u) << code;
}

TEST(ProgramTest, TheCakeIsAsGoodAsTheSame) // Only round edges differ, as recipes have whole numbers
{
    for (int seed : {0, 57})
        for (int eaten : {1, 4})
        {
            CakeRecipe c;
            c.top = 30, c.middle = 90, c.bottom = 170, c.seed = static_cast<uint32_t>(seed), c.eaten = static_cast<uint32_t>(eaten);
            EXPECT_LT(different(grown(written("programs/cake"), {{"seed_", seed}, {"eaten", eaten}}), growCake(7, c)), 700u);
        }
}

TEST(ProgramTest, KeysChangeNumbersSayAndPaint)
{
    Recipe r = grown(FLOOR + "slider high 3 1:9\nvalue many 0\nkey f1 more {many}\n set many many+typed\n box many 1 0 red\n say {many} and {high*2}\nend\nlit f1 many>4\nkey f2 up\n set high high+1\nend\nwhen many>=9\n say done\n buzz 2\nend");
    EXPECT_EQ(r.shown().at(0).label, "more 0");
    EXPECT_FALSE(r.shown().at(0).lit);
    auto h = r.press("f1", 5);
    EXPECT_TRUE(h.any && h.painted && !h.again);
    EXPECT_EQ(h.said, "5 and 6");
    EXPECT_EQ(r.get(5, 1, 0), SeedCube);
    EXPECT_TRUE(r.shown().at(0).lit);
    EXPECT_EQ(r.press("f1", 5).said, "done"); // It became so
    EXPECT_EQ(r.press("f1", 5).said, "15 and 6"); // And was so already
    h = r.press("f2");
    EXPECT_TRUE(h.again && !h.painted);
    EXPECT_EQ(r.state().at("high"), 4);
    EXPECT_FALSE(r.press("up").any);
    for (int i = 0; i < 9; ++i)
        r.press("f2");
    EXPECT_EQ(r.state().at("high"), 9);
}

TEST(ProgramTest, TimeFingersAndPlaces)
{
    Recipe r = grown(FLOOR + "value ticks 0\nvalue began 0\nwhen start\n set began began+1\nend\nwhen every 100\n set ticks ticks+1\nend\nwhen tap\n box besidex besidey besidez mint\nend\nwhen near 20 20 4\n go 2 3 90\nend");
    r.pass(0);
    for (int i = 0; i < 20; ++i)
        r.pass(50, 0, 0);
    EXPECT_EQ(r.state().at("ticks"), 10);
    EXPECT_EQ(r.state().at("began"), 1);
    const auto t = r.look({10.5, 20, 12.5}, {0, -1, 0}, 100);
    ASSERT_TRUE(t.has_value());
    EXPECT_TRUE(r.tap(t->at, t->beside).painted);
    EXPECT_EQ(r.get(10, 1, 12), 6u);
    const auto h = r.pass(10, 21, 19);
    ASSERT_TRUE(h.go.has_value());
    EXPECT_EQ((*h.go), (std::array<int, 3>{2, 3, 90}));
    EXPECT_FALSE(r.pass(10, 21, 20).go.has_value()); // Only on coming
}

TEST(ProgramTest, LifeGoesOnAndSandIsNeverLost)
{
    Recipe life = grown(written("programs/life"));
    life.press("f4"); // A gun of 36 cells, that is back where it was after 30 steps, and has made one glider of 5
    for (int i = 0; i < 30; ++i)
        life.pass(220);
    EXPECT_EQ(count(life, 3), 41u);
    Recipe sand = grown(written("programs/sand"));
    for (int i = 0; i < 200; ++i)
        sand.pass(60);
    sand.press("f1");
    const size_t before = count(sand, 1);
    EXPECT_GT(before, 1000u);
    for (int i = 0; i < 200; ++i)
        sand.pass(60);
    EXPECT_EQ(count(sand, 1), before);
}

TEST(ProgramTest, WhatIsWrongIsSaidBeforeItHappens)
{
    const auto wrong = [](const std::string &text) { const Recipe r{FLOOR + text, 1}; return std::to_string(r.line()) + ": " + r.error(); };
    EXPECT_EQ(wrong("key f9 x\nend").substr(0, 21), "3: There is no key f9");
    EXPECT_EQ(wrong("key f1 x\n set a 3\nend").substr(0, 8), "4: a is ");
    EXPECT_EQ(wrong("set a 3"), "3: set belongs in a key or a when.");
    EXPECT_EQ(wrong("key f1 x\n world 64\nend").substr(0, 3), "4: ");
    EXPECT_EQ(wrong("value a 0\nwhen every 9\n repeat i 0:100000\n  box 0:32 0:32 0:32 any(9,x,y,z,i)\n end\nend").find("too much work") != std::string::npos, true);
    EXPECT_EQ(wrong("key f1 x"), wrong("key f1 x")); // Without an end
    Recipe loop = grown(FLOOR + "value a 0\nwhen a%2==0\n set a a+1\nend\nwhen a%2==1\n set a a+1\nend");
    loop.pass(10); // It ends, although what it says never would
    SUCCEED();
}

TEST(ProgramTest, EverythingThatComesWithItCanBeRead)
{
    for (const char *name : {"shop", "town", "woods", "cabin", "programs/cake", "programs/crystal", "programs/rule", "programs/life", "programs/sand"})
    {
        const Recipe r{written(name), 1};
        EXPECT_TRUE(r.good()) << name << " " << r.line() << ": " << r.error();
    }
}

TEST(Recipe, GoesOnWithMoreLines)
{
    using namespace voxigen;
    const std::string first = "world 32\ngrow a 45\nbox 0:32 0:2 0:32 wood if on(a, x, z)\n", more = first + "origin 0 0 0\nball 16 8 16 9 red\n";
    Recipe before{first, 5}, after{more, 5}, whole{more, 5}, other{more, 6};
    before.grow(before.steps());
    before.changes();
    EXPECT_FALSE(other.goOn(before));
    ASSERT_TRUE(after.goOn(before));
    after.grow(after.steps()), whole.grow(whole.steps());
    for (uint32_t z = 0; z < 32; ++z)
        for (uint32_t y = 0; y < 32; ++y)
            for (uint32_t x = 0; x < 32; ++x) ASSERT_EQ(after.get(x, y, z), whole.get(x, y, z));
}

TEST(Recipe, PutsModelsAndKnowsItsGravityAndSky)
{
    using namespace voxigen;
    auto tree = std::make_shared<VoxDag>(4u);
    tree->set(3, 1, 5, 7), tree->set(4, 1, 5, 7), tree->set(3, 2, 5, 9); // Two long, two high, one deep
    Recipe::models()["thing"] = {tree, 0, {3, 1, 5}, {5, 3, 6}};
    const std::string text = "world 64 fine 2\ngravity 40\nhour 22 30\nday 60\nbox 0:64 0:2 0:64 wood\nmodel thing 20 2 20\nmodel thing 40 2 40 turn 1\nmodel nobody 1 1 1";
    Recipe r{text, 1};
    ASSERT_TRUE(r.good()) << r.error();
    r.grow(r.steps());
    EXPECT_EQ(r.gravity(), 40);
    EXPECT_EQ(r.hour(), 22 * 60 + 30);
    EXPECT_EQ(r.day(), 60);
    ASSERT_EQ(r.missing().size(), 1u);
    EXPECT_EQ(r.missing()[0], "nobody");
    ASSERT_EQ(r.placed().size(), 2u);
    EXPECT_EQ(r.placed()[1].line, 7);
    int seven = 0, nine = 0;
    for (uint32_t z = 0; z < 64; ++z)
        for (uint32_t y = 0; y < 64; ++y)
            for (uint32_t x = 0; x < 64; ++x) seven += r.get(x, y, z) == 7, nine += r.get(x, y, z) == 9;
    EXPECT_EQ(seven, 2 * 2 * 8);
    EXPECT_EQ(nine, 2 * 8); // Each voxel is two a side here
    EXPECT_EQ(r.get(18, 2, 19), 7u);
    EXPECT_EQ(r.get(18, 4, 19), 9u);
    EXPECT_EQ(r.get(20, 4, 19), 0u);
    const auto &p = r.placed()[1];
    EXPECT_EQ(p.to[0] - p.from[0], 2);
    EXPECT_EQ(p.to[2] - p.from[2], 4);
    Recipe::models().clear();
}

// --- What stands carries its own weight (see VoxRuin.hpp)
namespace
{
    // A deck on four posts, 40 wide, with a tower on it
    Recipe deck(int posts = 4)
    {
        std::string text = "name Deck\nworld 128\norigin 0 4 0\nbox 0:128 -4:0 0:128 matcha\nbox 40:80 20:24 40:80 plank\nbox 56:64 24:44 56:64 brick\nwalk 10 64\n";
        const char *all[]{"box 40:46 0:20 40:46 timber\n", "box 74:80 0:20 40:46 timber\n", "box 40:46 0:20 74:80 timber\n", "box 74:80 0:20 74:80 timber\n"};
        for (int i = 0; i < posts; ++i) text += all[i];
        Recipe r{text, 1};
        EXPECT_TRUE(r.good()) << r.error();
        r.grow(r.steps());
        return r;
    }
    size_t solid(const Recipe &r)
    {
        size_t n = 0;
        for (uint32_t z = 0; z < r.size(); ++z) for (uint32_t y = 0; y < r.tall(); ++y) for (uint32_t x = 0; x < r.size(); ++x) n += r.get(x, y, z) != 0;
        return n;
    }
}
TEST(Ruin, StandsUntilWhatHoldsItIsGone)
{
    Recipe place = deck();
    Ruin ruin{place, 0};
    EXPECT_FALSE(ruin.busy());
    const auto run = [&](int frames) { for (int i = 0; i < frames && ruin.busy(); ++i) ruin.step(); };
    // One post is hit. The others hold the deck and its tower, as long as they can.
    ASSERT_TRUE(ruin.hit({43, 14, 43}, 6, {10, 0, 0}));
    run(1200);
    EXPECT_EQ(place.get(43, 14, 43), 0u);
    EXPECT_NE(place.get(60, 40, 60), 0u);
    // Without any, all of it comes down, and lies there
    ruin.hit({77, 14, 43}, 6, {}), ruin.hit({43, 14, 77}, 6, {}), ruin.hit({77, 14, 77}, 6, {});
    const size_t before = solid(place);
    run(3000);
    EXPECT_FALSE(ruin.busy());
    EXPECT_EQ(place.get(60, 46, 60), 0u);
    double low = 0, count = 0;
    for (uint32_t z = 0; z < 128; ++z) for (uint32_t y = 4; y < 128; ++y) for (uint32_t x = 0; x < 128; ++x) if (place.get(x, y, z)) low += y, ++count;
    EXPECT_LT(low / count, 16); // The deck was at 26
    EXPECT_GT(static_cast<double>(solid(place)) - 128 * 128 * 4, (static_cast<double>(before) - 128 * 128 * 4) * 0.6); // Most of it is still there, somewhere
    std::array<int, 4> where{};
    EXPECT_TRUE(ruin.changed(where));
    EXPECT_FALSE(ruin.changed(where));
}
TEST(Ruin, ABallGoesThroughAWall)
{
    Recipe place{"name Wall\nworld 128\norigin 0 4 0\nbox 0:128 -4:0 0:128 matcha\nbox 60:63 0:40 20:108 plank\nwalk 10 64\n", 1};
    place.grow(place.steps());
    Ruin ruin{place, 0};
    ruin.ball({20, 24, 64}, {170, 10, 0});
    ASSERT_EQ(ruin.pieces().size(), 1u);
    for (int i = 0; i < 1500 && ruin.busy(); ++i) ruin.step();
    EXPECT_EQ(place.get(61, 24, 64), 0u);
    EXPECT_NE(place.get(61, 10, 30), 0u); // The wall stands
    EXPECT_TRUE(ruin.pieces().empty());
}

TEST(Ruin, WhatLandsHardGoesToPieces)
{
    // A block of glass and one of iron, each on a thin post, high up
    for (const std::string what : {"glass", "iron"})
    {
        Recipe place{"name Tower\nworld 128\norigin 0 4 0\nbox 0:128 -4:0 0:128 matcha\nbox 62:66 0:50 62:66 timber\nbox 54:74 50:66 54:74 " + what + "\nwalk 10 64\n", 1};
        ASSERT_TRUE(place.good()) << place.error();
        place.grow(place.steps());
        Ruin ruin{place, 0};
        ruin.hit({64, 46, 64}, 5, {});
        size_t most = 0, whole = 0;
        for (int i = 0; i < 1800 && ruin.busy(); ++i)
        {
            ruin.step();
            size_t many = 0;
            for (const auto &p : ruin.pieces()) many += p->voxels > 150, whole = std::max(whole, p->voxels);
            most = std::max(most, many);
        }
        EXPECT_GT(whole, 1500u);
        if (what == "glass") EXPECT_GE(most, 6u);
        else EXPECT_LE(most, 3u);
        EXPECT_FALSE(ruin.busy());
    }
}

// What the guides say has to work
TEST(GuidesTest, EveryExampleInThemGrows)
{
    const std::string here = __FILE__;
    std::ifstream in{here.substr(0, here.find_last_of("/\\") + 1) + "../../docs/GUIDES.md"};
    std::stringstream all;
    all << in.rdbuf();
    const std::string s = all.str();
    int recipes = 0, motions = 0;
    for (size_t at = 0; (at = s.find("```", at)) != std::string::npos;)
    {
        const size_t from = s.find('\n', at) + 1, to = s.find("```", from);
        ASSERT_NE(to, std::string::npos);
        const std::string kind = s.substr(at + 3, from - at - 4), text = s.substr(from, to - from);
        at = to + 3;
        if (kind == "motion")
        {
            ++motions;
            try { EXPECT_FALSE(Motion::read(text).name.empty()); }
            catch (const Motion::Wrong &w) { ADD_FAILURE() << text << "line " << w.line << ": " << w.why; }
            continue;
        }
        ++recipes;
        Recipe r = grown(text);
        EXPECT_TRUE(r.good()) << text << r.line() << ": " << r.error();
        for (const auto &key : r.keys())
            for (int k = 0; k < 7; ++k) EXPECT_EQ(r.press(key.name).wrong, "") << text;
    }
    EXPECT_GE(recipes, 3);
    EXPECT_GE(motions, 1);
}

TEST(ProgramTest, LampsNeedWiresThatAreWhole)
{
    const auto on = [](const std::string &more) { Recipe r("name Lamps\nworld 128\nbox 0:128 0:2 0:128 stone\nbox 10:12 0:20 10:12 iron\npower 11 19 11\nwire 11 20 11  60 30 11 6\nwire 60 30 11  90 30 11\nlamp 90 28 11 cream 60 bulb\nlamp 20 10 90 butter 40\nlamp 5 10 90 cream 40 bulb\n" + more, 1); EXPECT_TRUE(r.good()) << r.error(); r.grow(100000); return r.shining(); };
    EXPECT_EQ(on(""), (std::vector<char>{1, 1, 0})); // By two wires, by itself, and by nothing
    EXPECT_EQ(on("carve 70:72 0:60 0:30"), (std::vector<char>{0, 1, 0}));
    EXPECT_EQ(on("carve 8:14 0:20 8:14"), (std::vector<char>{0, 1, 0}));
    EXPECT_EQ(on("carve 0:128 5:12 80:100"), (std::vector<char>{1, 0, 0}));
}

TEST(ProgramTest, WorldsSayHowTheyAndTheirPeopleAreDrawn)
{
    const Recipe r = grown(FLOOR + "look style cartoon\nlook cowboy bits8\nlook people own");
    EXPECT_EQ(r.seen().at("style"), "cartoon");
    EXPECT_EQ(r.seen().at("cowboy"), "bits8");
    EXPECT_EQ(r.seen().at("people"), "own");
    EXPECT_FALSE((Recipe{FLOOR + "look style crayon", 1, {}}).good());
}
