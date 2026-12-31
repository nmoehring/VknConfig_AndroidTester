#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <mutex>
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


// Walking that goes round and round, balanced the same way as still_whole.cpp does standing. A hand that steadies them (and never lifts) lets the
// muscles find a stride that is true to the physics. Then the hand goes. For each moment of the stride it is worked out what comes of what is off and of
// what is done, and from that what to do about it.
//   ./walk_whole <list> [file to write the answers to]      TRIES, ROUNDS, DOES, PUSH, COSTS, HAND
int main(int count, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    const Puppet who = Puppet::whole(3);
    const int TRIES = static_cast<int>(env("TRIES", 20000)), ROUNDS = static_cast<int>(env("ROUNDS", 4)), hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    const double DOES = env("DOES", 0.1), PUSH = env("PUSH", 0.5), COSTS = env("COSTS", 0.05), WHEN = env("WHEN", 0), FALLS = env("FALLS", 0.4);
    for (const Lesson &l : lessonsOf(args[1]))
    {
        std::vector<std::unique_ptr<Whole>> bodies;
        for (int h = 0; h < hands; ++h) bodies.push_back(std::make_unique<Whole>(who, l.motion)), bodies.back()->place(0, 0, 0, 0), bodies.back()->loosens(false);
        Whole &one = *bodies[0];
        const int M = one.muscles() - Whole::LIMBS, P = static_cast<int>(one.rig().parts.size()), T = static_cast<int>(std::lround((l.motion.seconds + (l.motion.loops ? 0 : env("HOLDS", 0))) / Whole::TICK)); // What is done once is followed by standing as it ends
        const std::vector<float> calm(static_cast<size_t>(M + 2 * Whole::LIMBS), 0);
        one.within(true), one.guide({}, env("HAND", 0.1));
        if (l.motion.loops) for (int t = 0; t < T * 12; ++t) one.act(calm.data());
        else { one.waits(true); for (int t = 0; t < 3; ++t) one.act(calm.data()); one.waits(false); }
        const bool ROUND = l.motion.loops; // Or once, from beginning to end
        const auto after = [&](int k) { return ROUND ? (k + 1) % T : std::min(k + 1, T - 1); };
        std::vector<Whole::Kept> start;
        std::vector<std::vector<float>> should;
        for (int t = 0; t < T; ++t) start.push_back(one.keep()), should.push_back(one.state()), one.act(calm.data());
        { double off = 0; const auto d = one.differs(should[0]); for (size_t q = 3; q < d.size(); ++q) off = std::max(off, std::abs(d[q])); std::printf("%s: %d moments, comes back to itself within %.2f, goes %.1f on\n", l.name.c_str(), T, off, std::hypot(one.rig().parts[0].at.x - should[0][0], one.rig().parts[0].at.z - should[0][2])); }
        one.guide({}, 0);
        // Whoever only lay there when the hand was still with them has nothing to teach: hips have to be as high as the motion has them
        std::vector<double> high;
        { const auto film = one.shown(Whole::TICK); double worst = 0; int at = 0; for (int t = 0; t < T; ++t) { high.push_back(film[std::min(film.size() - 1, static_cast<size_t>(t))].at[0].y); if (const double low = high.back() - start[static_cast<size_t>(t)].rig.parts[0].at.y; low > worst) worst = low, at = t; } std::printf("  with the hand, hips are %.1f lower than they should be at most, at %.1f s\n", worst, at / 30.0); if (worst > 2.5) { std::puts("  THEY FALL even with that hand. Nothing to learn from"); continue; } }
        const int S = 12 + 9 * (P - 1), Z = S + M + 1;
        const bool PLACE = env("PLACE", 0) > 0;
        int lands = T, flies = T; // Until they leave the ground. After that nobody can choose their place any more
        {
            const auto foot = [&](int t) { double low = 99; const Rig &r = start[static_cast<size_t>(t)].rig; for (size_t p = 0; p < static_cast<size_t>(P); ++p) if (one.name(p).starts_with("foot")) low = std::min(low, r.parts[p].at.y); return low; };
            double floor = 99;
            for (int t = 0; t < T; ++t) floor = std::min(floor, foot(t));
            for (int t = T; t-- > 0;) if (foot(t) > floor + 1.2) flies = t;
            for (lands = flies; lands < T - 1 && foot(lands) > floor + 0.5; ) ++lands;
            lands = std::min(T, lands + 2);
            std::printf("  leaves the ground at %.2f s and stands on it again at %.2f\n", flies / 30.0, lands / 30.0);
        }
        std::vector<Vec3> placed(bodies.size()); // Where they came down, next to where they should have. That is their place from then on
        const auto placeOf = [&](const Whole &b) -> Vec3 & { size_t h = 0; while (h + 1 < bodies.size() && bodies[h].get() != &b) ++h; return placed[h]; };
        // Up is felt by something that floats: what comes and goes quickly hardly moves it, and what stays is felt a little late (FLUID, seconds)
        const double FLUID = env("FLUID", 0), SETTLES = FLUID > 0 ? 1 - std::exp(-Whole::TICK / FLUID) : 1;
        struct Felt { Vec3 at, speed; std::array<double, 12> x{}; bool knows{false}; };
        std::vector<Felt> felt(bodies.size());
        const auto feltBy = [&](const Whole &b) -> Felt & { size_t h = 0; while (h + 1 < bodies.size() && bodies[h].get() != &b) ++h; return felt[h]; };
        // How high the ground is, as their feet tell them: where they are stood on, a little of it in each moment (CURBS: practice goes down steps of up to that, which nobody told them of)
        const double CURBS = env("CURBS", 0);
        struct Ground { double floor{0}; Vec3 at, speed; bool knows{false}; };
        std::vector<Ground> grounds(bodies.size());
        const auto groundOf = [&](const Whole &b) -> Ground & { size_t h = 0; while (h + 1 < bodies.size() && bodies[h].get() != &b) ++h; return grounds[h]; };
        const auto again = [&](Whole &b, const Whole::Kept &k) { b.returns(k), feltBy(b).knows = false, groundOf(b) = {}; };
        const auto treads = [&](Whole &b)
        {
            Ground &g = groundOf(b);
            const Rig::Part &h = b.rig().parts[0];
            if (g.knows && length(h.at - g.at) < 1e-12 && length(h.speed - g.speed) < 1e-12) return g.floor;
            double low = 1e9;
            for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; const Vec3 v = q.at + turned(q.turn, c.at - q.center); low = std::min(low, b.rig().ground(v.x, v.z)); }
            if (low < 1e8) g.floor += (low - g.floor) * 0.3;
            g.knows = true, g.at = h.at, g.speed = h.speed;
            return g.floor;
        };
        // A step down somewhere ahead of them
        const auto curb = [&](Whole &b, std::mt19937 &r, double nearest, double farthest)
        {
            std::uniform_real_distribution<double> u{0, 1};
            const Vec3 o = b.rig().parts[0].at, on = start[static_cast<size_t>(T - 1)].rig.parts[0].at - start[0].rig.parts[0].at;
            const double l_ = std::hypot(on.x, on.z), wx = on.x / l_, wz = on.z / l_, far = o.x * wx + o.z * wz + nearest + (farthest - nearest) * u(r), deep = CURBS * (0.3 + 0.7 * u(r));
            b.rig().ground = [=](double x, double z) { return x * wx + z * wz > far ? -deep : 0.0; };
        };
        const auto feels = [&](Whole &b, int at) // What is off, and what the muscles are at by now
        {
            std::vector<double> x = b.differs(should[static_cast<size_t>(at)]);
            x.erase(x.begin()), x.erase(x.begin() + 1); // Where on the ground they stand doesn't matter
            x.insert(x.begin(), {0.0, 0.0});
            const Whole::Kept k = b.keep();
            for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const Vec3 v = turns::asVector(turns::straight(back(start[static_cast<size_t>(at)].pulls[p]) * k.pulls[p])); x.push_back(v.x), x.push_back(v.y), x.push_back(v.z); }
            // Feet are the ground they stand on: how far hips are from between them
            const Rig &r = b.rig();
            Vec3 mid, was;
            for (size_t p = 0; p < static_cast<size_t>(P); ++p) if (b.name(p).starts_with("foot")) mid = mid + r.parts[p].at * 0.5, was = was + start[static_cast<size_t>(at)].rig.parts[p].at * 0.5;
            const Vec3 d = (r.parts[0].at - mid) - (start[static_cast<size_t>(at)].rig.parts[0].at - was);
            x[0] = d.x * 0.3, x[1] = d.z * 0.3;
            // What is done once has a place where it is done: whoever only minds their hips over their feet shuffles away backwards
            if (at == lands) placeOf(b) = Vec3{(mid - was).x, 0, (mid - was).z};
            if (PLACE && !ROUND && at > lands) { const Vec3 off = r.parts[0].at - start[static_cast<size_t>(at)].rig.parts[0].at - placeOf(b); x[0] = off.x * 0.3, x[1] = off.z * 0.3; }
            if (PLACE && !ROUND && at < flies) { const Vec3 off = r.parts[0].at - start[static_cast<size_t>(at)].rig.parts[0].at; x[0] = off.x * 0.3, x[1] = off.z * 0.3; }
            if (CURBS > 0) x[2] -= 0.3 * treads(b);
            if (FLUID > 0)
            {
                Felt &f = feltBy(b);
                const Rig::Part &h = r.parts[0];
                const bool same = f.knows && length(h.at - f.at) < 1e-12 && length(h.speed - f.speed) < 1e-12;
                if (!f.knows) std::copy_n(x.begin(), 12, f.x.begin());
                else if (!same) for (size_t i = 0; i < 12; ++i) f.x[i] += (x[i] - f.x[i]) * SETTLES;
                f.knows = true, f.at = h.at, f.speed = h.speed;
                std::copy_n(f.x.begin(), 12, x.begin());
            }
            return x;
        };
        const int S1 = static_cast<int>(feels(one, 0).size());
        if (S1 != S) { std::printf("%d %d\n", S1, S); return 1; }
        // As in still_whole.cpp: which joints may balance, from the ground up, and how much dearer each kind is than the one below it
        const double USE = env("USE", 4), RISES = env("RISES", 1);
        const auto level = [&](size_t part) { const std::string &n = one.name(part); return n.starts_with("toes") || n.starts_with("foot") ? 1 : n.starts_with("shin") || n.starts_with("thigh") ? 2 : n == "belly" || n == "spine" || n == "chest" ? 3 : 4; };
        const auto dear = [&](int m) { const int k = level(static_cast<size_t>(m / 3 + 1)); return k > USE ? 1e7 : std::pow(RISES, k - 1); };
        const double FAR = env("FAR", 1.5);
        const double CALM = env("CALM", 0), JOLTS = env("JOLTS", 0), HEAD = env("HEAD", 0), LOST = env("LOST", 0), STILL = env("STILL", 2);
        int headed = 0;
        for (int p = 0; p < P; ++p) if (one.name(static_cast<size_t>(p)) == "head") headed = p;
        const auto above = [&](int p) { return static_cast<int>(one.rig().joints[static_cast<size_t>(p)].above); };
        // After a hard landing nobody has fine control of what was hit: NUMB is how much dearer toes and ankles get, for LASTS seconds, less and less so
        const double NUMB = env("NUMB", 0), LASTS = env("LASTS", 0.3);
        std::vector<double> numb(static_cast<size_t>(T), 0);
        {
            const auto foot = [&](int t) { double low = 99; const Rig &r = start[static_cast<size_t>(t)].rig; for (size_t p = 0; p < static_cast<size_t>(P); ++p) if (one.name(p).starts_with("foot")) low = std::min(low, r.parts[p].at.y); return low; };
            double floor = 99;
            for (int t = 0; t < T; ++t) floor = std::min(floor, foot(t));
            for (int t = 1; t < T; ++t)
            {
                numb[static_cast<size_t>(t)] = std::max(0.0, numb[static_cast<size_t>(t - 1)] - Whole::TICK / LASTS);
                if (foot(t) < floor + 0.8 && foot(t - 1) >= floor + 0.8) { const double hits = -start[static_cast<size_t>(t - 1)].rig.parts[0].speed.y; numb[static_cast<size_t>(t)] = std::clamp((hits - 5) / 10, 0.0, 1.0); std::printf("  lands at %.2f s, falling at %.1f, numb %.2f\n", t / 30.0, hits, numb[static_cast<size_t>(t)]); }
            }
        }
        std::vector<Table> K(static_cast<size_t>(T), Table{M, S + 1});
        // What was learned before stays as it is, and only what comes after it is learned: a landing on top of a take-off (FROM, a file with answers)
        int knows = 0;
        if (const char *from = std::getenv("FROM")) { std::ifstream in{from, std::ios::binary}; for (Table &t : K) { Table was{M, S + 1}; if (!in.read(reinterpret_cast<char *>(was.v.data()), static_cast<std::streamsize>(8 * was.v.size()))) break; t = was, ++knows; } knows = std::min(std::max(0, knows - 3), static_cast<int>(env("KNOWS", 1e6))), std::printf("  knows %d moments of %d already\n", knows, T); }
        const double RELAX = env("RELAX", 1); // How much dearer it is to do something about it once they have landed: the motion itself brings them back
        const double EASY = env("EASY", 1), MOST = env("MOST", 1.5); // How much of what they would do about it they do once they have landed, and the most of it for any joint
        const auto answer = [&](const std::vector<double> &x, int at, std::vector<float> &out) { const Table &K_ = K[static_cast<size_t>(at)]; const double off = std::hypot(std::hypot(x[3], x[5]), std::hypot(x[0], x[1])), hopes = LOST > 0 ? std::clamp(2 - off / LOST, 0.0, 1.0) : 1; for (int m = 0; m < M; ++m) { double s = K_[m][S]; for (int i = 0; i < S; ++i) s += K_[m][i] * x[static_cast<size_t>(i)]; out[static_cast<size_t>(m)] = static_cast<float>(std::clamp(s * hopes * (at >= lands - 2 && !ROUND ? EASY : 1), -MOST, MOST)); } };
        const auto fallen = [&](Whole &b, int at) { return b.rig().parts[0].at.y < high[static_cast<size_t>(at)] - 3.5 || !std::isfinite(b.rig().parts[0].at.y); };
        const auto shoved = [&](Whole &b, std::mt19937 &r, double much) { std::uniform_real_distribution<double> u{0, 6.283}; const double way = u(r); for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{std::cos(way), 0, std::sin(way)} * much * (p.at.y / 13); };
        const auto exam = [&](double much)
        {
            std::atomic<int> next{0};
            std::vector<std::thread> crew;
            std::vector<double> got(24, 0);
            for (int h = 0; h < hands; ++h)
                crew.emplace_back([&, h] { Whole &b = *bodies[static_cast<size_t>(h)]; std::vector<float> does = calm; for (int i; (i = next++) < 24;) { std::mt19937 r{static_cast<uint32_t>(i + 77)}; const int from = i * T / 24, most = ROUND ? 300 : T - 1 - from; again(b, start[static_cast<size_t>(from)]), placeOf(b) = {}, shoved(b, r, much); int n = 0; for (; n < most && !fallen(b, (from + n) % T); ++n) answer(feels(b, (from + n) % T), (from + n) % T, does), b.act(does.data()); got[static_cast<size_t>(i)] = ROUND ? n / 30.0 : 10.0 * n / most; // Of all there is, for what is done once
 } });
            for (auto &c : crew) c.join();
            double sum = 0;
            for (double g : got) sum += g / 24;
            return sum;
        };
        struct Begun { int whole{0}; double got{0}; int stands{0}; double leans{0}; int recorded{0}; };
        const auto begins = [&](double much) // All of it, from the very beginning, and then two seconds more of standing as it ended
        {
            Whole &b = one;
            std::vector<float> does = calm;
            Begun o;
            for (int i = 0; i < 12; ++i)
            {
                std::mt19937 r{static_cast<uint32_t>(i + 5)};
                again(b, start[0]), shoved(b, r, much);
                int n = 0;
                for (; n < T + 60 && !fallen(b, std::min(n, T - 1)); ++n) { const std::vector<double> x = feels(b, std::min(n, T - 1)); if (n < T) o.leans = std::max(o.leans, 57.3 * std::hypot(x[3], x[5])); answer(x, std::min(n, T - 2), does), b.act(does.data()); }
                o.recorded += n >= static_cast<int>(l.motion.seconds / Whole::TICK) - 1, o.whole += n >= T - 1, o.stands += n == T + 60, o.got += std::min(1.0, n / (T - 1.0)) / 12;
            }
            return o;
        };
        const auto shakes = [&](const char *when) -> double // How suddenly parts of the body change their turning, beside the recording. The head by itself. And after a fall
        {
            Whole &b = one;
            std::vector<float> does = calm;
            double all[3][3]{};
            const auto adds = [&](int to, const Rig &now, const Rig &was) { double sum = 0; for (size_t p = 0; p < static_cast<size_t>(P); ++p) sum += dot(now.parts[p].spin - was.parts[p].spin, now.parts[p].spin - was.parts[p].spin) / P; const Vec3 h = now.parts[static_cast<size_t>(headed)].spin - was.parts[static_cast<size_t>(headed)].spin; all[to][0] += sum, all[to][1] += dot(h, h), ++all[to][2]; };
            for (int t = 0; t + 1 < T; ++t) adds(0, start[static_cast<size_t>(t + 1)].rig, start[static_cast<size_t>(t)].rig);
            for (int i = 0; i < 12; ++i)
            {
                std::mt19937 r{static_cast<uint32_t>(i + 5)};
                again(b, start[0]), shoved(b, r, 0.2);
                bool lies = false;
                for (int n = 0; n < (ROUND ? 300 : T + 30); ++n) { const int at = ROUND ? n % T : std::min(n, T - 1); lies |= fallen(b, at); const Rig was = b.rig(); answer(feels(b, at), ROUND ? at : std::min(at, T - 2), does), b.act(does.data()), adds(lies ? 2 : 1, b.rig(), was); }
            }
            // And the recording's own head, which nobody had to hold up
            const auto film = one.shown(Whole::TICK);
            double own = 0;
            int many = 0;
            const auto turns_ = [&](size_t t) { const size_t h = static_cast<size_t>(headed); return turns::asVector(turns::straight(film[t + 1].turn[h] * back(film[t].turn[h]))) * 30; };
            for (size_t t = 0; t + 2 < film.size(); ++t) { const Vec3 d = turns_(t + 1) - turns_(t); own += dot(d, d), ++many; }
            const auto rms = [&](int a, int k) { return all[a][2] > 0 ? std::sqrt(all[a][k] / all[a][2]) : 0; };
            if (when) std::printf("  SHAKES %s: body %.2f (with the hand %.2f), head %.2f (%.2f, the recording %.2f), after a fall %.2f and %.2f\n", when, rms(1, 0), rms(0, 0), rms(1, 1), rms(0, 1), std::sqrt(own / std::max(1, many)), rms(2, 0), rms(2, 1));
            return rms(1, 0) + rms(1, 1);
        };
        // How many still walk after a step down
        const auto curbs = [&](int many, int first)
        {
            std::atomic<int> some{0}, up{0};
            std::vector<std::thread> crew;
            for (int h = 0; h < hands; ++h) crew.emplace_back([&, h]
            {
                Whole &b = *bodies[static_cast<size_t>(h)];
                std::vector<float> does = calm;
                for (int i; (i = some++) < many;)
                {
                    std::mt19937 r{static_cast<uint32_t>(first + i * 31)};
                    const int from = i * 11 % T;
                    again(b, start[static_cast<size_t>(from)]), shoved(b, r, 0.3), curb(b, r, 6, 14);
                    int n = 0;
                    for (; n < 190 && b.rig().parts[0].at.y >= high[static_cast<size_t>((from + n) % T)] - 4.5 - CURBS; ++n) answer(feels(b, (from + n) % T), (from + n) % T, does), b.act(does.data());
                    up += n == 190;
                }
            });
            for (auto &c : crew) c.join();
            return static_cast<double>(up) / many;
        };
        if (CURBS > 0 && ROUND) std::printf("  CURBS before: %.0f%% of 600 still walk\n", 100 * curbs(600, 5000000)), std::fflush(stdout);
        const auto good = [&] { const double calmly = shakes(nullptr) / 2; return ROUND ? exam(1) + exam(3) - calmly + (CURBS > 0 ? 20 * curbs(80, 700000) : 0) : -calmly + [&] { const Begun a = begins(0.2), c = begins(1); return 10 * (a.got + c.got) + (a.stands + c.stands) / 6.0 - (a.leans + c.leans) / 60; }(); }; // What is done once counts from its beginning only
        const auto films = [&](const char *to) // As they were in every thirtieth of a second, to be drawn: pushed after two seconds, and again after five
        {
            Whole &b = one;
            std::vector<float> does = calm;
            std::ofstream out{to, std::ios::binary};
            again(b, start[0]);
            for (int t = 0; t < static_cast<int>(env("FRAMES", 270)); ++t)
            {
                const std::vector<float> s = b.state();
                out.write(reinterpret_cast<const char *>(s.data()), static_cast<std::streamsize>(4 * s.size())), answer(feels(b, ROUND ? t % T : std::min(t, T - 1)), ROUND ? t % T : std::min(t, T - 2), does), b.act(does.data());
            }
        };
        if (const char *to = std::getenv("FILM")) films((std::string{to} + "-before").c_str());
        shakes("before");
        const auto t0 = std::chrono::steady_clock::now();
        std::printf("%s: walks for %.1f s (of 10), pushed %.1f, harder %.1f\n", l.name.c_str(), exam(0.2), exam(1), exam(3)), std::fflush(stdout);
        std::vector<Table> zz(static_cast<size_t>(T), Table{Z, Z}), zy(static_cast<size_t>(T), Table{Z, S});
        std::vector<Table> best = K;
        double most = good();
        for (int round = 0; round < ROUNDS; ++round)
        {
            for (Table &t : zz) for (double &x : t.v) x *= FALLS;
            for (Table &t : zy) for (double &x : t.v) x *= FALLS;
            // Half of all practice goes on from where they really get to by themselves, and not from where the hand would have had them
            struct Real { int first; Whole::Kept second; Vec3 place; double floor{0}; };
            std::vector<Real> real;
            if (ROUND && CURBS > 0)
            {
                std::mutex mine;
                std::atomic<int> some{0};
                std::vector<std::thread> all_;
                for (int h = 0; h < hands; ++h) all_.emplace_back([&, h]
                {
                    Whole &b = *bodies[static_cast<size_t>(h)];
                    std::vector<float> does = calm;
                    for (int i; (i = some++) < 90;)
                    {
                        std::mt19937 r{static_cast<uint32_t>(round * 991 + i)};
                        const int from = i * 7 % T;
                        again(b, start[static_cast<size_t>(from)]), shoved(b, r, 0.3), curb(b, r, 3, 12);
                        for (int n = 0; n < 130; ++n)
                        {
                            const int at = (from + n) % T;
                            const auto x = feels(b, at);
                            if (!(b.rig().parts[0].at.y >= high[static_cast<size_t>(at)] - 4)) break;
                            if (n > 6) { Real k{at, b.keep(), {}, groundOf(b).floor}; const std::lock_guard lock{mine}; real.push_back(std::move(k)); }
                            answer(x, at, does), b.act(does.data());
                        }
                    }
                });
                for (auto &c : all_) c.join();
                std::shuffle(real.begin(), real.end(), std::mt19937{static_cast<uint32_t>(round)});
            }
            if (!ROUND && env("REAL", 0) > 0)
            {
                std::vector<float> does = calm;
                for (int i = 0; i < 40; ++i) { std::mt19937 r{static_cast<uint32_t>(round * 77 + i)}; again(one, start[0]), shoved(one, r, 0.3); for (int t = 0; t < T - 1 && !fallen(one, t); ++t) { const auto x = feels(one, t); if (t >= knows) real.push_back({t, one.keep(), placeOf(one)}); answer(x, t, does), one.act(does.data()); } }
                std::shuffle(real.begin(), real.end(), std::mt19937{static_cast<uint32_t>(round)});
            }
            std::vector<std::mutex> own(static_cast<size_t>(T));
            std::atomic<int> next{0};
            std::vector<std::thread> crew;
            for (int h = 0; h < hands; ++h)
                crew.emplace_back([&, h]
                {
                    Whole &b = *bodies[static_cast<size_t>(h)];
                    std::vector<float> does = calm;
                    std::vector<double> z(static_cast<size_t>(Z));
                    for (int i; (i = next++) < TRIES / 12;) // Wherever in the stride
                    {
                        std::mt19937 r{static_cast<uint32_t>(round * 1000003 + i)};
                        std::normal_distribution<double> n;
                        int at = i % T;
                        if (i % 2 && !real.empty()) at = real[static_cast<size_t>(i / 2) % real.size()].first, again(b, real[static_cast<size_t>(i / 2) % real.size()].second), placeOf(b) = real[static_cast<size_t>(i / 2) % real.size()].place, groundOf(b).floor = real[static_cast<size_t>(i / 2) % real.size()].floor; else { placeOf(b) = {}; if (knows && at < knows - 2) at = knows - 2 + at % (T - knows); again(b, start[static_cast<size_t>(at)]); }
                        shoved(b, r, std::abs(n(r)) * PUSH);
                        for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{n(r), n(r) * 0.3, n(r)} * (0.2 * PUSH), p.spin = p.spin + Vec3{n(r), n(r), n(r)} * (0.4 * PUSH);
                        std::vector<double> e(static_cast<size_t>(M), 0);
                        for (int j = 0; j < 12 && !fallen(b, at) && (ROUND || at < T - 1); ++j, at = after(at))
                        {
                            const std::vector<double> x = feels(b, at);
                            answer(x, at, does);
                            for (int m = 0; m < M; ++m) { auto &q = e[static_cast<size_t>(m)]; q = 0.5 * q + 0.87 * n(r); auto &d = does[static_cast<size_t>(m)]; d += static_cast<float>(dear(m) > 1e6 ? 0 : (round < ROUNDS / 2 ? DOES : DOES / 2) * q); }
                            b.act(does.data());
                            const std::vector<double> y = feels(b, after(at));
                            std::copy(x.begin(), x.end(), z.begin());
                            for (int m = 0; m < M; ++m) z[static_cast<size_t>(S + m)] = does[static_cast<size_t>(m)];
                            z.back() = 1;
                            double far = 0;
                            for (double q : y) far = std::max(far, std::abs(q));
                            if (far > FAR) break;
                            const std::lock_guard lock{own[static_cast<size_t>(at)]};
                            Table &A = zz[static_cast<size_t>(at)], &B = zy[static_cast<size_t>(at)];
                            for (int a = 0; a < Z; ++a) { const double w = z[static_cast<size_t>(a)]; if (w == 0) continue; double *__restrict p = A[a], *__restrict q = B[a]; for (int c = 0; c < Z; ++c) p[c] += w * z[static_cast<size_t>(c)]; for (int c = 0; c < S; ++c) q[c] += w * (y[static_cast<size_t>(c)] - x[static_cast<size_t>(c)]); }
                        }
                    }
                });
            for (auto &c : crew) c.join();
            double all = 0;
            for (const Table &t : zz) all += t[Z - 1][Z - 1];
            std::vector<Table> line(static_cast<size_t>(T));
            next = 0, crew.clear();
            for (int h = 0; h < hands; ++h)
                crew.emplace_back([&]
                {
                    for (int k; (k = next++) < T;)
                    {
                        Table A = zz[static_cast<size_t>(k)], B = zy[static_cast<size_t>(k)]; // The moments beside it are much like it
                        for (int o : {after(k), ROUND ? (k + T - 1) % T : std::max(0, k - 1)}) { for (size_t i = 0; i < A.v.size(); ++i) A.v[i] += 0.3 * zz[static_cast<size_t>(o)].v[i]; for (size_t i = 0; i < B.v.size(); ++i) B.v[i] += 0.3 * zy[static_cast<size_t>(o)].v[i]; }
                        for (int i = 0; i < Z; ++i) A[i][i] += 1e-5 * A[Z - 1][Z - 1] + 1e-9;
                        Table f = tipped(solved(A, B));
                        for (int i = 0; i < S; ++i) f[i][i] += 1;
                        line[static_cast<size_t>(k)] = std::move(f);
                    }
                });
            for (auto &c : crew) c.join();
            // What matters: where the hips are over the feet, how upright, how fast; and a little that joints are as they were
            const double SPEED = env("SPEED", 4); // How much it matters how fast they go. A hop needs its way forward
            const auto matters = [&](int i) { return i < 3 ? 10.0 : i < 6 ? 10.0 : i < 9 ? SPEED : i < 12 ? 2.0 : i < 12 + 6 * (P - 1) ? ((i - 12) % 6 < 3 ? 0.3 : 0.03) : 0.02; };
            const int N = S + 1;
            // What jolts: muscles that change their pull at once, joints that change their speed at once, and a head that isn't held still
            const auto jolts = [&](const Table &a, const Table &b, Table &ja, Table &jb, int at)
            {
                ja = Table{2 * M + 6, N}, jb = Table{2 * M + 6, M};
                const auto adds = [&](int row, int of, double k, bool change) { for (int j = 0; j < N; ++j) ja[row][j] += k * (a[of][j] - (change && j == of ? 1 : 0)); for (int j = 0; j < M; ++j) jb[row][j] += k * b[of][j]; };
                for (int m = 0; m < M; ++m) adds(m, 12 + 6 * (P - 1) + m, CALM, true), adds(M + m, 12 + m / 3 * 6 + 3 + m % 3, JOLTS, true);
                // The head as it turns in the world: hips, and every joint from there up, each in the directions of what it hangs on
                const Rig &now = start[static_cast<size_t>(at)].rig, &next = start[static_cast<size_t>(after(at))].rig;
                for (int x = 0; x < 3; ++x)
                {
                    adds(2 * M + x, 3 + x, HEAD, false), adds(2 * M + 3 + x, 9 + x, HEAD * STILL, true);
                    for (int q = headed; q > 0; q = above(q))
                        for (int c = 0; c < 3; ++c)
                        {
                            const Vec3 way = turned(now.parts[static_cast<size_t>(above(q))].turn, {c == 0 ? 1.0 : 0, c == 1 ? 1.0 : 0, c == 2 ? 1.0 : 0});
                            const double k = x == 0 ? way.x : x == 1 ? way.y : way.z;
                            adds(2 * M + x, 12 + 6 * (q - 1) + c, HEAD * k, false), adds(2 * M + 3 + x, 12 + 6 * (q - 1) + 3 + c, HEAD * STILL * k, true);
                        }
                    // Still in the world, not as shaky as it was with the hand
                    const Vec3 did = next.parts[static_cast<size_t>(headed)].spin - now.parts[static_cast<size_t>(headed)].spin;
                    ja[2 * M + 3 + x][S] += HEAD * STILL * 0.1 * (x == 0 ? did.x : x == 1 ? did.y : did.z);
                }
            };
            Table p{N, N};
            for (int i = 0; i < S; ++i) p[i][i] = matters(i);
            if (!ROUND) for (int i = 0; i < 12; ++i) p[i][i] *= env("ENDS", 1); // How they end matters more: whoever is about to fall when the motion stops hasn't done it
            for (int k = ROUND ? T * 5 : T - 1 + (env("HOLDS", 0) > 0 ? 150 : 0); k-- > 0;) // From far ahead back to now
            {
                const Table &f = line[static_cast<size_t>(ROUND ? k % T : std::min(k, T - 2))];
                Table a{N, N}, b{N, M};
                for (int i = 0; i < S; ++i) std::copy_n(f[i], S, a[i]), std::copy_n(f[i] + S, M, b[i]), a[i][S] = f[i][Z - 1];
                a[S][S] = 0.98;
                const Table bt = tipped(b), pa = times(p, a), pb = times(p, b);
                Table g = times(bt, pb), h = times(bt, pa);
                for (int i = 0; i < M; ++i) g[i][i] += COSTS * (!ROUND && k >= lands - 2 ? RELAX : 1) * dear(i) * (level(static_cast<size_t>(i / 3 + 1)) == 1 ? 1 + NUMB * numb[static_cast<size_t>(ROUND ? k % T : std::min(k, T - 1))] : 1);
                Table ja, jb;
                jolts(a, b, ja, jb, ROUND ? k % T : std::min(k, T - 1));
                { const Table t = tipped(jb), u = times(t, jb), w = times(t, ja); for (size_t i = 0; i < g.v.size(); ++i) g.v[i] += u.v[i]; for (size_t i = 0; i < h.v.size(); ++i) h.v[i] += w.v[i]; }
                Table k_ = solved(g, h);
                for (double &x : k_.v) x = -x;
                Table n1 = times(tipped(a), pa);
                { const Table u = times(tipped(ja), ja); for (size_t i = 0; i < n1.v.size(); ++i) n1.v[i] += u.v[i]; }
                const Table n2 = times(tipped(h), k_);
                for (int i = 0; i < N; ++i) for (int j = 0; j <= i; ++j) p[i][j] = p[j][i] = (n1[i][j] + n1[j][i] + n2[i][j] + n2[j][i]) / 2 + (i == j && i < S ? matters(i) : 0);
                if (k >= knows && k < (ROUND ? T : T - 1)) K[static_cast<size_t>(k)] = k_;
            }
            const double now = good();
            if (now > most) most = now, best = K;
            std::printf("  round %d: from %.0f moments. Goes on %.1f of 10, pushed %.1f, harder %.1f. Counts %.1f. %.0f s\n", round + 1, all, exam(0.2), exam(1), exam(3), now, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()), std::fflush(stdout);
        }
        K = best;
        if (CURBS > 0 && ROUND) std::printf("  CURBS after: %.0f%% of 600 still walk\n", 100 * curbs(600, 5000000));
        if (std::getenv("LANDS")) // What feet, knees, hips, back and arms do about it, and how the hips go on
        {
            Whole &b = one;
            std::vector<float> does = calm;
            again(b, start[0]);
            for (int t = 0; t < T; ++t)
            {
                const std::vector<double> x = feels(b, t);
                answer(x, std::min(t, T - 2), does);
                double kinds[5]{};
                for (int m = 0; m < M; ++m) { const std::string &n = b.name(static_cast<size_t>(m / 3 + 1)); double &q = kinds[n.starts_with("toes") || n.starts_with("foot") ? 0 : n.starts_with("shin") ? 1 : n.starts_with("thigh") ? 2 : n == "belly" || n == "spine" || n == "chest" ? 3 : 4]; q = std::max(q, 57.3 * std::abs(does[static_cast<size_t>(m)])); }
                const Vec3 v = b.rig().parts[0].speed, w = start[static_cast<size_t>(t)].rig.parts[0].speed;
                if (t % 2 == 0 && t > T / 3) std::printf("   %.2f s: hips go %5.1f %5.1f %5.1f (should %5.1f %5.1f %5.1f), tilt %4.0f %4.0f, over feet %5.2f %5.2f; corrects feet %3.0f knees %3.0f hips %3.0f back %3.0f arms+head %3.0f\n", t / 30.0, v.x, v.y, v.z, w.x, w.y, w.z, 57.3 * x[3], 57.3 * x[5], x[0] / .3, x[1] / .3, kinds[0], kinds[1], kinds[2], kinds[3], kinds[4]);
                b.act(does.data());
            }
        }
        shakes("after");
        if (env("QUICK", 0) == 0) std::printf("  best: walks for %.1f s, pushed %.1f, harder %.1f, hard %.1f\n", exam(0.2), exam(1), exam(3), exam(5));
        if (const char *to = std::getenv("FILM")) films((std::string{to} + "-after").c_str());
        { // For a minute, from everywhere in the stride
            int stay = 0;
            double far = 0, lasts = 0;
            Whole &b = one;
            std::vector<float> does = calm;
            if (ROUND) for (int i = 0; i < 12; ++i)
            {
                const int from = i * T / 12;
                again(b, start[static_cast<size_t>(from)]);
                const Vec3 at = b.rig().parts[0].at;
                int n = 0;
                for (; n < 1800 && !fallen(b, (from + n) % T); ++n) answer(feels(b, (from + n) % T), (from + n) % T, does), b.act(does.data());
                stay += n == 1800, lasts += n / 30.0 / 12, far += std::hypot(b.rig().parts[0].at.x - at.x, b.rig().parts[0].at.z - at.z) / 12;
            }
            if (!ROUND) { const auto [whole, got, stands, leans, recorded] = begins(0.2); std::printf("  AS LONG AS THE RECORDING: %d of 12\n", recorded); std::printf("  FROM THE BEGINNING: %d of 12 do all of it, %.0f%% on average, %d still up two seconds later, hips tilt %.0f degrees more than they should at most\n", whole, 100 * got, stands, leans); }
            if (ROUND) std::printf("  A MINUTE: %d of 12 walk all of it, %.1f s and %.0f steps' length on average\n", stay, lasts, far);
        }
        // Surprise reaches the reflexes. They walk, and somewhere the ground goes down by a little that nobody told them of. How surprised they are says when
        // something happens and how much of it. What it is, they find by trying: how joints bend, how tense they are and how much they balance (REFLEX=<rounds>)
        if (ROUND && std::getenv("REFLEX"))
        {
            constexpr size_t WAYS = 11;
            using Reflex = std::array<double, WAYS>; // Thighs, knees, ankles, upper arms (3), elbows, belly, how tense, how much more they balance, how long it lasts
            const char *names[WAYS]{"thighs", "knees", "ankles", "arms x", "arms y", "arms z", "elbows", "belly", "tense", "balance", "lasts"};
            const double DEEP = env("DEEP", 1), LEAST = env("LEAST", 0.4), LONG = env("LONG", 5);
            Expectation usual;
            std::ofstream *filming = nullptr;
            struct Went { double lasts{0}, head{0}, surprise{0}; bool up{false}; };
            // touch: they learn how high the ground is from what their feet stand on, and not only from how it was where they practised
            const auto walks = [&](Whole &b, int i, bool drops, bool touch, const Reflex *reflex, Expectation *learns) -> Went
            {
                std::mt19937 r{static_cast<uint32_t>(i * 7919 + 13)};
                std::uniform_real_distribution<double> u{0, 1};
                const int from = static_cast<int>(u(r) * T) % T;
                again(b, start[static_cast<size_t>(from)]), shoved(b, r, 0.3);
                const Vec3 o = b.rig().parts[0].at, on = start[static_cast<size_t>(T - 1)].rig.parts[0].at - start[0].rig.parts[0].at;
                const double far = 8 + 14 * u(r), deep = LEAST + (DEEP - LEAST) * u(r), l_ = std::hypot(on.x, on.z), wx = on.x / l_, wz = on.z / l_;
                if (filming) std::printf("CURB %.4f %.4f %.4f %.4f\n", o.x * wx + o.z * wz + far, deep, wx, wz);
                if (drops) b.rig().ground = [=](double x, double z) { return (x - o.x) * wx + (z - o.z) * wz > far ? -deep : 0.0; };
                std::vector<float> does = calm;
                Inner in;
                b.feels(in);
                double floor = 0, fires = 0;
                Went w;
                const int most = static_cast<int>(LONG * 30) + static_cast<int>(far / 9 * 30);
                int n = 0, since = -1;
                for (; n < most; ++n)
                {
                    const int at = (from + n) % T;
                    const Vec3 h = b.rig().parts[0].at;
                    if (since < 0 && (h.x - o.x) * wx + (h.z - o.z) * wz > far - 2) since = n;
                    if (!(h.y >= high[static_cast<size_t>(at)] - 4.5 - (drops ? deep : 0))) break;
                    if (touch && !(CURBS > 0)) { double low = 1e9; for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; low = std::min(low, b.rig().ground((q.at + turned(q.turn, c.at - q.center)).x, (q.at + turned(q.turn, c.at - q.center)).z)); } if (low < 1e8) floor += (low - floor) * 0.3; }
                    std::vector<double> x = feels(b, at);
                    x[2] -= 0.3 * floor; // How high the hips are
                    answer(x, at, does);
                    for (size_t k = static_cast<size_t>(M); k < does.size(); ++k) does[k] = 0;
                    if (reflex && fires > 0.01)
                    {
                        const Reflex &f = *reflex;
                        for (int p = 1; p < P; ++p)
                        {
                            const std::string &name = b.name(static_cast<size_t>(p));
                            const double side = name.ends_with(".r") ? -1 : 1;
                            float *d = does.data() + 3 * (p - 1);
                            const auto add = [&](double x_, double y_, double z_) { d[0] = static_cast<float>(d[0] * (1 + fires * f[9]) + fires * x_), d[1] = static_cast<float>(d[1] * (1 + fires * f[9]) + fires * y_), d[2] = static_cast<float>(d[2] * (1 + fires * f[9]) + fires * z_); };
                            if (name.starts_with("thigh")) add(0, 0, f[0]); else if (name.starts_with("shin")) add(0, 0, f[1]); else if (name.starts_with("foot")) add(0, 0, f[2]);
                            else if (name.starts_with("upperarm")) add(side * f[3], side * f[4], f[5]); else if (name.starts_with("forearm")) add(0, 0, f[6]); else if (name == "belly") add(0, 0, f[7]); else add(0, 0, 0);
                        }
                        for (size_t k = static_cast<size_t>(M); k < static_cast<size_t>(M + Whole::LIMBS); ++k) does[k] = static_cast<float>(fires * f[8]);
                    }
                    if (filming) { const std::vector<float> st = b.state(); filming->write(reinterpret_cast<const char *>(st.data()), static_cast<std::streamsize>(4 * st.size())); const float g = static_cast<float>(b.rig().ground(h.x, h.z)); (void)g; }
                    b.act(does.data()), b.feels(in);
                    w.head = std::max(w.head, b.hits()[static_cast<size_t>(headed)]);
                    if (learns) learns->learns(static_cast<size_t>(at), in);
                    else if (!usual.many.empty())
                    {
                        const double a = Expectation::all(usual.surprises(static_cast<size_t>(at), in));
                        w.surprise = std::max(w.surprise, a);
                        const double now = std::clamp((a - 2) / 3, 0.0, 1.0); // Below 2 nothing happens. From 5 on, all of it
                        fires = std::max(now, fires * std::exp(-Whole::TICK / std::max(0.05, reflex ? 0.4 + (*reflex)[10] : 0.4)));
                    }
                }
                w.up = n == most, w.lasts = since < 0 ? 0 : (n - since) / 30.0;
                if (!w.up) for (int k = 0; k < 25; ++k) { if (filming) { const std::vector<float> st = b.state(); filming->write(reinterpret_cast<const char *>(st.data()), static_cast<std::streamsize>(4 * st.size())); } b.act(calm.data()), w.head = std::max(w.head, b.hits()[static_cast<size_t>(headed)]); }
                b.rig().ground = [](double, double) { return 0.0; };
                return w;
            };
            for (int i = 0; i < 80; ++i) walks(one, 100000 + i, false, false, nullptr, &usual);
            struct All { double up{0}, lasts{0}, head{0}, surprise{0}, good{0}; };
            const auto many = [&](int first, int n, bool drops, bool touch, const Reflex *reflex)
            {
                std::atomic<int> next{0};
                std::vector<Went> got(static_cast<size_t>(n));
                std::vector<std::thread> crew;
                for (int h = 0; h < hands; ++h) crew.emplace_back([&, h] { for (int i; (i = next++) < n;) got[static_cast<size_t>(i)] = walks(*bodies[static_cast<size_t>(h)], first + i, drops, touch, reflex, nullptr); });
                for (auto &c : crew) c.join();
                All a;
                for (const Went &w : got) a.up += 100.0 * w.up / n, a.lasts += w.lasts / n, a.head += w.head / n, a.surprise += w.surprise / n, a.good += (2 * w.up + w.lasts / LONG - 0.01 * w.head) / n;
                return a;
            };
            const auto tells = [&](const char *what, const All &a) { std::printf("  %-46s %3.0f%% still walk %.0f s later, up for %.1f s, head hits at %4.1f, surprise %.1f\n", what, a.up, LONG, a.lasts, a.head, a.surprise), std::fflush(stdout); };
            const int TESTS = static_cast<int>(env("TESTS", 200));
            tells("level ground", many(900000, 40, false, false, nullptr));
            tells("a drop, as they are", many(900000, TESTS, true, false, nullptr));
            tells("a drop, feet tell how high the ground is", many(900000, TESTS, true, true, nullptr));
            Reflex mean{}, wide{0.3, 0.3, 0.3, 0.5, 0.5, 0.5, 0.5, 0.2, 1, 0.4, 0.3};
            if (const char *is = std::getenv("REFLEX_IS")) { std::istringstream in{is}; for (double &v : mean) in >> v; }
            std::mt19937 r{5};
            std::normal_distribution<double> n;
            for (int round = 0; round < static_cast<int>(env("REFLEX", 12)); ++round)
            {
                std::vector<std::pair<double, Reflex>> tried;
                for (int c = 0; c < 24; ++c)
                {
                    Reflex f = mean;
                    if (c) for (size_t k = 0; k < WAYS; ++k) f[k] += wide[k] * n(r);
                    tried.push_back({many(1000 * round, 48, true, true, &f).good, f});
                }
                std::sort(tried.begin(), tried.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
                for (size_t k = 0; k < WAYS; ++k) { double m = 0, v = 0; for (int c = 0; c < 6; ++c) m += tried[static_cast<size_t>(c)].second[k] / 6; for (int c = 0; c < 6; ++c) v += std::pow(tried[static_cast<size_t>(c)].second[k] - m, 2) / 6; mean[k] = m, wide[k] = 0.3 * wide[k] + 0.7 * std::sqrt(v) + 0.01; }
                std::printf("   round %d: best %.2f, middle %.2f\n", round + 1, tried[0].first, tried[12].first), std::fflush(stdout);
            }
            tells("a drop, with the reflex they found", many(900000, TESTS, true, true, &mean));
            if (env("AGAIN", 0) > 0)
            {
                const int more = static_cast<int>(env("AGAIN", 0));
                tells("NEW DROPS, as they were", many(2000000, more, true, false, nullptr));
                tells("NEW DROPS, feet tell how high the ground is", many(2000000, more, true, true, nullptr));
                tells("NEW DROPS, with the reflex too", many(2000000, more, true, true, &mean));
                Reflex half = mean;
                for (size_t k : {0, 1, 2, 3, 4, 5, 6, 7}) half[k] = 0;
                tells("NEW DROPS, only tense and calmer", many(2000000, more, true, true, &half));
                if (const char *to = std::getenv("FILM"))
                    for (int i = 2000000; i < 2000200; ++i)
                    {
                        const Went a = walks(one, i, true, false, nullptr, nullptr), c = walks(one, i, true, true, &mean, nullptr);
                        static int shown = 0;
                        if (shown == 0 ? a.up || !c.up || a.surprise < 5 || a.lasts > 2.5 : a.up || c.up || c.surprise < 5 || c.lasts > 3) continue;
                        const std::string to_ = std::string{to} + (shown ? "2" : "1");
                        std::ofstream x{to_ + "-was", std::ios::binary}, y{to_ + "-is", std::ios::binary};
                        filming = &x, walks(one, i, true, false, nullptr, nullptr), filming = &y, walks(one, i, true, true, &mean, nullptr), filming = nullptr;
                        std::printf("  filmed %d, fell after %.1f s\n", i, a.lasts);
                        if (++shown == 2) break;
                    }
            }
            tells("level ground, with it", many(900000, 40, false, true, &mean));
            std::printf("  THE REFLEX:");
            for (size_t k = 0; k < WAYS; ++k) std::printf(" %s %.2f", names[k], mean[k]);
            std::puts("");
        }
        // What it feels like, and what they expect it to feel like (VoxInner.hpp)
        if (const char *to = std::getenv("SENSES"))
        {
            Whole &b = one;
            std::vector<float> does = calm;
            const int all = ROUND ? T * 4 : static_cast<int>(l.motion.seconds / Whole::TICK);
            double off[4]{}, top[4]{};
            int many = 0;
            const auto degrees = [](Vec3 a, Vec3 b_) { return 57.3 * std::acos(std::clamp(dot(a, b_) / std::max(1e-9, length(a) * length(b_)), -1.0, 1.0)); };
            // lives: does it, and tells what is felt in each moment. drops: the ground is lower than it was from then on
            // For nerves that learn to expect: what is felt, what muscles are told, where the motion pulls the joints; then what is felt next, what the table says, and which try and moment it was
            std::ofstream rows;
            if (const char *r = std::getenv("ROWS")) rows.open(r, std::ios::binary);
            const Expectation *table = nullptr;
            const auto lives = [&](int i, double sways, int drops, auto &&tells)
            {
                std::mt19937 r{static_cast<uint32_t>(i + 500)};
                again(b, start[0]), shoved(b, r, sways);
                Inner in;
                b.feels(in);
                for (int n = 0; n < all; ++n)
                {
                    const int at = ROUND ? n % T : std::min(n, T - 1);
                    if (n == drops) b.rig().ground = [](double, double) { return -1.0; };
                    if (fallen(b, at)) break;
                    answer(feels(b, at), ROUND ? at : std::min(at, T - 2), does);
                    std::vector<float> row;
                    if (rows && table)
                    {
                        row.assign(in.feels.begin(), in.feels.end()), row.insert(row.end(), does.begin(), does.begin() + M);
                        for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const Vec3 v = turns::asVector(turns::straight(start[static_cast<size_t>(at)].pulls[p])); for (double q : {v.x, v.y, v.z}) row.push_back(static_cast<float>(q)); }
                    }
                    b.act(does.data()), b.feels(in);
                    if (rows && table)
                    {
                        const size_t k = static_cast<size_t>(ROUND ? at : n);
                        row.insert(row.end(), in.feels.begin(), in.feels.end());
                        for (size_t q = 0; q < Inner::MANY; ++q) row.push_back(static_cast<float>(table->sum[k][q] / table->many[k]));
                        row.push_back(static_cast<float>(drops >= 0 ? -i : i)), row.push_back(static_cast<float>(n));
                        rows.write(reinterpret_cast<const char *>(row.data()), static_cast<std::streamsize>(4 * row.size()));
                    }
                    tells(n, at, in);
                }
                b.rig().ground = [](double, double) { return 0.0; };
            };
            Expectation usual, still;
            for (int i = 0; i < 60; ++i) lives(i, 0.3, -1, [&](int n, int at, const Inner &in)
            {
                usual.learns(static_cast<size_t>(ROUND ? at : n), in);
                if (!ROUND && n < 8) still.learns(0, in), still.learns(1, in);
                Vec3 up{0, 1, 0};
                size_t h = static_cast<size_t>(headed), c = 0;
                for (int p = 0; p < P; ++p) if (b.name(static_cast<size_t>(p)) == "chest") c = static_cast<size_t>(p);
                const Quat head = turns::straight(b.rig().parts[h].turn * b.facing()), chest = turns::straight(b.rig().parts[c].turn * b.facing());
                const auto v = [&](size_t k) { return Vec3{in.feels[k], in.feels[k + 1], in.feels[k + 2]}; };
                const double is[4]{degrees(v(0), turned(back(head), up)), degrees(v(6), turned(back(head), up)), degrees(v(12), turned(back(chest), up)), degrees(v(15), turned(back(chest), up))};
                for (int k = 0; k < 4; ++k) off[k] += is[k], top[k] = std::max(top[k], is[k]);
                ++many;
            });
            std::printf("  UP in the head: stones alone %.0f degrees wrong (%.0f at most), with rings and time %.1f (%.0f). In the trunk: pull alone %.0f (%.0f), through the neck %.1f (%.0f)\n", off[0] / many, top[0], off[1] / many, top[1], off[2] / many, top[2], off[3] / many, top[3]);
            table = &usual;
            if (rows) { for (int i = 200; i < 200 + static_cast<int>(env("LIVES", 400)); ++i) lives(i, 0.6, -1, [](int, int, const Inner &) {}); }
            std::ofstream out{to};
            const auto tale = [&](const char *name, const Expectation &e, double sways, int drops, bool frozen)
            {
                double sum = 0, most = 0;
                int n_ = 0, when = 0;
                for (int i = 100; i < 112; ++i) lives(i, sways, drops, [&](int n, int at, const Inner &in)
                {
                    const auto s = e.surprises(frozen ? 0 : static_cast<size_t>(ROUND ? at : n), in);
                    const double a = Expectation::all(s);
                    if (i == 100) { static std::ofstream film; if (!n) film = std::ofstream{std::string{to} + '-' + name, std::ios::binary}; const std::vector<float> st = b.state(); film.write(reinterpret_cast<const char *>(st.data()), static_cast<std::streamsize>(4 * st.size())), film.flush(); out << name << ' ' << n << ' ' << a; for (float f : in.feels) out << ' ' << f; for (double q : s) out << ' ' << q; out << '\n'; }
                    sum += a, ++n_;
                    if (a > most) most = a, when = n;
                });
                std::printf("  SURPRISE %-32s %.1f on average, %.1f at most (at %.2f s)\n", name, sum / n_, most, when / 30.0);
            };
            tale("what_they_always_do", usual, 0.3, -1, false);
            if (!ROUND) tale("a_hop_while_expecting_to_stand", still, 0.3, -1, true);
            for (int d : ROUND ? std::vector<int>{T + T / 2} : std::vector<int>{45}) tale("ground_a_hand_lower", usual, 0.3, d, false);
        }
        if (!ROUND && env("TOUCH", 0) > 0) // How they come down, next to how they should: the whole weight of them, from the middle of the feet
        {
            const auto whole = [&](const Rig &r, Vec3 &at, Vec3 &goes, Vec3 &feet) { double all = 0; at = goes = feet = {}; for (size_t p = 0; p < static_cast<size_t>(P); ++p) { const double m = 1 / r.parts[p].lighter; at = at + r.parts[p].at * m, goes = goes + r.parts[p].speed * m, all += m; if (one.name(p).starts_with("foot")) feet = feet + r.parts[p].at * 0.5; } at = at * (1 / all), goes = goes * (1 / all); };
            const auto film = one.shown(Whole::TICK);
            std::vector<float> does = calm;
            std::vector<std::array<double, 4>> is(static_cast<size_t>(T));
            std::vector<int> many(static_cast<size_t>(T), 0);
            for (int i = 0; i < 12; ++i)
            {
                std::mt19937 r{static_cast<uint32_t>(i + 5)};
                again(one, start[0]), shoved(one, r, 0.2);
                for (int n = 0; n < T && !fallen(one, n); ++n) { Vec3 a, g, f; whole(one.rig(), a, g, f); auto &q = is[static_cast<size_t>(n)]; q[0] += a.x - f.x, q[1] += g.x, q[2] += a.z - f.z, q[3] += a.y, ++many[static_cast<size_t>(n)]; answer(feels(one, n), std::min(n, T - 2), does), one.act(does.data()); }
            }
            for (int t = flies - 4; t < static_cast<int>(l.motion.seconds * 30) && t < T; t += 3)
            {
                Vec3 a, f, a2; double all = 0;
                const auto &m = film[std::min(film.size() - 1, static_cast<size_t>(t))], &m2 = film[std::min(film.size() - 1, static_cast<size_t>(t + 1))];
                for (size_t p = 0; p < static_cast<size_t>(P); ++p) { const double w = 1 / one.rig().parts[p].lighter; a = a + m.at[p] * w, a2 = a2 + m2.at[p] * w, all += w; if (one.name(p).starts_with("foot")) f = f + m.at[p] * 0.5; }
                a = a * (1 / all), a2 = a2 * (1 / all);
                const double n = std::max(1, many[static_cast<size_t>(t)]);
                const auto &q = is[static_cast<size_t>(t)];
                std::printf("  TOUCH %.2f s: weight ahead of ankles %5.2f (recording %5.2f), goes on at %5.1f (%5.1f), sideways %5.2f, high %.1f (%.1f), %d still up\n", t / 30.0, q[0] / n, a.x - f.x, q[1] / n, (a2.x - a.x) * 30, q[2] / n, q[3] / n, a.y, many[static_cast<size_t>(t)]);
            }
        }
        // From one thing they can do to the next: the balance of standing (still_whole.cpp, WHEN at the end of this motion) takes over, a little more in each moment
        if (const char *with = std::getenv("STANDS"); with && !ROUND)
        {
            Whole &b = one;
            b.place(0, 0, 0, l.motion.seconds), b.waits(true), b.within(true), b.guide({}, 0.1);
            for (int t = 0; t < 150; ++t) b.act(calm.data());
            b.guide({}, 0);
            const Whole::Kept rest = b.keep();
            const std::vector<float> rests = b.state();
            b.waits(false);
            Table k{M, S + 1};
            std::ifstream{with, std::ios::binary}.read(reinterpret_cast<char *>(k.v.data()), static_cast<std::streamsize>(8 * k.v.size()));
            const auto off = [&]
            {
                std::vector<double> x = b.differs(rests);
                x.erase(x.begin()), x.erase(x.begin() + 1), x.insert(x.begin(), {0.0, 0.0});
                const Whole::Kept is = b.keep();
                for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const Vec3 v = turns::asVector(turns::straight(back(rest.pulls[p]) * is.pulls[p])); x.push_back(v.x), x.push_back(v.y), x.push_back(v.z); }
                Vec3 mid, was;
                for (size_t p = 0; p < static_cast<size_t>(P); ++p) if (b.name(p).starts_with("foot")) mid = mid + b.rig().parts[p].at * 0.5, was = was + rest.rig.parts[p].at * 0.5;
                const Vec3 d = (b.rig().parts[0].at - mid) - (rest.rig.parts[0].at - was);
                x[0] = d.x * 0.3, x[1] = d.z * 0.3;
                return x;
            };
            const auto goes = [&](int i, double from, double merge, std::ofstream *film)
            {
                std::mt19937 r{static_cast<uint32_t>(i + 5)};
                again(b, start[0]), shoved(b, r, 0.2);
                std::vector<float> does = calm;
                int n = 0;
                for (; n < static_cast<int>(env("UNTIL", 240)) && b.rig().parts[0].at.y > rest.rig.parts[0].at.y - (n > T - 20 ? 3.5 : 7); ++n)
                {
                    if (film) { const std::vector<float> s = b.state(); film->write(reinterpret_cast<const char *>(s.data()), static_cast<std::streamsize>(4 * s.size())); }
                    const double u = std::clamp((n / 30.0 - from) / merge, 0.0, 1.0), much = u * u * (3 - 2 * u);
                    answer(feels(b, std::min(n, T - 1)), std::min(n, T - 2), does);
                    if (much > 0) { const std::vector<double> x = off(); for (int m = 0; m < M; ++m) { double v = k[m][S]; for (int q = 0; q < S; ++q) v += k[m][q] * x[static_cast<size_t>(q)]; does[static_cast<size_t>(m)] = static_cast<float>((1 - much) * does[static_cast<size_t>(m)] + much * std::clamp(v, -1.5, 1.5)); } }
                    b.act(does.data());
                }
                return n;
            };
            double top = -1, best_ = 0, long_ = 0;
            for (double merge : {0.05, 0.4, 0.8}) for (double from = 1.8; from < 2.75; from += 0.15) { int all = 0; double sum = 0; for (int i = 0; i < 12; ++i) { const int n = goes(i, from, merge, nullptr); all += n >= static_cast<int>(env("UNTIL", 240)), sum += n / 360.0; } std::printf("  HANDOVER from %.2f s, merging for %.2f: %d of 12 still stand at %.0f s, up for %.1f s\n", from, merge, all, env("UNTIL", 240) / 30, sum); if (all * 10 + sum > top) top = all * 10 + sum, best_ = from, long_ = merge; }
            if (const char *to = std::getenv("FILM")) { std::ofstream film{std::string{to} + "-handover", std::ios::binary}; int longest = 0, which = 0; for (int i = 0; i < 12; ++i) if (const int n = goes(i, best_, long_, nullptr); n > longest) longest = n, which = i; std::printf("  filmed the longest: %d moments\n", goes(which, best_, long_, &film)); }
        }
        if (count > 2) { std::ofstream out{args[2], std::ios::binary}; for (const Table &t : K) out.write(reinterpret_cast<const char *>(t.v.data()), static_cast<std::streamsize>(8 * t.v.size())); }
    }
}
