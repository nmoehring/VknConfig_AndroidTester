#include "known.hpp"
#include "course.hpp"
#include "muscles.hpp"
#include <atomic>
#include <mutex>
#include <thread>

// The lower brain: small nerves that get what is off, what the inner ear, the neck, the trunk and the soles feel, and how surprising that is. Nobody tells them which
// motion it is. They add to the balance that was worked out, and learn what to add by trying, on steps down that nobody told them of. brainstem_learn.py is the other half.
//   ./brainstem_whole tries <file to write> <nerves or none> <how much they try> <seed> <list hand answers>
//   ./brainstem_whole look <nerves or none> <list hand answers>                                          DEEP, TRIES, TESTS
// Grounds nobody told them of: 0 a step down, 1 a step up, 2 downhill, 3 uphill, 4 bumpy (up and down by a little, every stride or so). -1: any of them. 5: a whole course, -2: mostly that
static int GROUND = 0, LONG = 0; // LONG: how many thoughts they live, if they don't fall
static double groundAt(int kind, double d, double much, double wave) // d: how far beyond where it begins
{
    if (d <= 0) return 0;
    const double run = std::min(d, 25.0);
    if (kind == 0) return -much;
    if (kind == 1) return much * 0.5;
    if (kind == 2) return -run * 0.12 * much;
    if (kind == 3) return run * 0.12 * much;
    return 0.35 * much * std::sin(d * wave) * std::sin(d * wave * 0.37 + 1);
}
static constexpr int AFTER = 120; // Four seconds from the step on

static double ROUND_AND_ROUND = 0;
static double TURNS = 0; // Up to how many degrees a second they want to turn, one way or the other, and how long: chance has it

struct Spends { std::atomic<double> watts{0}; std::atomic<int> many{0}; };
struct Life
{
    Spends *spends{nullptr};
    Known &k;
    const Expectation &usual;
    bool alone{false}; // Without anything worked out beneath: what the nerves say is all there is
    std::vector<float> asks(const std::vector<double> &x, int at, const Inner &in) const
    {
        std::vector<float> o = k.asked(x, at);
        const auto s = usual.surprises(static_cast<size_t>(at), in);
        for (float f : in.feels) o.push_back(f);
        for (double q : s) o.push_back(static_cast<float>(std::clamp(q / 5, -3.0, 3.0)));
        return o;
    }
    const Muscles *own{nullptr}; // Whoever feels their muscles. Nerves from before just don't look at it
    const Nerves *base{nullptr}; // What they know already, and keep while something new is learned on top of it
    static std::vector<float> &worked() { thread_local std::vector<float> w; return w; } // What the tables say, for whoever is to copy them
    // acts: gets what they are asked and says what they add. tells: how it went, after each thought
    template <class Acts, class Tells> bool live(Whole &b, int i, double deep, Acts &&acts, Tells &&tells) const
    {
        std::mt19937 r{static_cast<uint32_t>(i) * 7919U + 13U};
        std::uniform_real_distribution<double> u{0, 1};
        const int T = k.T, from = static_cast<int>(u(r) * T) % T;
        b.returns(k.start[static_cast<size_t>(from)]), Known::sways(b, r, 0.3);
        const Vec3 o = b.rig().parts[0].at, on = k.start[static_cast<size_t>(T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
        const double l_ = std::hypot(on.x, on.z), wx = on.x / l_, wz = on.z / l_, far = 5 + 9 * u(r), low = deep * (0.4 + 0.6 * u(r));
        const int kind = GROUND == -2 ? i % 4 ? 5 : i / 4 % 5 : GROUND < 0 ? i % 5 : GROUND;
        const auto ways = std::make_shared<Course>(static_cast<uint32_t>(i) * 2654435761U + 1);
        const double wave = 0.5 + 0.8 * u(r);
        // The ground stays where it is when he turns, so he comes to a curb from any side. And he begins facing anywhere, where a course is level
        const auto world = std::make_shared<Lies>();
        double begins = 0;
        if (TURNS > 0 && kind == 5 && deep > 0)
        {
            for (begins = 20 + 60 * u(r);; begins += 1) { bool even = true; for (double q = -6; q < 6; q += 0.5) even &= std::abs(ways->high(begins + q) - ways->high(begins)) < 0.01; if (even) break; }
            world->round = 6.28318530718 * u(r);
            const Vec3 at = world->out(o);
            world->x = o.x - at.x, world->z = o.z - at.z;
        }
        const double h0 = kind == 5 ? ways->high(begins) : 0;
        const auto along = [=](double x, double z) { const Vec3 v = world->out({x, 0, z}); return (v.x - o.x) * wx + (v.z - o.z) * wz; };
        if (deep > 0) b.rig().ground = [=](double x, double z) { const double d = along(x, z); return kind == 5 ? ways->high(d + begins) - h0 : groundAt(kind, d - far, low, wave); };
        std::vector<float> does = k.calm;
        std::vector<float> &right = worked();
        std::vector<double> before, pulls;
        Inner in;
        b.feels(in);
        double floor = 0;
        int since = 0;
        std::vector<float> held;
        double want = 0, turning = 0;
        int goesFor = 0;
        for (int n = 0, at = from; n < (LONG ? LONG : 400) && since < (LONG ? LONG : kind == 5 && deep > 0 ? 2 * AFTER : AFTER); ++n, at = k.after(at))
        {
            const Vec3 h = b.rig().parts[0].at;
            since += along(h.x, h.z) > far - 2;
            double y = 1e9;
            for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; const Vec3 v = q.at + turned(q.turn, c.at - q.center); y = std::min(y, b.rig().ground(v.x, v.z)); }
            if (y < 1e8) floor += (y - floor) * 0.3;
            std::vector<double> x = k.feels(b, at);
            x[2] -= 0.3 * floor;
            k.answer(x, at, does);
            std::vector<float> asked = asks(x, at, in);
            if (own)
            {
                pulls = own->feels(b);
                const std::vector<double> gets = own->gets(pulls, before);
                std::vector<double> z(pulls.size(), 0);
                for (const auto &[range, felt] : std::array<std::pair<const Range *, const std::vector<double> *>, 2>{{{&own->pulls, &pulls}, {&own->asked, &gets}}})
                {
                    if (!before.empty()) range->surprise(at, *felt, &z);
                    static const bool DEAF = std::getenv("DEAF") != nullptr; // To see whether he uses it
                    for (double v : z) asked.push_back(DEAF ? 0.0F : static_cast<float>(std::clamp(v / 5, -3.0, 3.0)));
                }
            }
            if (base) { const std::vector<float> a = base->think(asked); std::copy(a.begin(), a.end(), does.begin()); }
            right = does;
            static const int EVERY = std::getenv("EVERY") ? std::atoi(std::getenv("EVERY")) : 1; // Thinks only every so often, and holds on to it in between
            if (n % EVERY == 0) held = acts(asked);
            const std::vector<float> &adds = held;
            if (alone) std::fill(does.begin(), does.begin() + k.M, 0.0F);
            double much = 0;
            for (int m = 0; m < k.M && !adds.empty(); ++m) does[static_cast<size_t>(m)] = std::clamp(does[static_cast<size_t>(m)] + adds[static_cast<size_t>(m)], -1.5F, 1.5F), much += adds[static_cast<size_t>(m)] * adds[static_cast<size_t>(m)] / k.M;
            if (own) before = Muscles::asks(k, x, pulls, does, at);
            const Rig was = b.rig();
            std::array<double, 3> burnt{};
            for (const auto &j : b.rig().joints) burnt[0] -= j.worked, burnt[1] -= j.slowed, burnt[2] -= j.held;
            b.act(does.data()), b.feels(in);
            for (const auto &j : b.rig().joints) burnt[0] += j.worked, burnt[1] += j.slowed, burnt[2] += j.held;
            // Watts for a kilogram: muscles turn about a quarter into work, braking and holding cost something too
            static const double ECON = std::getenv("ECON") ? std::atof(std::getenv("ECON")) : 0;
            static const double HOLDS_ = std::getenv("HOLDS") ? std::atof(std::getenv("HOLDS")) : 0.25;
            const double watts = (burnt[0] / 0.25 + burnt[1] / 1.2 + HOLDS_ * burnt[2]) / (b.rig().mass() * 13.7 * 13.7 * Whole::TICK);
            if (spends) // What it cost: work in W a kilogram, and how hard the head, the neck and the right shoulder pull
            {
                spends->watts += (burnt[0] + burnt[1]) / (b.rig().mass() * 13.7 * 13.7 * Whole::TICK), ++spends->many;
            }
            const bool falls = !(b.rig().parts[0].at.y >= k.high[static_cast<size_t>(k.after(at))] - 4 + (deep > 0 ? std::min(b.rig().ground(b.rig().parts[0].at.x, b.rig().parts[0].at.z), since > 0 && kind == 0 ? -low : 9.0) : 0));
            double off = 0, jolt = 0;
            for (int q = 0; q < 6; ++q) off += x[static_cast<size_t>(q)] * x[static_cast<size_t>(q)];
            for (size_t p = 0; p < static_cast<size_t>(k.P); ++p) { const Vec3 d = b.rig().parts[p].spin - was.parts[p].spin; jolt += dot(d, d) / k.P; }
            if (ROUND_AND_ROUND > 0 && n > 10) turning += ((i % 2 ? 1 : -1) * ROUND_AND_ROUND / 57.3 - turning) * 0.15, faces(b, in, *world, turning * Whole::TICK);
            if (TURNS > 0) { if (n == goesFor) goesFor = n + 15 + static_cast<int>(135 * u(r)), want = u(r) < 0.25 ? 0 : (2 * u(r) - 1) * TURNS / 57.3; if (n > 10) turning += (want - turning) * 0.15, faces(b, in, *world, turning * Whole::TICK); }
            tells(asked, adds, 1 - 0.6 * std::min(1.0, std::sqrt(off)) - 0.03 * std::min(9.0, jolt) - (ECON > 0 ? 0.05 : 0.5) * much - ECON * std::min(2.0, watts / 20), falls);
            if (falls) return false;
        }
        return true;
    }
};

int main(int count, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    const bool tries = std::string{args[1]} == "tries" || std::string{args[1]} == "copies";
    const int hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency())), first = tries ? 6 : 3;
    if (count < first + 3) return 1;
    Nerves nerves;
    const bool can = nerves.read(args[tries ? 3 : 2]);
    const Puppet who = Puppet::whole(3);
    Known k{who, lessonsOf(args[first])[0], std::atof(args[first + 1]), args[first + 2], hands};
    Expectation usual;
    const auto grows = [&](int from, int n, double deep, auto &&makes)
    {
        std::atomic<int> next{0};
        std::vector<std::thread> crew;
        for (int h = 0; h < hands; ++h) crew.emplace_back([&, h] { for (int i; (i = next++) < n;) makes(*k.bodies[static_cast<size_t>(h)], from + i, deep); });
        for (auto &c : crew) c.join();
    };
    { // What walking on level ground feels like
        std::vector<float> does = k.calm;
        Whole &b = *k.bodies[0];
        for (int i = 0; i < 60; ++i)
        {
            std::mt19937 r{static_cast<uint32_t>(i + 100)};
            const int from = i * 7 % k.T;
            b.returns(k.start[static_cast<size_t>(from)]), Known::sways(b, r, 0.3);
            Inner in;
            b.feels(in);
            for (int n = 0, at = from; n < 92; ++n, at = k.after(at)) { k.answer(k.feels(b, at), at, does), b.act(does.data()), b.feels(in); if (n > 3) usual.learns(static_cast<size_t>(k.after(at)), in); }
        }
    }
    if (const char *to = std::getenv("USUAL")) // What is usual, for whoever has no tables to find it out with
    {
        std::ofstream f{to, std::ios::binary};
        for (size_t m = 0; m < usual.many.size(); ++m) for (size_t q = 0; q < Inner::MANY; ++q) for (double v : {usual.sum[m][q] / usual.many[m], usual.square[m][q] / usual.many[m]}) { const float w = static_cast<float>(v); f.write(reinterpret_cast<const char *>(&w), 4); }
    }
    Nerves knows;
    const bool has = std::getenv("BASE") && knows.read(std::getenv("BASE"));
    static Spends spent;
    Muscles muscles;
    muscles.knows(*k.bodies[0]);
    const bool feels = std::getenv("MUSCLES") && muscles.reads(std::getenv("MUSCLES"));
    const Life life{&spent, k, usual, env("ALONE", 0) > 0, feels ? &muscles : nullptr, has ? &knows : nullptr};
    const double DEEP = env("DEEP", 1);
    GROUND = static_cast<int>(env("GROUND", 0)), TURNS = env("TURNS", 0);
    if (std::string{args[1]} == "copies") // <file to write> <pupil or none> <share the pupil does itself> <seed> <list hand answers>, TEACHER: nerves that add to the tables
    {
        Nerves teacher;
        const bool more = std::getenv("TEACHER") && teacher.read(std::getenv("TEACHER"));
        std::ofstream out{args[2], std::ios::binary};
        std::mutex own;
        const Life real{nullptr, k, usual, true, feels ? &muscles : nullptr, has ? &knows : nullptr};
        grows(std::atoi(args[5]) * 100000, static_cast<int>(env("TRIES", 300)), DEEP, [&](Whole &b, int i, double deep)
        {
            std::mt19937 r{static_cast<uint32_t>(i) + 77U};
            std::normal_distribution<float> g;
            const bool itself = can && static_cast<double>(r() % 1000) / 1000 < std::atof(args[4]);
            std::vector<float> rows;
            real.live(b, i, i % 6 == 0 ? 0 : deep, [&](const std::vector<float> &asked)
            {
                std::vector<float> right = Life::worked();
                right.resize(static_cast<size_t>(k.M));
                if (more) { const std::vector<float> a = teacher.think(asked); for (size_t m = 0; m < a.size(); ++m) right[m] = std::clamp(right[m] + a[m], -1.5F, 1.5F); }
                rows.insert(rows.end(), asked.begin(), asked.end()), rows.insert(rows.end(), right.begin(), right.end());
                std::vector<float> a = itself ? nerves.think(asked) : right;
                for (float &v : a) v += 0.03F * g(r);
                return a;
            }, [](const auto &, const auto &, double, bool) {});
            const std::lock_guard lock{own};
            out.write(reinterpret_cast<const char *>(rows.data()), static_cast<std::streamsize>(4 * rows.size()));
        });
        return 0;
    }
    if (tries)
    {
        LONG = static_cast<int>(env("LONG", 0));
        std::ofstream out{args[2], std::ios::binary};
        std::mutex own;
        const double much = std::atof(args[4]);
        std::atomic<int> up{0};
        const int n = static_cast<int>(env("TRIES", 200));
        grows(std::atoi(args[5]) * 100000, n, DEEP, [&](Whole &b, int i, double deep)
        {
            std::mt19937 r{static_cast<uint32_t>(i) + 77U};
            std::normal_distribution<float> g;
            std::vector<float> rows;
            const bool level = i % 8 == 0;
            const bool stays = life.live(b, i, level ? 0 : deep, [&](const std::vector<float> &asked) { std::vector<float> a = can ? nerves.think(asked) : std::vector<float>(static_cast<size_t>(k.M), 0); for (float &v : a) v += static_cast<float>(much) * g(r); return a; },
                [&](const std::vector<float> &asked, const std::vector<float> &adds, double good, bool falls) { rows.insert(rows.end(), asked.begin(), asked.end()), rows.insert(rows.end(), adds.begin(), adds.end()), rows.push_back(static_cast<float>(good)), rows.push_back(falls ? 1 : 0), rows.push_back(0); });
            if (!rows.empty()) rows.back() = 1; // The last of this try
            up += stays;
            const std::lock_guard lock{own};
            out.write(reinterpret_cast<const char *>(rows.data()), static_cast<std::streamsize>(4 * rows.size()));
        });
        std::printf("%d %d %d\n", static_cast<int>(k.asked(std::vector<double>(static_cast<size_t>(k.S), 0), 0).size() + 2 * Inner::MANY + (feels ? 2 * static_cast<size_t>(k.M) : 0)), k.M, 100 * up / n);
        return 0;
    }
    if (const char *to = std::getenv("FILM")) // Two steps that he falls from without these nerves, and doesn't with them
    {
        Whole &b = *k.bodies[0];
        int shown = 0;
        for (int i = 1500000000; shown < 2; ++i)
        {
            const double deep = shown ? 1.5 : 1.0;
            const auto none = [](const std::vector<float> &) { return std::vector<float>{}; };
            const auto with = [&](const std::vector<float> &asked) { return nerves.think(asked); };
            const auto quiet = [](const auto &, const auto &, double, bool) {};
            int lasted = 0;
            if (life.live(b, i, deep, none, [&](const auto &, const auto &, double, bool) { ++lasted; }) || lasted > 110 || !life.live(b, i, deep, with, quiet)) continue;
            ++shown;
            const std::string name = std::string{to} + std::to_string(shown);
            const auto films = [&](const char *kind, auto &&acts)
            {
                std::ofstream out{name + kind, std::ios::binary};
                const auto writes = [&] { const std::vector<float> st = b.state(); out.write(reinterpret_cast<const char *>(st.data()), static_cast<std::streamsize>(4 * st.size())); };
                if (!life.live(b, i, deep, acts, [&](const auto &, const auto &, double, bool) { writes(); })) for (int n = 0; n < 25; ++n) b.act(k.calm.data()), writes();
            };
            films("-was", none), films("-is", with);
            // Where the step was: as in Life::live
            std::mt19937 r{static_cast<uint32_t>(i) * 7919U + 13U};
            std::uniform_real_distribution<double> u{0, 1};
            const int from = static_cast<int>(u(r) * k.T) % k.T;
            b.returns(k.start[static_cast<size_t>(from)]), Known::sways(b, r, 0.3);
            const Vec3 o = b.rig().parts[0].at, on = k.start[static_cast<size_t>(k.T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
            const double l_ = std::hypot(on.x, on.z), wx = on.x / l_, wz = on.z / l_, far = 5 + 9 * u(r), low = deep * (0.4 + 0.6 * u(r));
            std::printf("CURB %.4f %.4f %.4f %.4f\n", o.x * wx + o.z * wz + far, low, wx, wz);
        }
        return 0;
    }
    if (env("TURNING", 0) > 0) // All the time the same way, on level ground
    {
        for (double t : {0.0, 10.0, 20.0, 40.0, 60.0, 90.0})
        {
            TURNS = 0, LONG = 300;
            std::atomic<int> up{0};
            const int n = static_cast<int>(env("TESTS", 60));
            ROUND_AND_ROUND = t;
            grows(1000000000, n, 0, [&](Whole &b, int i, double d) { up += life.live(b, i, d, [&](const std::vector<float> &asked) { return can ? nerves.think(asked) : std::vector<float>{}; }, [](const auto &, const auto &, double, bool) {}); });
            std::printf("  turning %3.0f degrees a second: %3.0f%% of %d walk on for ten seconds\n", t, 100.0 * up / n, n), std::fflush(stdout);
        }
        return 0;
    }
    if (GROUND == 5) // A minute each on courses they have never seen
    {
        LONG = 1800;
        const int fresh = static_cast<int>(env("FRESH", 1000000000)); // Other courses than those that the best were chosen by
        std::atomic<int> up{0}, lived{0};
        const int n = static_cast<int>(env("TESTS", 60));
        grows(fresh, n, 1, [&](Whole &b, int i, double d) { up += life.live(b, i, d, [&](const std::vector<float> &asked) { return can ? nerves.think(asked) : std::vector<float>{}; }, [&](const auto &, const auto &, double, bool) { ++lived; }); });
        std::printf("  %d of %d walk a whole minute of new courses. A fall every %.0f s. Work %.2f W/kg\n", static_cast<int>(up), n, lived / 30.0 / std::max(1, n - up), spent.watts / std::max(1, static_cast<int>(spent.many)));
        return 0;
    }
    if (GROUND < 0)
    {
        const char *names[]{"steps down, up to 7 cm", "steps up, up to 4 cm", "downhill, up to 12 in 100", "uphill, up to 12 in 100", "bumpy, up to 3 cm"};
        const int n = static_cast<int>(env("TESTS", 200));
        for (GROUND = 0; GROUND < 5; ++GROUND)
        {
            std::atomic<int> up{0};
            grows(1000000000, n, 1, [&](Whole &b, int i, double d) { up += life.live(b, i, d, [&](const std::vector<float> &asked) { return can ? nerves.think(asked) : std::vector<float>{}; }, [](const auto &, const auto &, double, bool) {}); });
            std::printf("  %-28s %3.0f%% of %d still walk four seconds later\n", names[GROUND], 100.0 * up / n, n), std::fflush(stdout);
        }
        return 0;
    }
    for (double deep : {0.0, 0.6, 1.0, 1.5})
    {
        std::atomic<int> up{0};
        const int n = static_cast<int>(env("TESTS", 400)) / (deep == 0 ? 4 : 1);
        grows(1000000000, n, deep, [&](Whole &b, int i, double d) { up += life.live(b, i, d, [&](const std::vector<float> &asked) { return can ? nerves.think(asked) : std::vector<float>{}; }, [](const auto &, const auto &, double, bool) {}); });
        std::printf("  down by up to %4.1f cm: %3.0f%% of %d still walk four seconds later\n", deep * 7.3, 100.0 * up / n, n), std::fflush(stdout);
    }
}
