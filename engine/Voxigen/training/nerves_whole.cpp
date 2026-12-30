#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <mutex>
#include <random>
#include <thread>
#include "VoxTurns.hpp"
using namespace voxigen;

// One small set of nerves that copies the balance that was worked out for several motions (walk_whole.cpp), each of which is a table for every moment.
// Nerves get what is off, and a fingerprint of the moment: where the motion pulls the joints now and a little later. They aren't told which motion it is.
//   ./nerves_whole gather <file to write> <nerves or none> <share of tries that the nerves do themselves> <list hand answers>...
//   ./nerves_whole look <nerves> <list hand answers>...
// Nerves in the file: how many layers, then for each: into, out of, weights, what is added. Between layers: x / sqrt(1 + x x).      TRIES, PUSH, DOES, SWAY, FILM, FRAMES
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
    bool fallen(Whole &b, int at) const { return !(b.rig().parts[0].at.y >= high[static_cast<size_t>(at)] - 3.5); }
    static void sways(Whole &b, std::mt19937 &r, double much) { std::uniform_real_distribution<double> u{0, 6.283}; const double way = u(r); for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{std::cos(way), 0, std::sin(way)} * much * (p.at.y / 13); }
};

int main(int count, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    const bool gather = std::string{args[1]} == "gather";
    const int hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency())), first = gather ? 5 : 3;
    Nerves nerves;
    const bool can = nerves.read(args[gather ? 3 : 2]);
    const Puppet who = Puppet::whole(3);
    std::ofstream out;
    if (gather) out.open(args[2], std::ios::binary);
    for (int a = first; a + 2 < count; a += 3)
        for (const Lesson &l : lessonsOf(args[a]))
        {
            Known k{who, l, std::atof(args[a + 1]), args[a + 2], hands};
            const auto act = [&](const std::vector<double> &x, int at, std::vector<float> &does) { if (!can) return; const std::vector<float> y = nerves.think(k.asked(x, at)); for (size_t m = 0; m < y.size(); ++m) does[m] = std::clamp(y[m], -1.5F, 1.5F); };
            std::atomic<int> next{0};
            std::vector<std::thread> crew;
            if (gather)
            {
                std::mutex own;
                const int most = static_cast<int>(env("TRIES", 1500));
                for (int h = 0; h < hands; ++h)
                    crew.emplace_back([&, h]
                    {
                        Whole &b = *k.bodies[static_cast<size_t>(h)];
                        for (int i; (i = next++) < most;)
                        {
                            std::mt19937 r{static_cast<uint32_t>(i + 1000003 * env("SEED", 1))};
                            std::normal_distribution<double> n;
                            std::uniform_real_distribution<double> u{0, 1};
                            const bool itself = can && u(r) < std::atof(args[4]);
                            int at = static_cast<int>(u(r) * k.T) % k.T;
                            b.returns(k.start[static_cast<size_t>(at)]), Known::sways(b, r, std::abs(n(r)) * env("PUSH", 1));
                            std::vector<float> does = k.calm, right = k.calm, all;
                            std::vector<double> e(static_cast<size_t>(k.M), 0);
                            for (int j = 0; j < 90 && !k.fallen(b, at) && (k.round() || at < k.T - 1); ++j, at = k.after(at))
                            {
                                const std::vector<double> x = k.feels(b, at);
                                k.answer(x, at, right);
                                const std::vector<float> in = k.asked(x, at);
                                all.insert(all.end(), in.begin(), in.end()), all.insert(all.end(), right.begin(), right.begin() + k.M);
                                does = right;
                                if (itself) act(x, at, does);
                                for (int m = 0; m < k.M; ++m) { auto &q = e[static_cast<size_t>(m)]; q = 0.5 * q + 0.87 * n(r), does[static_cast<size_t>(m)] += static_cast<float>(env("DOES", 0.05) * q); }
                                b.act(does.data());
                            }
                            const std::lock_guard lock{own};
                            out.write(reinterpret_cast<const char *>(all.data()), static_cast<std::streamsize>(4 * all.size()));
                        }
                    });
                for (auto &c : crew) c.join();
                std::printf("%s: %d in, %d out\n", l.name.c_str(), k.S + static_cast<int>(k.print[0].size()), k.M);
                continue;
            }
            if (const char *to = std::getenv("FILM")) // As they are in every thirtieth of a second, for films
            {
                Whole &b = *k.bodies[0];
                std::ofstream film{std::string{to} + "-" + l.name.substr(0, l.name.find('.')), std::ios::binary};
                b.returns(k.start[0]);
                std::vector<float> does = k.calm;
                for (int n = 0, at = 0; n < static_cast<int>(env("FRAMES", 240)); ++n, at = k.after(at)) { const std::vector<float> s = b.state(); film.write(reinterpret_cast<const char *>(s.data()), static_cast<std::streamsize>(4 * s.size())), act(k.feels(b, at), at, does), b.act(does.data()); }
            }
            for (const char *by : {"nothing", "table", "nerves"}) // The same twelve starts for each. A minute if it goes round, else all of it from its beginning
            {
                std::vector<double> got(12, 0), body(12, 0), head(12, 0); // How long, and how suddenly the body and the head change their turning
                next = 0, crew.clear();
                const int most = k.round() ? 1800 : k.T - 1;
                for (int h = 0; h < hands; ++h)
                    crew.emplace_back([&, h]
                    {
                        Whole &b = *k.bodies[static_cast<size_t>(h)];
                        for (int i; (i = next++) < 12;)
                        {
                            std::mt19937 r{static_cast<uint32_t>(i + 5)};
                            const int from = k.round() ? i * k.T / 12 : 0;
                            b.returns(k.start[static_cast<size_t>(from)]), Known::sways(b, r, env("SWAY", 0.2));
                            std::vector<float> does = k.calm;
                            int n = 0;
                            for (int at = from; n < most && !k.fallen(b, at); ++n, at = k.after(at)) { const auto x = k.feels(b, at); if (by[0] == 't') k.answer(x, at, does); if (by[0] == 'n' && by[1] == 'e') act(x, at, does); const Rig was = b.rig(); b.act(does.data()); if (n < 300) for (size_t p = 0; p < static_cast<size_t>(k.P); ++p) { const Vec3 d = b.rig().parts[p].spin - was.parts[p].spin; body[static_cast<size_t>(i)] += dot(d, d) / k.P; if (b.name(p) == "head") head[static_cast<size_t>(i)] += dot(d, d); } }
                            body[static_cast<size_t>(i)] /= std::clamp(n, 1, 300), head[static_cast<size_t>(i)] /= std::clamp(n, 1, 300), got[static_cast<size_t>(i)] = n;
                        }
                    });
                for (auto &c : crew) c.join();
                double sum = 0, shakes = 0, nods = 0;
                for (size_t i = 0; i < 12; ++i) shakes += body[i] / 12, nods += head[i] / 12;
                int whole = 0;
                for (double g : got) sum += g / most / 12, whole += g >= most;
                std::printf("%-14s by %-7s %2d of 12 do all %.1f s of it, %3.0f%% on average, body shakes %.2f, head %.2f\n", l.name.c_str(), by, whole, most / 30.0, 100 * sum, std::sqrt(shakes), std::sqrt(nods)), std::fflush(stdout);
            }
        }
}
