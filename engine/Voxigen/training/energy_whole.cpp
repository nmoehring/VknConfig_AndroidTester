// What motions cost: energy_whole <hand> <list...>   Recordings are followed with a hand that helps, so what the muscles do is a little less than it would be
#include "stop.hpp"
int main(int count, char **args)
{
    const Puppet who = Puppet::whole(3);
    bool told = false;
    for (int a = 2; a < count; ++a) for (const Lesson &l : lessonsOf(args[a]))
    {
        Whole b{who, l.motion};
        const double mass = b.rig().mass(), G = 140, U = 13.7;
        b.place(0, 0, 0, 0), b.loosens(false);
        if (!told)
        {
            told = true;
            double arm = 0, leg = 0, armTwist = 0, legTwist = 0;
            Vec3 shoulder, hip, upper, fore, thigh, shin;
            for (size_t p = 0; p < b.rig().parts.size(); ++p) { const Vec3 c = b.rig().parts[p].center; if (b.name(p) == "upperarm.l") upper = c; if (b.name(p) == "forearm.l") fore = c; if (b.name(p) == "thigh.l") thigh = c; if (b.name(p) == "shin.l") shin = c; }
            shoulder = upper + (upper - fore) * 0.5, hip = thigh + (thigh - shin) * 0.5;
            for (size_t p = 0; p < b.rig().parts.size(); ++p)
            {
                const std::string &n = b.name(p);
                const double m = 1 / b.rig().parts[p].lighter;
                if (!n.ends_with(".l")) continue;
                const bool isArm = n.starts_with("upperarm") || n.starts_with("forearm") || n.starts_with("hand");
                if (isArm) arm += m, armTwist += m * length(b.rig().parts[p].center - shoulder); else leg += m, legTwist += m * length(b.rig().parts[p].center - hip);
            }
            std::printf("arm %.1f%% of him, leg %.1f%%. Held straight out: arm %.2f Nm/kg, leg %.2f. Lifting to there: arm %.2f J/kg, leg %.2f\n", 100 * arm / mass, 100 * leg / mass, armTwist * G / mass / U / U, legTwist * G / mass / U / U, armTwist * G / mass / U / U, legTwist * G / mass / U / U);
        }
        b.within(false), b.guide({}, std::atof(args[1]));
        std::vector<float> calm(static_cast<size_t>(b.muscles()), 0);
        double w = 0, s = 0, h = 0, t = 0;
        const int n = static_cast<int>(l.motion.seconds / Whole::TICK) - 2;
        for (int i = 0; i < n; ++i)
        {
            std::array<double, 3> was{}, is{};
            for (const auto &j : b.rig().joints) was[0] += j.worked, was[1] += j.slowed, was[2] += j.held;
            b.act(calm.data());
            for (const auto &j : b.rig().joints) is[0] += j.worked, is[1] += j.slowed, is[2] += j.held;
            if (i > 10) w += is[0] - was[0], s += is[1] - was[1], h += is[2] - was[2], t += Whole::TICK;
        }
        const double u = 1 / (mass * U * U * std::max(1e-9, t));
        std::printf("%-40s speeds up %.2f W/kg, slows down %.2f, holds %.2f\n", args[a], w * u, s * u, h * u);
    }
}
