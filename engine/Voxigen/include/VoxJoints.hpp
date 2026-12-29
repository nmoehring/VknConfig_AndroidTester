/**
 * @file VoxJoints.hpp
 * @brief How far each joint of a body goes, in five zones, as text that anybody can change.
 *
 * Around the bend it rests in, a joint moves freely (easy). Then it pushes back, so that muscles have to work
 * to hold it there (can). Further on only something from outside gets it, which hurts, and at the end
 * (most) bone meets bone. A body that isn't like ours brings a text of its own.
 *
 *     bend shin swing rest -55 easy -100 2 can -135 3 most -150 6
 *
 * Angles are in degrees from how the body stands in its model: swing ahead, lean away from the middle, and twist.
 */
#pragma once

#include <array>
#include <string>
#include <vector>

namespace voxigen
{
    struct Reach
    {
        static constexpr std::array<const char *, 3> WAYS{"swing", "lean", "twist"};
        std::string name;                         ///< Which bone it moves, without its side
        std::array<double, 3> rest{};             ///< Where it goes by itself
        std::array<double, 6> easy{}, can{}, most{}; ///< Least and most for each way
    };
    class Joints
    {
    public:
        static const Joints &people();
        /// The same people, where the back is three pieces and the neck two and a head: together they go as far as a back and a neck do
        static const Joints &finely();
        /// People, and then whatever the text says otherwise. Lines that aren't about bends are left alone.
        static Joints read(const std::string &text, std::string *wrong = nullptr, const Joints &from = people());
        std::string write() const;
        const Reach *of(const std::string &name) const; ///< Also "shin.l", or nullptr where nothing is known
        std::vector<Reach> all;
    };
}
