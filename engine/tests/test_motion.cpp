// Skeletons and motions: names, fitting, and that anything with bones can follow
#include <random>
#include <gtest/gtest.h>

#include <cmath>
#include <fstream>
#include <sstream>

#include "../Voxigen/include/VoxMotion.hpp"
#include "../Voxigen/include/VoxPosing.hpp"
#include "../Voxigen/include/VoxFollow.hpp"
#include "../Voxigen/include/VoxFolk.hpp"
#include "../Voxigen/include/VoxRecipe.hpp"
#include "../Voxigen/include/VoxShell.hpp"

using namespace voxigen;

namespace
{
    std::string written(const std::string &name)
    {
        const std::string here = __FILE__;
        std::ifstream in{here.substr(0, here.find_last_of("/\\") + 1) + "../Voxigen/recipes/motions/" + name + ".txt"};
        std::stringstream s;
        s << in.rdbuf();
        return s.str();
    }
    std::vector<std::string> named(std::vector<std::pair<std::string, int>> bones)
    {
        std::vector<Take::Bone> all;
        for (auto &[name, above] : bones) all.push_back({name, above, {}});
        return boneNames(all);
    }
    size_t count(const VoxDag &t)
    {
        size_t n = 0;
        for (Material m : t.grid()) n += m != 0;
        return n;
    }
    double low(const VoxDag &t)
    {
        const auto g = t.grid();
        const size_t n = t.size();
        for (size_t y = 0; y < n; ++y)
            for (size_t z = 0; z < n; ++z)
                for (size_t x = 0; x < n; ++x)
                    if (g[(z * n + y) * n + x]) return static_cast<double>(y);
        return -1;
    }
    // Someone in a T, who walks and moves ahead, facing z as most files have them
    std::string bvh()
    {
        std::string s = "HIERARCHY\nROOT Hips\n{\nOFFSET 0 0 0\nCHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation\n";
        const auto leg = [&](const std::string &side, int x)
        {
            s += "JOINT " + side + "UpLeg\n{\nOFFSET " + std::to_string(x) + " 0 0\nCHANNELS 3 Zrotation Xrotation Yrotation\nJOINT " + side + "Leg\n{\nOFFSET 0 -42 0\nCHANNELS 3 Zrotation Xrotation Yrotation\nJOINT " + side + "Foot\n{\nOFFSET 0 -40 0\nCHANNELS 3 Zrotation Xrotation Yrotation\nEnd Site\n{\nOFFSET 0 0 10\n}\n}\n}\n}\n";
        };
        const auto arm = [&](const std::string &side, int x) { s += "JOINT " + side + "Arm\n{\nOFFSET " + std::to_string(x) + " 40 0\nCHANNELS 3 Zrotation Xrotation Yrotation\nJOINT " + side + "ForeArm\n{\nOFFSET " + std::to_string(x * 2) + " 0 0\nCHANNELS 3 Zrotation Xrotation Yrotation\nEnd Site\n{\nOFFSET " + std::to_string(x) + " 0 0\n}\n}\n}\n"; };
        leg("Left", 9), leg("Right", -9), arm("Left", 15), arm("Right", -15);
        s += "}\nMOTION\nFrames: 31\nFrame Time: 0.0333333\n";
        for (int f = 0; f <= 30; ++f)
        {
            const double a = 25 * std::sin(f * 2 * M_PI / 30);
            std::stringstream l;
            l << "0 82 " << f * 4 << " 0 0 0 " << "0 " << -a << " 0 0 0 0 0 0 0 " << "0 " << a << " 0 0 0 0 0 0 0 " << "-90 0 0 0 0 0 " << "90 0 0 0 0 0\n";
            s += l.str();
        }
        return s;
    }
}

TEST(MotionTest, KnowsBonesByManyNames)
{
    EXPECT_EQ(named({{"mixamorig:Hips", -1}, {"mixamorig:Spine", 0}, {"mixamorig:Spine1", 1}, {"mixamorig:Spine2", 2}, {"mixamorig:LeftShoulder", 3}, {"mixamorig:LeftArm", 4}, {"mixamorig:LeftForeArm", 5}, {"mixamorig:LeftHand", 6}, {"mixamorig:LeftUpLeg", 0}, {"mixamorig:LeftLeg", 8}, {"mixamorig:LeftFoot", 9}, {"mixamorig:LeftToeBase", 10}}),
              (std::vector<std::string>{"hips", "belly", "spine", "chest", "collar.l", "upperarm.l", "forearm.l", "hand.l", "thigh.l", "shin.l", "foot.l", "toes.l"}));
    EXPECT_EQ(named({{"hip", -1}, {"rThigh", 0}, {"rShin", 1}, {"rFoot", 2}, {"abdomen", 0}, {"chest", 4}, {"rCollar", 5}, {"rShldr", 6}, {"head", 5}})[1], "thigh.r");
    EXPECT_EQ(named({{"Pelvis", -1}, {"thigh.L", 0}, {"shin.L", 1}, {"foot.L", 2}, {"upper_arm.R", 0}, {"forearm.R", 4}, {"hand.R", 5}}), (std::vector<std::string>{"hips", "thigh.l", "shin.l", "foot.l", "upperarm.r", "forearm.r", "hand.r"}));
    EXPECT_EQ(named({{"Hips", -1}, {"LeftHip", 0}, {"LeftKnee", 1}, {"LeftAnkle", 2}, {"LeftShoulder", 0}, {"LeftElbow", 4}, {"LeftWrist", 5}}), (std::vector<std::string>{"hips", "thigh.l", "shin.l", "foot.l", "upperarm.l", "forearm.l", "hand.l"}));
    EXPECT_EQ(named({{"b_Hip_01", -1}, {"b_LeftLeg01_015", 0}, {"b_LeftLeg02_016", 1}, {"b_Tail01_012", 0}, {"b_Tail02_013", 3}}), (std::vector<std::string>{"hips", "thigh.l", "shin.l", "tail1", "tail2"}));
    EXPECT_EQ(named({{"hand.R", -1}, {"f_index.01.R", 0}, {"f_index.02.R", 1}, {"thumb.01.R", 0}, {"RightHandPinky1", 0}}), (std::vector<std::string>{"hand.r", "index1.r", "index2.r", "thumb1.r", "pinky1.r"}));
}

TEST(MotionTest, WordsGoInAndOutTheSame)
{
    for (const char *name : {"breathe", "walk", "run", "jump", "dance", "wave", "trot", "slither"})
    {
        Motion a, b;
        try { a = Motion::read(written(name)), b = Motion::read(a.write()); }
        catch (const Motion::Wrong &w) { FAIL() << name << " " << w.line << ": " << w.why; }
        ASSERT_EQ(a.bones(), b.bones()) << name;
        for (size_t i = 0; i < a.bones().size(); ++i)
            for (double t : {0.0, 0.3, 0.77})
            {
                const Quat d = back(a.turn(static_cast<int>(i), t)) * b.turn(static_cast<int>(i), t);
                EXPECT_LT(2 * std::acos(std::min(1.0, std::abs(d.w))), 0.03) << name << " " << a.bones()[i];
            }
    }
    const auto wrong = [](const std::string &text) { try { Motion::read(text); } catch (const Motion::Wrong &w) { return w.line; } return -1; };
    EXPECT_EQ(wrong("motion A\nbone head nod 3"), 2);
    EXPECT_EQ(wrong("motion A\nloop\nbone head swing 3 4"), 3); // Waves come in pairs
    EXPECT_EQ(wrong("motion A\nonce\nbone head swing 3 4"), -1);
    EXPECT_EQ(wrong("hello"), 1);
    EXPECT_EQ(wrong("motion A\nbone head swing nan"), 2);
}

TEST(MotionTest, ARecordingBecomesAFewWaves)
{
    const Take take = Take::fromBvh(bvh());
    ASSERT_EQ(take.frames.size(), 31u);
    double off = 99;
    const Motion m = Motion::from(take, {}, &off);
    EXPECT_TRUE(m.loops);
    EXPECT_FALSE(m.flies);
    EXPECT_LT(off, 3);
    EXPECT_NEAR(m.seconds, 1, 0.01);
    EXPECT_NEAR(m.go, 120.0 / 82 * 100, 3); // Ahead, whichever way that was in the file
    EXPECT_LT(m.write().size(), 700u);
    // The thigh swings 25 degrees ahead, and arms that were held out in a T are down at 0
    const Vec3 thigh = turned(m.turn(m.find("thigh.l"), 0.25), {0, -1, 0}), arm = turned(m.turn(m.find("upperarm.l"), 0.25), {0, -1, 0});
    EXPECT_NEAR(std::atan2(thigh.x, -thigh.y) * 180 / M_PI, 25, 2);
    EXPECT_NEAR(arm.y, -1, 0.02);
    EXPECT_THROW(Take::fromBvh("HIERARCHY ROOT"), std::runtime_error);
    EXPECT_THROW(Take::fromBvh("a b c"), std::runtime_error);
}

TEST(MotionTest, SomeoneFollowsItAndLosesNothing)
{
    const Puppet p = Puppet::person(3);
    ASSERT_EQ(p.pieces().size(), 15u);
    ASSERT_EQ(p.joints().size(), 14u);
    size_t all = 0;
    for (const auto &t : p.pieces()) all += count(t);
    for (const char *name : {"walk", "run", "dance"})
    {
        const Motion m = Motion::read(written(name));
        for (double t : {0.0, 0.2, 0.5})
        {
            const VoxDag d = p.drawn(m, t, 7);
            EXPECT_GT(count(d), all * 0.85) << name; // Some are inside of each other where it bends
            EXPECT_LT(count(d), all * 1.1) << name;
            if (!m.flies) { EXPECT_LE(low(d), 1) << name; }
        }
    }
    // The jump leaves the ground, and comes back
    const Motion jump = Motion::read(written("jump"));
    double most = 0;
    for (int i = 0; i < 20; ++i) most = std::max(most, low(p.drawn(jump, jump.seconds * i / 20, 7)));
    EXPECT_GT(most, 12);
    EXPECT_LE(low(p.drawn(jump, 0, 7)), 3);
}

TEST(MotionTest, BonesGoIntoAnyModel)
{
    // Someone made of boxes, whose arms hang down
    VoxDag t{6};
    t.build([](uint32_t x, uint32_t y, uint32_t z) -> Material
    {
        const auto in = [&](int a, int b, int c, int d, int e, int f) { return static_cast<int>(x) >= a && static_cast<int>(x) < b && static_cast<int>(y) >= c && static_cast<int>(y) < d && static_cast<int>(z) >= e && static_cast<int>(z) < f; };
        if (in(28, 36, 0, 26, 25, 31) || in(28, 36, 0, 26, 33, 39)) return 5;
        if (in(27, 37, 26, 44, 24, 40)) return 4;
        if (in(29, 35, 22, 43, 18, 23) || in(29, 35, 22, 43, 41, 46)) return 7;
        if (in(27, 37, 44, 56, 27, 37)) return 9;
        return 0;
    });
    const Puppet p = Puppet::planned(t, {});
    ASSERT_EQ(p.pieces().size(), 11u);
    size_t all = 0;
    for (const auto &one : p.pieces()) all += count(one);
    EXPECT_EQ(all, count(t)); // Every voxel is in one of them
    const auto piece = [&](const char *name) { return static_cast<size_t>(std::find(p.names().begin(), p.names().end(), name) - p.names().begin()); };
    EXPECT_NEAR(static_cast<double>(count(p.pieces()[piece("upperarm.l")])), 6 * 5 * 10.5, 100);
    EXPECT_GT(p.center(static_cast<int>(piece("thigh.r"))).z, 32); // Right is right
    Puppet::Plan snake;
    snake.kind = Puppet::Snake;
    EXPECT_EQ(Puppet::planned(t, snake).pieces().size(), 8u);
    Puppet::Plan legs;
    legs.kind = Puppet::FourLegs;
    EXPECT_GE(Puppet::planned(t, legs).pieces().size(), 3u);
}

TEST(MotionTest, EveryBoneWithEnoughVoxelsIsKept)
{
    // A big body with a hand whose fingers are tiny next to it, but large enough to turn
    VoxDag t{7}, tags{7};
    std::vector<Take::Bone> bones{{"Hips", -1, {{60, 40, 64}, {}}}, {"LeftArm", 0, {{60, 70, 40}, {}}}, {"LeftHand", 1, {{60, 70, 20}, {}}}};
    const std::vector<std::string> fingers{"Thumb", "Index", "Middle", "Ring", "Pinky"};
    for (int f = 0; f < 5; ++f)
        for (int k = 0; k < 3; ++k)
            bones.push_back({"LeftHand" + fingers[static_cast<size_t>(f)] + std::to_string(k + 1), k ? static_cast<int>(bones.size()) - 1 : 2, {{50.0 + f * 4, 70, 14.0 - k * 4}, {}}});
    const auto tag = [](int x, int y, int z) -> Material
    {
        if (x >= 40 && x < 80 && y < 100 && z >= 44 && z < 90) return 1;
        if (x >= 55 && x < 65 && y >= 65 && y < 75 && z >= 24 && z < 44) return 2;
        if (x >= 48 && x < 70 && y >= 67 && y < 73 && z >= 14 && z < 24) return 3;
        for (int f = 0; f < 5; ++f)
            if (x >= 49 + f * 4 && x < 51 + f * 4 && y >= 69 && y < 71 && z >= 2 && z < 14) return static_cast<Material>(4 + f * 3 + (13 - z) / 4);
        return 0;
    };
    tags.build([&](uint32_t x, uint32_t y, uint32_t z) { return tag(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)); });
    t.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material { return tag(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)) ? 5 : 0; });
    const Puppet p = Puppet::from(t, tags, bones);
    EXPECT_EQ(p.pieces().size(), 18u);
    EXPECT_EQ(p.names()[3], "thumb1.l");
    EXPECT_EQ(p.names()[17], "pinky3.l");
}

TEST(MotionTest, JointsCanBeMoved)
{
    const Puppet p = Puppet::person(3);
    const auto joint = [&](const Puppet &q, const std::string &name)
    {
        for (size_t j = 0; j < q.joints().size(); ++j)
            if (q.names()[static_cast<size_t>(q.child(static_cast<int>(j)))] == name) return static_cast<int>(j);
        return -1;
    };
    const auto size = [](const Puppet &q, const std::string &name) { return count(q.pieces()[static_cast<size_t>(std::find(q.names().begin(), q.names().end(), name) - q.names().begin())]); };
    const auto all = [](const Puppet &q) { size_t n = 0; for (const auto &t : q.pieces()) n += count(t); return n; };
    const int knee = joint(p, "shin.l"), other = joint(p, "shin.r");
    ASSERT_GE(knee, 0);
    EXPECT_EQ(p.twin(knee), other);
    EXPECT_EQ(p.twin(joint(p, "head")), -1);
    const Vec3 was = p.joints()[static_cast<size_t>(knee)].at, up = was + Vec3{0, 6, 0};
    const Puppet q = p.moved(knee, up, true);
    EXPECT_GT(size(q, "shin.l"), size(p, "shin.l") + 30); // Six more of the leg are shin now
    EXPECT_EQ(all(q), all(p)); // And nothing is lost
    EXPECT_EQ(size(q, "shin.r"), size(p, "shin.r"));
    EXPECT_NEAR(static_cast<double>(size(q.moved(knee, was, true), "shin.l")), static_cast<double>(size(p, "shin.l")), 40);
    EXPECT_EQ(size(p.moved(knee, up, false), "shin.l"), size(p, "shin.l")); // Only the hinge
    const Vec3 m = p.mirrored(knee, up), there = p.joints()[static_cast<size_t>(other)].at;
    EXPECT_NEAR(m.y, up.y, 0.01);
    EXPECT_NEAR(m.z, there.z, 0.6);
    // From the front, a finger on the knee finds the middle of the leg
    const auto inside = p.middle(knee, {was.x + 100, was.y, was.z}, {-1, 0, 0});
    ASSERT_TRUE(inside.has_value());
    EXPECT_NEAR(inside->x, was.x, 4);
    EXPECT_FALSE(p.middle(knee, {was.x + 100, was.y, was.z + 60}, {-1, 0, 0}).has_value());
}

TEST(MotionTest, FinerVoxelsMoveTheSame)
{
    // The same body with voxels a quarter as long, and something tiny on its hat
    const Puppet p = Puppet::person(3);
    std::vector<VoxDag> pieces;
    std::vector<Puppet::Joint> joints = p.joints();
    for (const auto &t : p.pieces()) pieces.push_back(t.finer(2));
    for (auto &j : joints) j.at = j.at * 4;
    const Puppet q{pieces, p.names(), joints};
    EXPECT_NEAR(q.hips(), p.hips() * 4, 0.01);
    const Motion m = Motion::read(written("walk"));
    const VoxDag a = p.drawn(m, 0.2, 7), b = q.drawn(m, 0.2, 7, 4);
    EXPECT_NEAR(static_cast<double>(count(a)), static_cast<double>(count(b)), count(a) * 0.02);
    size_t off = 0;
    a.each([&](uint32_t x, uint32_t y, uint32_t z, Material v) { off += b.get(x, y, z) != v; });
    EXPECT_LT(off, count(a) / 20);
    const Puppet r = Puppet::planned(p.pieces()[1].finer(1), {}), s = Puppet::planned(p.pieces()[1], {});
    EXPECT_EQ(r.names(), s.names());
}

TEST(PosingTest, PullsLimbsAndWritesItDown)
{
    const Puppet someone = Puppet::person(3);
    Posing posing{someone, Motion{}};
    const auto which = [&](const std::string &name) { return static_cast<int>(std::find(someone.names().begin(), someone.names().end(), name) - someone.names().begin()); };
    const auto handle = [&](const std::string &name, double u) { for (const auto &h : posing.handles(u)) if (h.piece == which(name)) return h.at; return Vec3{}; };
    const double tall = someone.hips();
    const Vec3 ahead = turned(someone.facing(), {1, 0, 0});

    // A hand, half way through. At the start all stays as it was.
    const Vec3 start = handle("forearm.r", 0), to = start + ahead * (0.35 * tall) + Vec3{0, 0.4 * tall, 0};
    posing.begin();
    posing.pull(which("forearm.r"), to, 0.5, false);
    EXPECT_LT(length(handle("forearm.r", 0.5) - to), 0.05 * tall);
    EXPECT_LT(length(handle("forearm.r", 0) - start), 1e-6);
    EXPECT_LT(length(handle("forearm.r", 1) - start), 1e-6);
    EXPECT_EQ(posing.moments().size(), 2u);

    double off = 0;
    const Motion made = posing.written(3, &off);
    EXPECT_LT(off, 4);
    EXPECT_EQ(made.find("thigh.l"), -1); // Nothing else is in it
    EXPECT_LT(made.write().size(), 400u);
    const Motion again = Motion::read(made.write());
    const auto a = posing.pose(0.5), b = someone.pose(again, 0.5);
    for (size_t p = 0; p < a.size(); ++p)
        EXPECT_LT(length(a[p].at - b[p].at), 0.08 * tall) << someone.names()[p];

    EXPECT_TRUE(posing.undo());
    EXPECT_EQ(posing.moments().size(), 1u);
    EXPECT_LT(length(handle("forearm.r", 0.5) - start), 1e-6);
}

TEST(PosingTest, HipsBendTheKneesAndJump)
{
    const Puppet someone = Puppet::person(1);
    const auto which = [&](const std::string &name) { return static_cast<int>(std::find(someone.names().begin(), someone.names().end(), name) - someone.names().begin()); };
    Posing posing{someone, Motion{}};
    const auto handle = [&](const std::string &name, double u) { for (const auto &h : posing.handles(u)) if (h.piece == which(name)) return h.at; return Vec3{}; };
    const double tall = someone.hips();
    const Vec3 hips = handle("hips", 0), left = handle("shin.l", 0), right = handle("shin.r", 0);
    posing.pull(which("hips"), hips - Vec3{0, 0.3 * tall, 0}, 0.25, false);
    EXPECT_NEAR(handle("hips", 0.25).y, hips.y - 0.3 * tall, 0.06 * tall);
    EXPECT_LT(length(handle("shin.l", 0.25) - left), 0.08 * tall); // The feet stay
    EXPECT_LT(length(handle("shin.r", 0.25) - right), 0.08 * tall);
    posing.pull(which("hips"), hips + Vec3{0, 0.5 * tall, 0}, 0.6, false);
    EXPECT_NEAR(handle("hips", 0.6).y, hips.y + 0.5 * tall, 0.08 * tall);
    const Motion made = Motion::read(posing.written(3).write());
    EXPECT_TRUE(made.flies);
    double high = 0;
    for (int f = 0; f < 60; ++f) high = std::max(high, someone.pose(made, f / 60.0)[static_cast<size_t>(which("hips"))].at.y);
    EXPECT_GT(high, hips.y + 0.3 * tall);
}

TEST(PosingTest, SidesCanBeAlikeOrSwapped)
{
    const Puppet someone = Puppet::person(0);
    const auto which = [&](const std::string &name) { return static_cast<int>(std::find(someone.names().begin(), someone.names().end(), name) - someone.names().begin()); };
    Posing posing{someone, Motion{}};
    const auto handle = [&](const std::string &name, double u) { for (const auto &h : posing.handles(u)) if (h.piece == which(name)) return h.at - h.from; return Vec3{}; };
    const Quat faces = someone.facing();
    const auto mirrored = [&](Vec3 v) { v = turned(back(faces), v); v.z = -v.z; return turned(faces, v); };
    const Vec3 up{0, 0.5 * someone.hips(), 0};
    posing.pull(which("forearm.l"), posing.handles(0)[0].at + turned(faces, {8, 12, -14}) + up, 0, true);
    EXPECT_LT(length(handle("upperarm.l", 0) - mirrored(handle("upperarm.r", 0))), 2);
    EXPECT_LT(length(handle("forearm.l", 0) - mirrored(handle("forearm.r", 0))), 2);

    Posing step{someone, Motion{}};
    const auto end = [&](const std::string &name, double u) { for (const auto &h : step.handles(u)) if (h.piece == which(name)) return h.at - h.from; return Vec3{}; };
    step.pull(which("thigh.l"), step.handles(0)[0].at + turned(faces, {20, -10, -4}), 0, false);
    step.swapped(0, 0.5);
    EXPECT_LT(length(end("thigh.r", 0.5) - mirrored(end("thigh.l", 0))), 1);
    EXPECT_LT(length(end("thigh.l", 0.5) - mirrored(end("thigh.r", 0))), 1);
}

TEST(FollowTest, WhatWasLearnedFitsInTheWords)
{
    std::vector<float> all(FollowNetwork::ALL);
    std::mt19937 random{4};
    for (float &v : all) v = static_cast<float>(random() % 2001) / 1000 - 1;
    const std::string letters = FollowNetwork::from(all).write();
    EXPECT_EQ(letters.size(), all.size());
    const auto again = FollowNetwork::read(letters);
    ASSERT_TRUE(again);
    for (size_t i = 0; i < all.size(); ++i) EXPECT_NEAR(again->numbers()[i], all[i], 0.045);
    EXPECT_EQ(again->write(), letters);
    EXPECT_FALSE(FollowNetwork::read("abc"));
    EXPECT_TRUE(FollowNetwork::read(FollowNetwork::learned().write()));

    Motion m = Motion::read("motion Stand\nseconds 2\nloop\nbone chest swing -1 2 0\n");
    m.learned = letters;
    EXPECT_EQ(Motion::read(m.write()).learned, letters);
}

TEST(FollowTest, FallsAloneAndLearnsNotTo)
{
    const Motion stand = Motion::read("motion Stand\nseconds 2\nloop\nbone chest swing -1 2 0\nbone thigh.l swing 0\nbone thigh.r swing 0\n");
    Follower body{Puppet::person(3), stand};
    ASSERT_TRUE(body.stands());
    // Shoved over, it falls, and stays down
    body.place(5, -3, 0.5, 0);
    EXPECT_NEAR(body.way(), 0.5, 0.01);
    EXPECT_NEAR(body.at().x, 5, 0.01);
    body.push({120, 0, 0});
    for (int f = 0; f < 120; ++f) body.step({});
    EXPECT_TRUE(body.fallen());
    EXPECT_GT(body.at().y, 0);
    // With a hand on its back it doesn't
    body.place(0, 0, 0, 0);
    body.help = 1;
    for (int f = 0; f < 120; ++f) body.step({});
    EXPECT_FALSE(body.fallen());

    // Every round is the same for whoever makes its tries, and it gets better
    Teacher teacher, other;
    const auto exam = [&](const std::vector<float> &w) { double sum = 0; for (uint32_t i = 0; i < 6; ++i) sum += Teacher::live(body, w, 5000 + i, 1); return sum / 6; };
    const double before = exam(teacher.numbers());
    for (int r = 0; r < 12; ++r)
    {
        other.become(teacher.numbers(), teacher.round(), teacher.level());
        EXPECT_EQ(other.attempt(3), teacher.attempt(3));
        std::vector<float> scores;
        double stood = 0;
        for (int i = 0; i < 2 * Teacher::PAIRS; ++i) { double l; scores.push_back(static_cast<float>(Teacher::live(body, teacher.attempt(i), teacher.round(), teacher.level(), &l))), stood += l / (2 * Teacher::PAIRS); }
        teacher.learn(scores, stood);
    }
    EXPECT_GT(exam(teacher.numbers()), before);
}

TEST(Motion, KeepsWhereItIsPractised)
{
    const Motion m = Motion::read("motion Mine\nseconds 1\nloop\ngo 100\nfree\npractice hills 40 gravity 60 shoves 0");
    EXPECT_TRUE(m.free);
    const Motion again = Motion::read(m.write());
    EXPECT_TRUE(again.free);
    EXPECT_EQ(again.practice, m.practice);
    EXPECT_EQ(again.practice.ground, Motion::Practice::Hills);
    EXPECT_EQ(again.practice.gravity, 60);
    EXPECT_EQ(again.practice.shoves, 0);
    EXPECT_THROW(Motion::read("motion Mine\nfree\npractice sideways"), Motion::Wrong);
}

TEST(FollowTest, ANewNetworkOnTopChangesNothingUntilItLearns)
{
    const Motion side = Motion::read("motion Aside\nseconds 0.95\nloop\nside 60\nbone thigh.r lean 6 9 270\nbone thigh.r swing 9 8 0\nbone shin.r swing -18 15 180\nbone thigh.l lean -6 9 90\nbone thigh.l swing 9 8 180\nbone shin.l swing -18 15 0\npractice flat rubble 40 gravity 70 to 140 shoves 100 yield 50 urge 20 match 30 grip 60 sway 40 dizzy 20");
    Follower body{Puppet::person(3), side};
    std::vector<int> ranked;
    const Knowledge below{FollowNetwork::learned()}, knows = Teacher::onTop(below, "aside", 6, body, &ranked);
    ASSERT_EQ(knows.skills.size(), 1u);
    EXPECT_EQ(static_cast<int>(knows.skills[0].links.size()), Skill::LINKS);
    EXPECT_EQ(static_cast<int>(ranked.size()), below.neurons());
    std::array<double, FollowNetwork::SENSES> feels{};
    feels[0] = 0.4, feels[7] = -0.3;
    std::array<double, Skill::MORE> more{};
    more[2] = 1;
    const auto a = below.think(feels, more), b = knows.think(feels, more);
    for (size_t i = 0; i < a.size(); ++i) EXPECT_NEAR(a[i], b[i], 1e-9);

    // It fits in the words of the motion, and comes back
    Motion told = side;
    knows.write(told);
    const Motion again = Motion::read(told.write());
    EXPECT_EQ(again.practice, side.practice);
    const auto back = Knowledge::read(again);
    ASSERT_TRUE(back);
    EXPECT_EQ(back->skills[0].links, knows.skills[0].links);
    EXPECT_EQ(back->numbers().size(), knows.numbers().size());
    Motion broken = told;
    broken.skills[0].pop_back();
    EXPECT_FALSE(Knowledge::read(broken));

    // Growing keeps what it can do, and those below that should stay do
    Teacher teacher{knows, 0, 12, 0.5};
    teacher.ranked(ranked);
    const std::vector<float> none(2 * Teacher::PAIRS, 0.5f);
    for (int i = 0; i < 80; ++i) teacher.learn(none, 0.5);
    EXPECT_GE(teacher.grown(), 1);
    EXPECT_GT(teacher.knows().skills[0].neurons, 6);
    const std::vector<float> tried = teacher.attempt(3), first = below.numbers();
    ASSERT_EQ(tried.size(), teacher.numbers().size());
    for (size_t i = 0; i < first.size(); ++i) EXPECT_EQ(tried[i], first[i]);
}

TEST(FollowTest, GoesAlongWithAPushOrDoesNot)
{
    Motion stand = Motion::read("motion Stand\nseconds 2\nloop\nbone chest swing 0 1 0\npractice flat 50 gravity 100 shoves 100");
    Follower resists{Puppet::person(3), stand};
    stand.practice.yield = 100;
    Follower gives{Puppet::person(3), stand};
    resists.push({6, 0, 0}), gives.push({6, 0, 0});
    EXPECT_EQ(resists.heeds(), 0);
    EXPECT_GT(gives.heeds(), 0.5);
    EXPECT_LT(gives.hurts(), 0.2); // Standing is comfortable
    const Knowledge knows{FollowNetwork::learned()};
    for (int i = 0; i < 400 && !gives.fallen(); ++i) gives.step(knows);
    if (!gives.fallen()) { EXPECT_LT(gives.heeds(), 0.1); }
}

TEST(MotionTest, ARecordingIsKeptAsItIs)
{
    // As the CMU recordings are: a joint between the hips and the thigh, and someone with their arms out to begin with
    std::string text = "HIERARCHY\nROOT Hips\n{\nOFFSET 0 0 0\nCHANNELS 6 Xposition Yposition Zposition Zrotation Yrotation Xrotation\n";
    const auto joint = [&](const std::string &name, const std::string &off, const std::string &in) { return "JOINT " + name + "\n{\nOFFSET " + off + "\nCHANNELS 3 Zrotation Yrotation Xrotation\n" + in + "}\n"; };
    const std::string end = "End Site\n{\nOFFSET 0 -1 0\n}\n";
    for (const std::string side : {"Left", "Right"})
    {
        const std::string x = side == "Left" ? "1.6 " : "-1.6 ";
        text += joint(side.substr(0, 1) + "HipJoint", "0 0 0", joint(side + "UpLeg", x + "-1.8 0", joint(side + "Leg", "0 -7 0", joint(side + "Foot", "0 -7 0", end))));
        text += joint(side + "Arm", (side == "Left" ? std::string("3") : std::string("-3")) + " 6 0", joint(side + "ForeArm", (side == "Left" ? std::string("5") : std::string("-5")) + " 0 0", end));
    }
    text += joint("Spine", "0 2 0", joint("Head", "0 5 0", end)) + "}\nMOTION\nFrames: 61\nFrame Time: 0.0333333\n";
    for (int f = 0; f < 61; ++f)
    {
        const double t = f ? 1 : 0;
        text += "0 16 " + std::to_string(f * 0.4) + " 0 0 0";
        for (int s : {1, -1}) // Hip joint, thigh, shin and foot, then the arm and the forearm
            text += " 0 0 0 0 0 " + std::to_string(t * s * 25 * std::sin(f * 0.31)) + " 0 0 " + std::to_string(t * (20 + 15 * std::sin(f * 0.5))) + " 0 0 0 " + std::to_string(t * s * -70) + " 0 0 0 0 0";
        text += " 0 " + std::to_string(t * f) + " 0 0 0 0\n";
    }
    const Take take = Take::fromBvh(text);
    const auto names = boneNames(take.bones);
    const auto find = [&](const char *n) { return static_cast<size_t>(std::find(names.begin(), names.end(), n) - names.begin()); };
    ASSERT_LT(find("shin.l"), names.size());
    EXPECT_EQ(take.bones[find("shin.l")].name, "LeftLeg");
    EXPECT_EQ(take.bones[find("thigh.r")].name, "RightUpLeg");
    ASSERT_TRUE(Motion::showsPose(take));
    double off = 0;
    const Motion m = Motion::from(take, {Motion::Fit::Once, 0, -1, 0.5, true}, &off), again = Motion::read(m.write());
    EXPECT_LT(off, 0.51);
    ASSERT_TRUE(again.recorded());
    const Quat home = about({0, 1, 0}, 1.5707963267948966);
    for (int f = 1; f < 61; ++f)
        for (const auto &[a, b] : {std::pair{"thigh.l", "shin.l"}, std::pair{"shin.l", "foot.l"}, std::pair{"upperarm.r", "forearm.r"}})
        {
            const auto &now = take.frames[static_cast<size_t>(f)];
            const Vec3 was = turned(home, now[find(b)].at - now[find(a)].at), is = turned(again.turn(again.find(a), (f - 1) / 60.0 * 60 / 59 * again.seconds), {0, -1, 0});
            EXPECT_GT(dot(was, is) / length(was), std::cos(0.021)) << a << " at " << f;
        }
    EXPECT_GT(again.move(again.seconds).x, 1.2); // It went that way
    const Motion part = Motion::read(again.part(0.25, 0.75, true).write());
    EXPECT_NEAR(part.seconds, again.seconds / 2, 0.05);
    EXPECT_GT(part.go, 50);
    EXPECT_THROW(Motion::read("motion Lost\nlike abc123"), Motion::Wrong);
}

TEST(MotionTest, FindsWhereItGoesRound)
{
    // Three seconds of standing, and then steps of one second each, going off to the side of where the recording began
    std::string text = "HIERARCHY\nROOT Hips\n{\nOFFSET 0 0 0\nCHANNELS 6 Xposition Yposition Zposition Zrotation Yrotation Xrotation\n";
    for (const std::string side : {"Left", "Right"})
        text += "JOINT " + side + "UpLeg\n{\nOFFSET " + (side == "Left" ? "1.6" : "-1.6") + " 0 0\nCHANNELS 3 Zrotation Yrotation Xrotation\nJOINT " + side + "Leg\n{\nOFFSET 0 -7 0\nCHANNELS 3 Zrotation Yrotation Xrotation\nJOINT " + side + "Foot\n{\nOFFSET 0 -7 0\nCHANNELS 3 Zrotation Yrotation Xrotation\nEnd Site\n{\nOFFSET 0 -1 2\n}\n}\n}\n}\n";
    text += "}\nMOTION\nFrames: 240\nFrame Time: 0.0333333\n";
    for (int f = 0; f < 240; ++f)
    {
        const double t = std::max(0.0, f / 30.0 - 3), swing = t > 0 ? 25 * std::sin(t * 6.283185) : 0;
        text += std::to_string(t * 12) + " 15 0 0 90 0";
        for (int s : {1, -1}) text += " 0 0 " + std::to_string(s * swing) + " 0 0 " + std::to_string(t > 0 ? 15 + 15 * std::sin(t * 6.283185 * 1 + s) : 0) + " 0 0 0";
        text += "\n";
    }
    const Take take = Take::fromBvh(text);
    const Motion all = Motion::from(take, {Motion::Fit::Once, 0, -1, 0.5, true});
    const auto [from, to] = all.round();
    EXPECT_GT(from * all.seconds, 2.6);
    EXPECT_NEAR((to - from) * all.seconds, 1, 0.12);
    const Motion loop = all.part(from, to, true);
    EXPECT_TRUE(loop.loops);
    EXPECT_GT(loop.go, 50); // Ahead is where it faces
    EXPECT_NEAR(loop.side, 0, 10);
}

TEST(FollowTest, PractisesInAWorld)
{
    Recipe place{"name Hall\nworld 128\ngravity 25\nwind 30\nsway 10\ngrip glass 20\nbox 0:128 0:4 0:128 paper\nbox 0:64 3 0:128 glass\nbox 100:128 4:40 0:128 stone\nstart 40 60\nwalk 20 64\n", 1};
    ASSERT_TRUE(place.good()) << place.error();
    place.grow(place.steps());
    const auto field = std::make_shared<Field>(Field::of(place, 2));
    EXPECT_EQ(field->wide, 128);
    EXPECT_NEAR(field->tempo, 0.5, 1e-9);
    EXPECT_NEAR(field->height(10, 30), 2, 1e-5); // Half as many of theirs
    EXPECT_NEAR(field->grip[field->at(10, 30)], 0.2, 1e-5);
    EXPECT_NEAR(field->grip[field->at(40, 30)], 1, 1e-5);
    ASSERT_EQ(field->starts.size(), 1u);
    EXPECT_NEAR(field->starts[0][0], 20, 1e-5);
    EXPECT_EQ(field->avoid(20, 30, 0, 2.6), 0);
    EXPECT_NE(field->avoid(43, 30, 0, 2.6), 0); // There is a wall
    // The place is in the words of whoever practises there
    const Motion m = Motion::read("motion Mine\nseconds 1\nloop\ngo 100\nfree\nin ice");
    EXPECT_EQ(Motion::read(m.write()).place, "ice");
}

TEST(ShellTest, IsAsDeepAsTheVoxels)
{
    VoxDag ball{5};
    ball.build([](uint32_t x, uint32_t y, uint32_t z) -> Material { const double a = x - 15.5, b = y - 15.5, c = z - 15.5; return a * a + b * b + c * c < 100 ? Icing : 0u; });
    const auto shell = Shell::of(ball, 0.5);
    ASSERT_TRUE(shell);
    Vec3 way;
    EXPECT_NEAR(shell->feel({8, 8, 8}), 5, 0.7); // The middle of it, half as long
    EXPECT_NEAR(shell->feel({12, 8, 8}, &way), 1, 0.35);
    EXPECT_GT(way.x, 0.95);
    EXPECT_NEAR(shell->feel({14, 8, 8}), -1, 0.35);
    EXPECT_LT(shell->feel({40, 8, 8}), -100);
    EXPECT_GT(shell->points.size(), 20u);
    const auto twice = shell->times(2);
    EXPECT_NEAR(twice->feel({24, 16, 16}), 2, 0.7);
}

// Voxels never go through each other: two bodies, one of them, and those of the world
TEST(ShellTest, NothingGoesThroughAnything)
{
    const auto cube = [](int from, int to) { VoxDag t{4}; t.build([=](uint32_t x, uint32_t y, uint32_t z) -> Material { return static_cast<int>(std::min({x, y, z})) >= from && static_cast<int>(std::max({x, y, z})) < to ? Plank : 0u; }); return t; };
    const auto body = [&](Vec3 at, Vec3 speed) {
        auto r = std::make_unique<Rig>();
        r->parts.resize(1), r->joints.resize(1);
        const VoxDag t = cube(4, 12);
        r->weigh(0, t);
        r->shells = {Shell::of(t, 1)};
        r->parts[0].at = r->parts[0].oldAt = at, r->parts[0].speed = speed;
        r->ground = [](double, double) { return -100.0; };
        r->solid = [](Vec3 p) { return p.y < 0 || p.x > 30; }; // A floor and a wall
        r->grain = 1, r->walled = true;
        return r;
    };
    const auto a = body({0, 6, 0}, {60, 0, 0}), b = body({16, 6, 0.7}, {0, 0, 0}), c = body({12, 30, 1}, {0, 0, 0});
    double most = 0, low = 1e9, far = 0;
    for (int f = 0; f < 300; ++f)
    {
        Rig::step({a.get(), b.get(), c.get()}, {0, 0, 0}, {}, 1.0 / 60, 14);
        most = std::max({most, a->inside(*b), a->inside(*c), b->inside(*c)});
        for (const Rig *r : {a.get(), b.get(), c.get()})
            for (const Vec3 &p : r->shells[0]->points)
            {
                const Vec3 at = r->parts[0].at + turned(r->parts[0].turn, p - r->parts[0].center);
                low = std::min(low, at.y), far = std::max(far, at.x);
            }
    }
    EXPECT_LT(most, 0.4) << "of a voxel";
    EXPECT_GT(low, 0.1); // Half a voxel over it is where they should be
    EXPECT_LT(far, 29.9);
    EXPECT_GT(a->parts[0].at.x, 3); // It pushed the other on
    EXPECT_LT(length(a->parts[0].speed) + length(b->parts[0].speed) + length(c->parts[0].speed), 1.5); // And all of them lie still
}

TEST(ShellTest, ArmsStayOutOfTheBody)
{
    const Motion walk = Motion::read(written("walk"));
    Follower body{Puppet::person(3), walk};
    const Knowledge knows{FollowNetwork::learned()};
    body.place(0, 0, 0, 0);
    double most = 0;
    for (int f = 0; f < 300; ++f)
    {
        body.step(knows);
        if (f > 20) most = std::max(most, body.rig().insideSelf());
    }
    EXPECT_FALSE(body.fallen());
    EXPECT_LT(most, 0.33); // One of its voxels
}

static Motion still(const std::string &more) { return Motion::read("motion Hold\nseconds 2\nloop\n" + more); }
TEST(EffortTest, HoldingALimbOutTakesMore)
{
    const Puppet who = Puppet::person(3);
    const auto takes = [&](const Motion &m) { return Follower{who, m}.takes(); };
    const double down = takes(still("bone upperarm.l swing 0\n")), out = takes(still("bone upperarm.l lean -80\n")), bent = takes(still("bone upperarm.l lean -80\nbone forearm.l swing 130\n"));
    EXPECT_GT(out, down * 1.1);
    EXPECT_LT(bent, out); // Nearer to the body, it is lighter
    EXPECT_GT(takes(Motion::read(written("walk"))), 2 * takes(Motion::read(written("breathe"))));
    EXPECT_GT(takes(Motion::read(written("run"))), 1.5 * takes(Motion::read(written("walk"))));
}
TEST(EffortTest, WhoeverHasTooLittleOrHurtsTooMuchGivesUp)
{
    const Knowledge knows{FollowNetwork::learned()};
    const auto gives = [&](const std::string &line, double pushed)
    {
        Follower body{Puppet::person(3), Motion::read(written("breathe") + "\n" + line)};
        body.help = 1; // It can't fall, so it is only about what it feels
        for (int f = 0; f < 900; ++f)
        {
            if (pushed > 0 && f % 12 == 0) body.push({f % 24 ? pushed : -pushed, 0, 0});
            body.step(knows);
            if (body.givesUp()) return true;
        }
        return false;
    };
    EXPECT_FALSE(gives("practice flat 50 gravity 100 shoves 100", 0));
    EXPECT_TRUE(gives("practice flat 50 gravity 100 shoves 100 energy 100 pain 100", 60));
    EXPECT_FALSE(gives("practice flat 50 gravity 100 shoves 100 energy 400 pain 100", 60));
}
TEST(EffortTest, NobodyShakesWhoOnlyStands)
{
    const Knowledge knows{FollowNetwork::learned()};
    Follower body{Puppet::person(3), Motion::read(written("breathe"))};
    std::vector<Vec3> a(body.rig().parts.size()), b = a;
    double shakes = 0;
    for (int f = 0; f < 300; ++f)
    {
        body.step(knows);
        for (size_t p = 0; p < a.size(); ++p)
        {
            const Vec3 s = body.rig().parts[p].spin;
            if (f > 60) shakes += length(s - a[p] * 2 + b[p]) / static_cast<double>(a.size()) / 239;
            b[p] = a[p], a[p] = s;
        }
    }
    EXPECT_LT(shakes, 0.25); // It was 0.52 when contacts threw it
}

TEST(HoldTest, WhoeverIsDizzyBesideAWallPutsAHandOnIt)
{
    const Knowledge knows{FollowNetwork::learned()};
    const auto leans = [&](bool wall, double dizzy)
    {
        Follower body{Puppet::person(3), Motion::read(written("breathe"))};
        if (wall) body.amid([](Vec3 p) { return p.z > 5; }, 0.8);
        body.place(0, 0, 0, 0), body.sways(0, dizzy, 4);
        double most = 0;
        for (int f = 0; f < 300; ++f) body.step(knows), most = std::max(most, body.leans());
        return most;
    };
    EXPECT_GT(leans(true, 0.6), 0.02);
    EXPECT_EQ(leans(true, 0), 0); // Nobody needs it who stands well
    EXPECT_EQ(leans(false, 0.6), 0);
}
TEST(HoldTest, ItsWordsAreReadAndWritten)
{
    const Motion m = Motion::read(written("breathe") + "\npractice flat 50 gravity 100 shoves 100 hold 0 limp 60\n");
    EXPECT_EQ(m.practice.hold, 0);
    EXPECT_EQ(m.practice.limp, 60);
    EXPECT_EQ(Motion::read(m.write()).practice, m.practice);
    EXPECT_EQ(Motion::read(written("breathe")).practice.hold, -1);
}
TEST(FollowTest, ARecordingHasItsFeetOnTheGround)
{
    // Otherwise whoever follows it is told that it flies
    Follower body{Puppet::person(3), Motion::read(written("relaxed"))};
    EXPECT_EQ(body.legs(), 2);
    const Knowledge knows{FollowNetwork::learned()};
    body.help = 1;
    double fears = 0;
    for (int f = 0; f < 100; ++f) body.steer(body.base()), body.step(knows), fears = std::max(fears, body.fears()); // These nerves never learned this walk
    EXPECT_FALSE(body.fallen());
}
TEST(FollowTest, OnAllFoursEveryLimbIsALeg)
{
    VoxDag tree{6};
    tree.build([](uint32_t x, uint32_t y, uint32_t z_) -> Material
    {
        const int z = static_cast<int>(z_) - 32;
        const bool body = x >= 10 && x < 50 && y >= 10 && y < 19 && std::abs(z) <= 6, leg = y <= 10 && ((x >= 11 && x < 16) || (x >= 44 && x < 49)) && std::abs(z) <= 6 && std::abs(z) >= 3, head = x >= 48 && x < 60 && y >= 16 && y < 25 && std::abs(z) <= 4;
        return body || leg || head ? 1 : 0;
    });
    Puppet::Plan plan;
    plan.kind = Puppet::FourLegs, plan.legs = 60;
    Follower body{Puppet::planned(tree, plan), Motion::read(written("breathe"))};
    EXPECT_EQ(body.legs(), 4);
    const Knowledge knows{FollowNetwork::learned(4)};
    for (int f = 0; f < 200; ++f) body.step(knows);
    EXPECT_FALSE(body.fallen()); // Its front paws used to sink into the ground, and to count as bare hands
    EXPECT_LT(body.pain(), 0.5);
}

// One set of nerves for all they do on their feet, and signals for what they want
TEST(FolkTest, StandsAndGoesWithOneSetOfNerves)
{
    const Motion walk = Motion::read(written("stroll"));
    const auto gait = Folk::Gait::of(walk, Person::Cowboy);
    ASSERT_TRUE(gait);
    EXPECT_FALSE(Folk::Gait::of(Motion::read("motion Stand\nseconds 2\nloop\nbone chest swing 0\n"), Person::Cowboy)); // Nobody learned that, and it goes nowhere
    Folk someone{[](double, double) { return 0.0; }, Person::Cowboy};
    someone.walks(gait), someone.place(3, 4, 0.5);
    ASSERT_TRUE(someone.nerved());
    EXPECT_FALSE(someone.walking());
    EXPECT_NEAR(someone.pose(Person::Pelvis).at.x, 3, 0.7);
    for (int f = 0; f < 20; ++f) someone.order(0.6, 0), someone.step();
    EXPECT_TRUE(someone.walking());
    EXPECT_NEAR(length(someone.rig().parts[0].at - someone.pose(Person::Pelvis).at), 0, 1e-9); // Whoever moves it, it is one body
    someone.walks(nullptr);
    EXPECT_FALSE(someone.nerved());
    // Shoved over, whoever lands and gets up has the same body
    someone.walks(gait), someone.push({60, 0, 0}, 3);
    bool fell = false;
    for (int f = 0; f < 240; ++f) someone.step(), fell = fell || !someone.nerved();
    EXPECT_TRUE(fell);
}

TEST(MotionTest, KnowsWhereItWouldMeetItself)
{
    const Motion walk = Motion::read(written("walk"));
    const auto from = walk.meets(0.25, 101);
    ASSERT_EQ(from.size(), 101u);
    EXPECT_NEAR(from[25], 0, 1);  // There it is
    EXPECT_GT(from[75], 15);      // And there it is on the other foot
    const auto start = walk.meets(0, 101);
    EXPECT_NEAR(start[100], 0, 1); // One round later it is as it was
}

// Nobody holds it, and still a knee that is folded all the way opens again by itself, as flesh and sinews push back
TEST(FolkTest, AFoldedKneeOpensByItself)
{
    using namespace voxigen;
    const auto after = [](bool firm) {
        Person p{[](double, double) { return -1000.0; }, static_cast<Person::Look>(0)};
        Rig &rig = p.rig();
        size_t shin = 0;
        for (size_t i = 1; i < rig.joints.size() && !shin; ++i)
            if (rig.joints[i].most[0] < -2.4) shin = i; // Only a knee folds that far
        EXPECT_GT(shin, 0u);
        Rig::Joint &knee = rig.joints[shin];
        const double firm_ = knee.firm;
        const auto bent = [&] { const Quat q = back(rig.parts[static_cast<size_t>(knee.above)].turn) * rig.parts[shin].turn; return 2 * std::atan2(std::abs(q.z), std::abs(q.w)); };
        const auto on = [&](int frames) { for (int i = 0; i < frames; ++i) Rig::step({&rig}, {0}, {}, 1.0 / 60, 14); };
        knee.firm = 0, knee.aim = about({0, 0, 1}, -2.5), knee.strong *= 5, on(60); // Somebody folds it, and lets go
        EXPECT_GT(bent(), 2.3);
        for (auto &part : rig.parts) part.spin = {}, part.speed = {};
        for (auto &j : rig.joints) j.strong = j.stiff = 1e-6;
        knee.firm = firm ? firm_ : 0, on(20);
        return bent();
    };
    EXPECT_LT(after(true), after(false) - 0.2);
    EXPECT_LT(after(true), 2.2);
}

TEST(JointsTest, AreReadAndWrittenAndKeepTheirOrder)
{
    using namespace voxigen;
    EXPECT_EQ(Joints::read(Joints::people().write()).write(), Joints::people().write());
    std::string wrong;
    const Joints dog = Joints::read("bend shin swing rest 40 easy 0 90 can -5 200 most -10 120 # the other way", &wrong);
    EXPECT_EQ(wrong, "");
    const Reach *shin = dog.of("shin.l");
    ASSERT_NE(shin, nullptr);
    EXPECT_EQ(shin->rest[0], 40);
    EXPECT_EQ(shin->can[1], 120); // Never further than bone lets it
    Joints::read("bend shin sideways rest 3", &wrong);
    EXPECT_NE(wrong.find("line 1"), std::string::npos);
    const Motion m = Motion::read(written("walk") + "\nbend shin swing rest -20\n");
    EXPECT_EQ(Motion::read(m.write()).bends, m.bends);
}

TEST(BonesTest, CanBeSimplerAndOldBodiesStayAsTheyWere)
{
    using namespace voxigen;
    EXPECT_EQ(Bones::read(Bones{}.write(), Bones::before()), Bones{});
    EXPECT_EQ(Bones::read("motion Somebody\n", Bones::before()), Bones::before());
    EXPECT_EQ(Puppet::whole(3, Bones::before()).names(), Puppet::whole(3).names());
    const auto count = [](const Bones &b) { return Puppet::whole(3, b).pieces().size(); };
    EXPECT_EQ(count(Bones::before()), 21U);
    EXPECT_EQ(count({3, 2, 1, 2, 3}), 37U);
    EXPECT_EQ(count({3, 2, 1, 1, 1}), 23U);
    EXPECT_EQ(count({1, 0, 0, 1, 1}), 17U);
    for (const Bones &b : {Bones{}, Bones{2, 1, 1, 2, 2}, Bones{1, 0, 0, 1, 1}})
    {
        const Puppet p = Puppet::whole(3, b);
        const Joints joints = Joints::with(b);
        for (size_t i = 0; i < p.pieces().size(); ++i)
        {
            EXPECT_FALSE(p.corners(i).empty()) << p.names()[i]; // Everything is made of something
            if (p.names()[i] != "hips") EXPECT_NE(joints.of(p.names()[i]), nullptr) << p.names()[i];
        }
        double ahead = 0; // What a whole back can do stays the same, however many pieces it has
        for (const char *n : {"belly", "spine", "chest"}) if (const Reach *r = joints.of(n)) ahead += r->can[0];
        EXPECT_NEAR(ahead, -90, 0.5);
    }
}
TEST(BonesTest, RestWhereNobodyWeighsAnything)
{
    using namespace voxigen;
    const Joints joints = Joints::with({});
    EXPECT_EQ(joints.of("thigh.l")->rest[0], 52);
    EXPECT_EQ(joints.of("shin.r")->rest[0], -47);
    EXPECT_EQ(Joints::floats("toes", 0, {})[1], 0); // Nobody measured that
    const Motion m = Motion::read(written("walk") + "\nbones spine 2 hands 1\n");
    EXPECT_EQ(Motion::read(m.write()).has, "bones spine 2 neck 2 shoulders 1 toes 1 hands 1");
}
