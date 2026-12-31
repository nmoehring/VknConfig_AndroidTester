#include "known.hpp"
#include <atomic>
#include <mutex>
#include <thread>

// The lower brain: small nerves that get what is off, what the inner ear, the neck, the trunk and the soles feel, and how surprising that is. Nobody tells them which
// motion it is. They add to the balance that was worked out, and learn what to add by trying, on steps down that nobody told them of. brainstem_learn.py is the other half.
//   ./brainstem_whole tries <file to write> <nerves or none> <how much they try> <seed> <list hand answers>
//   ./brainstem_whole look <nerves or none> <list hand answers>                                          DEEP, TRIES, TESTS
static constexpr int AFTER = 120; // Four seconds from the step on

struct Life
{
    Known &k;
    const Expectation &usual;
    std::vector<float> asks(const std::vector<double> &x, int at, const Inner &in) const
    {
        std::vector<float> o = k.asked(x, at);
        const auto s = usual.surprises(static_cast<size_t>(at), in);
        for (float f : in.feels) o.push_back(f);
        for (double q : s) o.push_back(static_cast<float>(std::clamp(q / 5, -3.0, 3.0)));
        return o;
    }
    // acts: gets what they are asked and says what they add. tells: how it went, after each thought
    template <class Acts, class Tells> bool live(Whole &b, int i, double deep, Acts &&acts, Tells &&tells) const
    {
        std::mt19937 r{static_cast<uint32_t>(i) * 7919U + 13U};
        std::uniform_real_distribution<double> u{0, 1};
        const int T = k.T, from = static_cast<int>(u(r) * T) % T;
        b.returns(k.start[static_cast<size_t>(from)]), Known::sways(b, r, 0.3);
        const Vec3 o = b.rig().parts[0].at, on = k.start[static_cast<size_t>(T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
        const double l_ = std::hypot(on.x, on.z), wx = on.x / l_, wz = on.z / l_, far = 5 + 9 * u(r), low = deep * (0.4 + 0.6 * u(r));
        if (deep > 0) b.rig().ground = [=](double x, double z) { return (x - o.x) * wx + (z - o.z) * wz > far ? -low : 0.0; };
        std::vector<float> does = k.calm;
        Inner in;
        b.feels(in);
        double floor = 0;
        int since = 0;
        for (int n = 0, at = from; n < 400 && since < AFTER; ++n, at = k.after(at))
        {
            const Vec3 h = b.rig().parts[0].at;
            since += (h.x - o.x) * wx + (h.z - o.z) * wz > far - 2;
            double y = 1e9;
            for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; const Vec3 v = q.at + turned(q.turn, c.at - q.center); y = std::min(y, b.rig().ground(v.x, v.z)); }
            if (y < 1e8) floor += (y - floor) * 0.3;
            std::vector<double> x = k.feels(b, at);
            x[2] -= 0.3 * floor;
            k.answer(x, at, does);
            const std::vector<float> asked = asks(x, at, in);
            const std::vector<float> adds = acts(asked);
            double much = 0;
            for (int m = 0; m < k.M && !adds.empty(); ++m) does[static_cast<size_t>(m)] = std::clamp(does[static_cast<size_t>(m)] + adds[static_cast<size_t>(m)], -1.5F, 1.5F), much += adds[static_cast<size_t>(m)] * adds[static_cast<size_t>(m)] / k.M;
            const Rig was = b.rig();
            b.act(does.data()), b.feels(in);
            const bool falls = !(b.rig().parts[0].at.y >= k.high[static_cast<size_t>(k.after(at))] - 4 - (deep > 0 ? low * (since > 0) : 0));
            double off = 0, jolt = 0;
            for (int q = 0; q < 6; ++q) off += x[static_cast<size_t>(q)] * x[static_cast<size_t>(q)];
            for (size_t p = 0; p < static_cast<size_t>(k.P); ++p) { const Vec3 d = b.rig().parts[p].spin - was.parts[p].spin; jolt += dot(d, d) / k.P; }
            tells(asked, adds, 1 - 0.6 * std::min(1.0, std::sqrt(off)) - 0.03 * std::min(9.0, jolt) - 0.5 * much, falls);
            if (falls) return false;
        }
        return true;
    }
};

int main(int count, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    const bool tries = std::string{args[1]} == "tries";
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
    const Life life{k, usual};
    const double DEEP = env("DEEP", 1);
    if (tries)
    {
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
        std::printf("%d %d %d\n", static_cast<int>(k.asked(std::vector<double>(static_cast<size_t>(k.S), 0), 0).size() + 2 * Inner::MANY), k.M, 100 * up / n);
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
    for (double deep : {0.0, 0.6, 1.0, 1.5})
    {
        std::atomic<int> up{0};
        const int n = static_cast<int>(env("TESTS", 400)) / (deep == 0 ? 4 : 1);
        grows(1000000000, n, deep, [&](Whole &b, int i, double d) { up += life.live(b, i, d, [&](const std::vector<float> &asked) { return can ? nerves.think(asked) : std::vector<float>{}; }, [](const auto &, const auto &, double, bool) {}); });
        std::printf("  down by up to %4.1f cm: %3.0f%% of %d still walk four seconds later\n", deep * 7.3, 100.0 * up / n, n), std::fflush(stdout);
    }
}
