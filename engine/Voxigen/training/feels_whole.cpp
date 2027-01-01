#include "course.hpp"
#include "known.hpp"
#include "VoxStores.hpp"
#include <map>
#include <thread>

// Would it help to feel how hard each muscle pulls, and to know how hard it usually does? What is usual is a range in every moment of a walk, for three kinds of senses:
// how he is bent and moves (body), the inner ear, neck, trunk and soles (inner), and the pull in every joint (muscles).
// A fourth: the pull he gets, next to what he should get after what he asked of his muscles just now (asked). That is learned from walking too, as a straight line Then something goes wrong, and it is seen which notice, and when.
//   ./feels_whole <walking nerves> <list hand answers>      TOP: nerves on top, TESTS
struct Range // A low and a high for everything that is felt, in every moment
{
    std::vector<std::vector<double>> sum, square;
    std::vector<double> many;
    double least; // Nobody notices less than that
    double heard{1}; // As loud as it only gets once a minute while all is well
    void learns(size_t m, const std::vector<double> &x)
    {
        if (m >= many.size()) sum.resize(m + 1), square.resize(m + 1), many.resize(m + 1, 0);
        if (sum[m].empty()) sum[m].assign(x.size(), 0), square[m].assign(x.size(), 0);
        for (size_t i = 0; i < x.size(); ++i) sum[m][i] += x[i], square[m][i] += x[i] * x[i];
        ++many[m];
    }
    double surprise(int at, const std::vector<double> &x, std::vector<double> *which = nullptr) const
    {
        double best = 1e30;
        const int T = static_cast<int>(many.size());
        for (int o = -1; o < 2; ++o)
        {
            const auto m = static_cast<size_t>((at + o + T) % T);
            if (many[m] < 2) continue;
            double s = 0;
            std::vector<double> z(x.size());
            for (size_t i = 0; i < x.size(); ++i) { const double a = sum[m][i] / many[m]; z[i] = (x[i] - a) / (std::sqrt(std::max(0.0, square[m][i] / many[m] - a * a)) + least), s += std::min(z[i] * z[i], 400.0); }
            if (s < best) { best = s; if (which) *which = z; }
        }
        return std::sqrt(best / static_cast<double>(x.size()));
    }
};
int main(int, char **a)
{
    const Puppet who = Puppet::whole(3);
    const int hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    Known k{who, lessonsOf(a[2])[0], std::atof(a[3]), a[4], hands};
    Nerves walks, top;
    walks.read(a[1]);
    const bool two = std::getenv("TOP") && top.read(std::getenv("TOP"));
    const int TESTS = std::getenv("TESTS") ? std::atoi(std::getenv("TESTS")) : 100;
    Stores can;
    for (int p = 1; p < k.P; ++p) can.add(k.bodies[0]->name(static_cast<size_t>(p)));
    Expectation usual; // What his nerves were raised with
    std::array<Range, 4> range{Range{{}, {}, {}, 0.02}, Range{{}, {}, {}, 0.08}, Range{{}, {}, {}, 0.02}, Range{{}, {}, {}, 0.02}};
    std::vector<double> A; // What he gets from what he asks
    size_t ins = 0;
    const char *names[]{"body", "inner", "muscles", "asked"};
    const double unit = 60 / (k.bodies[0]->rig().mass() * 13.7 * 13.7); // did is twist times a 60th of a second
    { // As in brainstem_whole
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
    using Felt = std::array<std::vector<double>, 4>;
    std::vector<std::pair<std::vector<double>, std::vector<double>>> seen;
    bool watches = false;
    // ground: what he walks on. weak: which limb gives way, from when, for how long, and how much is left. Gives when he fell, or -1
    const auto lives = [&](Whole &b, int seed, int most, auto &&ground, int weak, int when, int lasts, double left, auto &&tells)
    {
        std::mt19937 r{static_cast<uint32_t>(seed) * 7919U + 13U};
        const int from = static_cast<int>(r() % static_cast<uint32_t>(k.T));
        b.strong({1, 1, 1, 1, 1}), b.returns(k.start[static_cast<size_t>(from)]), Known::sways(b, r, 0.3);
        const Vec3 o = b.rig().parts[0].at, on = k.start[static_cast<size_t>(k.T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
        const double l = std::hypot(on.x, on.z);
        b.rig().ground = [=](double x, double z) { return ground(((x - o.x) * on.x + (z - o.z) * on.z) / l); };
        std::vector<float> does = k.calm;
        std::vector<double> before;
        Inner in;
        b.feels(in);
        double floor = 0;
        for (int n = 0, at = from; n < most; ++n, at = k.after(at))
        {
            std::array<double, 5> how{1, 1, 1, 1, 1};
            if (weak >= 0 && n >= when && n < when + lasts) how[static_cast<size_t>(weak)] = left;
            b.strong(how);
            double y = 1e9;
            for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; const Vec3 v = q.at + turned(q.turn, c.at - q.center); y = std::min(y, b.rig().ground(v.x, v.z)); }
            if (y < 1e8) floor += (y - floor) * 0.3;
            std::vector<double> x = k.feels(b, at);
            x[2] -= 0.3 * floor;
            std::vector<float> q = k.asked(x, at);
            const auto s = usual.surprises(static_cast<size_t>(at), in);
            for (float v : in.feels) q.push_back(v);
            for (double v : s) q.push_back(static_cast<float>(std::clamp(v / 5, -3.0, 3.0)));
            std::vector<float> m = walks.think(q);
            if (two) { const auto more = top.think(q); for (size_t i = 0; i < more.size(); ++i) m[i] += more[i]; }
            for (int i = 0; i < k.M; ++i) does[static_cast<size_t>(i)] = std::clamp(m[static_cast<size_t>(i)], -1.5F, 1.5F);
            Felt f;
            f[0] = x, f[1].assign(in.feels.begin(), in.feels.end());
            for (size_t p = 1; p < static_cast<size_t>(k.P); ++p) { const Vec3 v = turned(back(b.rig().parts[p].turn), b.rig().joints[p].did) * (unit / can[p - 1].most); for (double w : {v.x, v.y, v.z}) f[2].push_back(w); }
            if (watches && n > 20) seen.emplace_back(before, f[2]);
            f[3] = f[2];
            if (!A.empty() && before.size() == ins) for (size_t j = 0; j < f[3].size(); ++j) for (size_t i = 0; i < ins; ++i) f[3][j] -= A[j * ins + i] * before[i];
            if (n > 20) tells(n, at, f);
            before = x, before.insert(before.end(), f[2].begin(), f[2].end()), before.insert(before.end(), does.begin(), does.begin() + k.M);
            for (float v : k.print[static_cast<size_t>(at)]) before.push_back(v);
            before.push_back(1);
            b.act(does.data()), b.feels(in);
            if (b.rig().parts[0].at.y < k.high[static_cast<size_t>(k.after(at))] - 4 + b.rig().ground(b.rig().parts[0].at.x, b.rig().parts[0].at.z)) return n;
        }
        return -1;
    };
    const auto level = [](double) { return 0.0; };
    { // What is usual, and how loud it gets when all is well
        watches = true;
        for (int i = 0; i < 80; ++i) lives(*k.bodies[0], 3000 + i, 320, level, -1, 0, 0, 1, [](int, int, const Felt &) {});
        watches = false, ins = seen[0].first.size();
        const size_t out = seen[0].second.size();
        std::vector<double> C(ins * ins, 0), D(out * ins, 0);
        for (const auto &[x, y] : seen) for (size_t i = 0; i < ins; ++i) { for (size_t j = 0; j <= i; ++j) C[i * ins + j] += x[i] * x[j]; for (size_t o = 0; o < out; ++o) D[o * ins + i] += y[o] * x[i]; }
        for (size_t i = 0; i < ins; ++i) C[i * ins + i] += 1e-4 * static_cast<double>(seen.size());
        for (size_t i = 0; i < ins; ++i) for (size_t j = 0; j <= i; ++j) { double v = C[i * ins + j]; for (size_t q = 0; q < j; ++q) v -= C[i * ins + q] * C[j * ins + q]; C[i * ins + j] = i == j ? std::sqrt(v) : v / C[j * ins + j]; }
        for (size_t o = 0; o < out; ++o)
        {
            double *d = &D[o * ins];
            for (size_t i = 0; i < ins; ++i) { for (size_t q = 0; q < i; ++q) d[i] -= C[i * ins + q] * d[q]; d[i] /= C[i * ins + i]; }
            for (size_t i = ins; i-- > 0;) { for (size_t q = i + 1; q < ins; ++q) d[i] -= C[q * ins + i] * d[q]; d[i] /= C[i * ins + i]; }
        }
        A = D, seen.clear();
        for (int i = 0; i < 60; ++i) lives(*k.bodies[0], 5000 + i, 320, level, -1, 0, 0, 1, [&](int, int at, const Felt &f) { for (size_t g = 0; g < 4; ++g) range[g].learns(static_cast<size_t>(at), f[g]); });
        std::array<std::vector<double>, 4> loud;
        for (int i = 0; i < 60; ++i) lives(*k.bodies[0], 7000 + i, 320, level, -1, 0, 0, 1, [&](int, int at, const Felt &f) { for (size_t g = 0; g < 4; ++g) loud[g].push_back(range[g].surprise(at, f[g])); });
        for (size_t g = 0; g < 4; ++g) std::sort(loud[g].begin(), loud[g].end()), range[g].heard = loud[g][loud[g].size() - 1 - loud[g].size() / 1800], std::printf("%-8s usually %.2f, once a minute %.2f\n", names[g], loud[g][loud[g].size() / 2], range[g].heard);
    }
    struct Test { const char *name; int weak; int lasts; double left; double down; };
    for (const Test &t : {Test{"a leg gives way a little (half as strong, 1/3 s)", 1, 10, 0.5, 0}, {"a leg gives way (a fifth, 1/3 s)", 1, 10, 0.2, 0}, {"his back gives way (a fifth, 1/3 s)", 0, 10, 0.2, 0}, {"an arm hangs (a tenth, 1 s)", 3, 30, 0.1, 0}, {"a step down, 7 cm", -1, 0, 1, 1}, {"a step down, 15 cm", -1, 0, 1, 2}})
    {
        std::array<std::vector<double>, 4> heard; // When each noticed
        std::array<int, 4> first{};
        int falls = 0, none = 0;
        std::vector<double> fell;
        for (int i = 0; i < TESTS; ++i)
        {
            const int when = 60 + i % 30;
            std::array<int, 4> at{-1, -1, -1, -1};
            int begins = t.down > 0 ? -1 : when;
            const double edge = 20 + i % 30 * 0.5;
            Whole &b = *k.bodies[0];
            const int f = lives(b, 90000 + i, 260, [&, edge](double d) { return t.down > 0 && d > edge ? -t.down : 0.0; }, t.weak, when, t.lasts, t.left, [&](int n, int m, const Felt &q)
            {
                if (t.down > 0 && begins < 0) for (const Rig::Part &p : b.rig().parts) if (b.rig().ground(p.at.x, p.at.z) < -0.1) { begins = n; break; } // The first of him is beyond the edge
                if (begins < 0 || n < begins || n > begins + 60) return;
                for (size_t g = 0; g < 4; ++g) if (at[g] < 0 && range[g].surprise(m, q[g]) > range[g].heard) at[g] = n;
            });
            if (f >= 0) ++falls, fell.push_back((f - begins) / 30.0);
            int least = 1 << 30;
            for (size_t g = 0; g < 4; ++g) if (at[g] >= 0) heard[g].push_back((at[g] - begins) / 30.0), least = std::min(least, at[g]);
            if (least == 1 << 30) ++none;
            for (size_t g = 0; g < 4; ++g) first[g] += at[g] == least;
        }
        std::printf("%s: %d of %d fall", t.name, falls, TESTS);
        if (!fell.empty()) std::sort(fell.begin(), fell.end()), std::printf(" (usually after %.2f s)", fell[fell.size() / 2]);
        std::puts("");
        for (size_t g = 0; g < 4; ++g) { std::sort(heard[g].begin(), heard[g].end()); std::printf("   %-8s notices %3zu of %d, usually after %.2f s, first or together %d\n", names[g], heard[g].size(), TESTS, heard[g].empty() ? 0 : heard[g][heard[g].size() / 2], first[g]); }
        std::fflush(stdout);
    }
}
