/**
 * @file VoxWhole.hpp
 * @brief One set of nerves for a whole body, that does what a motion shows from wherever it is.
 *
 * Thirty times a second they feel the body as it feels to itself: how every joint is bent and turns, which way is up, how it moves,
 * how far each part is from the ground and what lies on it. They also feel the way from there to how it should be a moment from now, and
 * a little later. What they say is how every joint should be bent. Nothing here knows of legs or steps.
 */
#pragma once
#include "VoxStores.hpp"
#include "VoxInner.hpp"
#include "VoxFollow.hpp"
#include <memory>

namespace voxigen
{
    /// Layers of neurons, each linked to all of the one before
    struct Brain
    {
        std::vector<int> sizes;     ///< Senses first, muscles last
        std::vector<float> weights; ///< Layer after layer: for each neuron how much it takes of every one before, then all their own numbers
        std::vector<float> mean, wide; ///< How the senses usually are
        void think(const float *senses, float *muscles) const;
        size_t size() const;
        static float bends(float x) { return x > 0 ? x : std::exp(x) - 1; } ///< What a neuron makes of its sum
    };

    class Whole
    {
    public:
        static constexpr int FRAMES = 2; ///< Of the body, for each thought
        static constexpr double TICK = FRAMES * Follower::FRAME;
        static constexpr int LIMBS = 5; ///< Back and neck, left leg, right leg, left arm, right arm
        /// How all bodies are, until it is changed. Training programs set it from outside (SLOW, LETS_OUT, WEIGHS, EVEN, ROOM, CARRIES), the app by its settings
        struct Ways
        {
            double slow{0};     ///< Seconds that muscles lag behind what nerves say. 0.035 for everybody who learned since 30 December 2026
            double lets{0};     ///< See Rig::lets. 1 for them, too
            bool weighs{false}; ///< Weight is shifted until the motion is one that a body with weight can do. True for them
            bool even{false};   ///< The same left and right: the right is made as the left is, in the mirror
            std::array<double, 4> room{}; ///< Of legs, trunk, arms, neck and head: how much of the range that people have the motion leaves to their nerves
        };
        static Ways &ways();
        Whole(const Puppet &puppet, const Motion &motion, std::function<double(double, double)> ground = {});
        int senses() const { return 10 + LIMBS + 8 * static_cast<int>(m_told - 1) + 2 * static_cast<int>(m_told) + 2 * (3 * static_cast<int>(m_told - 1) + 7); }
        size_t told() const { return m_told; } ///< How many parts nerves are told of: all but fingers, which hands see to by themselves
        void grips(size_t side, double much) { m_grip[side] = std::clamp(much, -1.0, 1.0); } ///< A hand (0 left, 1 right): 1 is a fist, 0 rests, -1 is spread out
        int muscles() const { return 3 * static_cast<int>(m_told - 1) + LIMBS; } ///< Where every joint should be, and how tense each limb is

        /// The motion as it is shown, from beginning to end, on its way over the ground: where every part is and how it is turned (as a rig has it), every dt
        struct Shown { std::vector<Vec3> at; std::vector<Quat> turn; };
        std::vector<Shown> shown(double dt) const;
        void place(double x, double z, double way, double when); ///< As it is at that moment of the motion, moving
        void begins(double when = 0);                             ///< The motion begins there, wherever the body is and whichever way it lies
        void goesOnFrom(const Whole &other);                      ///< The same body, as another motion had it
        struct Kept { Rig rig; double time, way, yaw; Vec3 from; std::vector<Quat> pulls; std::array<double, LIMBS> pulled; };
        Kept keep() const { return {m_as.m_rig, m_time, m_way, m_yaw, m_from, m_pulls, m_pulled}; }              ///< All there is to say of this moment
        void returns(const Kept &k) { m_as.m_rig = k.rig, m_time = k.time, m_way = k.way, m_yaw = k.yaw, m_from = k.from, m_pulls = k.pulls, m_pulled = k.pulled; } ///< And to go on from it
        /// How a body did it once, found by trying: what the muscles were told in each tenth of a second, and how it lay then. Nerves only add to that.
        struct Plan { int window{3}; std::vector<std::vector<float>> does, states; };
        void follows(std::shared_ptr<const Plan> plan);
        void turns(double by); ///< The motion goes on another way from here, that many radians to one side
        double startle() const;                ///< How far their weight is from where they expected it
        std::vector<float> state() const;
        void place(const std::vector<float> &state, double when); ///< As it was then
        /// How far it is from how it lay in that moment of a plan, in numbers that are 0 when it is the same: hips, how they go, every joint and how it turns
        std::vector<double> differs(const std::vector<float> &state) const;
        void strong(const std::array<double, LIMBS> &how);        ///< Next to what anybody has, which is 1. They feel it.
        void alone(bool yes) { m_alone = yes; }                   ///< Nothing is shown to them: only what they feel of themselves, for reflexes
        const std::vector<double> &hits() const { return m_hits; } ///< How fast each part came down on something in the last thought
        double harm() const;                                       ///< And how bad that is: heads are not for landing on, hands are
        const std::string &name(size_t part) const { return m_names[part]; }
        /// What they were born with, underneath everything they learn. It moves them for as long as they are surprised, and whatever they were doing waits.
        void born(std::shared_ptr<const Brain> reflexes) { m_born = std::move(reflexes); }
        double surprised() const { return m_surprised; } ///< From 0, as expected, to 1, when only the reflexes are left
        bool up() const;                                 ///< On their feet
        /// How far a motion has let go of them, from 0 to 1. It holds them in its pose while they are near it. Off course it pulls less and less, and
        /// their joints start from how they are bent, with the tone that anybody has. They still know what they were doing, and may find back to it.
        double loose() const { return m_loose; }
        void loosens(bool may) { m_loosens = may; } ///< Without it a motion holds on whatever happens
        double peace() const;                                     ///< How well they do that, from 0 to 1: still, carried, relaxed, nothing hurt, and not far away
        /// The recording itself moves them, limb by limb: 1 is playing it, 0 is all on their own, and in between it helps. The hand holds only hips and
        /// chest. It goes on like that until something else is said.
        void guide(const std::array<double, LIMBS> &limbs, double hand = 0) { m_guide = limbs, m_hand = hand; }
        /// As if a motion were played on the nerves: it moves the limbs against one another, as muscles do, and can neither lift nor push nor turn the
        /// whole body. Weight, balance and what the ground gives back stay real, so nobody floats. Only the hand can hold them.
        void within(bool yes) { m_within = yes; }
        double helped() const { return m_helped; } ///< How much that had to do in the last thought: how far off they would have gone without, in speed
        void waits(bool yes) { m_waits = yes; }                   ///< The motion doesn't go on
        void feel(std::vector<float> &out) const;
        Quat facing() const { return m_as.m_facing; }
        void feels(Inner &inner) const;                           ///< After each thought: see VoxInner.hpp
        void act(const float *muscles);
        /// Eight at once, on level ground: the same, and much faster. They are all built alike, but do whatever they want.
        static void act(const std::array<Whole *, 8> &who, const std::array<const float *, 8> &muscles, Flock &flock);
        /// Joints that move together. With chords there are as many more things to say after the muscles: how loud each chord is.
        /// What is said to single muscles counts less then, as a correction.
        void chorded(bool on) { m_chorded = on; }
        /// And how loud a single joint's own correction is next to chords: hips, shoulders, neck and belly go every way, and keep all of theirs
        float alone(size_t joint) const;
        /// Reflexes always say what they would do, and the last things that nerves say are how much each limb should listen to them. Without
        /// anything learned, that is as much as they are startled. So what protects them becomes a part of what they can do, or is held back.
        bool caught() const { return m_caught; } ///< Whether what they were doing waits, as reflexes are busy
        void listens(bool on) { m_listens = on; }
        static int chords();
        std::vector<double> shape(double t) const; ///< How every joint is bent in the motion, in one row
        double well() const;    ///< How much it is like it should be, from 0 to 1
        double base() const;    ///< And how well what carries them is where it should be: hands, knees and feet, however light they are. From 0 to 1
        double tips() const;    ///< How far its weight will soon be from where the motion has it: where it is, and where that is going
        double off() const;     ///< How far it is from that, on average: every part, in lengths of the world
        std::string why() const; ///< What is off, in words
        std::vector<Rig::Pose> drawn(double half, double low) const { return m_as.drawn(half, low); } ///< Where each piece of the puppet is now, for Puppet::drawn
        /// And where the motion has each of them now, with its hips over or beside theirs
        std::vector<Rig::Pose> ghost(double half, double low, double beside);
        double pain() const { return m_pain; }
        double tense(size_t limb) const { return m_tenses[limb]; }
        double works(size_t limb) const;                     ///< How much of its strength a limb is using, from 0 to 1
        void firm(double much) { m_firm = much; }            ///< Tighter or looser than others, who have 1
        double tense() const { return m_tense; } ///< From 0, limp, to 1
        double effort() const { return m_effort; }
        void tires(bool yes); ///< Whether muscles get tired, each joint's on its own
        Stores &stores() { return m_stores; }
        bool ended() const { return !m_as.m_loops && m_time >= m_as.m_seconds - 1e-6; }
        double seconds() const { return m_as.m_loops ? 12 : m_as.m_seconds; } ///< What goes round is practised for so long
        double time() const { return m_time; }
        double scale() const { return m_as.m_scale; }                                    ///< Of a piece's voxels
        size_t piece(size_t part) const { return static_cast<size_t>(m_as.m_pieceOf[part]); } ///< Which of the puppet's a part is
        Rig &rig() { return m_as.m_rig; }
        const Rig &rig() const { return m_as.m_rig; }

    private:
        void means(const float *muscles);
        void before();
        void after();
        void guides();
        std::array<double, LIMBS> m_guide{};
        bool m_within{false};
        double m_hand{0}, m_helped{0};
        int m_frame{0};
        std::vector<double> m_falls;
        double m_spent{0}, m_hurts{0};
        void makeSoles(const Puppet &puppet);
        void makeRound(const Puppet &puppet);
        void fitHands();
        void together();
        void holds(size_t part, Quat home, Quat away);
        void evens(); ///< See Ways::even
        void fitSoles();
        void fitFeet(const Puppet &puppet);
        struct Want { Quat turn; Vec3 at; };
        Want wants(size_t part, double t) const; ///< In the world
        Quat bend(size_t part) const;            ///< Of a joint now, as the body would feel it
        Quat bent(size_t part, double t) const;  ///< And as it should be
        Vec3 placed(double t) const;
        Follower m_as;
        size_t m_parts, m_told;
        std::array<double, 2> m_grip{}, m_curl{};
        std::vector<Quat> m_rest;
        std::vector<double> m_size, m_strong, m_stiff;
        Stores m_stores;
        bool m_tires{false};
        std::vector<int> m_limb;
        std::array<double, LIMBS> m_how{1, 1, 1, 1, 1};
        bool m_waits{false}, m_alone{false}, m_chorded{false}, m_listens{false}, m_loosens{true};
        double m_loose{0}, m_firm{1};
        std::array<double, LIMBS> m_tenses{1, 1, 1, 1, 1};
        std::vector<Quat> m_bent; ///< How they are bent while they rest
        Vec3 m_gave;              ///< Where they gave up
        std::shared_ptr<const Brain> m_born;
        std::vector<Quat> m_pulls; ///< What the muscles are doing by now. They need a moment to do what they are told, as anybody's do
        std::array<double, LIMBS> m_pulled{};
        double m_surprised{0};
        int m_calm{0};
        bool m_caught{false}; ///< The reflexes have them
        void startles();
        double fits() const;            ///< Where in the plan someone was most like they are now
        Vec3 leans() const;             ///< Where its weight will soon be, from between its feet, as it would face
        Vec3 expects(double t) const;   ///< And where they expect that to be, from the plan or from the motion
        std::vector<Vec3> m_expects;
        std::vector<size_t> m_feet;
        std::vector<double> m_hits;
        std::vector<std::string> m_names;
        std::shared_ptr<const Plan> m_plan;
        double m_time{0}, m_way{0}, m_yaw{0}, m_pain{0}, m_effort{0}, m_tense{1};
        Vec3 m_from; ///< Where the way it should go is by now
    };
}
