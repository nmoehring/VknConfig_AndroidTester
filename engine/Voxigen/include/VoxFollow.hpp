/**
 * @file VoxFollow.hpp
 * @brief Learning to do a motion with a body that has weight, and can fall.
 *
 * The pieces of a puppet hang on one another by joints with muscles. The muscles pull towards the motion,
 * which is not enough: a motion says nothing about balance. So there is a very small network, one for a leg
 * and the same for all of them, that feels how the body tips and moves and where its weight is, and bends
 * the legs and the back a little differently. It learns that by trying. Nobody says how.
 */
#pragma once

#include <algorithm>
#include <memory>
#include <optional>
#include <random>

#include "VoxMotion.hpp"

namespace voxigen
{
    struct FollowNetwork : SmallNetwork<26, 12, 8>
    {
        static constexpr int HABITS = 20, ALL = SIZE + HABITS;
        std::array<float, HABITS> habits{}; ///< How far each rule of thumb is from its first guess
        /// All the numbers in a row, and back. As letters, one byte for each.
        std::vector<float> numbers() const;
        static FollowNetwork from(const std::vector<float> &numbers);
        std::string write() const;
        static const FollowNetwork &learned(int legs = 2); ///< What everyone starts from: those on two legs, and those on four
        static std::optional<FollowNetwork> read(const std::string &letters);
    };

    /// A network for something new, on top of what is known already. It feels more than the first one: it sees the ground
    /// ahead, and knows where it should go and what pushed it. It is also linked to neurons of the networks below, those that
    /// turned out to matter. What it says is added to what they say, so with nothing learned yet it changes nothing.
    struct Skill
    {
        static constexpr int EARLIER = 9, HANDLESS = 14, WILLLESS = 19; ///< Those from before they could feel what they carry have only this many more senses, and those from before their hands felt what they hold on to this many And those from before they felt what they want this many.
        static constexpr int MORE = 21, SENSES = FollowNetwork::SENSES + MORE, MUSCLES = FollowNetwork::MUSCLES;
        static constexpr int LINKS = 6, LEAST = 4, MOST = 16; ///< Neurons it starts with and can grow to
        std::string name;
        int neurons{0};
        int more{MORE};
        std::vector<int> links; ///< Neurons of those below, counted through from the first network's
        std::vector<float> weights; ///< The last ones say how far it moves each rule of thumb
        static constexpr int HABITS = FollowNetwork::HABITS + 4; ///< Those of the first network, and what it does when it is unsteady
        int inputs() const { return 1 + FollowNetwork::SENSES + more + static_cast<int>(links.size()); }
        int size() const { return neurons * inputs() + (neurons + 1) * MUSCLES + HABITS; }
        const float *habits() const { return weights.data() + weights.size() - HABITS; }
        std::string write() const;
        static std::optional<Skill> read(const std::string &words);
    };

    /// All that someone has learned about one motion: a first network, and whatever was put on top of it.
    struct Knowledge
    {
        FollowNetwork first;
        std::vector<Skill> skills;
        static constexpr size_t MOST = 5;
        Knowledge() = default;
        Knowledge(FollowNetwork network) : first(std::move(network)) {}
        std::vector<float> numbers() const;
        void numbers(const std::vector<float> &all);
        void write(Motion &into) const;
        static std::optional<Knowledge> read(const Motion &motion);
        int neurons() const; ///< Of all of them
        using Out = std::array<double, FollowNetwork::MUSCLES>;
        /// inside, if it is there, gets what every neuron said
        Out think(const std::array<double, FollowNetwork::SENSES> &senses, const std::array<double, Skill::MORE> &more, std::vector<double> *inside = nullptr) const;
    };

    class Recipe;
    /// The ground of a world, as large as it is for someone whose hips are at Follower::TALL
    struct Field
    {
        int wide{0};
        double cell{1};
        std::vector<float> high, grip; ///< Of each place, x first. grip is next to what is usual.
        std::vector<uint8_t> made;     ///< Of which material
        std::vector<std::array<float, 2>> starts;
        double wind{0}, sway{0};
        double tempo{1}; ///< Where things fall slowly, bodies move slowly, too, and then it is the same for them. So this is all that is left of gravity: how fast time goes.
        size_t at(double x, double z) const { return static_cast<size_t>(std::clamp(static_cast<int>(std::floor(z / cell)), 0, wide - 1)) * static_cast<size_t>(wide) + static_cast<size_t>(std::clamp(static_cast<int>(std::floor(x / cell)), 0, wide - 1)); }
        double height(double x, double z) const { return high[this->at(x, z)]; }
        /// That of a place that has grown, for someone for whom k of its voxels are as long as one here
        static Field of(const Recipe &place, double k);
        /// Whether something is in the way ahead: which way to turn, or 0
        double avoid(double x, double z, double way, double step) const;
        /// Somewhere to start, x and z, and a way with some room ahead
        std::array<double, 3> start(uint32_t seed) const;
    };

    class Follower
    {
    public:
        static constexpr double FRAME = 1.0 / 60, GRAVITY = 140, TALL = 13, SOFT = 0.1; ///< Every body is as large as this while it learns: its hips are at 13
        /// scale: how long one of its voxels is, if it has to be as large as it is, and not TALL
        Follower(const Puppet &puppet, const Motion &motion, std::function<double(double x, double z)> ground = {}, double scale = 0);

        /// At some moment of the motion, moving as it does then
        void place(double x, double z, double way, double moment, bool moving = true);
        void steer(double way) { m_way = way; }
        void step(const Knowledge &knows);
        /// The two halves of a step, for those who are moved together with others: what it does with its muscles, and, after Rig::step, how that felt
        void begin(const Knowledge &knows);
        void end();
        char lies() const { return static_cast<char>(m_fallen || m_hasLow); } ///< Whoever may be on the floor can touch it with everything
        /// A body can be moved by others than this, and handed over in the middle of it. Parts and feet are in the order of the puppet's pieces, left foot first.
        std::pair<double, double> nearest(const std::vector<Rig::Part> &pieces, double way) const; ///< When in the motion it is most like that, and how far off that is
        void take(const std::vector<Rig::Part> &pieces, double way, double time, const std::vector<double> &press);
        void give(std::vector<Rig::Part> &pieces, std::vector<double> &press) const;
        Rig &body() { return m_rig; }
        std::vector<double> *listens{nullptr}; ///< Gets what the neurons say, leg after leg, if it is there
        void push(Vec3 speed);
        /// It is in a world from now on. rough: how much of its ups and downs there is, from 0 to 1, as seen from x, z.
        void in(std::shared_ptr<const Field> field, double rough, double x, double z);
        const std::shared_ptr<const Field> &field() const { return m_field; }
        /// What is around it in a world: voxels that long, and whoever is moved by someone else
        void amid(std::function<bool(Vec3)> solid, double grain) { m_rig.solid = std::move(solid), m_rig.grain = grain, m_rig.walled = grain > 0; }
        void among(std::vector<const Rig *> others, std::vector<Rig::Post> posts) { m_rig.others = std::move(others), m_posts = std::move(posts); }
        void gravity(double much) { m_rig.gravity = GRAVITY * much; } ///< 1 is as it is here
        /// The ground is like this from now on. A little of it around 0, 0 is level, to start from.
        void ground(Motion::Practice::Ground kind, double much, uint32_t seed);
        const Motion::Practice &practice() const { return m_practice; }
        double base() const { return m_base; } ///< What to steer to so that it faces as it was placed
        bool ended() const { return !m_loops && m_time > m_seconds; } ///< The motion is over, and it holds how that ended
        void again() { m_way += this->yawAt(m_seconds), m_base += this->yawAt(m_seconds), m_time = 0; }   ///< From the start, where it stands now
        double help{0}; ///< A hand that holds it upright, from 0 to 1

        bool fallen() const { return m_fallen; }
        /// How well it is doing it now, from 0 to 1
        double well() const;
        /// How far its bones are from where they should point, in degrees
        double off() const;
        double way() const;
        Vec3 at() const;
        bool stands() const { return !m_legs.empty(); } ///< On anything that could balance it
        double scale() const { return m_scale; } ///< Of a voxel
        double fast() const { return std::hypot(m_go, m_side) * (m_still.empty() ? 1 : m_will); }
        /// From now on it can also do nothing, as in that motion, and anything in between: what it wants is a signal, and all of it is felt and done by one set of nerves
        void rests(const Follower &still) { m_still = still.m_moments, m_stillSeconds = still.m_seconds, m_will = m_wills = 0; }
        void wants(double go, double turn) { m_wills = std::clamp(go, 0.0, 1.0), m_turn = turn; } ///< How much it wants to go, from 0 to 1, and to turn, in radians a second
        double will() const { return m_will; }
        double turns() const { return m_turn; } ///< In radians a second
        /// One leg is weak, from 0 to 1, and hurts when it carries. 0 is the first leg.
        void limps(int leg, double much) { m_weak = {}; if (much > 0) m_weak[static_cast<size_t>(leg & 1)] = much; }
        void sways(double much, double dizzy, uint32_t seed); ///< The ground tips about, and it feels up where it is not, from now on. Both from 0 to 1.
        /// Something in its left and right hand and on its back, in parts of what it weighs itself
        void load(double left, double right, double back);
        /// Blows at it from now on, that hard, next to its own weight. It comes and goes.
        void wind(Vec3 force) { m_wind = force; }
        void slick(std::function<double(double x, double z)> how) { m_rig.slick = std::move(how); } ///< How well the ground holds there, next to elsewhere
        void grip(double much) { m_rig.grip = 0.9 * much; }
        double unsteady() const { return m_unsteady; }
        std::array<double, 4> look() const { const Moment &m = this->moment(m_time); return {m_rig.parts[0].at.y - m_rig.ground(m_rig.parts[0].at.x, m_rig.parts[0].at.z), m.hips, m.low, m.up.y}; } ///< How high its hips are and should be, and how much of it is on the floor
        double hurts() const; ///< How far its joints are out of where they are comfortable, from 0 to 1
        /// What the motion takes a second, by itself: to turn every joint as it does, against its weight, and to hold it there. In its own weight times how high its hips are.
        double takes() const { return m_takes; }
        double needs() const; ///< What a body like this spends a second when it does that well, on its own two feet, with what it carries and as heavy as it is
        double spends() const { return m_spends; } ///< And what it spends now
        double energy() const { return m_energy; } ///< What is left of what it can save, from 0 to 1
        double pain() const { return m_pain; }     ///< From 0 to 1, where it gives up
        std::array<double, 3> aches() const { return m_aches; } ///< What makes it more at the moment: joints, rubbing, and landing hard
        bool givesUp() const { return m_energy <= 0 || m_pain >= 1 || m_late > 1.5; } ///< Only whoever practises does
        double holds() const { return std::max(m_holds[0], m_holds[1]); } ///< On to a wall, or goes for it
        double leans() const { return m_grips[0].load + m_grips[1].load; } ///< How much of its weight its hands take
        int legs() const { return static_cast<int>(m_legs.size()); }
        double fears() const { return m_fear; } ///< That it falls: from 0 to 1
        double pace() const { return m_paces; } ///< How fast it gets where it should go, over about a second, next to how fast it should
        void spare(double much) { m_spare = much; } ///< Gets that much more of both than it is given, while it still learns to stand
        double heeds() const { return m_heeds; } ///< How much it goes along with a push now, from 0 to 1
        /// As the puppet's own pieces would be, in the middle of their box, so that it can be drawn there
        std::vector<Rig::Pose> drawn(double half, double low) const;
        Puppet::Floor floor() const; ///< The ground around it, as drawn() turns it, in squares
        int pieces() const { return static_cast<int>(m_partOf.size()); }
        /// Of a piece of the puppet, and where it balances, from the corner of its tree
        Rig::Pose pose(int piece) const;
        Vec3 center(int piece) const { return m_rig.parts[static_cast<size_t>(m_partOf[static_cast<size_t>(piece)])].center; }
        const Rig &rig() const { return m_rig; }

    private:
        friend class Whole; // Moves all of the body itself, and only wants to know what it should look like
        void fresh(double way, double time);
        void willing();
        struct Leg
        {
            int thigh, shin{-1}, foot{-1}, toes{-1}; // Parts
            double side{1}, front{0};
            std::vector<int> corners; // Of m_rig.feet
            double press{0};
        };
        struct Moment // Of the motion, as it should be
        {
            std::vector<Quat> turns; // Of each part, as seen by someone who faces along x
            std::vector<Vec3> at;
            Vec3 middle, up; // Of the weight, and of the chest
            Vec3 goes;     // How fast, as seen from the way it faces then
            double yaw{0}; // And that way
            double low{0}; // From 0, on its feet, to 1, down on the floor, where all of it can touch and nothing has to be balanced
            double hips{0}, bends{0}; // And how far out of what is comfortable its joints are
            std::vector<Vec3> feet; // From the middle of the weight
            std::vector<char> down;
        };
        const Moment &moment(double t) const;
        const Moment &moving(double t) const; ///< Of the motion alone
        std::vector<Moment> m_still; ///< And of doing nothing, if it can
        double m_stillSeconds{1}, m_will{1}, m_wills{1};
        mutable std::array<Moment, 8> m_mixed;
        mutable std::array<std::array<double, 3>, 8> m_mixedAt{};
        mutable size_t m_mixes{0};
        double m_takes{0}, m_spends{0}, m_energy{1}, m_pain{0}, m_spare{1};
        std::array<double, 3> m_aches{};
        double m_paces{1}, m_late{0};
        // Fidgeting: how stiff each joint is by now, where it would rather be, and where it is on the way there. Then the same for the weight, from side to side.
        struct Itch { double stiff{0}; Vec3 to, at; };
        std::vector<Itch> m_itches;
        uint32_t m_itch{1};
        double m_leans{0}, m_leansTo{0}, m_tired{0};
        void fidget(bool stands);
        double m_fear{0}, m_floats{0};
        Vec3 m_tips; // Which way it tips, as seen from itself
        std::array<double, 2> m_holds{}; // How much the left and the right hand go for something to hold on to
        struct Hand { bool has{false}; Vec3 there, on, out; double load{0}, waits{0}; }; // From the shoulder, as the body faces. Where in the world, and which way is away from it
        std::array<Hand, 2> m_grips;
        double m_needs{0};
        std::array<double, 2> m_weak{};
        void steady(double low);
        void fear(const Moment &want, double low, bool flies);
        double strays() const; ///< From 0, as fast as it should be, more or less, up
        void measure(const std::vector<std::vector<char>> &touches); // What the motion takes
        void feel();
        std::vector<Quat> m_fixes; // How far each joint's aim is from what the motion says, which only changes as fast as a muscle does
        std::vector<double> m_firm;
        Moment m_aims;
        void between(double t, Moment &out) const; // As moment, but for where its parts turn, right in between two of them
        void soften(const Moment &aims);
        void resist(const Moment &aims); // Nobody turns a joint to where it hurts, and what does go there goes slowly
        double bends(const std::function<Quat(int)> &turnOf) const; // How far out of what is comfortable
        Rig m_rig;
        std::vector<int> m_partOf, m_pieceOf;
        std::vector<Leg> m_legs;
        std::vector<Moment> m_moments;
        std::vector<double> m_matters, m_stiff, m_strong;
        bool m_hasLow{false}; // Whether any of the motion is on the floor
        double m_wasLow{0}, m_wrong{0}; // For how long it has been far from what it should do
        Quat m_facing;
        double m_scale, m_tall, m_seconds, m_go, m_tempo{1}, m_time{0}, m_way{0}, m_effort{0};
        double m_side, m_turn;
        // What a push started: where it runs from it, how far that turns it, and a beat to step to
        Vec3 m_run;
        double m_veer{0}, m_heeds{0}, m_beat{0}, m_held{0};
        int m_head{0};
        std::vector<Rig::Part> m_bare; // As it is without anything on it
        std::array<int, 2> m_hands{0, 0};
        std::array<double, 3> m_loads{};
        Vec3 m_wind, m_blows;
        bool m_travels{false}; // The motion itself says where it goes and turns, and not only how fast
        double m_turned{0};    // By every time round of it
        std::vector<Rig::Post> m_posts;
        double m_base{0};
        std::shared_ptr<const Field> m_field;
        double yawAt(double t) const;
        void travel();
        static double yawOf(Quat q, double was);
        double m_clock{0}, m_sways{0}, m_dizzy{0}, m_unsteady{0};
        std::array<double, 4> m_waves{};
        bool m_catches{false};
        // How far a joint bends: swing, lean away from the middle, and twist, in radians. Comfortable first, then possible.
        struct Range { std::array<double, 6> easy, can, most; bool known{false}; };
        std::vector<Range> m_ranges;
        std::vector<double> m_sides;
        std::vector<int> m_arms;
        std::vector<double> m_gives; ///< How much each part gives way, as it has just hit something
        void giving();
        Quat within(int part, Quat bend) const; ///< As close to that as the joint goes
        bool m_loops, m_free, m_fallen{false};
        Motion::Practice m_practice;
        int m_chest{0};
    };

    /// Tries, and keeps what works. Every try can be made anywhere, as long as the scores come back.
    class Teacher
    {
    public:
        explicit Teacher(std::vector<float> from = {}, int pairs = PAIRS);
        /// Teaches the topmost network. Those below change as loose says: 0 not at all, 1 as if they were all there is.
        /// It grows up to most neurons when it gets no further.
        Teacher(Knowledge knows, double loose, int most, double level);
        const Knowledge &knows() const { return m_knows; } ///< In the shape it has now. Its numbers are numbers().
        Knowledge now() const { Knowledge k = m_knows; k.numbers(m_mean); return k; }
        void ranked(std::vector<int> all) { m_ranked = std::move(all); } ///< Neurons below, the ones that matter most first
        int grown() const { return m_grown; } ///< How often it changed its shape
        /// Puts a new network on top, linked to the neurons below that do the most where it practises
        static Knowledge onTop(Knowledge below, const std::string &name, int neurons, Follower &body, std::vector<int> *ranked = nullptr);
        static constexpr int PAIRS = 16; ///< Tries in a round, two and two: one a step to one side, one as far to the other
        static constexpr int LONG = 540; ///< The longest try, in sixtieths of a second
        /// The numbers of one try of this round
        std::vector<float> attempt(int which) const;
        /// What a try meets. The two of a pair meet the same, so that nothing but the change between them counts.
        uint32_t meets(int which) const { return m_round * static_cast<uint32_t>(m_pairs) + static_cast<uint32_t>(which / 2); }
        /// How a try goes, from 0 to 1. Rounds differ, but all tries in one meet the same.
        static double live(Follower &body, const Knowledge &knows, uint32_t round, double level, double *lasted = nullptr);
        static double live(Follower &body, const std::vector<float> &numbers, uint32_t round, double level, double *lasted = nullptr) { return live(body, Knowledge{FollowNetwork::from(numbers)}, round, level, lasted); }
        /// The scores of all tries in this round, and how much of the time they stayed up. Goes on to the next round.
        void learn(const std::vector<float> &scores, double lasted);
        /// Is as far as another teacher is, to make tries for it
        void become(std::vector<float> numbers, uint32_t round, double level) { m_mean = std::move(numbers), m_mean.resize(m_scale.size()), m_round = round, m_level = level; }
        const std::vector<float> &numbers() const { return m_mean; }
        uint32_t round() const { return m_round; }
        double level() const { return m_level; } ///< How hard it is now: from 0, held upright, by 1, alone, to 2, shoved about

    private:
        std::vector<float> m_mean, m_fast, m_wild;
        std::vector<float> m_scale; // How far each number is changed
        Knowledge m_knows;
        int m_most{0}, m_grown{0};
        double m_best{-1}, m_usual{-1};
        uint32_t m_since{0};
        std::vector<int> m_ranked;
        double m_loose{1};
        float m_fresh{-1};
        bool m_apart{false};
        static double prepare(Follower &body, uint32_t round, int life, double level, std::mt19937 &random);
        void shape();
        void grow();
        std::vector<float> noise(int pair) const;
        int m_pairs;
        bool m_new; // It starts from nothing
        uint32_t m_round{0};
        double m_level{0};
    };
}
