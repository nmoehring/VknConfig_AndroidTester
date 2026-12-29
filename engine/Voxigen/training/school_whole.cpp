// The school. A search finds what to do from wherever a body is, shoved and all: many tries of a tenth of a second, and the next go on from the
// best of them. One set of nerves copies what led to something good, and then the search begins with what they would do. So they get better
// together. (After Liu and others, "Guided learning of control graphs", 2016.)
//   ./school_whole <list> <brain to write> [brain to go on from]
// MINUTES, TRIES for each tenth of a second, KEEP, WIDE (neurons), SHOVES (how hard), SEED
#include "net.hpp"
#include <deque>

int main(int count, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    std::vector<Lesson> lessons = lessonsOf(args[1]);
    const Puppet who = Puppet::whole(3);
    std::mt19937 random{static_cast<uint32_t>(env("SEED", 1))};
    const int hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency())), KEEP = static_cast<int>(env("KEEP", 40));
    const double MOST = env("TRIES", 500), SHOVES = env("SHOVES", 3), MINUTES = env("MINUTES", 5);
    constexpr int WINDOW = 3, LONG = 30, AHEAD = 5; // Thoughts in a window, windows in a search, and how much later something has to have been good for
    Crew crew{hands};
    std::vector<std::vector<std::unique_ptr<Whole>>> bodies(static_cast<size_t>(hands));
    for (auto &b : bodies) b.resize(lessons.size());
    const Whole sample{who, lessons[0].motion};
    const auto S = static_cast<size_t>(sample.senses()), M = static_cast<size_t>(sample.muscles());
    const int wide = static_cast<int>(env("WIDE", 256));
    Net net;
    net.begin({static_cast<int>(S), wide, wide, static_cast<int>(M)}, random, 0.01f);
    net.mean.assign(S, 0), net.wide.assign(S, 1);
    bool knows = false;
    if (Brain old; count > 3 && read(old, args[3]) && old.sizes == net.sizes) net.weights = old.weights, net.mean = old.mean, net.wide = old.wide, knows = true;
    // What was seen, and what was good to do then
    const size_t ROOM = static_cast<size_t>(env("ROOM", 300000));
    std::vector<float> xs(ROOM * S), ys(ROOM * M);
    size_t filled = 0, at = 0;
    struct Place { std::vector<float> state; }; // Where searches got to, for each window of each lesson
    std::vector<std::vector<Place>> got(lessons.size());
    std::vector<double> goes(lessons.size(), 0.3);
    std::vector<int> tried(lessons.size(), 0);
    for (size_t l = 0; l < lessons.size(); ++l) got[l].resize(static_cast<size_t>(std::max(1.0, lessons[l].motion.seconds / Whole::TICK / WINDOW)) + 1);
    std::mutex lock;
    std::vector<char> busy(bodies.size(), 0); // Which set of bodies is in use
    const auto began = std::chrono::steady_clock::now();
    const auto passed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() / 60; };

    struct Node { std::shared_ptr<const Whole::Kept> to; std::vector<float> offset, x, y, state; int parent{-1}, when{0}; double score{0}, now{0}, off{0}; bool lost{false}, wanted{false}; };
    for (int round = 0; passed() < MINUTES; ++round)
    {
        const Brain knowing = net; // As they are now
        const double share = std::min(1.0, passed() / std::max(1.0, MINUTES * 0.6)), trust = knows ? 1 : std::min(1.0, round / 3.0);
        const int TRIES = static_cast<int>(MOST * (1 - 0.6 * share));
        const float SPREAD = static_cast<float>(0.35 - 0.15 * share);
        double well = 0, lasted = 0, own = 0;
        long found = 0;
        const int jobs = hands * 4;
        crew.each(jobs, [&](int job)
        {
            std::mt19937 r{static_cast<uint32_t>(round * 7919 + job * 31 + env("SEED", 1) * 100003)};
            std::normal_distribution<float> n;
            const auto u = [&](double a, double b) { return std::uniform_real_distribution<double>{a, b}(r); };
            size_t l = 0;
            int first = 0;
            std::vector<float> begins;
            size_t hand = 0;
            {
                const std::lock_guard g{lock};
                double all = 0;
                for (double x : goes) all += 0.15 + 4 * x * (1 - x);
                double p = u(0, all);
                for (l = 0; l + 1 < lessons.size() && (p -= 0.15 + 4 * goes[l] * (1 - goes[l])) > 0;) ++l;
                const int windows = static_cast<int>(got[l].size()) - 1;
                first = u(0, 1) < 0.3 ? 0 : static_cast<int>(u(0, std::max(1, windows - 5)));
                begins = got[l][static_cast<size_t>(first)].state;
                while (busy[hand]) ++hand;
                busy[hand] = 1;
            }
            auto &mine = bodies[hand][l];
            if (!mine) mine = std::make_unique<Whole>(who, lessons[l].motion);
            Whole &b = *mine;
            if (begins.empty() || u(0, 1) < 0.15) b.place(0, 0, 0, first * WINDOW * Whole::TICK); else b.place(begins, first * WINDOW * Whole::TICK);
            const int windows = std::min(LONG, static_cast<int>((b.seconds() + 0.4) / Whole::TICK / WINDOW) - first);
            std::vector<std::vector<Node>> all;
            {
                std::vector<Node> start(1);
                start[0].to = std::make_shared<const Whole::Kept>(b.keep()), start[0].offset.assign(M, 0), start[0].state = b.state();
                all.push_back(std::move(start));
            }
            std::vector<float> x, y(M);
            int next = static_cast<int>(u(1, 8));
            double sum = 0, alone = 0;
            for (int w = 0; w < windows; ++w)
            {
                const std::vector<Node> &last = all.back();
                Vec3 push{};
                if (--next == 0) { const double way = u(0, 6.283), hard = SHOVES * std::abs(n(r)); push = {std::cos(way) * hard, 0, std::sin(way) * hard}, next = static_cast<int>(u(5, 14)); }
                std::vector<Node> tries(static_cast<size_t>(TRIES));
                for (int i = 0; i < TRIES; ++i)
                {
                    Node &t = tries[static_cast<size_t>(i)];
                    t.parent = i % static_cast<int>(last.size());
                    const Node &p = last[static_cast<size_t>(t.parent)];
                    const bool same = i < static_cast<int>(last.size());
                    const float on = same ? 0.0f : i % 3 == 0 ? 0.0f : i % 3 == 1 ? 0.6f : 0.9f, spread = same ? 0.0f : SPREAD * (i % 2 ? 1.0f : 0.4f);
                    t.offset.resize(M);
                    for (size_t m = 0; m < M; ++m) t.offset[m] = on * p.offset[m] + spread * n(r) * (m >= M - Whole::LIMBS ? 0.5f : 1.0f);
                    b.returns(*p.to);
                    if (dot(push, push) > 0) for (Rig::Part &q : b.rig().parts) q.speed = q.speed + push * std::clamp(q.at.y / 13, 0.2, 1.5);
                    t.x.reserve(S * WINDOW), t.y.reserve(M * WINDOW);
                    t.when = first + w;
                    for (int k = 0; k < WINDOW; ++k)
                    {
                        b.waits(b.ended());
                        b.feel(x);
                        if (trust > 0) knowing.think(x.data(), y.data()); else std::fill(y.begin(), y.end(), 0.0f);
                        for (size_t m = 0; m < M; ++m) y[m] = static_cast<float>(trust) * y[m] + t.offset[m];
                        t.x.insert(t.x.end(), x.begin(), x.end()), t.y.insert(t.y.end(), y.begin(), y.end());
                        b.act(y.data());
                        float big = 0;
                        for (float v : y) big += v * v / static_cast<float>(M);
                        t.now += (b.well() - 0.01 * std::min(3.0, b.effort()) - 0.01 * std::min(3.0, b.pain()) - 0.01 * std::min(9.0f, big) - 0.02 * b.tense()) / WINDOW;
                    }
                    t.off = b.off(), t.lost = !std::isfinite(t.off) || t.off > 7, t.score = 0.75 * p.score + t.now;
                    t.to = std::make_shared<const Whole::Kept>(b.keep()), t.state = b.state();
                }
                alone += tries[0].now;
                std::erase_if(tries, [](const Node &t) { return t.lost; });
                if (tries.empty()) break;
                std::sort(tries.begin(), tries.end(), [](const Node &a, const Node &c) { return a.score > c.score; });
                std::vector<Node> kept;
                const size_t pool = std::min(tries.size(), static_cast<size_t>(TRIES * 2 / 5));
                for (size_t i = 0; i < static_cast<size_t>(KEEP) && i < tries.size(); ++i) kept.push_back(i < static_cast<size_t>(KEEP) / 2 ? tries[i] : tries[i * (pool - 1) / static_cast<size_t>(KEEP)]);
                sum += kept[0].now;
                for (Node &t : all.back()) t.to = nullptr;
                all.push_back(std::move(kept));
            }
            // What the best of the last came from, further back than what could still have been luck
            const int reached = static_cast<int>(all.size()) - 1;
            std::vector<const Node *> good;
            for (int end = reached; end > 0; --end) // Whatever led to one of the best half, that much later
                if (end >= AHEAD || reached == windows)
                    for (size_t i = 0; i < all[static_cast<size_t>(end)].size() / 2; ++i)
                    {
                        const Node *t = &all[static_cast<size_t>(end)][i];
                        if (end == windows) for (int k = 0; k < AHEAD && t->parent >= 0; ++k) { const_cast<Node *>(t)->wanted = true; t = &all[static_cast<size_t>(end - k - 1)][static_cast<size_t>(t->parent)]; }
                        else for (int k = 0; k < AHEAD && t->parent >= 0; ++k) t = &all[static_cast<size_t>(end - k - 1)][static_cast<size_t>(t->parent)];
                        if (t->parent >= 0) const_cast<Node *>(t)->wanted = true;
                    }
            for (size_t w = 1; w < all.size(); ++w) for (Node &t : all[w]) if (t.wanted) good.push_back(&t);
            const std::lock_guard g{lock};
            for (const Node *t : good)
                for (size_t k = 0; k < WINDOW; ++k)
                {
                    std::copy_n(t->x.begin() + static_cast<std::ptrdiff_t>(k * S), S, xs.begin() + static_cast<std::ptrdiff_t>(at * S)), std::copy_n(t->y.begin() + static_cast<std::ptrdiff_t>(k * M), M, ys.begin() + static_cast<std::ptrdiff_t>(at * M));
                    at = (at + 1) % ROOM, filled = std::min(ROOM, filled + 1), ++found;
                    if (k + 1 == WINDOW && static_cast<size_t>(t->when + 1) < got[l].size()) got[l][static_cast<size_t>(t->when + 1)].state = t->state;
                }
            const double lasts = static_cast<double>(reached) / windows;
            goes[l] += 0.2 * (lasts * sum / std::max(1, reached) - goes[l]), ++tried[l];
            well += sum / std::max(1, reached) / jobs, lasted += lasts / jobs, own += alone / std::max(1, reached) / jobs;
            busy[hand] = 0;
        });
        if (filled < 1000) continue;
        // How their senses usually are, settled at the start, and then copying
        if (!knows)
        {
            knows = true;
            for (size_t i = 0; i < S; ++i)
            {
                double m = 0, q = 0;
                for (size_t k = 0; k < filled; k += 3) m += xs[k * S + i], q += static_cast<double>(xs[k * S + i]) * xs[k * S + i];
                const double many = static_cast<double>((filled + 2) / 3);
                net.mean[i] = static_cast<float>(m / many), net.wide[i] = static_cast<float>(std::max(0.03, std::sqrt(std::max(0.0, q / many - m / many * m / many)) * 1.3));
            }
        }
        constexpr int BATCH = 512, PART = 64;
        const double until = passed() + env("COPIES", 0.35) * (passed() / (round + 1));
        double off = 0;
        int steps = 0;
        const float rate = static_cast<float>(1e-3 * (1 - 0.8 * share));
        while (passed() < until || steps < 20)
        {
            std::vector<std::vector<float>> g(BATCH / PART);
            std::vector<double> e(BATCH / PART, 0);
            const uint32_t seed = static_cast<uint32_t>(random());
            crew.each(BATCH / PART, [&](int c)
            {
                std::mt19937 r{seed + static_cast<uint32_t>(c)};
                std::normal_distribution<float> n;
                std::vector<float> in(static_cast<size_t>(PART) * S), d(static_cast<size_t>(PART) * M);
                std::vector<size_t> which;
                for (int k = 0; k < PART; ++k)
                {
                    which.push_back(std::uniform_int_distribution<size_t>{0, filled - 1}(r));
                    for (size_t i = 0; i < S; ++i) in[static_cast<size_t>(k) * S + i] = std::clamp((xs[which.back() * S + i] - net.mean[i]) / net.wide[i], -5.0f, 5.0f) + 0.03f * n(r);
                }
                Net::Layers a;
                net.forward(in.data(), PART, a);
                for (int k = 0; k < PART; ++k) for (size_t m = 0; m < M; ++m) { const float o = a.back()[static_cast<size_t>(k) * M + m] - ys[which[static_cast<size_t>(k)] * M + m]; e[static_cast<size_t>(c)] += o * o, d[static_cast<size_t>(k) * M + m] = std::clamp(o, -1.0f, 1.0f) / BATCH; }
                g[static_cast<size_t>(c)].assign(net.weights.size(), 0);
                net.backward(a, std::move(d), PART, g[static_cast<size_t>(c)]);
            });
            for (size_t c = 1; c < g.size(); ++c) for (size_t i = 0; i < g[0].size(); ++i) g[0][i] += g[c][i];
            for (double v : e) off += v / BATCH / static_cast<double>(M);
            net.change(g[0], rate), ++steps;
        }
        if (round % static_cast<int>(env("SAY", 5)) == 0)
        {
            std::printf("RESULT %.1f min: searches last %.2f, well %.3f (%.3f as they would). %ld more to copy, %zu in all, copied to %.3f in %d steps\n", passed(), lasted, well, own, found, filled, std::sqrt(off / steps), steps);
            std::fflush(stdout), write(net, args[2]);
        }
    }
    write(net, args[2]);
    for (size_t l = 0; l < lessons.size(); ++l) std::printf("LESSON %s %.1f s goes %.3f in %d searches\n", lessons[l].name.c_str(), lessons[l].motion.seconds, goes[l], tried[l]);
}
