#pragma once
#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <random>
#include "VoxTurns.hpp"
using namespace voxigen;

// Small nerves, and motions whose balance has been worked out (walk_whole.cpp). For nerves_whole.cpp and brainstem_whole.cpp
struct Nerves
{
    struct Layer { int in{0}, out{0}; std::vector<float> w, b; };
    std::vector<Layer> layers;
    bool read(const char *from)
    {
        std::ifstream f{from, std::ios::binary};
        const auto number = [&] { int32_t n = 0; f.read(reinterpret_cast<char *>(&n), 4); return n; };
        layers.resize(static_cast<size_t>(number()));
        for (Layer &l : layers)
        {
            l.in = number(), l.out = number(), l.w.resize(static_cast<size_t>(l.in * l.out)), l.b.resize(static_cast<size_t>(l.out));
            f.read(reinterpret_cast<char *>(l.w.data()), static_cast<std::streamsize>(4 * l.w.size())), f.read(reinterpret_cast<char *>(l.b.data()), static_cast<std::streamsize>(4 * l.b.size()));
        }
        return f.good();
    }
    std::vector<float> think(std::vector<float> x) const
    {
        for (size_t k = 0; k < layers.size(); ++k)
        {
            const Layer &l = layers[k];
            std::vector<float> y = l.b;
            for (int o = 0; o < l.out; ++o) { const float *w = l.w.data() + o * l.in; float s = 0; for (int i = 0; i < l.in; ++i) s += w[i] * x[static_cast<size_t>(i)]; y[static_cast<size_t>(o)] += s; }
            if (k + 1 < layers.size()) for (float &v : y) v /= std::sqrt(1 + v * v);
            x = std::move(y);
        }
        return x;
    }
};

struct Known // One motion, its moments, and the answers that were worked out for it
{
    Lesson lesson;
    std::vector<std::unique_ptr<Whole>> bodies;
    int M{0}, P{0}, T{0}, S{0};
    std::vector<float> calm;
    std::vector<Whole::Kept> start;
    std::vector<std::vector<float>> should, print; // How it is, and its fingerprint
    std::vector<double> high, K;
    bool round() const { return lesson.motion.loops; }
    int after(int k, int n = 1) const { return round() ? (k + n) % T : std::min(k + n, T - 1); }

    Known(const Puppet &who, const Lesson &l, double hand, const char *answers, int hands) : lesson(l)
    {
        for (int h = 0; h < hands; ++h) bodies.push_back(std::make_unique<Whole>(who, l.motion)), bodies.back()->place(0, 0, 0, 0), bodies.back()->loosens(false);
        Whole &one = *bodies[0];
        M = one.muscles() - Whole::LIMBS, P = static_cast<int>(one.rig().parts.size()), T = static_cast<int>(std::lround(l.motion.seconds / Whole::TICK)), S = 12 + 9 * (P - 1);
        calm.assign(static_cast<size_t>(M + 2 * Whole::LIMBS), 0);
        one.within(true), one.guide({}, hand);
        if (round()) for (int t = 0; t < T * 12; ++t) one.act(calm.data());
        else { one.waits(true); for (int t = 0; t < 3; ++t) one.act(calm.data()); one.waits(false); }
        for (int t = 0; t < T; ++t) start.push_back(one.keep()), should.push_back(one.state()), one.act(calm.data());
        one.guide({}, 0);
        const auto film = one.shown(Whole::TICK);
        for (int t = 0; t < T; ++t) high.push_back(film[std::min(film.size() - 1, static_cast<size_t>(t))].at[0].y);
        for (int t = 0; t < T; ++t)
        {
            print.emplace_back();
            for (int later : {0, 3, 8}) for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const Vec3 v = turns::asVector(turns::straight(start[static_cast<size_t>(after(t, later))].pulls[p])); for (double q : {v.x, v.y, v.z}) print.back().push_back(static_cast<float>(q)); }
        }
        K.resize(static_cast<size_t>(T * M * (S + 1)));
        std::ifstream in{answers, std::ios::binary};
        if (!in.read(reinterpret_cast<char *>(K.data()), static_cast<std::streamsize>(8 * K.size()))) std::printf("NO ANSWERS in %s for %d moments\n", answers, T);
    }
    std::vector<double> feels(Whole &b, int at) const // As in walk_whole.cpp
    {
        std::vector<double> x = b.differs(should[static_cast<size_t>(at)]);
        x.erase(x.begin()), x.erase(x.begin() + 1), x.insert(x.begin(), {0.0, 0.0});
        const Whole::Kept k = b.keep();
        const Whole::Kept &s = start[static_cast<size_t>(at)];
        for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const Vec3 v = turns::asVector(turns::straight(back(s.pulls[p]) * k.pulls[p])); x.push_back(v.x), x.push_back(v.y), x.push_back(v.z); }
        const Rig &r = b.rig();
        Vec3 mid, was;
        for (size_t p = 0; p < static_cast<size_t>(P); ++p) if (b.name(p).starts_with("foot")) mid = mid + r.parts[p].at * 0.5, was = was + s.rig.parts[p].at * 0.5;
        const Vec3 d = (r.parts[0].at - mid) - (s.rig.parts[0].at - was);
        x[0] = d.x * 0.3, x[1] = d.z * 0.3;
        return x;
    }
    void answer(const std::vector<double> &x, int at, std::vector<float> &out) const
    {
        const double *k = K.data() + static_cast<size_t>(at) * static_cast<size_t>(M * (S + 1));
        static const double LOST = std::getenv("LOST") ? std::atof(std::getenv("LOST")) : 0.5; // Who is too far off gives up, as in walk_whole.cpp
        const double hopes = std::clamp(2 - std::hypot(std::hypot(x[3], x[5]), std::hypot(x[0], x[1])) / LOST, 0.0, 1.0);
        for (int m = 0; m < M; ++m, k += S + 1) { double s = k[S]; for (int i = 0; i < S; ++i) s += k[i] * x[static_cast<size_t>(i)]; out[static_cast<size_t>(m)] = static_cast<float>(std::clamp(s * hopes, -1.5, 1.5)); }
    }
    std::vector<float> asked(const std::vector<double> &x, int at) const // What nerves get
    {
        std::vector<float> in;
        for (double q : x) in.push_back(static_cast<float>(std::clamp(q, -3.0, 3.0)));
        in.insert(in.end(), print[static_cast<size_t>(at)].begin(), print[static_cast<size_t>(at)].end());
        return in;
    }
    std::vector<std::vector<double>> shapes; // How every joint is bent in each moment
    void shows_shapes() { for (int t = 0; t < T; ++t) shapes.push_back(bodies[0]->shape(start[static_cast<size_t>(t)].time)); }
    bool fallen(Whole &b, int at) const { return !(b.rig().parts[0].at.y >= high[static_cast<size_t>(at)] - 3.5); }
    static void sways(Whole &b, std::mt19937 &r, double much) { std::uniform_real_distribution<double> u{0, 6.283}; const double way = u(r); for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{std::cos(way), 0, std::sin(way)} * much * (p.at.y / 13); }
};

// Where he wants to go is where he faces, and the rest of the world goes round him when he wants to go somewhere else. All of physics is the same whichever way one looks,
// so nothing is pushed: his own speed now goes the wrong way for him, and he has to deal with that
inline void faces(Whole &b, Inner &in, double by)
{
    const Quat q = about(Vec3{0, 1, 0}, -by);
    const Vec3 o = b.rig().parts[0].at;
    const auto round = [&](Vec3 v) { const Vec3 w = turned(q, Vec3{v.x - o.x, 0, v.z - o.z}); return Vec3{w.x + o.x, v.y, w.z + o.z}; };
    for (Rig::Part &p : b.rig().parts) p.at = round(p.at), p.oldAt = round(p.oldAt), p.turn = turns::straight(q * p.turn), p.oldTurn = turns::straight(q * p.oldTurn), p.speed = turned(q, p.speed), p.spin = turned(q, p.spin);
    for (Rig::Corner &c : b.rig().feet) c.out = round(c.out);
    in.head = turned(q, in.head), in.trunk = turned(q, in.trunk);
}
// For him ahead is always the same way, and the world goes round him. This is how his world lies in ours
struct Lies { double round{0}, x{0}, z{0}; Vec3 out(Vec3 v) const { const Vec3 w = turned(about(Vec3{0, 1, 0}, round), Vec3{v.x, 0, v.z}); return {w.x + x, v.y, w.z + z}; } };
// Turns him by so much, in place: the world goes round his hips, and nothing in it moves
inline void faces(Whole &b, Inner &in, Lies &world, double by)
{
    const Vec3 before = world.out(b.rig().parts[0].at);
    faces(b, in, by), world.round += by;
    const Vec3 after = world.out(b.rig().parts[0].at);
    world.x += before.x - after.x, world.z += before.z - after.z;
}
