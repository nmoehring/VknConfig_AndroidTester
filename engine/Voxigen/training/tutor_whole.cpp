// Works out how to put right whatever goes wrong while a body does what plan_whole found. In every thirtieth of a second it measures, by many
// small pushes and small changes, what comes of them (a straight line through what it saw), and then what to do about each (Riccati's way).
// Nerves can learn from that much faster than from trying. (As Levine and Koltun's "Guided policy search", 2013.)
//   PLANS=<folder> ./tutor_whole <list> <folder to write to>     TRIES for each moment, ROUNDS
#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <random>
#include <thread>
using namespace voxigen;

struct Table // Numbers in rows
{
    int rows{0}, cols{0};
    std::vector<double> v;
    Table() = default;
    Table(int r, int c) : rows(r), cols(c), v(static_cast<size_t>(r) * static_cast<size_t>(c), 0) {}
    double *operator[](int r) { return v.data() + static_cast<size_t>(r) * static_cast<size_t>(cols); }
    const double *operator[](int r) const { return v.data() + static_cast<size_t>(r) * static_cast<size_t>(cols); }
};
static Table times(const Table &a, const Table &b) { Table o{a.rows, b.cols}; for (int i = 0; i < a.rows; ++i) for (int k = 0; k < a.cols; ++k) { const double x = a[i][k]; if (x == 0) continue; const double *__restrict q = b[k]; double *__restrict p = o[i]; for (int j = 0; j < b.cols; ++j) p[j] += x * q[j]; } return o; }
static Table tipped(const Table &a) { Table o{a.cols, a.rows}; for (int i = 0; i < a.rows; ++i) for (int j = 0; j < a.cols; ++j) o[j][i] = a[i][j]; return o; }
// x of a x = b, where a is the same tipped over and above nothing (Cholesky)
static Table solved(Table a, Table b)
{
    const int n = a.rows;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j <= i; ++j)
        {
            double s = a[i][j];
            for (int k = 0; k < j; ++k) s -= a[i][k] * a[j][k];
            a[i][j] = i == j ? std::sqrt(std::max(s, 1e-12)) : s / a[j][j];
        }
    for (int c = 0; c < b.cols; ++c)
    {
        for (int i = 0; i < n; ++i) { double s = b[i][c]; for (int k = 0; k < i; ++k) s -= a[i][k] * b[k][c]; b[i][c] = s / a[i][i]; }
        for (int i = n; i-- > 0;) { double s = b[i][c]; for (int k = i + 1; k < n; ++k) s -= a[k][i] * b[k][c]; b[i][c] = s / a[i][i]; }
    }
    return b;
}

int main(int, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    const Puppet who = Puppet::whole(3);
    const int TRIES = static_cast<int>(env("TRIES", 500)), ROUNDS = static_cast<int>(env("ROUNDS", 2)), hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    constexpr int STRETCH = 6; // How many moments in a row a try goes on for
    const double DOES = env("DOES", 0.12), PUSH = env("PUSH", 1.0), COSTS = env("COSTS", 0.02), STIFF = env("STIFF", 0.05);
    for (const Lesson &l : lessonsOf(args[1]))
    {
        if (!l.plan) continue;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<std::unique_ptr<Whole>> bodies;
        for (int h = 0; h < hands; ++h) bodies.push_back(std::make_unique<Whole>(who, l.motion)), bodies.back()->follows(l.plan);
        const int M = bodies[0]->muscles() - Whole::LIMBS, W = l.plan->window, T = static_cast<int>(l.plan->does.size()) * W;
        const std::vector<float> none(static_cast<size_t>(M + Whole::LIMBS), 0);
        // How it should be in every moment: as it was in each tenth of a second, and on from there
        std::vector<std::vector<float>> should;
        for (int k = 0; k < T; ++k)
        {
            if (k % W == 0) bodies[0]->place(l.plan->states[static_cast<size_t>(k / W)], k * Whole::TICK);
            should.push_back(bodies[0]->state()), bodies[0]->act(none.data());
        }
        should.push_back(l.plan->states.back());
        const int S = static_cast<int>(bodies[0]->differs(should[0]).size());
        std::vector<Table> answers(static_cast<size_t>(T), Table{M, S}); // What to do for what is off
        const auto answer = [&](Whole &b, int k, std::vector<float> &out, std::vector<double> *off = nullptr)
        {
            const auto x = b.differs(should[static_cast<size_t>(k)]);
            const Table &a = answers[static_cast<size_t>(k)];
            for (int m = 0; m < M; ++m) { double s = 0; for (int i = 0; i < S; ++i) s += a[m][i] * std::clamp(x[static_cast<size_t>(i)], -1.0, 1.0); out[static_cast<size_t>(m)] = static_cast<float>(std::clamp(s, -2.0, 2.0)); }
            if (off) *off = x;
        };
        // How long it goes on, when it is shoved at the start, from every half second
        const auto exam = [&](double shove)
        {
            double lasts = 0, could = 0;
            std::atomic<int> next{0};
            std::vector<std::thread> crew;
            std::vector<double> got(static_cast<size_t>(T / 15 * 2 + 2), 0);
            for (int h = 0; h < hands; ++h)
                crew.emplace_back([&, h] { Whole &b = *bodies[static_cast<size_t>(h)]; std::vector<float> does = none; for (int i; (i = next++) < T / 15 * 2;) { int k = i / 2 * 15 / W * W; b.place(l.plan->states[static_cast<size_t>(k / W)], k * Whole::TICK); for (Rig::Part &p : b.rig().parts) p.speed.z += i & 1 ? shove : -shove; int n = 0; for (; k < T && n < 240 && b.off() < 7; ++k, ++n) answer(b, k, does), b.act(does.data()); got[static_cast<size_t>(i)] = n; } });
            for (auto &c : crew) c.join();
            for (int i = 0; i < T / 15 * 2; ++i) lasts += got[static_cast<size_t>(i)], could += std::min(240, T - i / 2 * 15 / W * W);
            return lasts / could;
        };
        std::printf("%s, %.1f s: with the plan alone it lasts %.2f, shoved %.2f, harder %.2f\n", l.name.c_str(), T * Whole::TICK, exam(0), exam(2), exam(4)), std::fflush(stdout);
        for (int round = 0; round < ROUNDS; ++round)
        {
            // Tries: each begins somewhere, is pushed a little, and does a little differently
            struct Saw { std::vector<double> x, u, y; };
            std::vector<std::vector<Saw>> saw(static_cast<size_t>(T));
            const int many = TRIES * T / STRETCH;
            std::vector<std::vector<std::pair<int, Saw>>> each(static_cast<size_t>(hands));
            std::atomic<int> next{0};
            std::vector<std::thread> crew;
            for (int h = 0; h < hands; ++h)
                crew.emplace_back([&, h]
                {
                    Whole &b = *bodies[static_cast<size_t>(h)];
                    std::vector<float> does = none;
                    for (int i; (i = next++) < many;)
                    {
                        std::mt19937 r{static_cast<uint32_t>(round * 1000003 + i)};
                        std::normal_distribution<double> n;
                        int k = i % T;
                        b.place(should[static_cast<size_t>(k)], k * Whole::TICK);
                        const Vec3 push{n(r) * PUSH, n(r) * PUSH * 0.3, n(r) * PUSH}, spin{n(r) * 0.4, n(r) * 0.4, n(r) * 0.4};
                        const Vec3 mid = b.rig().parts[0].at;
                        for (Rig::Part &p : b.rig().parts) p.speed = p.speed + push + cross(spin, p.at - mid) + Vec3{n(r), n(r), n(r)} * 0.3, p.spin = p.spin + spin + Vec3{n(r), n(r), n(r)} * 0.5;
                        Saw s;
                        for (int j = 0; j < STRETCH && k < T; ++j, ++k)
                        {
                            answer(b, k, does, &s.x);
                            s.u.resize(static_cast<size_t>(M));
                            for (int m = 0; m < M; ++m) { auto &d = does[static_cast<size_t>(m)]; d += static_cast<float>(DOES * n(r)); s.u[static_cast<size_t>(m)] = d; }
                            b.act(does.data());
                            s.y = b.differs(should[static_cast<size_t>(k + 1)]);
                            if (!std::isfinite(s.y[0]) || b.off() > 6) break;
                            each[static_cast<size_t>(h)].push_back({k, s});
                        }
                    }
                });
            for (auto &c : crew) c.join();
            for (auto &e : each) for (auto &[k, s] : e) saw[static_cast<size_t>(k)].push_back(std::move(s));
            // What comes of what, at each moment
            std::vector<Table> line(static_cast<size_t>(T));
            next = 0, crew.clear();
            double fits = 0;
            std::mutex lock;
            for (int h = 0; h < hands; ++h)
                crew.emplace_back([&]
                {
                    const int Z = S + M + 1;
                    for (int k; (k = next++) < T;)
                    {
                        Table zz{Z, Z}, zy{Z, S};
                        // The moments beside it are much like it
                        for (int o : {k - 1, k, k + 1})
                        {
                            if (o < 0 || o >= T) continue;
                            const double w = o == k ? 1 : 0.3;
                            std::vector<double> z(static_cast<size_t>(Z));
                            for (const Saw &s : saw[static_cast<size_t>(o)])
                            {
                                std::copy(s.x.begin(), s.x.end(), z.begin()), std::copy(s.u.begin(), s.u.end(), z.begin() + S), z.back() = 1;
                                for (int i = 0; i < Z; ++i)
                                {
                                    const double a = z[static_cast<size_t>(i)] * w;
                                    double *__restrict p = zz[i], *__restrict q = zy[i];
                                    for (int j = 0; j < Z; ++j) p[j] += a * z[static_cast<size_t>(j)];
                                    for (int j = 0; j < S; ++j) q[j] += a * (s.y[static_cast<size_t>(j)] - s.x[static_cast<size_t>(j)]);
                                }
                            }
                        }
                        for (int i = 0; i < Z; ++i) zz[i][i] += STIFF * static_cast<double>(saw[static_cast<size_t>(k)].size() + 1) * 0.01;
                        line[static_cast<size_t>(k)] = tipped(solved(zz, zy)); // S rows: of x, of u, and what happens anyway
                        for (int i = 0; i < S; ++i) line[static_cast<size_t>(k)][i][i] += 1;
                        double off = 0, all = 0;
                        for (size_t e = 0; e < saw[static_cast<size_t>(k)].size(); e += 7)
                        {
                            const Saw &s = saw[static_cast<size_t>(k)][e];
                            for (int i = 0; i < 12; ++i) { const double *a = line[static_cast<size_t>(k)][i]; double g = a[Z - 1]; for (int j = 0; j < S; ++j) g += a[j] * s.x[static_cast<size_t>(j)]; for (int j = 0; j < M; ++j) g += a[S + j] * s.u[static_cast<size_t>(j)]; off += (g - s.y[static_cast<size_t>(i)]) * (g - s.y[static_cast<size_t>(i)]), all += s.y[static_cast<size_t>(i)] * s.y[static_cast<size_t>(i)]; }
                        }
                        const std::lock_guard g{lock};
                        fits += 1 - off / std::max(1e-9, all);
                    }
                });
            for (auto &c : crew) c.join();
            // And from the end back to the start: what is worth doing about it
            const auto matters = [&](int i) { return i < 3 ? 6.0 : i < 6 ? 6.0 : i < 9 ? 3.0 : i < 12 ? 1.5 : (i - 12) % 6 < 3 ? 0.5 : 0.05; };
            Table p{S, S};
            for (int i = 0; i < S; ++i) p[i][i] = matters(i) * 3;
            for (int k = T; k-- > 0;)
            {
                const Table &f = line[static_cast<size_t>(k)];
                Table a{S, S}, b{S, M};
                for (int i = 0; i < S; ++i) std::copy_n(f[i], S, a[i]), std::copy_n(f[i] + S, M, b[i]);
                const Table pa = times(p, a), pb = times(p, b), bt = tipped(b), at = tipped(a);
                Table g = times(bt, pb), h = times(bt, pa);
                for (int i = 0; i < M; ++i) g[i][i] += COSTS;
                Table K = solved(g, h);
                for (double &x : K.v) x = -x;
                answers[static_cast<size_t>(k)] = K;
                Table next_ = times(at, pa), more = times(tipped(h), K);
                for (size_t i = 0; i < next_.v.size(); ++i) next_.v[i] += more.v[i];
                for (int i = 0; i < S; ++i) for (int j = 0; j <= i; ++j) p[i][j] = p[j][i] = (next_[i][j] + next_[j][i]) / 2 + (i == j ? matters(i) : 0);
            }
            std::printf("  round %d: %d saw, %.2f of it understood. Lasts %.2f, shoved %.2f, harder %.2f. %.0f s\n", round + 1, many * STRETCH, fits / T, exam(0), exam(2), exam(4), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()), std::fflush(stdout);
        }
    }
}
