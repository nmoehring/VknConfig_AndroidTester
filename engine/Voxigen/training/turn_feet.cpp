#include "known.hpp"
#include <map>
// Does it matter which foot is in the air when he begins to turn?    ./turn_feet <nerves> <list hand answers>
int main(int, char **a)
{
    const Puppet who = Puppet::whole(3);
    Known k{who, lessonsOf(a[2])[0], std::atof(a[3]), a[4], 1};
    Nerves walks;
    walks.read(a[1]);
    Whole &b = *k.bodies[0];
    Expectation usual;
    std::vector<float> does = k.calm;
    for (int i = 0; i < 60; ++i)
    {
        std::mt19937 r{static_cast<uint32_t>(i + 100)};
        const int from = i * 7 % k.T;
        b.returns(k.start[static_cast<size_t>(from)]), Known::sways(b, r, 0.3);
        Inner in;
        b.feels(in);
        for (int n = 0, at = from; n < 92; ++n, at = k.after(at)) { k.answer(k.feels(b, at), at, does), b.act(does.data()), b.feels(in); if (n > 3) usual.learns(static_cast<size_t>(k.after(at)), in); }
    }
    size_t foot[2]{};
    for (size_t p = 0; p < static_cast<size_t>(k.P); ++p) if (b.name(p) == "foot.l") foot[0] = p; else if (b.name(p) == "foot.r") foot[1] = p;
    const Vec3 on = k.start[static_cast<size_t>(k.T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
    const double l = std::hypot(on.x, on.z), rx = -on.z / l, rz = on.x / l; // His right
    for (double fast : {0.0, 45.0, 90.0, 120.0})
    {
        struct Sum { int n{0}, falls{0}, crossed{0}; double narrow{0}; };
        std::map<int, Sum> sums; // 0: the inner foot is in the air, 1: the outer, 2: both are down
        for (int i = 0; i < 600; ++i)
        {
            std::mt19937 r{static_cast<uint32_t>(i) * 7919U + 13U};
            const int from = static_cast<int>(r() % static_cast<uint32_t>(k.T)), when = 45 + static_cast<int>(r() % static_cast<uint32_t>(k.T)), way = r() % 2 ? 1 : -1; // 1: to one side, whichever faces() means
            b.returns(k.start[static_cast<size_t>(from)]), Known::sways(b, r, 0.3), b.rig().ground = [](double, double) { return 0.0; };
            Lies world;
            Inner in;
            b.feels(in);
            double floor = 0, turning = 0, narrow = 1e9;
            int kind = 2;
            bool fell = false;
            for (int n = 0, at = from; n < when + 105; ++n, at = k.after(at))
            {
                double y = 1e9, press[2]{};
                for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; y = std::min(y, 0.0), press[b.name(static_cast<size_t>(c.part)).ends_with(".r")] += c.press; }
                if (n == when)
                {
                    // faces(by > 0) turns his body to his right next to where he wants to go. So it is to the left that he goes, and left is inside
                    const int inner = way > 0 ? 0 : 1;
                    kind = press[inner] <= 0 && press[1 - inner] > 0 ? 0 : press[1 - inner] <= 0 && press[inner] > 0 ? 1 : 2;
                }
                if (y < 1e8) floor += (y - floor) * 0.3;
                std::vector<double> x = k.feels(b, at);
                x[2] -= 0.3 * floor;
                std::vector<float> q = k.asked(x, at);
                const auto s = usual.surprises(static_cast<size_t>(at), in);
                for (float w : in.feels) q.push_back(w);
                for (double w : s) q.push_back(static_cast<float>(std::clamp(w / 5, -3.0, 3.0)));
                const std::vector<float> m = walks.think(q);
                for (int j = 0; j < k.M; ++j) does[static_cast<size_t>(j)] = std::clamp(m[static_cast<size_t>(j)], -1.5F, 1.5F);
                b.act(does.data()), b.feels(in);
                if (n >= when && n < when + 30) turning += (way * fast / 57.3 - turning) * 0.3; else if (n >= when) turning *= 0.7;
                // His own right, as it lies now: he always walks the same way in his world
                if (n >= when) faces(b, in, world, turning * Whole::TICK);
                if (n >= when && n < when + 45) { const Vec3 d = b.rig().parts[foot[1]].at - b.rig().parts[foot[0]].at; narrow = std::min(narrow, d.x * rx + d.z * rz); }
                if (b.rig().parts[0].at.y < k.high[static_cast<size_t>(k.after(at))] - 4) { fell = true; break; }
            }
            Sum &s = sums[kind];
            ++s.n, s.falls += fell, s.narrow += narrow, s.crossed += narrow < 0;
        }
        std::printf("%.0f degrees in a second:\n", fast);
        const char *names[]{"inner foot in the air", "outer foot in the air", "both down"};
        for (const auto &[kind, s] : sums) std::printf("   %-22s %3d tries, %3.0f%% fall, feet at least %5.1f cm beside each other, crossed in %3.0f%%\n", names[kind], s.n, 100.0 * s.falls / s.n, s.narrow / s.n / 13.7 * 100, 100.0 * s.crossed / s.n);
        std::fflush(stdout);
    }
}
