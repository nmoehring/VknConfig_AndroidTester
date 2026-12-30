#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <random>
#include <thread>
#include "VoxTurns.hpp"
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


// Standing still: the simplest thing there is to balance. The body settles into a pose with a hand that steadies it. Then the hand goes, and from
// small pushes and small efforts it is worked out what comes of what, and what to do about whatever is off (Riccati's way, with what happens anyway).
//   ./still_whole <list> [file to write the answers to]      TRIES, ROUNDS, DOES, PUSH, COSTS, WHEN (which moment of the motion)
int main(int count, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    const Puppet who = Puppet::whole(3);
    const int TRIES = static_cast<int>(env("TRIES", 20000)), ROUNDS = static_cast<int>(env("ROUNDS", 4)), hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    const double DOES = env("DOES", 0.1), PUSH = env("PUSH", 0.5), COSTS = env("COSTS", 0.05), WHEN = env("WHEN", 0), FALLS = env("FALLS", 0.4);
    for (const Lesson &l : lessonsOf(args[1]))
    {
        std::vector<std::unique_ptr<Whole>> bodies;
        for (int h = 0; h < hands; ++h) bodies.push_back(std::make_unique<Whole>(who, l.motion)), bodies.back()->place(0, 0, 0, WHEN), bodies.back()->waits(true), bodies.back()->loosens(false);
        Whole &one = *bodies[0];
        const int M = one.muscles() - Whole::LIMBS, P = static_cast<int>(one.rig().parts.size());
        const std::vector<float> none(static_cast<size_t>(M + 2 * Whole::LIMBS), 0);
        std::vector<float> calm = none; // As tense as it takes to hold a pose
        one.within(true), one.guide({}, 0.1);
        for (int t = 0; t < 150; ++t) one.act(calm.data());
        one.guide({}, 0);
        const Whole::Kept start = one.keep();
        const std::vector<float> should = one.state();
        const int S = 12 + 9 * (P - 1), Z = S + M + 1;
        const auto feels = [&](Whole &b) // What is off, and what the muscles are at by now
        {
            std::vector<double> x = b.differs(should);
            x.erase(x.begin()), x.erase(x.begin() + 1); // Where on the ground they stand doesn't matter
            x.insert(x.begin(), {0.0, 0.0});
            const Whole::Kept k = b.keep();
            for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const Vec3 v = turns::asVector(turns::straight(back(start.pulls[p]) * k.pulls[p])); x.push_back(v.x), x.push_back(v.y), x.push_back(v.z); }
            // Feet are the ground they stand on: how far hips are from between them
            const Rig &r = b.rig();
            Vec3 mid, was;
            for (size_t p = 0; p < static_cast<size_t>(P); ++p) if (b.name(p).starts_with("foot")) mid = mid + r.parts[p].at * 0.5, was = was + start.rig.parts[p].at * 0.5;
            const Vec3 d = (r.parts[0].at - mid) - (start.rig.parts[0].at - was);
            x[0] = d.x * 0.3, x[1] = d.z * 0.3;
            return x;
        };
        const int S1 = static_cast<int>(feels(one).size());
        if (S1 != S) { std::printf("%d %d\n", S1, S); return 1; }
        // USE: which joints may balance, from the ground up. 1 toes and ankles, 2 knees and hips too, 3 the back too, 4 arms and head as well.
        // RISES: how much dearer each of these is than the one below it
        const double USE = env("USE", 4), RISES = env("RISES", 1);
        const auto level = [&](size_t part) { const std::string &n = one.name(part); return n.starts_with("toes") || n.starts_with("foot") ? 1 : n.starts_with("shin") || n.starts_with("thigh") ? 2 : n == "belly" || n == "spine" || n == "chest" ? 3 : 4; };
        const auto dear = [&](int m) { const int k = level(static_cast<size_t>(m / 3 + 1)); return k > USE ? 1e7 : std::pow(RISES, k - 1); };
        Table K{M, S + 1};
        const auto answer = [&](const std::vector<double> &x, std::vector<float> &out) { for (int m = 0; m < M; ++m) { double s = K[m][S]; for (int i = 0; i < S; ++i) s += K[m][i] * x[static_cast<size_t>(i)]; out[static_cast<size_t>(m)] = static_cast<float>(std::clamp(s, -1.5, 1.5)); } };
        const auto fallen = [&](Whole &b) { return b.rig().parts[0].at.y < start.rig.parts[0].at.y - 3 || !std::isfinite(b.rig().parts[0].at.y); };
        const auto shoved = [&](Whole &b, std::mt19937 &r, double much) { std::uniform_real_distribution<double> u{0, 6.283}; const double way = u(r); for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{std::cos(way), 0, std::sin(way)} * much * (p.at.y / 13); };
        const auto exam = [&](double much)
        {
            std::atomic<int> next{0};
            std::vector<std::thread> crew;
            std::vector<double> got(24, 0);
            for (int h = 0; h < hands; ++h)
                crew.emplace_back([&, h] { Whole &b = *bodies[static_cast<size_t>(h)]; std::vector<float> does = calm; for (int i; (i = next++) < 24;) { std::mt19937 r{static_cast<uint32_t>(i + 77)}; b.returns(start), shoved(b, r, much); int n = 0; for (; n < 300 && !fallen(b); ++n) answer(feels(b), does), b.act(does.data()); got[static_cast<size_t>(i)] = n / 30.0; } });
            for (auto &c : crew) c.join();
            double sum = 0;
            for (double g : got) sum += g / 24;
            return sum;
        };
        const auto films = [&](const char *to) // As they were in every thirtieth of a second, to be drawn: pushed after two seconds, and again after five
        {
            Whole &b = one;
            std::vector<float> does = calm;
            std::ofstream out{to, std::ios::binary};
            b.returns(start);
            for (int t = 0; t < static_cast<int>(env("FRAMES", 270)); ++t)
            {
                if (std::getenv("PUSHED") && (t == 60 || t == 150)) for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{t == 60 ? -3.0 : 0.0, 0, t == 60 ? 0.0 : 2.0} * (p.at.y / 13);
                const std::vector<float> s = b.state();
                out.write(reinterpret_cast<const char *>(s.data()), static_cast<std::streamsize>(4 * s.size())), answer(feels(b), does), b.act(does.data());
            }
        };
        if (const char *to = std::getenv("FILM")) films((std::string{to} + "-before").c_str());
        const auto t0 = std::chrono::steady_clock::now();
        std::printf("%s: stands for %.1f s (of 10), pushed %.1f, harder %.1f\n", l.name.c_str(), exam(0.2), exam(1), exam(3)), std::fflush(stdout);
        Table zz{Z, Z}, zy{Z, S}, best = K;
        double most = exam(1) + exam(3);
        for (int round = 0; round < ROUNDS; ++round)
        {
            for (double &x : zz.v) x *= FALLS;
            for (double &x : zy.v) x *= FALLS;
            std::vector<Table> Zs(static_cast<size_t>(hands), Table{Z, Z}), Ys(static_cast<size_t>(hands), Table{Z, S});
            std::atomic<int> next{0};
            std::vector<std::thread> crew;
            for (int h = 0; h < hands; ++h)
                crew.emplace_back([&, h]
                {
                    Whole &b = *bodies[static_cast<size_t>(h)];
                    std::vector<float> does = calm;
                    std::vector<double> z(static_cast<size_t>(Z));
                    for (int i; (i = next++) < TRIES / 12;)
                    {
                        std::mt19937 r{static_cast<uint32_t>(round * 1000003 + i)};
                        std::normal_distribution<double> n;
                        b.returns(start), shoved(b, r, std::abs(n(r)) * PUSH);
                        for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{n(r), n(r) * 0.3, n(r)} * (0.2 * PUSH), p.spin = p.spin + Vec3{n(r), n(r), n(r)} * (0.4 * PUSH);
                        std::vector<double> e(static_cast<size_t>(M), 0);
                        for (int j = 0; j < 12 && !fallen(b); ++j)
                        {
                            const std::vector<double> x = feels(b);
                            answer(x, does);
                            for (int m = 0; m < M; ++m) { auto &q = e[static_cast<size_t>(m)]; q = 0.5 * q + 0.87 * n(r); auto &d = does[static_cast<size_t>(m)]; d += static_cast<float>(dear(m) > 1e6 ? 0 : DOES * q); }
                            b.act(does.data());
                            const std::vector<double> y = feels(b);
                            std::copy(x.begin(), x.end(), z.begin());
                            for (int m = 0; m < M; ++m) z[static_cast<size_t>(S + m)] = does[static_cast<size_t>(m)];
                            z.back() = 1;
                            double far = 0;
                            for (double q : y) far = std::max(far, std::abs(q));
                            if (far > 1.5) break;
                            Table &A = Zs[static_cast<size_t>(h)], &B = Ys[static_cast<size_t>(h)];
                            for (int a = 0; a < Z; ++a) { const double w = z[static_cast<size_t>(a)]; if (w == 0) continue; double *__restrict p = A[a], *__restrict q = B[a]; for (int c = 0; c < Z; ++c) p[c] += w * z[static_cast<size_t>(c)]; for (int c = 0; c < S; ++c) q[c] += w * (y[static_cast<size_t>(c)] - x[static_cast<size_t>(c)]); }
                        }
                    }
                });
            for (auto &c : crew) c.join();
            for (int h = 0; h < hands; ++h) { for (size_t i = 0; i < zz.v.size(); ++i) zz.v[i] += Zs[static_cast<size_t>(h)].v[i]; for (size_t i = 0; i < zy.v.size(); ++i) zy.v[i] += Ys[static_cast<size_t>(h)].v[i]; }
            Table soft = zz;
            for (int i = 0; i < Z; ++i) soft[i][i] += 1e-4 * zz[Z - 1][Z - 1] * 0.05 + 1e-9;
            Table f = tipped(solved(soft, zy));
            for (int i = 0; i < S; ++i) f[i][i] += 1;
            // What matters: where the hips are over the feet, how upright, how fast; and a little that joints are as they were
            const auto matters = [&](int i) { return i < 3 ? 10.0 : i < 6 ? 10.0 : i < 9 ? 4.0 : i < 12 ? 2.0 : i < 12 + 6 * (P - 1) ? ((i - 12) % 6 < 3 ? 0.3 : 0.03) : 0.02; };
            const int N = S + 1;
            Table a{N, N}, b{N, M}, p{N, N};
            for (int i = 0; i < S; ++i) { std::copy_n(f[i], S, a[i]), std::copy_n(f[i] + S, M, b[i]); a[i][S] = f[i][Z - 1]; p[i][i] = matters(i); }
            a[S][S] = 0.98;
            const Table at = tipped(a), bt = tipped(b);
            for (int k = 0; k < 200; ++k)
            {
                const Table pa = times(p, a), pb = times(p, b);
                Table g = times(bt, pb), h = times(bt, pa);
                for (int i = 0; i < M; ++i) g[i][i] += COSTS * dear(i);
                Table k_ = solved(g, h);
                for (double &x : k_.v) x = -x;
                Table n1 = times(at, pa), n2 = times(tipped(h), k_);
                double moved = 0;
                for (int i = 0; i < N; ++i) for (int j = 0; j <= i; ++j) { const double v = (n1[i][j] + n1[j][i] + n2[i][j] + n2[j][i]) / 2 + (i == j && i < S ? matters(i) : 0); moved = std::max(moved, std::abs(v - p[i][j]) / (1 + std::abs(v))); p[i][j] = p[j][i] = v; }
                K = k_;
                if (moved < 1e-4) break;
            }
            if (const double now = exam(1) + exam(3); now > most) most = now, best = K;
            std::printf("  round %d: from %.0f moments. Stands for %.1f s, pushed %.1f, harder %.1f. %.0f s\n", round + 1, zz[Z - 1][Z - 1], exam(0.2), exam(1), exam(3), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()), std::fflush(stdout);
        }
        K = best;
        std::printf("  best: stands for %.1f s, pushed %.1f, harder %.1f, hard %.1f\n", exam(0.2), exam(1), exam(3), exam(5));
        if (const char *to = std::getenv("FILM")) films((std::string{to} + "-after").c_str());
        for (double much : {1.0, 2.0, 3.0, 4.0, 5.0}) std::printf("  STAYS pushed %.0f: %.1f s\n", much, exam(much));
        if (std::getenv("LOOK")) // What moves, when they are leant to one side
            for (const char *way : {"ahead", "back", "right", "left"}) for (double much : {0.5, 1.5, 2.5, 3.5})
            {
                Whole &b = one;
                std::vector<float> does = calm;
                b.returns(start);
                Vec3 toes, feet;
                for (size_t q = 0; q < static_cast<size_t>(P); ++q) { if (b.name(q).starts_with("toes")) toes = toes + start.rig.parts[q].at; if (b.name(q).starts_with("foot")) feet = feet + start.rig.parts[q].at; }
                Vec3 f = toes - feet;
                f.y = 0, f = turns::unit(f);
                const Vec3 side{-f.z, 0, f.x}; // Their right
                const std::string w{way};
                const Vec3 to = (w == "ahead" ? f : w == "back" ? f * -1.0 : w == "right" ? side : side * -1.0) * much;
                for (Rig::Part &q : b.rig().parts) q.speed = q.speed + to * (q.at.y / 13);
                std::map<std::string, double> moves, press;
                int n = 0;
                for (; n < 90 && !fallen(b); ++n)
                {
                    answer(feels(b), does), b.act(does.data());
                    const Rig &r = b.rig();
                    for (size_t q = 1; q < static_cast<size_t>(P); ++q)
                    {
                        const auto a = static_cast<size_t>(r.joints[q].above);
                        const double bent = turns::apart(turns::straight(back(r.parts[a].turn) * r.parts[q].turn), turns::straight(back(start.rig.parts[a].turn) * start.rig.parts[q].turn)) * 57.3;
                        std::string name = b.name(q);
                        if (n < 45) moves[name] = std::max(moves[name], bent);
                    }
                    if (n < 25) for (const Rig::Corner &c : r.feet) { const auto q = static_cast<size_t>(c.part); const Vec3 at = r.parts[q].at + turned(r.parts[q].turn, c.at - r.parts[q].center); const double z = dot(at - r.parts[q].at, side); press[b.name(q) + (b.name(q).starts_with("foot") && c.ball > 0.4 ? " heel" : z > 0.25 ? " right" : z < -0.25 ? " left" : " middle")] += c.press / 25 / (r.mass() * Follower::GRAVITY); }
                }
                std::printf("  LEANT %s %.1f: %.1f s%s. Degrees:", way, much, n / 30.0, n < 90 ? ", falls" : "");
                for (const char *j : {"toes.l", "toes.r", "foot.l", "foot.r", "shin.l", "shin.r", "thigh.l", "thigh.r", "belly", "spine", "chest", "upperarm.l", "upperarm.r"}) std::printf(" %s %.0f", j, moves[j]);
                std::printf(" | carries %%:");
                for (const auto &[k, v] : press) if (v > 0.03) std::printf(" %s %.0f", k.c_str(), 100 * v);
                std::puts("");
            }
        if (count > 2) { std::ofstream out{args[2], std::ios::binary}; out.write(reinterpret_cast<const char *>(K.v.data()), static_cast<std::streamsize>(8 * K.v.size())); }
    }
}
