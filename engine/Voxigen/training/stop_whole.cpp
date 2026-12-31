// Learns to come to a stop and stand.   stop look <nerves or none> <walk list> <hand> <answers>        stop tries <rows> <nerves or none> <trembling> <seed> <walk list> <hand> <answers>
// BASE: nerves that walk. STAND, STAND_K: the pose to stand in and its balance. RAMP: seconds from the one to the other
#include "stop.hpp"
#include <atomic>
#include <mutex>
#include <thread>
struct Halt { bool up{true}; double drift{0}, shakes{0}, moved{0}, sway{0}; };
struct Stops
{
    const Known &k;
    const Nerves &base;
    double ramp{0.7}, ahead{0};
    int wait_{-1}; // -1: at any moment of the stride
    // acts(asked) after the string is pulled; each(good, down, asked, adds)
    template <class Acts, class Each> Halt live(Whole &w, Standing &s, int i, int longest, Acts &&acts, Each &&each) const
    {
        std::mt19937 r{static_cast<uint32_t>(i) * 7919U + 13U};
        std::uniform_real_distribution<double> u{0, 1};
        std::normal_distribution<float> g;
        const int T = k.T;
        int at = static_cast<int>(u(r) * T) % T;
        w.returns(k.start[static_cast<size_t>(at)]), Known::sways(w, r, 0.3);
        std::vector<float> does(k.calm);
        Inner in;
        w.feels(in);
        const auto walks = [&](Whole &b)
        {
            std::vector<float> asked = k.asked(k.feels(b, at), at);
            const auto q = usual->surprises(static_cast<size_t>(at), in);
            for (float v : in.feels) asked.push_back(v);
            for (double v : q) asked.push_back(static_cast<float>(std::clamp(v / 5, -3.0, 3.0)));
            return base.think(asked);
        };
        const int before = 40 + static_cast<int>(u(r) * 50);
        for (int n = 0; n < before || (wait_ >= 0 && at != wait_); ++n, at = k.after(at)) { const std::vector<float> a = walks(w); for (size_t m = 0; m < a.size(); ++m) does[m] = std::clamp(a[m], -1.5F, 1.5F) + 0.012F * g(r); w.act(does.data()), w.feels(in); }
        // Now somebody pulls the string. From here on it is the body that knows how to stand, with everything as it is
        const double round = turn;
        const auto over = [&](Whole &from, Whole &to, double by, bool keeps) { Whole::Kept t = keeps ? to.keep() : s.start; const Whole::Kept f = from.keep(); const auto ground = to.rig().ground; t.rig.parts = f.rig.parts, t.rig.feet = f.rig.feet, t.rig.rest = f.rig.rest, t.pulls = f.pulls, t.pulled = f.pulled; turns_round(t.rig, by); to.returns(t); };
        over(w, *s.body, round, false);
        Whole &b = *s.body;
        const Vec3 from = b.rig().parts[0].at;
        Halt f;
        const std::vector<double> pose = s.body->shape(0);
        std::vector<float> stands(s.calm);
        double share = 0;
        const int phase = at;
        for (int n = 0; n < longest; ++n)
        {
            share = std::min(1.0, share + Whole::TICK / ramp);
            const double soft = share * share * (3 - 2 * share);
            const std::vector<double> x = s.feels(b, 0);
            s.answer(x, stands);
            if (soft < 1)
            {
                Whole::Kept t = k.start[static_cast<size_t>(at)];
                const Whole::Kept now = b.keep();
                t.rig = w.keep().rig, t.rig.parts = now.rig.parts, t.rig.feet = now.rig.feet, t.rig.rest = now.rig.rest, t.pulls = now.pulls, t.pulled = now.pulled, turns_round(t.rig, -round), w.returns(t);
                std::vector<float> a = walks(w);
                for (float &v : a) v = std::clamp(v, -1.5F, 1.5F);
                between(k.shapes[static_cast<size_t>(k.after(at))], a.data(), pose, stands.data(), k.P - 1, soft);
            }
            std::vector<float> asked;
            for (double v : x) asked.push_back(static_cast<float>(std::clamp(v, -3.0, 3.0)));
            for (float v : in.feels) asked.push_back(v);
            // The string: that it is pulled, how long already, and where in the stride that was
            asked.push_back(1), asked.push_back(static_cast<float>(share)), asked.push_back(static_cast<float>(std::min(1.0, n / 60.0)));
            for (int h = 1; h < 3; ++h) asked.push_back(static_cast<float>(std::sin(6.2831853 * h * at / T) * (1 - soft))), asked.push_back(static_cast<float>(std::cos(6.2831853 * h * at / T) * (1 - soft)));
            const std::vector<float> adds = acts(asked);
            for (size_t m = 0; m < static_cast<size_t>(k.M); ++m) does[m] = std::clamp(stands[m] + (adds.empty() ? 0 : adds[m]), -4.0F, 4.0F) + 0.012F * g(r);
            const Rig was = b.rig();
            b.act(does.data()), b.feels(in), at = k.after(at);
            Vec3 goes;
            double all = 0, jolt = 0, off = 0;
            for (const Rig::Part &p : b.rig().parts) goes = goes + p.speed * (1 / p.lighter), all += 1 / p.lighter;
            goes = goes * (1 / all);
            for (size_t p = 0; p < static_cast<size_t>(k.P); ++p) { const Vec3 d = b.rig().parts[p].spin - was.parts[p].spin; jolt += dot(d, d) / k.P; }
            for (int q = 0; q < 6; ++q) off += x[static_cast<size_t>(q)] * x[static_cast<size_t>(q)];
            const double speed = std::hypot(goes.x, goes.z), high = b.rig().parts[0].at.y;
            const bool down = !(high > s.high - 3.5);
            double much = 0;
            for (float v : adds) much += v * v / k.M;
            // Upright and slower and slower; how the steps go is his affair
            each(1 - 0.35 * std::min(1.0, std::sqrt(off)) - 0.35 * std::min(1.0, speed / 12 * std::min(1.0, n / 25.0)) - 0.02 * std::min(9.0, jolt) - 0.3 * much, down, asked, adds);
            if (n > longest - 60) f.drift += speed / 60, f.shakes += std::sqrt(jolt) / 60;
            if (down) { f.up = false; break; }
        }
        f.moved = std::hypot(b.rig().parts[0].at.x - from.x, b.rig().parts[0].at.z - from.z);
        (void)phase;
        return f;
    }
    // And from standing into walking, from that moment of the stride on
    template <class Acts, class Each> Halt sets_off(Whole &w, Standing &s, int i, int longest, Acts &&acts, Each &&each) const
    {
        std::mt19937 r{static_cast<uint32_t>(i) * 7919U + 13U};
        std::uniform_real_distribution<double> u{0, 1};
        std::normal_distribution<float> g;
        Whole &b = *s.body;
        b.returns(s.start), Known::sways(b, r, 0.3);
        std::vector<float> stands(s.calm), does(k.calm);
        Inner in;
        b.feels(in);
        for (int n = 0; n < 20 + static_cast<int>(u(r) * 40); ++n) { s.answer(s.feels(b, 0), stands); for (size_t m = 0; m < static_cast<size_t>(k.M); ++m) does[m] = stands[m] + 0.012F * g(r); b.act(does.data()), b.feels(in); }
        int at = std::max(0, wait_);
        const auto moves = [&](Whole &from, Whole &to, const Whole::Kept &as, double by) { Whole::Kept t = as; const Whole::Kept f = from.keep(); t.rig.parts = f.rig.parts, t.rig.feet = f.rig.feet, t.rig.rest = f.rig.rest, t.pulls = f.pulls, t.pulled = f.pulled; turns_round(t.rig, by); to.returns(t); };
        moves(b, w, k.start[static_cast<size_t>(at)], -turn);
        const std::vector<double> pose = s.body->shape(0);
        const Vec3 from = w.rig().parts[0].at, on = k.start[static_cast<size_t>(k.T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
        const double l = std::hypot(on.x, on.z), wx = on.x / l, wz = on.z / l;
        double share = 0;
        Halt f;
        for (int n = 0; n < longest; ++n)
        {
            share = std::min(1.0, share + Whole::TICK / ramp);
            const double soft = share * share * (3 - 2 * share);
            const std::vector<double> x = k.feels(w, at);
            std::vector<float> asked = k.asked(x, at);
            const auto q = usual->surprises(static_cast<size_t>(at), in);
            for (float v : in.feels) asked.push_back(v);
            for (double v : q) asked.push_back(static_cast<float>(std::clamp(v / 5, -3.0, 3.0)));
            std::vector<float> a = base.think(asked);
            for (float &v : a) v = std::clamp(v, -1.5F, 1.5F);
            if (soft < 1) { moves(w, b, s.start, turn), s.answer(s.feels(b, 0), stands), between(pose, stands.data(), k.shapes[static_cast<size_t>(k.after(at))], a.data(), k.P - 1, soft); }
            const std::vector<float> adds = acts(asked);
            for (size_t m = 0; m < static_cast<size_t>(k.M); ++m) does[m] = std::clamp(a[m] + (adds.empty() ? 0 : adds[m]), -4.0F, 4.0F) + 0.012F * g(r);
            w.act(does.data()), w.feels(in), at = k.after(at);
            const Vec3 h = w.rig().parts[0].at, v = w.rig().parts[0].speed;
            double off = 0;
            for (double d : x) off += std::min(1.0, d * d);
            const double along = v.x * wx + v.z * wz;
            const bool down = !(h.y > k.high[static_cast<size_t>(at)] - 3.5);
            each(1 - 0.4 * std::min(1.0, std::sqrt(off) / 4) - 0.4 * std::clamp(1 - along / 9, 0.0, 1.0) * std::min(1.0, n / 30.0), down, asked, adds);
            if (down) { f.up = false; break; }
        }
        f.moved = (w.rig().parts[0].at.x - from.x) * wx + (w.rig().parts[0].at.z - from.z) * wz;
        return f;
    }
    double turn{0};
    const Expectation *usual{nullptr};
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
    k.shows_shapes();
    std::vector<std::unique_ptr<Standing>> stand;
    for (int h = 0; h < hands; ++h) stand.push_back(std::make_unique<Standing>(who, lessonsOf(std::getenv("STAND"))[0], std::getenv("STAND_K")));
    Expectation usual;
    std::ifstream e{std::getenv("USUAL"), std::ios::binary};
    for (std::array<float, 2 * Inner::MANY> row; e.read(reinterpret_cast<char *>(row.data()), sizeof row);)
    {
        usual.sum.emplace_back(), usual.square.emplace_back(), usual.many.push_back(1000);
        for (size_t q = 0; q < Inner::MANY; ++q) usual.sum.back()[q] = 1000.0 * row[2 * q], usual.square.back()[q] = 1000.0 * row[2 * q + 1];
    }
    Stops life{k, base, env("RAMP", 0.7)};
    life.usual = &usual;
    { // Which way each of them looks
        const Vec3 on = k.start[static_cast<size_t>(k.T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
        const auto across = [&](const Rig &r, const Whole &b) { Vec3 l, q; for (size_t p = 0; p < r.parts.size(); ++p) { if (b.name(p) == "thigh.l") l = r.parts[p].at; if (b.name(p) == "thigh.r") q = r.parts[p].at; } const Vec3 d = q - l; return std::atan2(-(-d.x), d.z); };
        // Right is ahead turned: ahead = (d.z, -d.x)
        const Rig &sr = stand[0]->start.rig;
        const auto ahead = [&](const Rig &r, const Whole &b) { Vec3 l, q; for (size_t p = 0; p < r.parts.size(); ++p) { if (b.name(p) == "thigh.l") l = r.parts[p].at; if (b.name(p) == "thigh.r") q = r.parts[p].at; } const Vec3 d = q - l; return Vec3{d.z, 0, -d.x}; };
        const Vec3 a = ahead(sr, *stand[0]->body);
        (void)across;
        const auto way = [](Vec3 v) { return std::atan2(-v.z, v.x); };
        life.turn = way(a) - way(on);
        if (!tries) std::printf("turn %.2f, stand high %.1f, walk %.1f\n", life.turn, stand[0]->high, k.high[0]);
    }
    const auto grows = [&](int from, int n, auto &&makes)
    {
        std::atomic<int> next{0};
        std::vector<std::thread> crew;
        for (int h = 0; h < hands; ++h) crew.emplace_back([&, h] { for (int i; (i = next++) < n;) makes(*k.bodies[static_cast<size_t>(h)], *stand[static_cast<size_t>(h)], from + i); });
        for (auto &c : crew) c.join();
    };
    std::mutex own;
    if (tries)
    {
        std::ofstream out{args[2], std::ios::binary};
        const double much = std::atof(args[4]);
        const int n = static_cast<int>(env("TRIES", 200));
        int up = 0, wide = 0;
        grows(std::atoi(args[5]) * 100000, n, [&](Whole &w, Standing &s, int i)
        {
            std::mt19937 r{static_cast<uint32_t>(i) + 77U};
            std::normal_distribution<float> g;
            std::vector<float> rows, none(static_cast<size_t>(k.M), 0);
            int in = 0;
            const Halt f = life.live(w, s, i, 150, [&](const std::vector<float> &asked) { std::vector<float> a = can ? nerves.think(asked) : none; for (float &v : a) v += static_cast<float>(much) * g(r); return a; },
                [&](double good, bool down, const std::vector<float> &asked, const std::vector<float> &adds) { in = static_cast<int>(asked.size()), rows.insert(rows.end(), asked.begin(), asked.end()), rows.insert(rows.end(), adds.begin(), adds.end()), rows.push_back(static_cast<float>(good)), rows.push_back(down), rows.push_back(0); });
            rows.back() = 1;
            const std::lock_guard lock{own};
            up += f.up, wide = in;
            out.write(reinterpret_cast<const char *>(rows.data()), static_cast<std::streamsize>(4 * rows.size()));
        });
        std::printf("%d %d %d\n", wide, k.M, 100 * up / n);
        return 0;
    }
    if (const char *to = std::getenv("PLAN")) // Looks for one good way to finish the step from one moment of the stride: what a few joints ask for at a few times, by keeping the best of many tries
    {
        const bool OFF = env("OFF", 0) > 0;
        const int KNOTS = 7, pop = static_cast<int>(env("POP", 160)), rounds = static_cast<int>(env("ROUNDS", 30)), longest = static_cast<int>(env("LONG", 120));
        std::vector<int> joints; // The numbers in what is asked: hips, knees, ankles, belly
        for (size_t p = 1; p < static_cast<size_t>(k.P); ++p)
        {
            const std::string &nm = k.bodies[0]->name(p);
            const int at = static_cast<int>(3 * (p - 1));
            if (nm.starts_with("thigh") || nm.starts_with("foot") || nm == "belly") joints.push_back(at), joints.push_back(at + 2);
            if (nm.starts_with("shin") || nm.starts_with("toes")) joints.push_back(at + 2);
        }
        const size_t D = joints.size() * static_cast<size_t>(KNOTS);
        const auto asks = [&](const std::vector<double> &v, int n) { std::vector<float> a(static_cast<size_t>(k.M), 0); const double t = std::min(n / 8.0, KNOTS - 1.001); const int i = static_cast<int>(t); for (size_t j = 0; j < joints.size(); ++j) a[static_cast<size_t>(joints[j])] = static_cast<float>((v[j * KNOTS + static_cast<size_t>(i)] * (1 - t + i) + v[j * KNOTS + static_cast<size_t>(i) + 1] * (t - i)) * (OFF ? std::clamp((60 - n) / 14.0, 0.0, 1.0) : 1.0)); return a; };
        const auto score = [&](Whole &w, Standing &s, const std::vector<double> &v, int phase, int seed, int longest_, bool *up)
        {
            Stops mine = life;
            mine.wait_ = phase;
            double sum = 0;
            int n = 0;
            const auto does_ = [&](const std::vector<float> &) { return asks(v, n++); };
            const auto counts = [&](double good, bool, const auto &, const auto &) { sum += good; };
            const Halt f = OFF ? mine.sets_off(w, s, seed, longest_, does_, counts) : mine.live(w, s, seed, longest_, does_, counts);
            if (up) *up = f.up;
            return sum / longest_;
        };
        struct Best { double is{-1}; std::vector<double> v; int phase{0}; };
        std::vector<Best> bests;
        std::mt19937 r{static_cast<uint32_t>(env("SEED", 1))};
        std::normal_distribution<double> g;
        const auto search = [&](int phase, std::vector<double> mean, double wide_, int rounds_)
        {
            std::vector<double> wide(D, wide_);
            Best best;
            best.phase = phase;
            for (int q = 0; q < rounds_; ++q)
            {
                std::vector<std::vector<double>> all(static_cast<size_t>(pop), mean);
                for (size_t c = 1; c < all.size(); ++c) for (size_t d = 0; d < D; ++d) all[c][d] += wide[d] * g(r);
                std::vector<double> got(all.size(), 0);
                grows(0, pop, [&](Whole &w, Standing &s, int c) { for (int seed = 0; seed < 3; ++seed) got[static_cast<size_t>(c)] += score(w, s, all[static_cast<size_t>(c)], phase, 500 + seed + 3 * q, longest, nullptr) / 3; double much = 0; for (double v : all[static_cast<size_t>(c)]) much += v * v / static_cast<double>(D); got[static_cast<size_t>(c)] -= 0.03 * much; });
                std::vector<size_t> order(all.size());
                for (size_t c = 0; c < order.size(); ++c) order[c] = c;
                std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return got[a] > got[b]; });
                const size_t keep = all.size() / 8;
                for (size_t d = 0; d < D; ++d) { double m = 0, v = 0; for (size_t c = 0; c < keep; ++c) m += all[order[c]][d] / static_cast<double>(keep); for (size_t c = 0; c < keep; ++c) v += std::pow(all[order[c]][d] - m, 2) / static_cast<double>(keep); mean[d] = 0.2 * mean[d] + 0.8 * m, wide[d] = 0.3 * wide[d] + 0.7 * std::sqrt(v) + 0.012; }
                best.is = got[order[0]], best.v = mean;
            }
            return best;
        };
        for (int c = 0; c < static_cast<int>(env("PHASES", 8)); ++c) { bests.push_back(search((static_cast<int>(env("AROUND", 0)) + c * static_cast<int>(env("APART", k.T / 8))) % k.T, std::vector<double>(D, 0), 0.5, rounds / 3)); std::printf("moment %d: %.3f\n", bests.back().phase, bests.back().is), std::fflush(stdout); }
        std::sort(bests.begin(), bests.end(), [](const Best &a, const Best &b) { return a.is > b.is; });
        for (int c = 0; c < std::min(2, static_cast<int>(bests.size())); ++c)
        {
            const Best b = search(bests[static_cast<size_t>(c)].phase, bests[static_cast<size_t>(c)].v, 0.25, rounds);
            std::atomic<int> up{0}, late{0};
            grows(0, 100, [&](Whole &w, Standing &s, int i) { bool u = false; score(w, s, b.v, b.phase, 9000 + i, longest, &u), up += u; score(w, s, b.v, b.phase, 9000 + i, 300, &u), late += u; });
            std::printf("moment %d, longer: %.3f. Up after %d s: %d of 100, after 10 s: %d\n", b.phase, b.is, longest / 30, static_cast<int>(up), static_cast<int>(late)), std::fflush(stdout);
            std::ofstream out{std::string{to} + std::to_string(c)};
            out << b.phase << ' ' << KNOTS << ' ' << joints.size() << '\n';
            for (int j : joints) out << j << ' ';
            out << '\n';
            for (double v : b.v) out << v << ' ';
            out << '\n';
        }
        return 0;
    }
    const int n = static_cast<int>(env("TESTS", 100)), longest = static_cast<int>(env("LONG", 300));
    std::vector<int> ups(12), all(12);
    double drift = 0, moved = 0, up = 0, shakes = 0;
    grows(1000000000, n, [&](Whole &w, Standing &s, int i)
    {
        Stops mine = life;
        mine.wait_ = i % k.T;
        const Halt f = mine.live(w, s, i, longest, [&](const std::vector<float> &asked) { return can ? nerves.think(asked) : std::vector<float>{}; }, [](double, bool, const auto &, const auto &) {});
        const std::lock_guard lock{own};
        const auto q = static_cast<size_t>(i % k.T * 12 / k.T);
        ++all[q], ups[q] += f.up;
        if (f.up) ++up, drift += f.drift, moved += f.moved, shakes += f.shakes;
    });
    std::printf("%.0f of %d stand %.0f s later. Still going %.2f, went %.1f on, shakes %.2f. By moment of the stride:", up, n, longest / 30.0, drift / std::max(1.0, up), moved / std::max(1.0, up), shakes / std::max(1.0, up));
    for (size_t q = 0; q < 12; ++q) std::printf(" %d", 100 * ups[q] / std::max(1, all[q]));
    std::puts("");
}
