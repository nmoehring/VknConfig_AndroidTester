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
#include "known.hpp"
using namespace voxigen;

// One small set of nerves that copies the balance that was worked out for several motions (walk_whole.cpp), each of which is a table for every moment.
// Nerves get what is off, and a fingerprint of the moment: where the motion pulls the joints now and a little later. They aren't told which motion it is.
//   ./nerves_whole gather <file to write> <nerves or none> <share of tries that the nerves do themselves> <list hand answers>...
//   ./nerves_whole look <nerves> <list hand answers>...
// Nerves in the file: how many layers, then for each: into, out of, weights, what is added. Between layers: x / sqrt(1 + x x).      TRIES, PUSH, DOES, SWAY, FILM, FRAMES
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
