/**
 * @file VoxMotion.hpp
 * @brief Skeletons made of pieces and joints, and motions that any of them can follow.
 *
 * A motion is a short text. It says which way each bone points as time goes by, as sums of waves,
 * and not in terms of any one body: a thigh is a thigh, however long. So a motion that was
 * recorded from someone tall can be followed by someone small, or by something with four legs.
 * Everything in it is seen by someone who faces along x, with y up and z to the right.
 */
#pragma once

#include <memory>
#include <optional>
#include <functional>
#include <string>
#include <vector>

#include "VoxDag.hpp"
#include "VoxRig.hpp"
#include "VoxWorkshop.hpp"

namespace voxigen
{
    /// What was recorded, or drawn by an animator: where every bone is in every frame
    struct Take
    {
        struct Bone
        {
            std::string name;
            int above{-1};
            Rig::Pose rest;
        };
        std::vector<Bone> bones;
        std::vector<std::vector<Rig::Pose>> frames; ///< Of each bone, in the world
        double rate{30};                            ///< Frames in a second
        /// A .bvh file. Throws what is wrong with it.
        static Take fromBvh(const std::string &text);
    };

    /// What bones are called here: hips, belly, chest, neck, head, and with .l or .r after it collar, upperarm,
    /// forearm, hand, thigh, shin, foot, toes, and thumb1 to pinky4. Any others keep a simple form of their own names.
    std::vector<std::string> boneNames(const std::vector<Take::Bone> &bones);

    class Motion
    {
    public:
        struct Wrong
        {
            int line;
            std::string why;
        };
        /// Reads a motion. Throws Wrong.
        static Motion read(const std::string &text);
        std::string write() const;

        struct Fit
        {
            enum Loop { Once, Loops, Find, Guess } loop{Guess};
            int from{0}, to{-1};   ///< Which frames
            double close{3};       ///< How many degrees it may be off
            bool exact{false};     ///< Keep the recording itself, and only leave out moments that lie between others
        };
        /// Finds the waves for a recording. off is how far any bone is from it at most, in degrees.
        static Motion from(const Take &take, Fit how, double *off = nullptr);

        /// Whether the first frame is only there to show the skeleton
        static bool showsPose(const Take &take);

        /// A recording of a part of this one, from and to between 0 and 1. If it loops, its end is brought to its start.
        Motion part(double from, double to, bool loop) const;
        /// Where in it something goes round best, as parts of how long it is
        std::pair<double, double> round() const;
        /// How far each of so many moments, all along it, is from that one, in degrees: how the limbs lie and how they move on. Both from 0 to 1. Where that is little, it could go on from one as if it were the other.
        std::vector<double> meets(double at, int many) const;

        std::string name{"A motion"};
        double seconds{1};
        bool loops{true};
        double go{0};      ///< How fast it goes ahead, in percent of the height of the hips in a second
        /// Nobody shows it how. Its bones only say how it holds itself, and it finds its own way to go.
        bool free{false};
        struct Practice ///< Where it is practised
        {
            enum Ground { Flat, Hills, Steps, Rubble, Slope } ground{Flat};
            uint32_t also{0}; ///< More kinds, a bit for each. Every try is on one of them.
            int much{50};     ///< How rough that is, in percent
            int gravity{100}; ///< Of what it is here, in percent
            int most{0};      ///< If this is more, it is anything from gravity up to this
            int shoves{100};  ///< How hard it is shoved about once it can stand, in percent
            /// What a push means. 0: resist it, and stay with the motion. 100: go with it, wherever it leads, and only stay up.
            int yield{0};
            /// How much it throws itself into where it wants to be. 0: calm, and in control. 100: head and shoulders first, falling there.
            int urge{0};
            int match{50}; ///< What counts more. 0: only to stay up, get on and be comfortable. 100: to look like the motion.
            int grip{100}; ///< How well the ground holds a foot, in percent
            int sway{0};   ///< How much the ground tips about, like a ship. 100 is a storm.
            int wind{0};   ///< How hard it blows, from any side and in gusts. 100 pushes with a quarter of its own weight.
            int carry{0};  ///< The most it holds in one hand, or both, in percent of its own weight
            int pack{0};   ///< The most it has on its back, in percent of its own weight
            int dizzy{0};  ///< How wrong its sense of up is, and never the same way for long
            int energy{140}; ///< What it gets to spend, in percent of what the motion itself takes. It comes little by little, and some can be saved. 400 is as much as it likes.
            int pain{50};    ///< How much it bears before it gives up. 100 is anything.
            int pace{12};    ///< How far its speed may be from the motion's, in percent of that, before it counts against it. Four times that for long ends a try. 100 is any speed.
            int fidget{40};  ///< How much it moves about while it only stands, as joints get stiff that aren't used. 0 is not at all.
            int hold{-1};    ///< Whether there is something to hold on to: a wall. It is always there at first, and later in so many tries out of 100. Below 0 there never is.
            int limp{0};     ///< How weak one of its legs is, and how much it hurts to stand on. Never the same one for long.
            bool operator==(const Practice &) const = default;
        } practice;
        static const std::vector<std::string> &grounds();
        std::string place; ///< The world it is practised in, or nothing
        std::string bends; ///< How far the joints of whoever does it go, where that is not as people's do. See VoxJoints.hpp
        std::string has;   ///< Which bones they have, as one line of text, if that was chosen. See Bones
        double side{0}, turns{0}; ///< How far it goes sideways, as go, and how far it turns, in degrees a second
        std::vector<std::string> skills; ///< Networks on top of the first, one after the other (see Skill in VoxFollow.hpp)
        std::string learned; ///< What a body has learned about doing it, as letters (see VoxFollow.hpp), or nothing
        bool flies{false}; ///< Whether it leaves the ground. If not, whatever is lowest is on it.

        const std::vector<std::string> &bones() const { return m_names; }
        int find(const std::string &bone) const; ///< Or -1
        bool recorded() const { return !m_keys.empty(); } ///< Whether it is a recording, and not waves
        size_t moments() const; ///< That it kept of a recording, for all bones
        Quat turn(int bone, double t) const;
        Vec3 move(double t) const; ///< Of the hips, in parts of their height

    private:
        struct Wave // A number that changes with time
        {
            double middle{0};
            std::vector<std::array<double, 2>> parts; // How much, and from where in the wave, in degrees
        };
        double at(const Wave &wave, double t) const;
        /// A wave through these numbers, with as few parts as will do. trend is how much they go on from one loop to the next.
        static Wave fitted(std::vector<double> numbers, double close, double trend, bool loops);
        /// The same for a bone that points these ways. The last one is there for where it goes from the end.
        static std::array<Wave, 3> fitted(const std::vector<Quat> &turns, int frames, double close, bool loops);
        std::vector<std::string> m_names;
        // A recording: how a bone is turned at some moments, and the straight way between them. If a bone has these, it has no waves.
        struct Keys
        {
            std::vector<float> times; // In frames
            std::vector<Quat> turns;
        };
        struct Path
        {
            std::vector<float> times;
            std::vector<Vec3> places; // In percent, as m_moves
        };
        static Keys keyed(const std::vector<Quat> &turns, double close, bool loops);
        static Path pathed(const std::vector<Vec3> &places, double close);
        void ahead(); // Turns a recording so that it starts out facing ahead
        std::vector<Keys> m_keys;
        Path m_path;
        double m_rate{30};
        std::vector<std::array<Wave, 3>> m_turns; // lean, turn and swing: about x, y and z, in degrees
        std::array<Wave, 3> m_moves;              // ahead, up and side, in percent
        friend class Posing;
    };

    /// A model made of pieces that can follow motions. All the pieces are trees of the same size.
    class Puppet
    {
    public:
        struct Joint
        {
            int a{0}, b{0};
            Vec3 at; ///< In voxels
        };
        Puppet() = default;
        Puppet(std::vector<VoxDag> pieces, std::vector<std::string> names, std::vector<Joint> joints);

        /// The bones of a model, by what they are. Finds them for something that has none yet.
        enum Kind { Person, FourLegs, Snake };
        struct Plan
        {
            Kind kind{Person};
            int facing{0};                             ///< Quarter turns from facing along x
            double hips{50}, neck{84}, wide{0};         ///< Person: percent of the height, and of the width for the body, or 0 to find out
            double knees{50}, elbows{50};               ///< Percent of the leg and of the arm
            double legs{45}, front{78}, back{22};       ///< Four legs: how high the legs go, and where, in percent of the length
            int count{8};                              ///< Snake: how many
        };
        static Puppet planned(const VoxDag &tree, const Plan &plan);
        /// From a model with the bone of each triangle, and a take with the same bones
        static Puppet from(const VoxDag &tree, const VoxDag &tags, const std::vector<Take::Bone> &bones);
        static constexpr size_t MOST = 60; ///< Pieces that a model can be made into

        /// The piece that hangs on a joint, and the same joint on the other side of the body, or -1
        int child(int joint) const;
        int twin(int joint) const;
        /// A joint in another place. cut: what is around it is divided again, there.
        Puppet moved(int joint, Vec3 to, bool cut) const;
        Vec3 mirrored(int joint, Vec3 to) const; ///< And where its twin would be then
        /// The middle of what is along this line, of the two pieces that it joins
        std::optional<Vec3> middle(int joint, Vec3 from, Vec3 way) const;

        static Puppet person(int look); ///< One of the people of the town, in pieces
        static Puppet whole(int look);  ///< The same, with every joint that recordings of people have: a back of three, a neck of two, and hands
        static Puppet whole(int look, const Bones &bones); ///< And with just these bones

        const std::vector<VoxDag> &pieces() const { return m_pieces; }
        const std::vector<std::string> &names() const { return m_names; }
        const std::vector<Joint> &joints() const { return m_joints; }
        size_t mark() const { return m_mark; } ///< The same for copies of it, and for nobody else
        Vec3 center(int piece) const { return m_centers[static_cast<size_t>(piece)]; }

        /// Which bone of the motion a piece follows, or -1 if it stays as it is on the one above it
        int follows(int piece, const Motion &motion) const { return motion.find(m_names[static_cast<size_t>(piece)]); }
        /// Where the center of each piece is, and how it is turned, in voxels
        std::vector<Rig::Pose> pose(const Motion &motion, double t) const;
        /// The same as one tree, in a box of this many levels, whose voxels are as long as this many of its own
        VoxDag drawn(const Motion &motion, double t, uint32_t levels, double small = 1) const { return this->drawn(this->pose(motion, t), levels, small); }
        /// floor says how high the ground is at x, z from its middle, in its own voxels, and what it is made of. A round piece of it is shown.
        using Floor = std::function<std::pair<double, Material>(double x, double z)>;
        /// ghost: the same body once more, as a pale thing that one can see through, wherever there is nothing else
        VoxDag drawn(const std::vector<Rig::Pose> &poses, uint32_t levels, double small = 1, const Floor &floor = {}, const std::vector<Rig::Pose> &ghost = {}) const;
        double hips() const { return m_height; } ///< How high they are, in voxels
        double low() const { return m_low; }     ///< Where its feet are
        Quat facing() const { return m_facing; }
        Vec3 pivot(size_t piece) const { return m_pivots[piece]; } ///< Where it hangs on the one above it
        int above(size_t piece) const { return m_above[piece]; }
        bool chosen() const { return m_newer; } ///< Whether its bones were chosen: see Bones
        const std::vector<Vec3> &corners(size_t piece) const { return m_corners[piece]; }
        std::vector<Vec3> jointsAt(const Motion &motion, double t) const; ///< Where each piece hangs then

    private:
        friend class Follower;
        friend class Posing;
        /// How every piece is turned at a moment, and where it all is if they are turned like that. joints: where they hang.
        std::vector<Quat> turns(const Motion &motion, double t) const;
        std::vector<Rig::Pose> placed(const std::vector<Quat> &turns, Vec3 moves, bool flies, std::vector<Vec3> *joints = nullptr) const;
        void gather();
        std::vector<VoxDag> m_pieces;
        mutable std::vector<std::shared_ptr<const Shell>> m_shells; ///< Made once someone follows a motion with it
        mutable double m_shellsAt{0};                                ///< And for voxels that long
        std::vector<std::string> m_names;
        std::vector<Joint> m_joints;
        std::vector<Vec3> m_centers, m_pivots;
        std::vector<int> m_above, m_order;
        std::vector<Quat> m_straight; // From the way it points now to straight down, for limbs
        std::vector<std::vector<Vec3>> m_corners;
        std::vector<std::vector<uint8_t>> m_grids; // Within their boxes
        std::vector<std::array<int, 6>> m_boxes;
        Quat m_facing;
        double m_height{1}, m_low{0};
        size_t m_mark{0};
        bool m_newer{false}; ///< With bones that were chosen: shoulders go along with arms, and every piece of the back follows its own
    };
}
