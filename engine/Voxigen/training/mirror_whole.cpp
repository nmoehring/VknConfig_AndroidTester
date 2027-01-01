#include "course.hpp"
#include "mirror.hpp"
// Can nerves that know one side of a walk do the other, when left and right are swapped in all they feel and say?    ./mirror_whole <nerves> <list hand answers>
int main(int, char **a)
{
    const Puppet who = Puppet::whole(3);
    Known k{who, lessonsOf(a[2])[0], std::atof(a[3]), a[4], 2};
    Nerves walks;
    walks.read(a[1]);
    Whole &v = *k.bodies[0], &b = *k.bodies[1]; // v is the one in the mirror, who thinks. b is real
    const Mirror mirror{b};
    std::printf("twins: corners at most %.4f apart (a body is 23 tall), weights differ by %.3f%%\n", mirror.apart, 100 * mirror.heavier);
    Expectation usual;
    {
        std::vector<float> does = k.calm;
        for (int i = 0; i < 60; ++i)
        {
            std::mt19937 r{static_cast<uint32_t>(i + 100)};
            const int from = i * 7 % k.T;
            v.returns(k.start[static_cast<size_t>(from)]), Known::sways(v, r, 0.3);
            Inner in;
            v.feels(in);
            for (int n = 0, at = from; n < 92; ++n, at = k.after(at)) { k.answer(k.feels(v, at), at, does), v.act(does.data()), v.feels(in); if (n > 3) usual.learns(static_cast<size_t>(k.after(at)), in); }
        }
    }
    Mirror own = mirror;
    own.same();
    for (int kind = 0; kind < 2; ++kind) for (int way = 0; way < 3; ++way)
    {
        int up = 0, falls = 0;
        double lived = 0;
        for (int i = 0; i < 40; ++i)
        {
            std::mt19937 r{static_cast<uint32_t>(i) * 7919U + 13U};
            const int from = static_cast<int>(r() % static_cast<uint32_t>(k.T));
            v.rig().ground = {}, v.returns(k.start[static_cast<size_t>(from)]), Known::sways(v, r, 0.3);
            const Vec3 o = v.rig().parts[0].at, on = k.start[static_cast<size_t>(k.T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
            const double l = std::hypot(on.x, on.z);
            Course course{static_cast<uint32_t>(i + 1000000) * 2654435761U + 1};
            const double h0 = course.high(0);
            const auto ground = [&](double x, double z) { return kind ? course.high(((x - o.x) * on.x + (z - o.z) * on.z) / l) - h0 : 0.0; };
            v.rig().ground = ground;
            if (way) b.returns(k.start[static_cast<size_t>(from)]), b.rig().ground = [&](double x, double z) { return ground(x, -z); }, (way == 2 ? own.makes(v.rig(), b.rig()) : void()), (way == 2 ? own : mirror).shows(v.rig(), b.rig(), false);
            Inner in;
            v.feels(in);
            std::vector<float> does = k.calm;
            double floor = 0;
            int n = 0;
            for (int at = from; n < 1800; ++n, at = k.after(at))
            {
                double y = 1e9;
                for (const Rig::Corner &c : v.rig().feet) if (c.press > 0) { const Rig::Part &q = v.rig().parts[static_cast<size_t>(c.part)]; const Vec3 w = q.at + turned(q.turn, c.at - q.center); y = std::min(y, v.rig().ground(w.x, w.z)); }
                if (y < 1e8) floor += (y - floor) * 0.3;
                std::vector<double> x = k.feels(v, at);
                x[2] -= 0.3 * floor;
                std::vector<float> q = k.asked(x, at);
                const auto s = usual.surprises(static_cast<size_t>(at), in);
                for (float w : in.feels) q.push_back(w);
                for (double w : s) q.push_back(static_cast<float>(std::clamp(w / 5, -3.0, 3.0)));
                const std::vector<float> m = walks.think(q);
                for (int j = 0; j < k.M; ++j) does[static_cast<size_t>(j)] = std::clamp(m[static_cast<size_t>(j)], -1.5F, 1.5F);
                v.act(does.data());
                if (way) // The real one does what the other meant, with its own weight and its own feet, and that is what is felt
                {
                    const Mirror &m = way == 2 ? own : mirror;
                    m.shows(v.rig(), b.rig(), true);
                    for (int f = 0; f < Whole::FRAMES; ++f) Rig::step({&b.rig()}, {1}, {}, Follower::FRAME, 14);
                    m.shows(b.rig(), v.rig(), false);
                }
                v.feels(in);
                if (v.rig().parts[0].at.y < k.high[static_cast<size_t>(k.after(at))] - 4 + v.rig().ground(v.rig().parts[0].at.x, v.rig().parts[0].at.z)) break;
            }
            up += n == 1800, falls += n < 1800, lived += n / 30.0;
        }
        std::printf("%s, %s: %d of 40 walk a whole minute, a fall every %.0f s\n", kind ? "courses" : "level", way == 2 ? "mirrored, body too" : way ? "mirrored" : "as learned", up, lived / std::max(1, falls)), std::fflush(stdout);
    }
}
