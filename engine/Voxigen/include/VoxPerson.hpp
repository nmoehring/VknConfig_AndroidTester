/**
 * @file VoxPerson.hpp
 * @brief Someone on two legs, who has to keep from falling over.
 *
 * The body is fifteen pieces of small voxels, made from a real one (see VoxPeople.hpp), each with
 * its own share of the weight. They hang on one another, so a leg that swings forward tugs on the
 * hips, and the chest leans to pull the rest along.
 *
 * What they feel: which way is up, as the ear does; how fast they tip and move; how hard and where
 * each foot is pressed; and how high the ground is where each foot might go, a very little sight.
 *
 * Walking is falling, and being caught. They lean until their weight is ahead of their feet. A foot
 * goes where it will catch them. When their weight has rolled over that foot, the one behind lifts,
 * and swings through, by its own weight as much as by muscle. No clock says when to step.
 *
 * As with VoxWalker, there are layers. Habit is these rules of thumb. Reflex is a tiny network, one
 * for a leg and the same for both, that corrects habit. The numbers in the habits were learned
 * together with the network.
 */
#pragma once

#include "VoxRig.hpp"

namespace voxigen
{
    struct BalanceNetwork : SmallNetwork<30, 16, 8>
    {
        static constexpr int HABITS = 24;
        std::array<float, HABITS> habits{}; ///< How far each is from its first guess
        static const BalanceNetwork &learned();
    };

    /// Lets them down gently when they fall. Like the other it is one network for both sides: each
    /// side's hip, knee, ankle, shoulder and elbow, and what it would do with the back.
    struct LandingNetwork : SmallNetwork<22, 24, 9>
    {
        static const LandingNetwork &learned();
    };

    /// Gets them up from the ground: some poses to go through one after the other, from
    /// lying on their front, how to keep their weight over their feet meanwhile,
    /// and how to roll over onto the front first.
    struct RisePlan
    {
        static constexpr int POSES = 6, BENDS = 8, ROLL = POSES * (BENDS + 1) + 6, SIZE = ROLL + 11;
        std::array<float, SIZE> numbers{}; ///< How far each is from its first guess
        static const RisePlan &learned();
        static const RisePlan &tight(); ///< For beside walls and on edges, where that one fails
    };

    class Person
    {
    public:
        enum PartName
        {
            Pelvis, Chest, Head, LeftThigh, LeftShin, LeftFoot, LeftToes, RightThigh, RightShin, RightFoot, RightToes, LeftArm, LeftHand, RightArm, RightHand, PARTS
        };
        enum Look : uint32_t
        {
            Manager,
            Trucker,
            Student,
            Cowboy,
            Looks
        };
        #ifndef PERSON_SOFT // For trying others
#define PERSON_SOFT 0.35
#endif
#ifndef PERSON_STOPS // Whether joints only go as far as people's do. That has to be learned with, too.
#define PERSON_STOPS 1
#endif
#ifndef PERSON_CALM // Whether contacts only stop things. What they learned has to have been learned with that.
#define PERSON_CALM 1
#endif
        static constexpr double SOFT = PERSON_SOFT; ///< How far flesh gives way where it lies on other flesh. Theirs is a third of one.
        static constexpr int LEG = 4;      ///< From a part of the left leg to the same of the right
        static constexpr int CORNERS = 6;  ///< Of each foot: heel, ball and tip, on either side
        static constexpr double GRAVITY = 140, FRAME = 1.0 / 60, PACE = 20; ///< PACE is the speed when told to go at 1

        /// The voxels of a part, in a tree 64 a side, facing +x, and how large they are
        static VoxDag growPart(int part, Look look);
        /// From near by, heads and hands are seen in finer voxels: SKINS of them. bare: that part without what a skin shows of it
        static constexpr int SKINS = 3;
        struct Skin { int part, finer; Vec3 corner; }; ///< Whose it is, how much finer, and where its corner is from that part's, in the part's voxels
        static Skin skin(int which, Look look);
        static VoxDag growSkin(int which, Look look);
        static const float *eyes(Look look); ///< Of both: the middle in the voxels of the first skin, and how large it is
        static VoxDag growBare(int part, Look look);
        static const double SCALE;
        /// Where that tree is, standing, and where it is joined to which other one
        struct Place
        {
            std::array<int, 3> corner;
            Vec3 joint;
            int above;
        };
        static Place place(int part, Look look);

        explicit Person(std::function<double(double x, double z)> ground, Look look = Manager, const BalanceNetwork &network = BalanceNetwork::learned());
        void place(double x, double z, double way);
        /// Both from -1 to 1
        void order(double forward, double turn) { m_forward = forward, m_turn = turn; }
        /// Which way to face the head, next to the way the chest faces
        void look(double side) { m_look = side; }
        void push(Vec3 speed, double above = 0) { m_rig.push(Chest, speed, above); }
        void lighten(double up) { for (Rig::Part &p : m_rig.parts) p.speed.y += up; } ///< Lifts all of them a little
        void step();
        /// Many at once, who can touch, push and trip over each other, and run into the posts
        static void step(const std::vector<Person *> &people, const std::vector<Rig::Post> &posts = {});

        Rig::Pose pose(int part) const { return {m_rig.parts[part].at, m_rig.parts[part].turn}; }
        Vec3 center(int part) const { return m_rig.parts[part].center; }
        const Rig &rig() const { return m_rig; }
        Rig &rig() { return m_rig; }
        void unbalance(double heavier, Vec3 shift) { m_rig.unbalance(Chest, heavier, shift); }
        double upright() const { return turned(m_rig.parts[Chest].turn, {0, 1, 0}).y; }
        double height() const; ///< Of the hips
        double tall() const { return m_leg + m_ankle; } ///< What that is when they stand
        double way() const;
        bool fallen() const { return upright() < 0.4 || height() < 0.62 * tall(); }
        /// From the moment they fall until they stand on their own feet again
        bool down() const { return m_down >= 0; }
        double downFor() const { return m_down; }
        void reaches(const Joints &how); ///< How far its joints go, and how they rest
        int failed() const { return m_failed; } ///< And how often they tried in vain
        int lying() const { return m_lies; } ///< While down: 1 once they are on their front
        /// The part of all their weight that is on a foot, 0 left and 1 right
        double weightOn(int leg) const { return m_press[leg]; }
        /// The leg they would like to rest on: -1 left, 1 right
        double favourite() const { return m_favourite; }
        bool stepping() const { return m_swings >= 0 || m_since < 0.3; }
        double effort() const { return m_effort; }
        bool reflexes{true};
        bool braces{true};
        bool rises{true}; ///< Or stays where they fell
        const LandingNetwork *lander{&LandingNetwork::learned()};
        const RisePlan *riser{&RisePlan::learned()}, *squeezes{&RisePlan::tight()};
        static constexpr double LANDS = 0.7; ///< How long they are busy with landing

    private:
        friend class Folk;
        void decide();
        void rise();
        void land(const std::array<std::array<double, 9>, 2> &plan, double t);
        void bend(const std::array<std::array<double, 9>, 2> &to, double fast);
        void strain(); // How strong they are now, landing or getting up
        void stand(double way); // As if they had stood here for a while
        void feel();
        bool lies() const { return m_down >= 0 || upright() < 0.75 || height() < 0.8 * tall(); }
        void lift(int leg);
        Rig m_rig;
        BalanceNetwork m_network;
        double m_leg{12}, m_ankle{1}, m_wide{1.6}; // Hip to ankle, ankle to sole, and half between the hips
        std::array<double, 15> m_stiff{}, m_strong{}, m_drag{};
        std::array<std::array<double, 9>, 2> m_bends{};       // How far every joint is bent, while getting up
        double m_down{-1}, m_up{0}, m_tries{0}, m_settled{0};               // m_tries: how long this way of getting up has taken
        double m_stretch{0}; // How much longer they stretch out before they try again
        int m_failed{0};     // How often they tried in vain to get up
        int m_lies{0};                                        // 1 once they are on their front
        std::array<std::array<double, 9>, 2> m_were{};
        int m_pose{0}, m_rolls{1};
       
        Vec3 m_falls{1, 0, 0};                                // The way they fall, from the way they face
                                  // How long they have been down, and up again
        double m_forward{0}, m_turn{0}, m_going{0}, m_turning{0}, m_look{0}, m_looking{0};
        double m_facing{0}, m_favourite{1}, m_shift{0}, m_rested{0}, m_stay{4}, m_effort{0}, m_arms{0};
        int m_swings{-1};                                       // The leg in the air, or none
        double m_sets{0};                                       // How long they have been getting ready to set off
        double m_swing{0}, m_since{1};                          // How far its swing is, and how long since it came down
        std::array<double, 2> m_press{}, m_along{}, m_across{}; // Weight on each foot, and where on it
        std::array<double, 2> m_planted{};                      // The way each foot pointed when it was put down
        std::array<double, 2> m_from{}, m_fromOut{};            // Where a leg began its swing
    };
}
