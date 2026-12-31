#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <cmath>
#include <cstdio>
#include "VoxTurns.hpp"
using namespace voxigen;
// Are the physics alright? What has to be true of a body whatever its nerves do.   ./laws_whole <list with a hop>
struct Sum { Vec3 at, goes, spin; double mass{0}, moves{0}; };
static Sum sum(const Rig &r)
{
    Sum s;
    for (const Rig::Part &p : r.parts) { const double m = 1 / p.lighter; s.mass += m, s.at = s.at + p.at * m, s.goes = s.goes + p.speed * m, s.moves += m * dot(p.speed, p.speed) / 2; }
    s.at = s.at * (1 / s.mass), s.goes = s.goes * (1 / s.mass);
    for (const Rig::Part &p : r.parts)
    {
        const Vec3 v = turned(back(p.turn), p.spin);
        const auto &m = p.inertia;
        s.spin = s.spin + cross(p.at - s.at, p.speed - s.goes) * (1 / p.lighter) + turned(p.turn, Vec3{m[0] * v.x + m[3] * v.y + m[5] * v.z, m[3] * v.x + m[1] * v.y + m[4] * v.z, m[5] * v.x + m[4] * v.y + m[2] * v.z});
    }
    s.spin = s.spin * (1 / s.mass);
    return s;
}
int main(int, char **args)
{
    const Puppet who = Puppet::whole(3);
    const Lesson l = lessonsOf(args[1])[0];
    const auto fresh = [&] { auto b = std::make_unique<Whole>(who, l.motion); b->place(0, 0, 0, 0), b->loosens(false), b->within(true), b->guide({}, 0); return b; };
    { // High up in the air, doing the motion as hard as they like
        auto b = fresh();
        std::vector<float> does(static_cast<size_t>(b->muscles() + 16), 0);
        for (Rig::Part &p : b->rig().parts) p.at.y += 200, p.speed = p.speed + Vec3{18, 0, 0};
        const Sum a = sum(b->rig());
        const int N = 30;
        double most = 0;
        for (int i = 0; i < N; ++i) { for (size_t m = 0; m < 60; ++m) does[m] = static_cast<float>(std::sin(i * 0.7 + static_cast<double>(m))); b->act(does.data()); most = std::max(most, length(sum(b->rig()).spin - a.spin)); }
        const Sum z = sum(b->rig());
        std::printf("IN THE AIR for %.1f s, thrashing: falls at %.1f (gravity %.1f), forward speed %.2f -> %.2f, sideways %.3f, turning changes by %.3f at most (a somersault in a second is about %.0f)\n", N / 30.0, (a.goes.y - z.goes.y) * 30 / N, b->rig().gravity, a.goes.x, z.goes.x, z.goes.z, most, 6.28 * 14);
    }
    for (double drops : {15.0, 35.0}) for (double fast : {0.0, 10.0, 20.0, -20.0}) // Lands holding a pose, with forward speed
    {
        auto b = fresh();
        std::vector<float> calm(static_cast<size_t>(b->muscles() + 16), 0);
        b->waits(true);
        for (int i = 0; i < 10; ++i) b->act(calm.data());
        for (Rig::Part &p : b->rig().parts) p.at.y += 0.3, p.speed = {fast, -drops, 0};
        const Sum a = sum(b->rig());
        std::printf("LANDS at %2.0f down, %3.0f forward: middle goes forward at", drops, fast);
        double up = -99;
        for (int i = 0; i < 12; ++i) { b->act(calm.data()); const Sum s = sum(b->rig()); if (i % 2) std::printf(" %5.1f", s.goes.x); up = std::max(up, s.goes.y); }
        const Sum z = sum(b->rig());
        std::printf(", up again at %.1f, moves with %.0f%% of what it had at %.2f s\n", std::max(0.0, up), 100 * z.moves / a.moves, 12 / 30.0);
    }
    { // Does the recording itself obey gravity? Its middle has to fall freely when nothing touches the ground
        auto b = fresh();
        const auto film = b->shown(Whole::TICK);
        std::vector<Vec3> mid;
        std::vector<double> low;
        for (const auto &f : film) { Vec3 m; double all = 0, y = 99; for (size_t p = 0; p < f.at.size(); ++p) { const double w = 1 / b->rig().parts[p].lighter; m = m + f.at[p] * w, all += w; if (b->name(p).starts_with("foot") || b->name(p).starts_with("toes")) y = std::min(y, f.at[p].y); } mid.push_back(m * (1 / all)), low.push_back(y); }
        double floor = 99;
        for (double y : low) floor = std::min(floor, y);
        std::printf("THE RECORDING (height of feet, middle's forward speed, up speed):\n");
        int from = -1, to = -1;
        for (size_t t = 1; t + 1 < film.size(); ++t) { const Vec3 v = (mid[t + 1] - mid[t - 1]) * 15; if (low[t] > floor + 0.5) { if (from < 0) from = static_cast<int>(t); to = static_cast<int>(t); std::printf("   %.2f s: %.1f, %.1f %.1f, %.1f\n", t / 30.0, low[t] - floor, v.x, v.z, v.y); } }
        if (to - from > 3) { const auto v = [&](int t) { return (mid[static_cast<size_t>(t + 1)].y - mid[static_cast<size_t>(t - 1)].y) * 15; }; std::printf("   in the air for %.2f s, slows by %.0f a second a second. Gravity here is %.0f\n", (to - from + 1) / 30.0, (v(from + 1) - v(to - 1)) * 30 / (to - from - 2), b->rig().gravity); }
    }
    { auto b = fresh(); double top = 0, low = 99; for (const Rig::Part &p : b->rig().parts) top = std::max(top, p.at.y), low = std::min(low, p.at.y); std::printf("SIZE: head's middle at %.1f, gravity %.0f. For 1.70 m tall that would be %.0f\n", top, b->rig().gravity, 9.81 * top / 1.6); }
}
