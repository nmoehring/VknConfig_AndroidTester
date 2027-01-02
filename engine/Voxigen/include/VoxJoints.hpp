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
    /// Which bones a whole body has. Each group can be simpler, and whoever learned before shoulders and fingers keeps the body that they know.
    ///     bones spine 3 neck 2 shoulders 1 toes 1 hands 3
    struct Bones
    {
        int spine{3};     ///< Pieces of the back above the hips: 1, 2 or 3
        int neck{2};      ///< Between chest and head: 0, 1 or 2
        int shoulders{1}; ///< 1: collarbone and shoulder blade, as one piece on each side
        int toes{1};      ///< 1: all together, 2: the big one apart, which makes balance harder to learn
        int hands{3};     ///< 1: one piece, 2: a thumb and all fingers together, 3: thumb, pointer and the other three, each of two pieces
        static constexpr Bones before() { return {3, 2, 0, 1, 1}; }
        bool operator==(const Bones &) const = default;
        static Bones read(const std::string &text, const Bones &otherwise); ///< From the line that begins with bones, if there is one
        std::string write() const;
    };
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
        /// And for just these bones: what is missing is done by what is next to it
        static Joints with(const Bones &bones);
        /// Where joints rest when nothing weighs, as NASA measured it on Skylab (12 people; NASA-STD-3000, 3.3.4): the middle, and how much people differ.
        /// Nothing if that way of that joint wasn't measured
        static std::array<double, 2> floats(const std::string &name, size_t way, const Bones &bones);
        /// People, and then whatever the text says otherwise. Lines that aren't about bends are left alone.
        static Joints read(const std::string &text, std::string *wrong = nullptr, const Joints &from = people());
        std::string write() const;
        const Reach *of(const std::string &name) const; ///< Also "shin.l", or nullptr where nothing is known
        std::vector<Reach> all;
    };
}
