/**
 * @file VoxRig.hpp
 * @brief Rigid parts made of voxels, joined by muscles, standing on the ground. Knows physics, but
 * nothing about what kind of creature it is. See VoxWalker.hpp and VoxPerson.hpp for those.
 *
 * Each part has the weight of what it is made of. A muscle turns a part towards an aim, next to the
 * part above it, and is only so strong. Corners rest on the ground and grip it, and each knows how
 * hard it is pressed.
 */
#pragma once

#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#ifndef PERSON_FIRM // And how hard they do at the end of what it can do, next to its muscles
#define PERSON_FIRM 2
#endif

#include "VoxDag.hpp"
#include "VoxJoints.hpp"

namespace voxigen
{
    struct Vec3
    {
        double x{0}, y{0}, z{0};
    };
    struct Quat
    {
        double w{1}, x{0}, y{0}, z{0};
    };

    inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    inline Vec3 operator*(Vec3 a, double k) { return {a.x * k, a.y * k, a.z * k}; }
    inline double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
    inline double length(Vec3 a) { return std::sqrt(dot(a, a)); }
    inline Quat operator*(Quat a, Quat b)
    {
        return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
                a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
    }
    inline Quat back(Quat q) { return {q.w, -q.x, -q.y, -q.z}; }
    inline Vec3 turned(Quat q, Vec3 v)
    {
        const Vec3 u{q.x, q.y, q.z}, t = cross(u, v) * 2;
        return v + t * q.w + cross(u, t);
    }
    inline Quat about(Vec3 axis, double angle)
    {
        const double s = std::sin(angle / 2);
        return {std::cos(angle / 2), axis.x * s, axis.y * s, axis.z * s};
    }

    /// A small neural network: senses, one row of neurons, muscles. Weights run neuron by neuron,
    /// each with its resting level first.
    template <int Senses, int Neurons, int Muscles>
    struct SmallNetwork
    {
        static constexpr int SENSES = Senses, NEURONS = Neurons, MUSCLES = Muscles;
        static constexpr int SIZE = (SENSES + 1) * NEURONS + (NEURONS + 1) * MUSCLES;
        std::array<float, SIZE> weights{};
        std::array<double, MUSCLES> think(const std::array<double, SENSES> &senses, std::array<double, NEURONS> *inside = nullptr) const
        {
            const float *w = weights.data();
            std::array<double, NEURONS> neurons;
            const auto row = [&w](const auto &from)
            {
                double sum = *w++;
                for (double v : from)
                    sum += *w++ * v;
                return std::tanh(sum);
            };
            for (double &n : neurons)
                n = row(senses);
            if (inside) *inside = neurons;
            std::array<double, MUSCLES> out;
            for (double &o : out)
                o = row(neurons);
            return out;
        }
    };

    struct Shell;
    struct Flock;
    class Rig
    {
    public:
        struct Part
        {
            Vec3 at, speed, spin, center; ///< center is where it balances, from the corner of its tree
            Quat turn;
            double lighter{0};                       ///< 1 / mass
            std::array<double, 6> inertia{}, ease{}; ///< And its inverse, in the part's own directions
            Vec3 oldAt;
            Quat oldTurn;
            std::array<double, 6> eased{}; ///< ease as it lies in the world, worked out a few times in each frame
        };
        /// Joins each part but the first to one before it
        struct Joint
        {
            int above{0};
            Vec3 on, self; ///< Where it is, from the corner of the tree above and of its own
            double strong{0}, stiff{0}, damp{26};
            Vec3 pulls, frames, did; ///< What it pulled just now, in this frame so far, and in the last one
            double worked{0}, slowed{0}, held{0}; ///< Since ever: what its muscles did on turning, on slowing down, and how hard they pulled for how long
            Quat aim{};
            Vec3 glides; ///< How far the aim goes on in each little step, as it lies in itself: a target that jumps makes muscles snap to it and stop, over and over
            double knows{0}; ///< How much of that speed the steadying allows for
            double drag{0}; ///< Turning force against each radian a second, so that light parts don't flap
            double slow{1}; ///< How much more it takes than drag says
            double hold{0};   ///< The pull it can take before it breaks, or 0 for any
            bool stops{false}; ///< Bone meets bone where it can't go on, whatever pulls
            std::array<double, 6> most{}; ///< And that is there: least and most about its own z, x and y, in radians, from how it is at rest
            Vec3 rest;        ///< How it is bent when nothing pulls on it, as an axis as long as the angle
            double tone{0};   ///< How hard it goes back there by itself, a radian away from it
            Quat home{};                  ///< Which way the body looks, where that is not along x
            std::array<double, 6> soft{}; ///< Up to there it goes by itself. Beyond, flesh and sinews push back, a little at first,
            std::array<double, 6> can{};  ///< and up to there muscles can hold it. Further only something from outside gets it.
            double firm{0};   ///< with this at the very end, and little at first
            double strained{0}; ///< How far beyond that it is, from 0 to 1 at the very end. That hurts.
            double snaps{0};  ///< And how far it can be bent from its aim, in radians
            double pulled{0}; ///< The pull on it, as an average over a frame
            bool broken{false};
            void reaches(const Reach &how, double side, double firm_); ///< side: -1 on the left, where leaning and twisting go the other way
        };
        struct Corner
        {
            int part{0};
            Vec3 at;
            double press{0}; ///< How hard it is pressed to the ground, as an average over a frame
            double pressed{0}; ///< And over the frame before
            Vec3 hold;         ///< The place on the ground it holds on to
            Vec3 out;          ///< Where it last was outside of the ground
            bool was{false};   ///< Whether it has been outside at all
            bool holds{false};
            double skin{1};     ///< How well this holds, next to a sole
            bool slides{false}; ///< It is not held now, but rubs
            double ball{0};     ///< How round it is: at is the middle of a ball that wide from there. It rolls over the ground, and only holds against sliding.
            double rolls{0};    ///< And how wide the ball is that really rolls along, as a knee does. 0: the middle of it stays above the same place.
            double left{1e30};  ///< How high it was when the ground last let go of it, so that whatever has pressed it down since is stopped too
            double soft{0};     ///< From 1, when it has just hit the ground hard, to 0: soles and flesh give, and take the bounce out of it. Whoever stands, stands on hard ground
            double give{1};     ///< How much of the way out it is pushed at once. Below 1 it gives a little, like fingers.
            double rubbed{0};   ///< What that took in the last frame: how hard it was held back, times how far it went
        };
        /// A part's flesh, for touching others: everything within wide of the line from one end to the
        /// other. Ends are from the corner of its tree.
        struct Flesh
        {
            int part{0};
            Vec3 from, to;
            double wide{1};
        };
        /// Something that is where it is, whoever runs into it: you, for one
        struct Post
        {
            Vec3 foot, speed;
            double tall{0}, wide{2.5};
        };
        struct Pose
        {
            Vec3 at;
            Quat turn;
        };

        std::vector<Part> parts;
        std::vector<Joint> joints; ///< joints[i] holds parts[i]; joints[0] is not used
        std::vector<Corner> feet;  ///< Always felt for
        std::vector<Corner> rest;  ///< Only felt for when lying
        std::vector<Flesh> flesh;
        /// What each part feels like, voxel for voxel (see VoxShell.hpp), or nothing. Those who both have it touch with it, and not with their flesh.
        std::vector<std::shared_ptr<const Shell>> shells;
        /// From now on its own parts touch each other, too, but no more than they do as they are now, and soft: that much
        /// more. Parts that are joined don't.
        void feelSelf(double soft = 0.05);
        /// Others who are moved by someone else. They push this one, as if they couldn't be stopped. Only read during a step.
        std::vector<const Rig *> others;
        double grain{0}; ///< How long the voxels of the world are. With it, solid is felt with shells from every side.
        std::vector<char> steps; ///< Parts that find the ground by their corners, and not by its voxels
        /// How deep the deepest voxel of this is in b, or in itself
        double inside(const Rig &b) const;
        double insideSelf() const;
        double reach{17}; ///< How far from the first part anything of it can be, for finding who may touch
        std::function<double(double x, double z)> ground;
        double bumped{0}; ///< How hard others pressed on this in the last frame, in its own weight
        Vec3 bumpedBy;    ///< And which way that sent it
        /// Walls: whether something solid is there. Asked only while walled is set, as it takes some time.
        std::function<bool(Vec3)> solid;
        bool walled{false};
        std::vector<double> hits; ///< How hard each part was pushed by walls in the last frame
        double gravity{70};
        double rubs{1};   ///< How much of the grip is left once something slides. Below 1, nothing is held either beyond what it is pressed down with right now.
        double lets{0}; ///< How fast ground lets out what has sunk into it. 0 is as it always was: at up to 40, which throws those who land back up
        /// What is lifted out of something isn't thrown by that, and joints are put together again after it. Without it everything that rests shakes.
        bool calm{false};
        double spent{0};  ///< What the muscles spent in the last frame: on turning something, some on slowing it down, and on only holding it as well
        static constexpr double HOLDS = 1, SLOWS = 0.3; ///< Holding costs as much as turning that hard at so many radians a second. Slowing down is cheaper than speeding up.
        /// A palm on something that stands still: it pushes and rubs, but can't pull
        struct Grasp
        {
            int part;
            Vec3 self, on, out; ///< Where on the part, where in the world, and which way is away from it
            double strong;      ///< The most it takes, as a force
            double rubs;        ///< How much it holds sideways, of what it is pressed on with
            double load{0};     ///< What it took on the whole in the last frame
        };
        std::vector<Grasp> grasps;
        double grip{0.9}; ///< How well feet hold on to the ground, next to how hard they are pressed on it
        std::function<double(double x, double z)> slick; ///< How well the ground holds there, next to elsewhere, if that differs
        Vec3 drift;       ///< Pulls on all of it sideways, as when the ground tips

        /// How large the part's voxels are, next to the world's, is the scale. Nothing on it is heavier than heaviest.
        void weigh(int part, const VoxDag &voxels, double scale = 1, double heaviest = 1e9);
        /// Makes a part heavier and moves where it balances
        void unbalance(int part, double heavier, Vec3 shift);
        double mass() const;
        Vec3 center() const; ///< Where all of it balances
        Vec3 speed() const;
        /// Puts parts in place, from the first down, with every joint at its aim
        void assemble(Vec3 at, Quat turn);
        /// Moves time on by one frame. Corners keep hold of the ground where they touched it.
        void step(double frame, int substeps, bool lying);
        /// The same for many at once, who touch, push and trip each other. lying says who is down.
        static void step(const std::vector<Rig *> &rigs, const std::vector<char> &lying, const std::vector<Post> &posts, double frame, int substeps);
        void push(int part, Vec3 speed, double above);
        /// How something turned next to a part would be sped up by a push
        static Vec3 easily(const Part &p, Vec3 v);

    private:
        friend struct Flock;
        void begin();
        void move(double dt);
        void settle(double dt, bool lying);
        void finish(int substeps);
        static void touch(Rig &a, Rig &b, double dt);
        void lean(double dt); // On walls
        static void touch(Rig &a, const Post &post, double dt);
        struct Pair { int a, b; double slack; };
        struct Contact { Rig *a; const Rig *b; int i, j; Vec3 at; double slack; bool moves; }; // A point of part i of a, at part j of b, who may be a himself. Without moves only a gives way.
        static void find(Rig &a, const Rig &b, double frame, bool moves, std::vector<Contact> &out);
        static void find(Rig &a, int i, const Rig &b, int j, double near, double slack, bool moves, std::vector<Contact> &out);
        static void meet(const Contact &c, double dt);
        void findWalls(double frame);
        void meetWalls(double dt);
        /// rubs: how much they rub. Below 0 the way out is slower the less deep it is, for those who lie against each other for long.
        static double shove(Rig *a, int i, Rig *b, int j, Vec3 p, Vec3 q, Vec3 moved, Vec3 n, double deep, double dt, double rubs = 0.35);
        struct Met { int i, j; Vec3 at, on, way; double held, goes; }; // Part i, that was pushed that way out of part j, or of something else if that is below 0, which itself goes there that fast
        std::vector<Met> m_met;
        void quiet(double dt);
        void join(double dt);
        void grasp(Grasp &g, double dt);
        std::vector<Pair> m_self;
    public:
        /// And the same on both sides: what two may overlap by, their twins may, too
        void evens(const std::vector<size_t> &twin)
        {
            std::vector<Pair> all = m_self;
            for (Pair &p : m_self)
                for (const Pair &q : all)
                {
                    const int a = static_cast<int>(twin[static_cast<size_t>(q.a)]), b = static_cast<int>(twin[static_cast<size_t>(q.b)]);
                    if ((a == p.a && b == p.b) || (a == p.b && b == p.a)) p.slack = std::max(p.slack, q.slack);
                }
        }
        /// Parts look out for each other as they do in another one, whose part p is this one's twin[p]
        void looksOutAs(const Rig &o, const std::vector<size_t> &twin) { m_self = o.m_self; for (Pair &p : m_self) p.a = static_cast<int>(twin[static_cast<size_t>(p.a)]), p.b = static_cast<int>(twin[static_cast<size_t>(p.b)]); }
        /// These parts needn't look out for each other, as their joints keep them apart: a back
        void untouched() { std::erase_if(m_self, [&](const Pair &p) { return !shells[static_cast<size_t>(p.a)] || !shells[static_cast<size_t>(p.b)]; }); } ///< After shells were taken away
        void apart(const std::vector<char> &which) { std::erase_if(m_self, [&](const Pair &p) { return which[static_cast<size_t>(p.a)] || which[static_cast<size_t>(p.b)]; }); } ///< These never get in the way of the rest of their own body
        void trusts(const std::vector<char> &which) { std::erase_if(m_self, [&](const Pair &p) { return which[static_cast<size_t>(p.a)] && which[static_cast<size_t>(p.b)]; }); }
    private:
        std::vector<std::pair<int, Vec3>> m_near; // Points that may touch a wall in this frame
        static bool press(Rig *a, const Flesh &f, Vec3 p, Rig *b, const Flesh *g, Vec3 q, Vec3 moved, double wide, double dt);
        std::vector<std::pair<Vec3, Vec3>> m_lines; // Where the flesh is now
        void pushApart(Corner &corner, double dt);
        bool m_odd{false};
    };
}
