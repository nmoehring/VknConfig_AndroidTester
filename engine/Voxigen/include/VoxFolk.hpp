/**
 * @file VoxFolk.hpp
 * @brief Someone of the town, with one set of nerves for all they do on their feet.
 *
 * All that someone does on their feet, standing, setting off, walking, turning and stopping, is one thing that a
 * Follower learned as a whole, with signals for what they want. Only landing and getting up again are still those of a
 * Person. They are the same fifteen pieces, so either can move the body from one frame to the next.
 */
#pragma once

#include "VoxFollow.hpp"
#include "VoxPerson.hpp"

namespace voxigen
{
    class Folk : public Person
    {
    public:
        /// How to walk. It can be shared by all who look the same.
        struct Gait
        {
            Follower body;
            Knowledge knows;
            /// Or nothing, if that motion doesn't go anywhere, or nobody ever learned it
            static std::shared_ptr<const Gait> of(const Motion &motion, Look look);
        };
        using Person::Person;
        void walks(const std::shared_ptr<const Gait> &gait); ///< Like that from now on, or, with nothing, as people did before
        bool walking() const { return m_on && m_body->will() > 0.1; }
        bool nerved() const { return m_on; } ///< Whether they are on their feet, with the nerves they were given
        const Follower *gait() const { return m_body.get(); }
        void place(double x, double z, double way);
        void push(Vec3 speed, double above = 0) { m_on ? m_body->push(speed) : Person::push(speed, above); }
        void lighten(double up);
        /// The one that moves now. In the middle of a walk its parts are in another order.
        const Rig &rig() const { return m_on ? m_body->rig() : Person::rig(); }
        Rig &rig() { return m_on ? m_body->body() : Person::rig(); }
        bool stepping() const { return m_on ? m_body->will() > 0.1 : Person::stepping(); }
        void step() { step({this}); }
        static void step(const std::vector<Folk *> &people, const std::vector<Rig::Post> &posts = {});

    private:
        void on();
        void off();
        void choose();
        void sees(double &go, double &turn);
        double room(double way, double most) const;
        std::unique_ptr<Follower> m_body;
        std::shared_ptr<const Gait> m_gait;
        bool m_on{false};
        double m_heads{0}, m_placed{0}, m_base{0}, m_up_{0}, m_slows{1}, m_shies{0};
    };
}
