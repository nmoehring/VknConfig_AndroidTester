// The alarm: what wakes when several senses feel what doesn't belong to what he is doing, and may then do anything at all. Silent while all is as expected.
// Nobody is pushed. He stumbles by himself, over courses that are harder than he can walk, and what comes after is practised to the end: caught, or down with the hands first.
//   alarm look <nerves or none> <list> <hand> <answers>       BASE: nerves that walk. HARD: how much higher than usual curbs are. TURNS
//   alarm tries <rows> <nerves or none> <trembling> <seed> <list> <hand> <answers>
#include "course.hpp"
#include "alarm.hpp"
#include <atomic>
#include <mutex>
#include <thread>
struct Fall { bool down{false}; double head{0}, trunk{0}, hands{0}, hips{0}; int alarmed{0}, lived{0}, woke{0}; double pain{0}; int shifts{0}; std::vector<std::vector<float>> asked; std::vector<int> when; int fell{-1}; };
struct Stumbles
{
    const Known &k;
    const Expectation &usual;
    const Nerves &base;
    std::vector<int> what; // 0 other, 1 head and neck, 2 trunk, 3 hands and forearms
    double hard{1}, turns{0};
    const Born *born{nullptr};
    double free{0}, wild{0}, some{0.3};
    const Nerves *hopes{nullptr};
    bool notes{false};
    std::vector<double> hurts;
    // acts(asked): what the alarm wants. each(n, surprise, awake, good, down, asked, adds): after every thought
    template <class Acts, class Each> Fall live(Whole &b, int i, int longest, int after, Acts &&acts, Each &&each) const
    {
        std::mt19937 r{static_cast<uint32_t>(i) * 7919U + 13U};
        std::uniform_real_distribution<double> u{0, 1};
        std::normal_distribution<float> g;
        const int T = k.T;
        int at = static_cast<int>(u(r) * T) % T;
        b.returns(k.start[static_cast<size_t>(at)]), Known::sways(b, r, 0.3);
        const Vec3 o = b.rig().parts[0].at, on = k.start[static_cast<size_t>(T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
        const double l_ = std::hypot(on.x, on.z), wx = on.x / l_, wz = on.z / l_;
        const auto ways = std::make_shared<Course>(static_cast<uint32_t>(i) * 2654435761U + 1);
        const auto world = std::make_shared<Lies>();
        double begins = 20 + 60 * u(r);
        for (;; begins += 1) { bool even = true; for (double q = -6; q < 6; q += 0.5) even &= std::abs(ways->high(begins + q) - ways->high(begins)) < 0.01; if (even) break; }
        world->round = 6.28318530718 * u(r);
        const Vec3 from = world->out(o);
        world->x = o.x - from.x, world->z = o.z - from.z;
        const double h0 = ways->high(begins), much_ = hard;
        b.rig().ground = [=](double x, double z) { const Vec3 v = world->out({x, 0, z}); return much_ * (ways->high((v.x - o.x) * wx + (v.z - o.z) * wz + begins) - h0); };
        Inner in;
        b.feels(in);
        double floor = 0, want = 0, turning = 0, awake = 0, before = 0;
        int goesFor = 0, since = -1, calm = 0, lying = 0, went = 0, wildly = -90;
        Fall f;
        Alarm alarm;
        std::vector<float> does(k.calm);
        for (int n = 0; n < longest; ++n, at = k.after(at))
        {
            double y = 1e9;
            for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; const Vec3 v = q.at + turned(q.turn, c.at - q.center); y = std::min(y, b.rig().ground(v.x, v.z)); }
            const Vec3 h = b.rig().parts[0].at;
            if (lying) y = b.rig().ground(h.x, h.z);
            if (y < 1e8) floor += (y - floor) * 0.3;
            if (awake > 0.3 && n - went > 6 && !lying && (hopes || wild > 0))
            {
                const int was = at;
                const bool tries_ = wild > 0 && n - wildly > 90 && u(r) < 0.6; // Something else once, and then as always: only so it shows what that one choice was worth
                if (tries_) wildly = n;
                if (tries_ && u(r) < wild) at = static_cast<int>(u(r) * T) % T, goes_on_from(b, k, at);
                else if (hopes) at = chooses(b, k, usual, in, *hopes, at, floor, some);
                if (at != was) ++f.shifts;
                went = n;
                if (notes && tries_) f.asked.push_back(asked_from(b, k, usual, in, at, floor)), f.when.push_back(n);
            }
            if (free > 0 && awake > 0.3 && n - went > 4 && !lying) if (const int to = lets_go(b, k, at, floor, free); to != at) at = to, went = n, ++f.shifts;
            std::vector<double> x = k.feels(b, at);
            x[2] -= 0.3 * floor;
            std::vector<float> asked = k.asked(x, at);
            const auto s = usual.surprises(static_cast<size_t>(at), in);
            for (float v : in.feels) asked.push_back(v);
            for (double q : s) asked.push_back(static_cast<float>(std::clamp(q / 5, -3.0, 3.0)));
            const double all = n > 6 ? Expectation::all(s) : 0;
            awake = alarm.hears(all);
            const double high = std::clamp((h.y - b.rig().ground(h.x, h.z)) / before_(at), 0.0, 1.05);
            const double keeps = Alarm::keeps(high);
            const std::vector<float> walks = base.think(asked);
            for (size_t m = 0; m < static_cast<size_t>(k.M); ++m) does[m] = static_cast<float>(keeps) * (std::clamp(walks[m], -1.5F, 1.5F) + 0.012F * g(r));
            std::vector<float> adds;
            if (awake > 0)
            {
                adds = acts(asked);
                std::vector<float> all_(static_cast<size_t>(k.M), 0.0F);
                if (born) born->adds(b, Vec3{wx, 0, wz}, all_);
                for (size_t m = 0; m < adds.size(); ++m) all_[m] += adds[m];
                for (size_t m = 0; m < all_.size(); ++m) does[m] = std::clamp(does[m] + static_cast<float>(awake) * all_[m], -4.0F, 4.0F);
            }
            const Rig was = b.rig();
            b.act(does.data()), b.feels(in);
            if (n > 10 && turns > 0) { if (n >= goesFor) goesFor = n + 15 + static_cast<int>(135 * u(r)), want = u(r) < 0.25 ? 0 : (2 * u(r) - 1) * turns / 57.3; turning += ((lying ? 0 : want) - turning) * 0.15, faces(b, in, *world, turning * Whole::TICK); }
            // What hit the ground, and how hard: the speed that it lost there
            double hits[4]{0, 0, 0, 0};
            for (const auto *corners : {&b.rig().rest, &b.rig().feet}) for (const Rig::Corner &c : *corners) if (c.press > 0)
            {
                const auto p = static_cast<size_t>(c.part);
                const double lost = std::max(0.0, b.rig().parts[p].speed.y - was.parts[p].speed.y);
                if (was.parts[p].speed.y < -4) hits[what[p]] = std::max(hits[what[p]], lost);
                if (p == 0 && was.parts[p].speed.y < -4) f.hips = std::max(f.hips, lost);
            }
            f.head = std::max(f.head, hits[1]), f.trunk = std::max(f.trunk, hits[2]), f.hands = std::max(f.hands, hits[3]);
            double hurt = 0;
            for (size_t p = 0; p < b.hits().size(); ++p) if (const double v = std::max(0.0, b.hits()[p] - 10) / 40; v > 0) hurt += hurts[p] * v * (1 + v);
            f.pain += hurt;
            double jolt = 0, off = 0;
            for (int q = 0; q < 6; ++q) off += x[static_cast<size_t>(q)] * x[static_cast<size_t>(q)];
            for (size_t p = 0; p < static_cast<size_t>(k.P); ++p) { const Vec3 d = b.rig().parts[p].spin - was.parts[p].spin; jolt += dot(d, d) / k.P; }
            const double hn = std::clamp((b.rig().parts[0].at.y - b.rig().ground(b.rig().parts[0].at.x, b.rig().parts[0].at.z)) / before_(k.after(at)), 0.0, 1.0);
            double much = 0;
            for (float v : adds) much += v * v / k.M;
            const double good = 0.7 * std::clamp((hn - 0.4) / 0.5, 0.0, 1.0) + 0.3 * (hn > 0.75) * (1 - std::min(1.0, std::sqrt(off))) - 0.01 * std::min(9.0, jolt) - 0.02 * much - 0.5 * std::min(20.0, hurt);
            if (!lying && hn < 0.62) f.down = true, lying = 1, f.fell = n;
            if (lying) ++lying;
            f.alarmed += awake > 0, f.woke += awake > 0 && since < 0, ++f.lived;
            if (awake > 0 && since < 0) since = n;
            each(n, all, awake, good, f.down, asked, adds);
            calm = awake > 0 ? 0 : calm + 1;
            if (lying > 45) break;
            if (after > 0 && since >= 0 && (n - since > after && !lying || calm > 15 && !lying)) break;
            if (after == 0 && calm > 15) since = -1;
        }
        return f;
    }
    double before_(int at) const { return k.high[static_cast<size_t>(at)]; }
};
int main(int count, char **args)
{
    const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
    const bool tries = std::string{args[1]} == "tries";
    const int hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency())), first = tries ? 6 : 3;
    if (count < first + 3) return 1;
    Nerves nerves, base;
    const bool can = nerves.read(args[tries ? 3 : 2]);
    if (!base.read(std::getenv("BASE"))) return 2;
    const Puppet who = Puppet::whole(3);
    Known k{who, lessonsOf(args[first])[0], std::atof(args[first + 1]), args[first + 2], hands};
    Expectation usual;
    std::ifstream e{std::getenv("USUAL"), std::ios::binary};
    for (std::array<float, 2 * Inner::MANY> row; e.read(reinterpret_cast<char *>(row.data()), sizeof row);)
    {
        usual.sum.emplace_back(), usual.square.emplace_back(), usual.many.push_back(1000);
        for (size_t q = 0; q < Inner::MANY; ++q) usual.sum.back()[q] = 1000.0 * row[2 * q], usual.square.back()[q] = 1000.0 * row[2 * q + 1];
    }
    if (usual.many.empty()) return 3;
    Stumbles life{k, usual, base, {}, env("HARD", 1), env("TURNS", 0)};
    for (size_t p = 0; p < k.bodies[0]->rig().parts.size(); ++p)
    {
        const std::string &n = k.bodies[0]->name(p);
        life.what.push_back(n == "head" || n == "nape" || n == "neck" ? 1 : n == "hips" || n == "belly" || n == "spine" || n == "chest" ? 2 : n.starts_with("hand") || n.starts_with("forearm") ? 3 : 0);
    }
    for (size_t p = 0; p < k.bodies[0]->rig().parts.size(); ++p) life.hurts.push_back(pains(k.bodies[0]->name(p)));
    const Born born{*k.bodies[0], env("BORN", 1)};
    life.free = env("FREE", 0);
    if (env("BORN", 1) > 0) life.born = &born;
    const auto grows = [&](int from, int n, auto &&makes)
    {
        std::atomic<int> next{0};
        std::vector<std::thread> crew;
        for (int h = 0; h < hands; ++h) crew.emplace_back([&, h] { for (int i; (i = next++) < n;) makes(*k.bodies[static_cast<size_t>(h)], from + i); });
        for (auto &c : crew) c.join();
    };
    std::mutex own;
    Nerves hopes;
    if (const char *h = std::getenv("HOPES")) if (hopes.read(h)) life.hopes = &hopes;
    life.wild = env("WILD", 0), life.some = env("SOME", 0.3);
    if (const char *to = std::getenv("NOTES")) // Every choice of a moment, and whether he was still up two and a half seconds later
    {
        life.notes = true;
        std::ofstream out{to, std::ios::binary};
        grows(static_cast<int>(env("SEED", 1)) * 100000 + 700000000, static_cast<int>(env("TESTS", 400)), [&](Whole &b, int i)
        {
            const Fall f = life.live(b, i, 1800, 0, [&](const std::vector<float> &asked) { return can ? nerves.think(asked) : std::vector<float>{}; }, [](int, double, double, double, bool, const auto &, const auto &) {});
            const std::lock_guard lock{own};
            for (size_t q = 0; q < f.asked.size(); ++q)
            {
                if (f.fell < 0 && f.when[q] > 1800 - 75) continue;
                const float good = f.fell >= 0 && f.fell - f.when[q] < 75 ? 0 : 1;
                out.write(reinterpret_cast<const char *>(f.asked[q].data()), static_cast<std::streamsize>(4 * f.asked[q].size())), out.write(reinterpret_cast<const char *>(&good), 4);
            }
        });
        return 0;
    }
    if (tries)
    {
        std::ofstream out{args[2], std::ios::binary};
        const double much = std::atof(args[4]);
        const int n = static_cast<int>(env("TRIES", 200));
        int woke = 0, up = 0;
        grows(std::atoi(args[5]) * 100000, n, [&](Whole &b, int i)
        {
            std::mt19937 r{static_cast<uint32_t>(i) + 77U};
            std::normal_distribution<float> g;
            std::vector<float> rows, none(static_cast<size_t>(k.M), 0);
            const Fall f = life.live(b, i, 900, 75, [&](const std::vector<float> &asked) { std::vector<float> a = can ? nerves.think(asked) : none; for (float &v : a) v += static_cast<float>(much) * g(r); return a; },
                [&](int, double, double, double good, bool, const std::vector<float> &asked, const std::vector<float> &adds)
                { if (adds.empty()) return; rows.insert(rows.end(), asked.begin(), asked.end()), rows.insert(rows.end(), adds.begin(), adds.end()), rows.push_back(static_cast<float>(good)), rows.push_back(0), rows.push_back(0); });
            const std::lock_guard lock{own};
            if (rows.empty()) return;
            rows.back() = 1, rows[rows.size() - 2] = f.down;
            ++woke, up += !f.down;
            out.write(reinterpret_cast<const char *>(rows.data()), static_cast<std::streamsize>(4 * rows.size()));
        });
        std::printf("%d %d %d\n", static_cast<int>(k.asked(std::vector<double>(static_cast<size_t>(k.S), 0), 0).size() + 2 * Inner::MANY), k.M, 100 * up / std::max(1, woke));
        return 0;
    }
    const int n = static_cast<int>(env("TESTS", 100));
    std::vector<double> quiet, last; // Surprise while all goes well, and in the second before he is down
    double lived = 0, alarmed = 0, woke = 0, downs = 0, head = 0, trunk = 0, first_ = 0, hard_ = 0, pain = 0;
    grows(1000000000, n, [&](Whole &b, int i)
    {
        std::vector<double> all;
        int down = -1;
        const Fall f = life.live(b, i, 1800, 0, [&](const std::vector<float> &asked) { return can ? nerves.think(asked) : std::vector<float>{}; }, [&](int at, double s, double, double, bool d, const auto &, const auto &) { all.push_back(s); if (d && down < 0) down = at; });
        const std::lock_guard lock{own};
        lived += f.lived, alarmed += f.alarmed, woke += f.woke;
        if (f.down) ++downs, head += f.head, trunk += f.trunk, first_ += f.hands > 4, hard_ += f.head > 25, pain += f.pain;
        const int end = down < 0 ? static_cast<int>(all.size()) : down;
        for (int q = 7; q < end; ++q) (down >= 0 && q > end - 30 ? last : quiet).push_back(all[static_cast<size_t>(q)]);
    });
    std::printf("%d tries: %.0f fell, one every %.0f s. Awake %.1f%% of the time, woke once every %.1f s. When he fell: head lost %.0f at the ground (over 25: %.0f%%), trunk %.0f, hands touched down %.0f%%, pain %.1f\n", n, downs, lived / 30 / std::max(1.0, downs), 100 * alarmed / lived, lived / 30 / std::max(1.0, woke), head / std::max(1.0, downs), 100 * hard_ / std::max(1.0, downs), trunk / std::max(1.0, downs), 100 * first_ / std::max(1.0, downs), pain / std::max(1.0, downs));
    for (auto *v : {&quiet, &last}) if (!v->empty()) { std::sort(v->begin(), v->end()); std::printf("%s", v == &quiet ? "surprise while it goes well: " : "in the last second before:   "); for (double q : {.1, .5, .9, .97, .99, .999}) std::printf(" %g%%: %.1f", 100 * q, (*v)[static_cast<size_t>(q * static_cast<double>(v->size() - 1))]); std::puts(""); }
}
