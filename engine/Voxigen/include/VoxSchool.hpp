/**
 * @file VoxSchool.hpp
 * @brief A whole body learns a motion, from nothing, in steps that anybody can choose and put in any order.
 *
 * One School is one body with one motion. Many of them, each on a core of its own, do lives() and send home what they saw. One of them
 * takes that in and learns from it. What is learned is a Mind: numbers that can be kept, copied, sent, and gone back to.
 *
 *  Balance    what comes of what is off and of what muscles do, worked out from many small trials. Gives answers for every moment: training wheels
 *  Expect     how everything feels when all is well, and how much that differs
 *  Copy       one set of nerves learns to say what the answers (or all nerves together) say. The training wheels can go then
 *  Practise   a small new set on top tries things out, and does more often what went better
 *  Test       places that nobody has ever seen, without trying anything
 */
#pragma once
#include <array>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "VoxInner.hpp"
#include "VoxWhole.hpp"

namespace voxigen
{
    /// Nerves that can be changed: each layer hears all of the one before
    struct Nerves
    {
        std::vector<int> sizes;
        std::vector<float> weights; ///< For each layer, neuron by neuron, and then what each says by itself
        std::vector<float> mean, wide; ///< How what it hears usually is
        bool empty() const { return sizes.empty(); }
        void begins(std::vector<int> sizes_, uint32_t seed, bool silent); ///< silent: says nothing until it learns to
        void hears(int inputs);                                          ///< More senses from now on, which it doesn't mind yet
        std::vector<float> think(const std::vector<float> &x) const;
        size_t connections() const;
    };
    /// All that somebody knows about a motion
    struct Mind
    {
        std::vector<float> answers; ///< Worked out, for each moment: training wheels
        Nerves first, top;
        Nerves pupil;               ///< Who is learning to say all of it. Takes the place of the others when it graduates
        std::vector<float> usual;   ///< For each moment: what is felt, and how much that differs
        std::vector<float> pulls;   ///< What muscles give for what they are asked: a straight line
        int moments{0};
        std::vector<uint8_t> write() const;
        static Mind read(const uint8_t *from, size_t size);
    };
    class School
    {
    public:
        enum Kind { Balance, Expect, Copy, Practise, Test };
        /// What can be chosen. As words: a name and a number each, in any order
        struct Settings
        {
            int grounds{1};        ///< 1 level, 2 steps down, 4 steps up, 8 downhill, 16 uphill, 32 bumpy, 64 a course of all of it
            double rough{1};       ///< 1: steps of up to 7 cm down and 4 up
            double turns{0};       ///< Degrees a second, one way or the other
            double sway{0.3};      ///< How they are moving already when it begins
            double seconds{13};    ///< Of a life
            double tremble{0.035}; ///< How much they try
            double effort{0.1};    ///< How much it counts what it costs
            double ahead{0.98};    ///< How much the next moment counts next to this one
            double rate{3e-4};
            double hand{0.2};      ///< While a stride is found that is true to the physics
            std::array<double, 4> room{}; ///< Legs, trunk, arms, neck and head
            int senses{127};       ///< 1 how joints are, 2 how they turn, 4 inner ear and trunk, 8 soles, 16 surprise, 32 what comes next in the motion, 64 muscles
            int wide{128}, deep{64}; ///< Neurons of new nerves
            static Settings read(const std::string &words);
        };
        explicit School(const Motion &motion);
        ~School();
        void set(const Settings &s);
        const Settings &settings() const { return m_set; }
        Mind mind;
        int inputs() const;
        int muscles() const { return M; }
        int moments() const { return T; }
        const Whole &body() const { return *m_body; }
        /// One life (or one bundle of trials). Gives rows of numbers, as learns() wants them
        std::vector<float> lives(Kind kind, uint32_t seed);
        int row(Kind kind) const; ///< How many numbers each has
        /// Before the lessons of a step, and after them. What it gives says how it went, in words
        void begins(Kind kind, uint32_t seed = 1);
        void hears(Kind kind, const float *rows, size_t many);
        void graduates(); ///< After copying: the pupil is who they are now, and the training wheels are gone
        std::string learns(Kind kind);
        /// To look at: it lives on and on, and begins again when it has fallen
        void shows(int thoughts);
        /// What to draw: for each piece where it is and how it is turned (7 numbers), and then the ground around it, GROUND by GROUND: how high, and which
        /// of two colours its square has. The ground is ACROSS pieces' voxels wide
        static constexpr int GROUND = 64;
        static constexpr double ACROSS = 96;
        std::vector<float> picture() const;
        struct Seen { double lasted{0}, far{0}; int falls{0}; double surprise{0}; } seen;

    private:
        struct Trainer;
        struct Life;
        std::unique_ptr<Whole> m_body;
        std::unique_ptr<Trainer> m_trainer;
        std::unique_ptr<Life> m_life;
        Settings m_set;
        int M{0}, P{0}, T{0}, S{0};
        bool m_round{true};
        std::vector<Whole::Kept> m_start;
        std::vector<std::vector<float>> m_should, m_print;
        std::vector<double> m_high, m_most;
        double m_unit{0}, m_wayX{1}, m_wayZ{0};
        int after(int k) const { return m_round ? (k + 1) % T : std::min(k + 1, T - 1); }
        std::vector<double> feels(Whole &b, int at, double floor) const;
        std::vector<double> pulls(const Whole &b) const;
        std::vector<double> asks(const std::vector<double> &x, const std::vector<double> &pulled, const std::vector<float> &does, int at) const;
        void answer(const std::vector<double> &x, int at, std::vector<float> &out) const;
        std::vector<float> heard(const std::vector<double> &x, int at, const Inner &in, const std::vector<double> &pulled, const std::vector<double> &gets) const;
        std::array<double, 2> surprise(int at, int first, const std::vector<double> &felt, std::vector<float> &out) const;
        std::vector<float> knows(const std::vector<double> &x, int at, const std::vector<float> &in) const;
        void begins(Life &l, uint32_t seed, double seconds, bool easy) const;
        bool goes_on(Life &l, float tremble);
    };
}
