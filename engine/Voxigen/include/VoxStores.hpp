/* A muscle that works gets tired, and that is two things.
 *
 * Tired: for every joint some of its muscle rests, some works and some is used up. Working uses it up, resting brings it back, and the harder it is asked next to what it can, the sooner it
 * is empty. What is used up can't pull. This goes by seconds and minutes. The three stores are those of Xia and Frey-Law (2008), with what Frey-Law, Looft and Heitsman (2012) found for
 * each joint from how long people can hold something; that it comes back faster when it isn't needed at all is from Looft, Herkert and Frey-Law (2018).
 * Sore: not from working but from being pulled long while it pulls, as in walking downhill, landing or sinking into a split, and more than it is used to. It tears a little. It hurts a
 * day or two later, whoever is sore is weaker, and afterwards the same does less. How much of it does how much here is a guess. Only what comes before what is known.
 */
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
namespace voxigen
{
    class Stores
    {
    public:
        struct Muscle { double most{1}, tires{0.0098}, rests{0.00064}, works{0}, used{0}, torn{0}, sore{0}, knows{1}, braked{0}; }; ///< most: twist for each kilogram of the body, in Nm. knows: how much braking, in J a kilogram, it is used to
        /// From the name of the part below the joint. The most that people can, roughly
        void add(const std::string &part)
        {
            const std::string n = part.substr(0, part.find('.'));
            Muscle m;
            const auto is = [&](double most, double tires, double rests) { m.most = most, m.tires = tires, m.rests = rests; };
            if (n == "foot" || n == "toes") is(n == "foot" ? 2.0 : 0.3, 0.00589, 0.00058);
            else if (n == "shin" || n == "thigh") is(3.0, 0.01500, 0.00149);
            else if (n == "belly" || n == "spine" || n == "chest") is(3.5, 0.00755, 0.00075);
            else if (n == "upperarm") is(1.0, 0.01820, 0.00168);
            else if (n == "forearm") is(0.9, 0.00912, 0.00094);
            else if (n == "hand") is(0.25, 0.00980, 0.00064);
            else is(0.5, 0.00755, 0.00075); // Necks, heads
            m_all.push_back(m);
        }
        size_t size() const { return m_all.size(); }
        const Muscle &operator[](size_t i) const { return m_all[i]; }
        Muscle &operator[](size_t i) { return m_all[i]; }
        /// A while of pulling that hard (Nm for each kilogram), of which so much braking (J for each kilogram)
        void pulls(size_t i, double twist, double braked, double seconds)
        {
            Muscle &m = m_all[i];
            const double wants = std::min(1.0, twist / m.most), rest = 1 - m.works - m.used, L = 10;
            const double calls = m.works >= wants ? L * (wants - m.works) : rest > wants - m.works ? L * (wants - m.works) : L * rest;
            const double back = m.rests * (m.works >= wants ? 15 : 1) * m.used, out = m.tires * m.works;
            m.works = std::clamp(m.works + (calls - out) * seconds, 0.0, 1.0), m.used = std::clamp(m.used + (out - back) * seconds, 0.0, 1.0 - m.works);
            // What it is used to runs off within a day. Only more than that tears
            m.braked += braked;
            m.torn += std::max(0.0, m.braked - m.knows) > 0 ? braked / m.knows * 0.02 * (1 + m.used) : 0;
        }
        /// Hours go by, as in sleep: soreness comes, and goes, and what tore grows back a little better
        void hours(double h)
        {
            for (Muscle &m : m_all)
            {
                const double comes = m.torn * (1 - std::exp(-h / 24));
                m.torn -= comes, m.sore = m.sore * std::exp(-h / 36) + comes, m.knows += comes * 2, m.braked *= std::exp(-h / 12);
                m.used *= std::exp(-h * 6);
            }
        }
        /// How much of its strength it has now
        double has(size_t i) const { const Muscle &m = m_all[i]; return std::max(0.05, (1 - m.used) * (1 - 0.5 * std::min(1.0, m.sore))); }
    private:
        std::vector<Muscle> m_all;
    };
}
