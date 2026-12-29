/**
 * @file VoxPosing.hpp
 * @brief Making motions by hand: take hold of a limb at some moment, and pull.
 *
 * A pose is only what is different from a motion that is there already, or from standing still. Between
 * the moments that were posed, it goes smoothly from one to the next. In the end it is written down
 * as waves, like any other motion, so anybody can follow it.
 */
#pragma once

#include "VoxMotion.hpp"

namespace voxigen
{
    class Posing
    {
    public:
        /// Moments go from 0, the start, to 1, the end. The start is posed from the beginning, as it is.
        Posing(Puppet puppet, Motion motion);

        struct Handle
        {
            int piece;
            Vec3 at;   ///< The far end of the piece, which is what one takes hold of. For the hips, their middle.
            Vec3 from; ///< Its joint
        };
        std::vector<Handle> handles(double moment) const;
        std::vector<Rig::Pose> pose(double moment) const;

        /// Pulls the end of a piece to a place. A forearm and a shin bring the upper half of the limb along, and
        /// the hips move with the feet staying where they are. both: the other side does the same.
        void pull(int piece, Vec3 to, double moment, bool both);
        /// Turns a piece about its own length
        void twist(int piece, double degrees, double moment, bool both);
        void pin(double moment);   ///< It stays as it is at this moment, whatever happens to others
        bool unpin(double moment); ///< Forgets the pose of this moment. There is always one left.
        /// The pose of one moment at another, with left and right the other way round
        void swapped(double from, double to);
        std::vector<double> moments() const;
        bool undo(); ///< Goes back to before the last change
        void begin() { m_past.push_back(m_keys); } ///< Everything until the next begin() is one change

        /// The motion to change the length of, or the name
        Motion &motion() { return m_motion; }
        const Puppet &puppet() const { return m_puppet; }
        /// As waves. off is how far any bone is from what was posed at most, in degrees.
        Motion written(double close, double *off = nullptr) const;

    private:
        struct Key
        {
            double moment{0};
            std::vector<Vec3> turns; // Of each piece on the one above it, as an axis as long as the angle
            Vec3 moves;              // Of the hips, in parts of their height: ahead, up and side
        };
        struct State
        {
            std::vector<Quat> turns;
            std::vector<Vec3> joints;
            std::vector<Rig::Pose> poses;
        };
        Key between(double moment) const;
        std::vector<Quat> turnsOf(const Key &key, double moment) const;
        State state(const Key &key, double moment) const;
        Key &at(double moment);
        void take(Key &key, const std::vector<Quat> &wanted, double moment) const; // The key that gives these turns
        Vec3 end(int piece, const State &s) const;
        int next(int piece) const; // The piece that a limb or the spine goes on with, or -1
        void reach(Key &key, int piece, Vec3 to, double moment) const;
        int other(int piece) const; // On the other side, or -1
        void alike(Key &key, int piece) const;
        void moveHips(Key &key, Vec3 by, double moment) const;

        Puppet m_puppet;
        Motion m_motion;
        bool m_flew; // Before anything was posed
        std::vector<Key> m_keys;
        std::vector<std::vector<Key>> m_past;
    };
}
