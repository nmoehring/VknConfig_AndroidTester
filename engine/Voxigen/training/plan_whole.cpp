// Finds how a body can do a recording, without any nerves: many tries of a tenth of a second each, and the next tries go on from the best of them.
// What is found is true to the physics, so nerves can copy it. (After Liu, van de Panne and others, "Sampling-based contact-rich motion control", 2010.)
//   ./plan_whole <list> <folder to write to>    TRIES a tenth of a second, KEEP of them
#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <random>
#include <thread>
using namespace voxigen;

int main(int, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    const Puppet who = Puppet::whole(3);
    const int MANY = static_cast<int>(env("TRIES", 600)), KEEP = static_cast<int>(env("KEEP", 60)), hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    constexpr int WINDOW = 3;
    const double EASE = env("EASE", 0);
    const double TIPS = env("TIPS", 0.06);
    const double LIMIT = env("LIMIT", 240); // Seconds, after which it no longer goes back
    const int AGAIN = static_cast<int>(env("AGAIN", 4));
    const double WIDE = env("WIDE", 0.3);
    for (const Lesson &l : lessonsOf(args[1]))
    {
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<std::unique_ptr<Whole>> bodies;
        for (int h = 0; h < hands; ++h) bodies.push_back(std::make_unique<Whole>(who, l.motion));
        const auto M = static_cast<size_t>(bodies[0]->muscles());
        struct Try { std::shared_ptr<const Whole::Kept> from, to; std::vector<float> does, state; int parent{-1}; double score{0}, now{0}, off{0}; bool lost{false}; };
        std::vector<std::vector<Try>> all; // Those that were kept, after each tenth of a second
        bodies[0]->place(0, 0, 0, 0);
        const auto start = std::make_shared<const Whole::Kept>(bodies[0]->keep());
        std::vector<Try> last(1);
        last[0].to = start, last[0].does.assign(M, 0);
        const int windows = std::max(1, static_cast<int>(bodies[0]->seconds() / Whole::TICK / WINDOW));
        int w = 0, again = 0, worst = 0;
        for (; w < windows; ++w)
        {
            const int TRIES = MANY * (w <= worst ? 1 + again : 1); // More of them where it went wrong before
            std::vector<Try> tries(static_cast<size_t>(TRIES));
            std::atomic<int> next{0};
            std::vector<std::thread> crew;
            for (int h = 0; h < hands; ++h)
                crew.emplace_back([&, h]
                {
                    Whole &b = *bodies[static_cast<size_t>(h)];
                    for (int i; (i = next++) < TRIES;)
                    {
                        std::mt19937 r{static_cast<uint32_t>((w + again * 1009) * 100003 + i)};
                        std::normal_distribution<float> n;
                        Try &t = tries[static_cast<size_t>(i)];
                        t.parent = i % static_cast<int>(last.size());
                        const Try &p = last[static_cast<size_t>(t.parent)];
                        t.does.assign(M, 0);
                        const float goes = i % 3 == 0 ? 0.0f : i % 3 == 1 ? 0.6f : 0.9f, wide = static_cast<float>(WIDE) * (i % 2 ? 1.0f : 0.5f);
                        for (size_t m = 0; m < M; ++m) t.does[m] = goes * p.does[m] + (i < static_cast<int>(last.size()) ? 0 : wide * n(r));
                        if (i % 4 == 3 && i >= static_cast<int>(last.size())) // Balance is both legs, or the whole back, doing the same
                        {
                            for (size_t m = 0; m < M; ++m) t.does[m] = 0.9f * p.does[m] + 0.05f * n(r);
                            for (const char *kind : {"foot", "thigh", "shin", "back"})
                            {
                                const float a[3]{0.5f * n(r), 0.5f * n(r), 0.2f * n(r)};
                                for (size_t q = 1; q < M / 3; ++q)
                                {
                                    const std::string &name = b.name(q);
                                    const bool back = name == "belly" || name == "spine" || name == "chest";
                                    if (name.starts_with(kind) || (kind[0] == 'b' && back)) for (size_t k = 0; k < 3; ++k) t.does[3 * (q - 1) + k] += a[k];
                                }
                            }
                        }
                        // How tense each limb is: all of them as much as can be, or, if ease counts, only as much as it takes. An arm that hangs may just swing
                        for (size_t m = M - Whole::LIMBS; m < M; ++m) t.does[m] = EASE > 0 ? std::clamp(p.does[m] + (i % 3 ? 0.35f * n(r) : 0.0f), -2.5f, 1.5f) : 1.5f;
                        b.returns(*p.to);
                        for (int k = 0; k < WINDOW; ++k)
                        {
                            b.act(t.does.data());
                            t.now += (b.well() - TIPS * std::min(8.0, b.tips())) / WINDOW - 0.01 * std::min(3.0, b.effort()) / WINDOW - 0.01 * std::min(3.0, b.pain()) / WINDOW - EASE * b.tense() / WINDOW;
                        }
                        t.off = b.off(), t.lost = !std::isfinite(t.off) || t.off > 7;
                        t.score = 0.7 * p.score + t.now;
                        t.state = b.state();
                        t.to = std::make_shared<const Whole::Kept>(b.keep());
                    }
                });
            for (auto &c : crew) c.join();
            std::erase_if(tries, [](const Try &t) { return t.lost; });
            if (tries.empty())
            {
                if (w > worst) worst = w, again = 0;
                if (++again > AGAIN || w < 4 || std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() > LIMIT) break;
                const int back = std::min({w - 1, 3 + 3 * again, 14}); // What led here was wrong already some time before
                if (!all[static_cast<size_t>(w - back) - 1][0].to) break; // Forgotten already
                all.resize(static_cast<size_t>(w - back)), last = all.back(), w -= back + 1;
                continue;
            }
            std::sort(tries.begin(), tries.end(), [](const Try &a, const Try &b) { return a.score > b.score; });
            // The best, and some of the others that are still good
            std::vector<Try> kept;
            const size_t pool = std::min(tries.size(), static_cast<size_t>(TRIES * 2 / 5));
            for (size_t i = 0; i < static_cast<size_t>(KEEP) && i < tries.size(); ++i) kept.push_back(i < static_cast<size_t>(KEEP) / 2 ? tries[i] : tries[i * (pool - 1) / static_cast<size_t>(KEEP)]);
            if (all.size() > 48) for (Try &t : all[all.size() - 48]) t.to = nullptr; // No longer needed
            all.push_back(kept), last = std::move(kept);
            if (std::getenv("SAY") && w % 2 == 0) bodies[0]->returns(*last[0].to), std::printf("  %.1f s: now %.2f, %s\n", (w + 1) * WINDOW * Whole::TICK, last[0].now, bodies[0]->why().c_str());
        }
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("PLAN %s: %.1f of %.1f s, well %.3f, took %.0f s\n", l.name.c_str(), static_cast<double>(all.size()) * WINDOW * Whole::TICK, bodies[0]->seconds(), [&] { double sum = 0; for (const auto &a : all) sum += a[0].now; return sum / static_cast<double>(std::max<size_t>(1, all.size())); }(), took), std::fflush(stdout);
        if (all.empty()) continue;
        // The way that led to the best end, as what the muscles were told
        std::vector<std::vector<float>> path, states;
        int at = 0;
        for (size_t k = all.size(); k-- > 0;) path.push_back(all[k][static_cast<size_t>(at)].does), states.push_back(all[k][static_cast<size_t>(at)].state), at = all[k][static_cast<size_t>(at)].parent;
        states.push_back([&] { bodies[0]->returns(*start); return bodies[0]->state(); }()); // How it was before each, and at the end
        std::reverse(path.begin(), path.end()), std::reverse(states.begin(), states.end());
        std::ofstream out{std::string{args[2]} + "/" + l.name + ".plan", std::ios::binary};
        const int32_t head[3]{static_cast<int32_t>(path.size()), WINDOW, static_cast<int32_t>(M)};
        out.write(reinterpret_cast<const char *>(head), 12);
        const auto many = static_cast<int32_t>(states[0].size());
        out.write(reinterpret_cast<const char *>(&many), 4);
        for (const auto &p : states) out.write(reinterpret_cast<const char *>(p.data()), static_cast<std::streamsize>(4 * p.size()));
        for (const auto &p : path) out.write(reinterpret_cast<const char *>(p.data()), static_cast<std::streamsize>(4 * M));
    }
}
