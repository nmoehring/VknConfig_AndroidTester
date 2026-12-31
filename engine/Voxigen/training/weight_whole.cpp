#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <cmath>
#include <cstdio>
#include "VoxTurns.hpp"
using namespace voxigen;
// Can this body do a motion at all? Where the ground has to push so that everybody moves as they do in it, beside where the soles are.
// 0 is the back of the heel, 1 the tip of the toes. Beyond that nobody can balance it, however good their nerves are.   ./weight_whole <list>
int main(int, char **args)
{
    const Puppet who = Puppet::whole(3);
    for (const Lesson &l : lessonsOf(args[1]))
    {
        Whole b{who, l.motion};
        const auto film = b.shown(Whole::TICK);
        const auto &parts = b.rig().parts;
        const double g = b.rig().gravity;
        b.place(0, 0, 0, 0);
        std::vector<Vec3> mid;
        for (const auto &f : film) { Vec3 m; double all = 0; for (size_t p = 0; p < parts.size(); ++p) m = m + f.at[p] * (1 / parts[p].lighter), all += 1 / parts[p].lighter; mid.push_back(m * (1 / all)); }
        // How much all of them turns about their middle. Arms that swing and a back that bends count, too
        std::vector<Vec3> turning(film.size());
        for (size_t t = 1; t + 1 < film.size(); ++t)
        {
            const Vec3 goes = (mid[t + 1] - mid[t - 1]) * 15;
            double all = 0;
            for (size_t p = 0; p < parts.size(); ++p)
            {
                const double m = 1 / parts[p].lighter;
                const Vec3 v = (film[t + 1].at[p] - film[t - 1].at[p]) * 15 - goes, spin = turned(back(film[t].turn[p]), turns::asVector(turns::straight(film[t + 1].turn[p] * back(film[t - 1].turn[p]))) * 15);
                const auto &i = parts[p].inertia;
                turning[t] = turning[t] + cross(film[t].at[p] - mid[t], v) * m + turned(film[t].turn[p], Vec3{i[0] * spin.x + i[3] * spin.y + i[5] * spin.z, i[3] * spin.x + i[1] * spin.y + i[4] * spin.z, i[5] * spin.x + i[4] * spin.y + i[2] * spin.z});
                all += m;
            }
            turning[t] = turning[t] * (1 / all);
        }
        // Which way the feet point, from the feet's own corners in the world
        std::printf("%s\n", l.name.c_str());
        double floor = 1e9;
        const auto corners = [&](size_t t, auto &&does) { for (const auto &c : b.rig().feet) { const auto p = static_cast<size_t>(c.part); does(film[t].at[p] + turned(film[t].turn[p], c.at - parts[p].center) - Vec3{0, c.ball, 0}); } };
        for (size_t t = 0; t < film.size(); ++t) corners(t, [&](Vec3 q) { floor = std::min(floor, q.y); });
        int bad = 0, many = 0;
        for (size_t t = 2; t + 2 < film.size(); ++t)
        {
            Vec3 toe, heel;
            for (size_t p = 0; p < parts.size(); ++p) { if (b.name(p).starts_with("toes")) toe = toe + film[t].at[p] * 0.5; if (b.name(p).starts_with("foot")) heel = heel + film[t].at[p] * 0.5; }
            Vec3 way = toe - heel; way.y = 0; way = way * (1 / std::max(1e-9, length(way)));
            double back_ = 1e9, front = -1e9;
            corners(t, [&](Vec3 q) { if (q.y < floor + 0.6) back_ = std::min(back_, dot(q, way)), front = std::max(front, dot(q, way)); });
            if (front - back_ < 0.5) { if (t % 3 == 0) std::printf("   %.2f s: in the air\n", t / 30.0); continue; }
            const Vec3 a = (mid[t + 2] - mid[t] * 2 + mid[t - 2]) * (900 / 4.0);
            const Vec3 turns_ = t > 2 && t + 3 < film.size() ? (turning[t + 2] - turning[t - 2]) * 7.5 : Vec3{};
            const double up = std::max(20.0, g + a.y), high = mid[t].y - floor;
            const double still = (dot(mid[t], way) - back_) / (front - back_), needs = (dot(mid[t], way) - dot(a, way) * high / up + dot(turns_, cross(way, Vec3{0, 1, 0})) / up - back_) / (front - back_);
            ++many, bad += needs < 0 || needs > 1;
            if (t % 3 == 0) std::printf("   %.2f s: soles %.1f long, weight at %.2f, ground has to push at %.2f with %.1f times the weight%s\n", t / 30.0, front - back_, still, needs, up / g, needs < 0 ? "  BEHIND THE HEELS" : needs > 1 ? "  beyond the toes" : "");
        }
        std::printf("   %d of %d moments on the ground can't be done\n", bad, many);
    }
}
