// Which joints balance: from many moments of a motion, each joint is bent a little more for a tenth of a second, one after the other, and it is seen
// how far that moves where the body is about to tip to, half a second later. Next to that stands how much of its strength the motion takes already.
//   ./balance_whole <list>      with PLANS, SLOW, BORN and so on as for practice. FROM and TO: only those seconds
#include "lessons.hpp"
#include "VoxTurns.hpp"
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>
using namespace voxigen::turns;
int main(int, char **args)
{
    const Puppet who = Puppet::whole(3);
    const double FROM = std::getenv("FROM") ? std::atof(std::getenv("FROM")) : 0, TO = std::getenv("TO") ? std::atof(std::getenv("TO")) : 1e9;
    for (const Lesson &l : lessonsOf(args[1]))
    {
        if (!l.plan) continue;
        Whole w{who, l.motion};
        w.follows(l.plan);
        const size_t P = w.rig().parts.size(), M = static_cast<size_t>(w.muscles());
        const auto tips = [&](const Whole &b) // Where their weight will be soon, and which way they turn
        {
            Vec3 is, goes, turns_;
            double all = 0;
            for (const Rig::Part &p : b.rig().parts) { const double m = 1 / p.lighter; is = is + p.at * m, goes = goes + p.speed * m, all += m; }
            const double soon = std::sqrt(std::max(3.0, is.y / all) / Follower::GRAVITY);
            return (is + goes * soon) * (1 / all);
        };
        struct Row { double ahead{0}, aside{0}, uses{0}; int n{0}; };
        std::map<std::string, Row> rows;
        for (size_t k = 0; k < l.plan->does.size(); ++k)
        {
            const double when = static_cast<double>(k) * l.plan->window * Whole::TICK;
            if (when < FROM || when > TO) continue;
            const auto after = [&](size_t joint, int axis, double much)
            {
                w.place(l.plan->states[k], when);
                std::vector<float> does(M, 0);
                Vec3 way;
                for (int t = 0; t < 14; ++t)
                {
                    if (joint) does[3 * (joint - 1) + static_cast<size_t>(axis)] = static_cast<float>(t < 3 ? much : 0);
                    w.act(does.data());
                }
                return tips(w);
            };
            const Vec3 still = after(0, 0, 0), faces = turned(straight(w.rig().parts[0].turn * Quat{}), Vec3{1, 0, 0});
            std::vector<double> uses(6, 0);
            for (size_t j = 1; j < P; ++j)
            {
                double ahead = 0, aside = 0;
                Vec3 way = l.plan->states.size() > k + 5 ? Vec3{l.plan->states[k + 5][0] - l.plan->states[k][0], 0, l.plan->states[k + 5][2] - l.plan->states[k][2]} : Vec3{};
                if (length(way) < 0.5) way = Vec3{faces.x, 0, faces.z};
                way = unit(way);
                const Vec3 side{-way.z, 0, way.x};
                for (int a = 0; a < 3; ++a)
                {
                    const Vec3 d = (after(j, a, 0.7) - after(j, a, -0.7)) * 0.5;
                    ahead = std::max(ahead, std::abs(dot(d, way))), aside = std::max(aside, std::abs(dot(d, side)));
                }
                std::string n = w.name(j);
                if (n.size() > 2 && n[n.size() - 2] == '.') n.resize(n.size() - 2);
                Row &r = rows[n];
                r.ahead += ahead, r.aside += aside, ++r.n;
            }
        }
        std::vector<std::pair<double, std::string>> order;
        for (auto &[n, r] : rows) order.push_back({(r.ahead + r.aside) / r.n, n});
        std::sort(order.rbegin(), order.rend());
        std::printf("BALANCE %s:", l.name.c_str());
        for (const auto &[much, n] : order) std::printf(" %s %.2f/%.2f", n.c_str(), rows[n].ahead / rows[n].n, rows[n].aside / rows[n].n);
        std::puts("");
    }
}
