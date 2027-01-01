#include "../training/alarm.hpp"
#include "../training/stop.hpp"
#include "../training/course.hpp"
#include <emscripten.h>
#include <string>
#include <bit>
#include <cstring>
#include <tuple>
#include <unordered_map>
#include "../include/VoxPeople.hpp"
#include "../include/VoxPerson.hpp"
#include "../include/VoxSkins.hpp"

// Him on a web page: his body, his nerves and a course that goes on for ever. Nothing is worked out beneath the nerves
// As in practice: how late muscles are, soft soles on firm ground, and the weight where this body needs it
__attribute__((constructor(101))) static void settings() { setenv("SLOW", ".035", 1), setenv("LETS_OUT", "1", 1), setenv("WEIGHS", "1", 1); }
namespace
{
    std::unique_ptr<Course> ways; // Another one each time
    double course(double d) { return ways->high(d); }
    enum Does { Walks, Stops, Goes }; // Goes: sets off from standing
    struct One { std::unique_ptr<Standing> stand; Does does{Walks}; int since{0}; double share{1}; bool wishes{true}, last{false}; std::unique_ptr<Whole> body; Inner in; std::shared_ptr<Lies> world = std::make_shared<Lies>(); Alarm alarm; double floor{0}, lane{0}, turning{0}, walked{0}, far{0}, surprise{0}; int at{0}, lies{0}, falls{0}, ticks{0}, lives{0}; std::mt19937 chance; };
    std::unique_ptr<Known> known;
    Nerves nerves, startles, off, halts;
    Step left, right, sets;
    bool wanted = true; // Whether they should walk: what the string says
    double apart = 0; // How far the pose he stands in is turned from his way
    bool can = false; // Catch himself
    std::unique_ptr<Born> born;
    Expectation usual;
    std::vector<One> all;
    std::vector<float> places, cubes, eyes, middles;
    int coarse = 0; // The first so many faces are for whoever is far away
    double wx = 1, wz = 0, spent = 0;
    double wants = 0; // How fast he should turn to the right, radians a second
    bool level = false;
    double along(Vec3 p) { return p.x * wx + p.z * wz; }
    double beside(Vec3 p) { return p.z * wx - p.x * wz; }
    void begins(One &o, double d)
    {
        o.does = Walks, o.share = 1, o.wishes = wanted;
        Whole &b = *o.body;
        // Nobody is anybody's copy: each begins at another moment of the stride, and sways in their own way. Where it's level for a while
        o.at = static_cast<int>(o.chance() % static_cast<unsigned>(known->T)), b.returns(known->start[static_cast<size_t>(o.at)]), Known::sways(b, o.chance, 0.4);
        if (!level) for (;; d += 1) { const double h = course(d); bool even = true; for (double u = -9; u < 9; u += 0.5) even &= std::abs(course(d + u) - h) < 0.01; if (even) break; }
        Lies &l = *o.world;
        l.x = l.z = 0;
        const Vec3 hips = l.out(b.rig().parts[0].at);
        l.x = d * wx - o.lane * wz - hips.x, l.z = d * wz + o.lane * wx - hips.z;
        const double h0 = level ? 0 : course(d);
        for (Rig::Part &p : b.rig().parts) p.at.y += h0, p.oldAt.y += h0;
        for (Rig::Corner &c : b.rig().feet) c.out.y += h0, c.left = c.left < 1e29 ? c.left + h0 : c.left;
        b.rig().ground = [w = o.world](double x, double z) { return level ? 0.0 : course(along(w->out({x, 0, z}))); };
        o.stand->body->rig().ground = b.rig().ground;
        o.turning = 0, ++o.lives, o.alarm = {};
        o.in = {}, b.feels(o.in), o.floor = h0, o.lies = 0, o.ticks = 0;
    }
}
namespace
{
    // Over from one body to the other, and the world with it, so that nothing moves in ours
    void changes(One &o, Does to)
    {
        Whole &from = to == Stops ? *o.body : *o.stand->body, &into = to == Stops ? *o.stand->body : *o.body;
        const double by = to == Stops ? apart : -apart;
        const Vec3 before = o.world->out(from.rig().parts[0].at);
        goes_over(from, into, to == Stops ? o.stand->start : known->start[static_cast<size_t>(o.at)], by);
        o.world->round -= by;
        const Vec3 after = o.world->out(into.rig().parts[0].at);
        o.world->x += before.x - after.x, o.world->z += before.z - after.z;
        o.last = o.at == left.phase, o.does = to, o.since = 0, o.share = 0, o.turning = 0;
    }
}
extern "C"
{
    EMSCRIPTEN_KEEPALIVE void walks(int yes) { wanted = yes; for (One &o : all) o.wishes = yes; } // The string
    EMSCRIPTEN_KEEPALIVE int does(int i) { const One &o = all[static_cast<size_t>(i)]; return o.does == Stops ? o.share < 1 ? 1 : 2 : o.does == Goes && o.since < 60 ? 3 : 0; }
    EMSCRIPTEN_KEEPALIVE int start(int seed)
    {
        ways = std::make_unique<Course>(static_cast<uint32_t>(seed));
        const Puppet who = Puppet::whole(3);
        if (!nerves.read("/nerves")) return -1;
        can = startles.read("/alarm");
        if (!off.read("/off") || !halts.read("/halts") || !left.read("/left") || !right.read("/right") || !sets.read("/sets")) return -2;
        known = std::make_unique<Known>(who, lessonsOf("/list")[0], 0.2, "/none", 1);
        std::ifstream f{"/usual", std::ios::binary};
        for (std::array<float, 2 * Inner::MANY> r; f.read(reinterpret_cast<char *>(r.data()), sizeof r);)
        {
            usual.sum.emplace_back(), usual.square.emplace_back(), usual.many.push_back(1000);
            for (size_t q = 0; q < Inner::MANY; ++q) usual.sum.back()[q] = 1000.0 * r[2 * q], usual.square.back()[q] = 1000.0 * r[2 * q + 1];
        }
        const Vec3 on = known->start[static_cast<size_t>(known->T - 1)].rig.parts[0].at - known->start[0].rig.parts[0].at;
        const double l = std::hypot(on.x, on.z);
        wx = on.x / l, wz = on.z / l;
        const Whole &w = *known->bodies[0];
        born = std::make_unique<Born>(w, 1.2), known->shows_shapes();
        { const Standing one{who, lessonsOf("/standlist")[0], "/stand"}; apart = turned_from(*known, one); }
        constexpr int LOOK = 3;
        const size_t parts = w.rig().parts.size();
        // One surface over all of him. A corner near a seam follows the parts on both sides of it, half and half where they meet, so cloth and skin stretch instead of coming apart.
        // It only needs to know what hangs on what, so it does for any body
        const double unit = w.scale();
        std::vector<std::vector<Material>> grids;
        std::vector<int> wide;
        for (size_t p = 0; p < parts; ++p) grids.push_back(who.pieces()[w.piece(p)].grid()), wide.push_back(who.pieces()[w.piece(p)].size());
        const int N = *std::max_element(wide.begin(), wide.end());
        const auto cell = [N](int x, int y, int z) { return (static_cast<size_t>(z) * N + y) * N + x; };
        std::vector<int> whoseIs(static_cast<size_t>(N) * N * N, -1);
        std::vector<Material> all(whoseIs.size(), 0);
        for (size_t p = 0; p < parts; ++p)
            for (int z = 0; z < wide[p]; ++z) for (int y = 0; y < wide[p]; ++y) for (int x = 0; x < wide[p]; ++x)
                if (const auto m = grids[p][(static_cast<size_t>(z) * wide[p] + y) * wide[p] + x]; m && whoseIs[cell(x, y, z)] < 0) whoseIs[cell(x, y, z)] = static_cast<int>(p), all[cell(x, y, z)] = m;
        const auto own = [&](int x, int y, int z) { return x < 0 || y < 0 || z < 0 || x >= N || y >= N || z >= N ? -1 : whoseIs[cell(x, y, z)]; };
        // A part much smaller than those it is between, as a slice of the neck, has no surface of its own: what is on it bends from the one to the other
        const std::vector<int> cut = whoseIs;
        const auto first = [&](int x, int y, int z) { return x < 0 || y < 0 || z < 0 || x >= N || y >= N || z >= N ? -1 : cut[cell(x, y, z)]; };
        std::vector<int> many(parts, 0);
        for (const int p : cut) if (p >= 0) ++many[static_cast<size_t>(p)];
        const auto &joints = who.joints();
        const auto joined = [&](int a, int b) -> const Puppet::Joint * { for (const auto &t : joints) { const int u = static_cast<int>(w.piece(static_cast<size_t>(a))), v = static_cast<int>(w.piece(static_cast<size_t>(b))); if ((t.a == u && t.b == v) || (t.a == v && t.b == u)) return &t; } return nullptr; };
        std::vector<bool> slight(parts, false);
        for (int p = 0; p < static_cast<int>(parts); ++p) { int n = 0, least = 1 << 30; for (int q = 0; q < static_cast<int>(parts); ++q) if (q != p && joined(p, q)) ++n, least = std::min(least, std::max(many[static_cast<size_t>(q)], 1)); slight[static_cast<size_t>(p)] = n == 2 && w.name(static_cast<size_t>(p)).starts_with("n"); }
        // What two parts hang together by, if need be by way of slight ones
        std::vector<const Puppet::Joint *> held(parts * parts, nullptr);
        for (int p = 0; p < static_cast<int>(parts); ++p) if (!slight[static_cast<size_t>(p)])
        {
            std::vector<std::pair<int, const Puppet::Joint *>> next{{p, nullptr}};
            std::vector<bool> seen(parts, false);
            seen[static_cast<size_t>(p)] = true;
            while (!next.empty())
            {
                const auto [a, by] = next.back();
                next.pop_back();
                for (int q = 0; q < static_cast<int>(parts); ++q) if (const auto *t = joined(a, q); t && !seen[static_cast<size_t>(q)]) { seen[static_cast<size_t>(q)] = true; if (slight[static_cast<size_t>(q)]) next.push_back({q, t}); else held[static_cast<size_t>(p) * parts + static_cast<size_t>(q)] = t; }
            }
        }
        const auto hangs = [&](int a, int b) { return held[static_cast<size_t>(a) * parts + static_cast<size_t>(b)]; };
        // The nearest part that isn't slight, for a place on a slight one
        const auto proper = [&](Vec3 v, int p)
        {
            if (!slight[static_cast<size_t>(p)]) return p;
            double best = 1e9;
            int is = p;
            for (int z = std::max(0, static_cast<int>(v.z) - 9); z < std::min(N, static_cast<int>(v.z) + 10); ++z) for (int y = std::max(0, static_cast<int>(v.y) - 9); y < std::min(N, static_cast<int>(v.y) + 10); ++y) for (int x = std::max(0, static_cast<int>(v.x) - 9); x < std::min(N, static_cast<int>(v.x) + 10); ++x)
                if (const int q = cut[cell(x, y, z)]; q >= 0 && !slight[static_cast<size_t>(q)] && (w.name(static_cast<size_t>(q)) == "head" || w.name(static_cast<size_t>(q)) == "chest")) { const Vec3 d = Vec3{x + .5, y + .5, z + .5} - v; if (const double far = dot(d, d); far < best) best = far, is = q; }
            return is;
        };
        for (int z = 0; z < N; ++z) for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) if (const int p = first(x, y, z); p >= 0) whoseIs[cell(x, y, z)] = proper(Vec3{x + .5, y + .5, z + .5}, p);
        // Where Puppet::person puts them all
        int from[3]{999, 999, 999}, to[3]{-999, -999, -999};
        for (int i = 0; i < Person::PARTS; ++i)
        {
            const auto g = Person::growPart(i, static_cast<Person::Look>(LOOK)).grid();
            const auto c = Person::place(i, static_cast<Person::Look>(LOOK)).corner;
            size_t k = 0;
            for (int z = 0; z < 64; ++z) for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) if (g[k++]) { const int q[3]{x + c[0], y + c[1], z + c[2]}; for (int a = 0; a < 3; ++a) from[a] = std::min(from[a], q[a]), to[a] = std::max(to[a], q[a] + 1); }
        }
        const int shift[3]{64 - (from[0] + to[0]) / 2, -from[1], 64 - (from[2] + to[2]) / 2};
        constexpr int WAYS[6][3]{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        // The head and both hands in finer voxels, each part of them belonging to the nearest of his own
        struct Fine { std::vector<Material> has; std::vector<int> whose; int n; double finer; Vec3 at; };
        std::vector<Fine> fines;
        const auto isHead = [&](size_t p) { return w.name(p) == "head" || w.name(p) == "nape" || w.name(p) == "neck"; };
        const auto isHand = [&](size_t p) { return w.name(p).starts_with("hand") || w.name(p).starts_with("forearm"); };
        for (int k = 0; k < 3; ++k)
        {
            const auto &sk = voxigen::SKINS[LOOK][k];
            const VoxDag tree = Person::growSkin(k, static_cast<Person::Look>(LOOK));
            Fine f{tree.grid(), {}, static_cast<int>(tree.size()), static_cast<double>(sk.finer), Vec3{static_cast<double>(sk.corner[0] + shift[0]), static_cast<double>(sk.corner[1] + shift[1]), static_cast<double>(sk.corner[2] + shift[2])}};
            f.whose.assign(f.has.size(), -1);
            std::vector<std::pair<Vec3, int>> near; // Voxels of his that this one is drawn over
            for (int z = 0; z < N; ++z) for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x)
                if (const int p = first(x, y, z); p >= 0 && (k == 0 ? isHead(static_cast<size_t>(p)) : isHand(static_cast<size_t>(p)) && w.name(static_cast<size_t>(p)).ends_with(k == 1 ? ".l" : ".r"))) near.push_back({Vec3{x + .5, y + .5, z + .5}, p});
            size_t at = 0;
            for (int z = 0; z < f.n; ++z) for (int y = 0; y < f.n; ++y) for (int x = 0; x < f.n; ++x, ++at) if (f.has[at])
            {
                const Vec3 q = Vec3{x + .5, y + .5, z + .5} * (1 / f.finer) + f.at;
                if (const int p = first(static_cast<int>(q.x), static_cast<int>(q.y), static_cast<int>(q.z)); p >= 0 && (k == 0 ? isHead(static_cast<size_t>(p)) : isHand(static_cast<size_t>(p)))) { f.whose[at] = p; continue; }
                double best = 1e9;
                for (const auto &[v, p] : near) if (const Vec3 d = v - q; dot(d, d) < best) best = dot(d, d), f.whose[at] = p;
            }
            at = 0;
            if (k == 0) for (int z = 0; z < f.n; ++z) for (int y = 0; y < f.n; ++y) for (int x = 0; x < f.n; ++x, ++at) if (f.whose[at] >= 0) f.whose[at] = proper(Vec3{x + .5, y + .5, z + .5} * (1 / f.finer) + f.at, f.whose[at]);
            fines.push_back(std::move(f));
        }
        // Skin only shows where he is bare: a stray voxel of it in his clothes takes the colour around it
        std::array<int, 256> counted{};
        for (const Material m : fines[1].has) if (m) ++counted[static_cast<uint8_t>(m)];
        const auto skin = static_cast<Material>(std::max_element(counted.begin(), counted.end()) - counted.begin());
        const auto bare = [&](uint32_t c) { const auto b = MATERIAL_COLORS[skin]; int off = 0; for (int k = 0; k < 24; k += 8) off += std::abs(static_cast<int>(c >> k & 255) - static_cast<int>(b >> k & 255)); return off < 90; };
        for (int again = 0; again < 4; ++again)
            for (int z = 1; z + 1 < N; ++z) for (int y = 1; y + 1 < N; ++y) for (int x = 1; x + 1 < N; ++x)
                if (const int p = own(x, y, z); p >= 0 && bare(MATERIAL_COLORS[all[cell(x, y, z)]]) && (w.name(static_cast<size_t>(p)).starts_with("thigh") || w.name(static_cast<size_t>(p)).starts_with("hips") || w.name(static_cast<size_t>(p)).starts_with("shin")))
                {
                    std::array<int, 256> round{};
                    for (int c = -1; c < 2; ++c) for (int b = -1; b < 2; ++b) for (int a = -1; a < 2; ++a) if (own(x + a, y + b, z + c) == p) if (const Material m = all[cell(x + a, y + b, z + c)]; !bare(MATERIAL_COLORS[m])) ++round[static_cast<uint8_t>(m)];
                    if (const auto best = std::max_element(round.begin(), round.end()); *best) all[cell(x, y, z)] = static_cast<Material>(best - round.begin());
                }
        // Seams: corners shared by two parts of which one hangs on the other
        std::vector<std::vector<std::vector<Vec3>>> seams(parts, std::vector<std::vector<Vec3>>(parts));
        const auto meets = [&](int a, int b, const Vec3 *corners)
        {
            const Puppet::Joint *t = hangs(a, b);
            if (!t) return;
            for (int c = 0; c < 4; ++c) if (const Vec3 d = corners[c] - t->at; dot(d, d) < 9 * 9) seams[static_cast<size_t>(a)][static_cast<size_t>(b)].push_back(corners[c]), seams[static_cast<size_t>(b)][static_cast<size_t>(a)].push_back(corners[c]);
        };
        // The four corners of a side, in the order that the page draws them
        const auto square = [&](Vec3 low, double size, int side, Vec3 *into)
        {
            const int axis = side / 2;
            for (int c = 0; c < 4; ++c) { double v[3]{0, 0, 0}; v[axis] = side % 2 ? 0 : 1, v[(axis + 1) % 3] = c & 1, v[(axis + 2) % 3] = c >> 1; into[c] = low + Vec3{v[0], v[1], v[2]} * size; }
        };
        Vec3 four[4];
        for (int z = 0; z < N; ++z) for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) if (const int p = own(x, y, z); p >= 0)
            for (int side = 0; side < 6; side += 2) if (const int q = own(x + WAYS[side][0], y + WAYS[side][1], z + WAYS[side][2]); q >= 0 && q != p) square(Vec3{double(x), double(y), double(z)}, 1, side, four), meets(p, q, four);
        for (const Fine &f : fines)
            for (int z = 0; z < f.n; ++z) for (int y = 0; y < f.n; ++y) for (int x = 0; x < f.n; ++x) if (const int p = f.whose[(static_cast<size_t>(z) * f.n + y) * f.n + x]; p >= 0)
                for (int side = 0; side < 6; side += 2)
                {
                    const int u = x + WAYS[side][0], v = y + WAYS[side][1], t = z + WAYS[side][2];
                    if (u >= f.n || v >= f.n || t >= f.n) continue;
                    if (const int q = f.whose[(static_cast<size_t>(t) * f.n + v) * f.n + u]; q >= 0 && q != p) square(Vec3{double(x), double(y), double(z)} * (1 / f.finer) + f.at, 1 / f.finer, side, four), meets(p, q, four);
                }
        const auto apart = [](const std::vector<Vec3> &a, Vec3 v) { double best = 1e9; for (const Vec3 &s : a) { const Vec3 d = s - v; best = std::min(best, dot(d, d)); } return std::sqrt(best); };
        // How far a seam is felt: never as far as the middle of the way to the next one
        std::vector<std::vector<double>> reach(parts, std::vector<double>(parts, 0));
        for (size_t p = 0; p < parts; ++p) for (size_t q = 0; q < parts; ++q) if (!seams[p][q].empty())
        {
            auto &e = seams[p][q];
            std::sort(e.begin(), e.end(), [](Vec3 a, Vec3 b) { return std::tie(a.x, a.y, a.z) < std::tie(b.x, b.y, b.z); });
            e.erase(std::unique(e.begin(), e.end(), [](Vec3 a, Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }), e.end());
        }
        for (size_t p = 0; p < parts; ++p) for (size_t q = 0; q < parts; ++q) if (!seams[p][q].empty())
        {
            double r = 5;
            for (size_t o = 0; o < parts; ++o) if (o != q && !seams[p][o].empty()) { double sum = 0; for (const Vec3 &v : seams[p][q]) sum += apart(seams[p][o], v); r = std::min(r, 0.5 * sum / static_cast<double>(seams[p][q].size())); }
            reach[p][q] = std::max(0.8, r);
        }
        for (size_t p = 0; p < parts; ++p) for (size_t q = 0; q < p; ++q) reach[p][q] = reach[q][p] = std::min(reach[p][q], reach[q][p]);
        // One side of a voxel, before its corners are drawn together
        struct Side { Vec3 at[4]; uint64_t key[4]; double share[4]; Vec3 lies; double open; uint32_t colour; int whose, other, side; };
        std::vector<Side> sides;
        const auto face = [&](const int *grid, double size, Vec3 from, int side, int whose, uint32_t c, Vec3 lies, double open, auto &&group)
        {
            Side f;
            const auto p = static_cast<size_t>(whose);
            square(Vec3{double(grid[0]), double(grid[1]), double(grid[2])} * size + from, size, side, f.at);
            Vec3 at[4];
            square(Vec3{double(grid[0]), double(grid[1]), double(grid[2])}, 1, side, at);
            const Vec3 flat = (f.at[0] + f.at[3]) * .5;
            size_t other = p;
            double least = 1e9;
            for (size_t q = 0; q < parts; ++q) if (!seams[p][q].empty()) if (const double d = apart(seams[p][q], flat) / reach[p][q]; d < least) least = d, other = q;
            for (int k = 0; k < 4; ++k)
            {
                f.share[k] = other != p && least < 1.6 ? 0.5 * std::max(0.0, 1 - apart(seams[p][other], f.at[k]) / reach[p][other]) : 0;
                const int x = static_cast<int>(at[k].x + .5), y = static_cast<int>(at[k].y + .5), z = static_cast<int>(at[k].z + .5);
                f.key[k] = ((static_cast<uint64_t>(z) * 512 + y) * 512 + x) * 32 + static_cast<uint64_t>(group(x, y, z));
            }
            f.lies = lies, f.open = open, f.colour = c, f.whose = whose, f.other = static_cast<int>(other), f.side = side;
            sides.push_back(f);
        };
        // Draws the corners of a surface together: every one towards the middle of those next to it, but not far. Where the surface ends they stay
        const auto draws = [&](double size)
        {
            std::unordered_map<uint64_t, int> ids;
            std::vector<Vec3> at, was, lies;
            std::vector<std::vector<int>> by;
            std::unordered_map<uint64_t, int> edges;
            std::vector<std::array<int, 4>> of;
            const auto edge = [](int a, int b) { return static_cast<uint64_t>(std::min(a, b)) << 32 | static_cast<uint32_t>(std::max(a, b)); };
            for (const Side &f : sides)
            {
                std::array<int, 4> c{};
                for (size_t k = 0; k < 4; ++k)
                {
                    const auto [it, fresh] = ids.try_emplace(f.key[k], static_cast<int>(at.size()));
                    if (fresh) at.push_back(f.at[k]), lies.push_back({0, 0, 0}), by.emplace_back();
                    c[k] = it->second, lies[static_cast<size_t>(c[k])] = lies[static_cast<size_t>(c[k])] + f.lies;
                }
                for (const auto &[a, b] : {std::pair{0, 1}, {1, 3}, {3, 2}, {2, 0}}) ++edges[edge(c[static_cast<size_t>(a)], c[static_cast<size_t>(b)])];
                of.push_back(c);
            }
            std::vector<bool> stays(at.size(), false);
            for (const auto &[e, n] : edges)
            {
                const auto a = static_cast<size_t>(e >> 32), b = static_cast<size_t>(e & 0xffffffff);
                by[a].push_back(static_cast<int>(b)), by[b].push_back(static_cast<int>(a));
                if (n == 1) stays[a] = stays[b] = true;
            }
            was = at;
            for (int again = 0; again < 3; ++again)
            {
                std::vector<Vec3> next = at;
                for (size_t i = 0; i < at.size(); ++i) if (!stays[i])
                {
                    Vec3 sum{0, 0, 0};
                    for (const int o : by[i]) sum = sum + at[static_cast<size_t>(o)];
                    Vec3 off = at[i] * 0.35 + sum * (0.65 / static_cast<double>(by[i].size())) - was[i];
                    const double far = std::sqrt(dot(off, off));
                    if (far > 0.7 * size) off = off * (0.7 * size / far);
                    next[i] = was[i] + off;
                }
                at = next;
            }
            for (size_t f = 0; f < sides.size(); ++f)
                for (size_t k = 0; k < 4; ++k)
                {
                    const auto c = static_cast<size_t>(of[f][k]);
                    const Side &q = sides[f];
                    const Vec3 v = at[c] * unit - w.rig().parts[static_cast<size_t>(q.whose)].center, off = at[c] - was[c], n = lies[c] * (1 / std::max(1e-6, std::sqrt(dot(lies[c], lies[c]))));
                    const auto byte = [](double d) { return static_cast<uint8_t>(static_cast<int8_t>(std::lround(std::clamp(d, -1.0, 1.0) * 127))); };
                    const uint8_t last[16]{byte(n.x), byte(n.y), byte(n.z), byte(q.open), static_cast<uint8_t>(q.colour >> 16), static_cast<uint8_t>(q.colour >> 8), static_cast<uint8_t>(q.colour), static_cast<uint8_t>(q.side), static_cast<uint8_t>(q.whose), static_cast<uint8_t>(q.other), static_cast<uint8_t>(std::lround(q.share[k] * 255)), 0, byte(off.x), byte(off.y), byte(off.z), 0};
                    float more[4];
                    std::memcpy(more, last, 16);
                    for (double d : {v.x, v.y, v.z}) cubes.push_back(static_cast<float>(d));
                    cubes.insert(cubes.end(), more, more + 4);
                }
            sides.clear();
        };
        // How open to the sky a side is: what is full in a ball in front of it takes the light away
        const auto open = [&](int side, int far, auto &&full)
        {
            int n = 0, has = 0;
            const int *d = WAYS[side], out = far - 1;
            for (int c = -far; c <= far; ++c) for (int b = -far; b <= far; ++b) for (int a = -far; a <= far; ++a) if (a * a + b * b + c * c <= far * far + 1) ++n, has += full(a + d[0] * out, b + d[1] * out, c + d[2] * out) ? 1 : 0;
            return std::clamp(1.12 - 1.9 * static_cast<double>(has) / n, 0.0, 1.0);
        };
        // Whose surface a corner is on, where two touch that aren't joined, as an arm and a hip
        const auto bunch = [&](int p, int x, int y, int z)
        {
            int here[8], n = 0;
            for (int k = 0; k < 8; ++k) if (const int o = own(x - (k & 1), y - (k >> 1 & 1), z - (k >> 2)); o >= 0) here[n++] = o;
            uint32_t mine = 1U << p;
            for (int again = 0; again < 3; ++again) for (int k = 0; k < n; ++k) if (!(mine >> here[k] & 1)) for (int o = 0; o < static_cast<int>(parts); ++o) if (mine >> o & 1 && hangs(o, here[k])) mine |= 1U << here[k];
            return std::countr_zero(mine);
        };
        // Away from what is full nearby
        const auto lie = [&](int side, int far, auto &&full)
        {
            Vec3 v{0, 0, 0};
            for (int c = -far; c <= far; ++c) for (int b = -far; b <= far; ++b) for (int a = -far; a <= far; ++a) if (a * a + b * b + c * c <= far * far + 1 && full(a, b, c)) v = v - Vec3{double(a), double(b), double(c)};
            const double l = std::sqrt(dot(v, v));
            const Vec3 straight{double(WAYS[side][0]), double(WAYS[side][1]), double(WAYS[side][2])};
            return l < 1e-6 ? straight : v * (1 / l);
        };
        const auto shell = [&](auto &&has)
        {
            for (int z = 0; z < N; ++z) for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x)
                if (const int p = own(x, y, z); p >= 0 && has(first(x, y, z), y))
                    for (int side = 0; side < 6; ++side)
                    {
                        const int *d = WAYS[side], q = own(x + d[0], y + d[1], z + d[2]);
                        if (q < 0 || !has(first(x + d[0], y + d[1], z + d[2]), y + d[1]) || (q != p && !hangs(p, q)))
                        {
                            const int at[3]{x, y, z};
                            const auto full = [&](int a, int b, int c) { const int o = own(x + a, y + b, z + c); return o >= 0 && (o == p || hangs(o, p)); };
                            if (q < 0 || !hangs(p, q)) face(at, 1, {0, 0, 0}, side, p, MATERIAL_COLORS[all[cell(x, y, z)]], lie(side, 3, full), open(side, 4, full), [&](int a, int b, int c) { return bunch(p, a, b, c); });
                        }
                    }
        };
        shell([](int, int) { return true; });
        draws(1);
        coarse = static_cast<int>(cubes.size() / 28);
        shell([&](int o, int y) { const auto p = static_cast<size_t>(o); return !isHead(p) && !(isHand(p) && y - shift[1] < voxigen::SKINS[LOOK][w.name(p).ends_with(".l") ? 1 : 2].cut); });
        draws(1);
        for (const Fine &f : fines)
        {
            for (int z = 0; z < f.n; ++z) for (int y = 0; y < f.n; ++y) for (int x = 0; x < f.n; ++x)
                if (const size_t at = (static_cast<size_t>(z) * f.n + y) * f.n + x; f.has[at])
                    for (int side = 0; side < 6; ++side)
                    {
                        const int *d = WAYS[side], u = x + d[0], v = y + d[1], t = z + d[2];
                        if (u < 0 || v < 0 || t < 0 || u >= f.n || v >= f.n || t >= f.n || !f.has[(static_cast<size_t>(t) * f.n + v) * f.n + u])
                        {
                            const int g[3]{x, y, z};
                            const auto full = [&](int a, int b, int c) { const int i = x + a, j = y + b, k = z + c; return i >= 0 && j >= 0 && k >= 0 && i < f.n && j < f.n && k < f.n && f.has[(static_cast<size_t>(k) * f.n + j) * f.n + i]; };
                            face(g, 1 / f.finer, f.at, side, f.whose[at], MATERIAL_COLORS[f.has[at]], lie(side, 2, full), open(side, 5, full), [](int, int, int) { return 0; });
                        }
                    }
            draws(1 / f.finer);
        }
        size_t head = 0;
        for (size_t p = 0; p < parts; ++p) if (w.name(p) == "head") head = p;
        for (const auto &e : voxigen::EYES[LOOK])
        {
            const Vec3 v = (Vec3{e[0], e[1], e[2]} * (1 / fines[0].finer) + fines[0].at) * unit - w.rig().parts[head].center;
            for (double q : {v.x, v.y, v.z, e[3] / fines[0].finer * unit, static_cast<double>(head)}) eyes.push_back(static_cast<float>(q));
        }
        for (const Rig::Part &p : w.rig().parts) for (double q : {p.center.x, p.center.y, p.center.z}) middles.push_back(static_cast<float>(q));
        if (std::getenv("SEAMS")) for (size_t p = 0; p < parts; ++p) for (size_t q = 0; q < p; ++q) if (hangs(static_cast<int>(p), static_cast<int>(q))) std::printf("%s - %s: %zu corners, felt for %.1f\n", w.name(p).c_str(), w.name(q).c_str(), seams[p][q].size(), reach[p][q]);
        return static_cast<int>(w.rig().parts.size());
    }
    EMSCRIPTEN_KEEPALIVE float *cubesAt() { return cubes.data(); }
    EMSCRIPTEN_KEEPALIVE int cubesMany() { return static_cast<int>(cubes.size() / 28); }
    EMSCRIPTEN_KEEPALIVE float *middlesAt() { return middles.data(); }
    EMSCRIPTEN_KEEPALIVE int coarseMany() { return coarse; }
    EMSCRIPTEN_KEEPALIVE float *eyesAt() { return eyes.data(); }
    EMSCRIPTEN_KEEPALIVE double scale() { return known->bodies[0]->scale(); }
    EMSCRIPTEN_KEEPALIVE double wayX() { return wx; }
    EMSCRIPTEN_KEEPALIVE double wayZ() { return wz; }
    EMSCRIPTEN_KEEPALIVE double high(double d) { return level ? 0 : course(d); }
    EMSCRIPTEN_KEEPALIVE void flat(int yes) { level = yes; for (One &o : all) begins(o, o.far); }
    EMSCRIPTEN_KEEPALIVE void people(int n)
    {
        const Puppet who = Puppet::whole(3);
        while (static_cast<int>(all.size()) > n) all.pop_back();
        while (static_cast<int>(all.size()) < n) { One o; o.stand = std::make_unique<Standing>(who, lessonsOf("/standlist")[0], "/stand"); o.chance.seed(static_cast<unsigned>(emscripten_random() * 4e9)); o.body = std::make_unique<Whole>(who, known->lesson.motion), o.body->place(0, 0, 0, 0), o.body->loosens(false), o.body->within(true), o.body->guide({}, 0); const int i = static_cast<int>(all.size());
            // Beside the first one, and going the same way
            const double off = (i % 2 ? 1 : -1) * std::ceil(i / 2.0) * 9, way = i ? -all[0].world->round : 0;
            o.world->round = -way, o.lane = (i ? all[0].lane : 0) + off * std::cos(way);
            const double d = i ? all[0].far - off * std::sin(way) : 3;
            all.push_back(std::move(o)), begins(all.back(), d); }
        places.resize(all.size() * known->bodies[0]->rig().parts.size() * 7);
    }
    // One thought for everybody, a thirtieth of a second
    EMSCRIPTEN_KEEPALIVE float *thinks()
    {
        size_t n = 0;
        spent = 0;
        for (One &o : all)
        {
            // Somebody pulls the string: he walks on to where a last step can begin, and then it's the body that knows how to stand
            if ((o.does == Walks || (o.does == Goes && o.since > 120)) && !o.wishes && !o.lies && o.ticks > 20 && (o.at == right.phase || (o.at == left.phase && o.does == Walks))) changes(o, Stops);
            else if (o.does == Stops && o.wishes && !o.lies && o.since > 60) o.at = sets.phase, changes(o, Goes);
            const bool stands = o.does == Stops;
            Whole &b = stands ? *o.stand->body : *o.body;
            if (stands && o.share < 1) goes_over(b, *o.body, known->start[static_cast<size_t>(o.at)], -apart);
            Whole &w = *o.body;
            const double before = emscripten_get_now();
            double y = 1e9;
            for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; const Vec3 v = q.at + turned(q.turn, c.at - q.center); y = std::min(y, b.rig().ground(v.x, v.z)); }
            if (y < 1e8) o.floor += (y - o.floor) * 0.3;
            std::vector<double> x = known->feels(w, o.at);
            x[2] -= 0.3 * o.floor;
            std::vector<float> asked = known->asked(x, o.at);
            const auto s = usual.surprises(static_cast<size_t>(o.at), o.in);
            for (float f : o.in.feels) asked.push_back(f);
            for (double q : s) asked.push_back(static_cast<float>(std::clamp(q / 5, -3.0, 3.0)));
            std::vector<float> does = known->calm;
            const std::vector<float> kept = asked, a = nerves.think(std::move(asked));
            for (size_t m = 0; m < a.size(); ++m) does[m] = std::clamp(a[m], -1.5F, 1.5F) + 0.012F * std::normal_distribution<float>{}(o.chance);
            if (o.does != Walks)
            {
                o.share = std::min(1.0, o.share + Whole::TICK / (stands ? 0.9 : 0.7));
                const double soft = o.share * o.share * (3 - 2 * o.share);
                std::vector<float> still(o.stand->calm);
                std::vector<double> felt;
                static const std::vector<double> pose = o.stand->body->shape(0);
                const auto &moves = known->shapes[static_cast<size_t>(known->after(o.at))];
                if (stands || soft < 1)
                {
                    if (!stands) goes_over(w, *o.stand->body, o.stand->start, apart);
                    felt = o.stand->feels(*o.stand->body, o.floor), o.stand->answer(felt, still);
                }
                if (stands) { if (soft < 1) between(moves, does.data(), pose, still.data(), known->P - 1, soft); (o.last ? left : right).adds(o.since, false, still), does = still;
                    // What practice added to it: he feels the string, how long already, and where in the stride that was
                    std::vector<float> ask;
                    for (double v : felt) ask.push_back(static_cast<float>(std::clamp(v, -3.0, 3.0)));
                    for (float v : o.in.feels) ask.push_back(v);
                    ask.push_back(1), ask.push_back(static_cast<float>(o.share)), ask.push_back(static_cast<float>(std::min(1.0, o.since / 60.0)));
                    for (int h = 1; h < 3; ++h) ask.push_back(static_cast<float>(std::sin(6.2831853 * h * o.at / known->T) * (1 - soft))), ask.push_back(static_cast<float>(std::cos(6.2831853 * h * o.at / known->T) * (1 - soft)));
                    const std::vector<float> l = halts.think(ask);
                    for (size_t m = 0; m < l.size(); ++m) does[m] += l[m];
                }
                else
                {
                    if (soft < 1) between(pose, still.data(), moves, does.data(), known->P - 1, soft);
                    sets.adds(o.since, true, does);
                    const std::vector<float> l = off.think(kept);
                    for (size_t m = 0; m < l.size(); ++m) does[m] += l[m]; // That it keeps: a walk of its own, that it found on the way
                }
                ++o.since;
            }
            // What doesn't belong to a walk wakes the alarm, and then he may do anything
            const Vec3 hips = b.rig().parts[0].at;
            const float keeps = static_cast<float>(Alarm::keeps(std::clamp((hips.y - b.rig().ground(hips.x, hips.z)) / known->high[static_cast<size_t>(o.at)], 0.0, 1.05)));
            for (size_t m = 0; m < a.size(); ++m) does[m] *= keeps;
            if (const double awake = o.alarm.hears((o.does == Stops || (o.does == Goes && o.since < 90)) && !o.lies ? 0 : o.ticks > 6 ? Expectation::all(s) : 0); awake > 0)
            {
                std::vector<float> more(a.size(), 0.0F);
                born->adds(b, Vec3{wx, 0, wz}, more);
                if (can) { const std::vector<float> l = startles.think(kept); for (size_t m = 0; m < more.size(); ++m) more[m] += l[m]; }
                for (size_t m = 0; m < more.size(); ++m) does[m] = std::clamp(does[m] + static_cast<float>(awake * std::clamp(1.6 - o.lies / 25.0, 0.0, 1.0)) * more[m], -4.0F, 4.0F);
            }
            spent += emscripten_get_now() - before;
            const Vec3 from = b.rig().parts[0].at;
            b.act(does.data()), b.feels(o.in);
            if (!o.lies) o.walked += (b.rig().parts[0].at.x - from.x) * wx + (b.rig().parts[0].at.z - from.z) * wz;
            if (o.turning += ((o.lies || o.does == Stops || (o.does == Goes && o.since < 90) ? 0 : wants) - o.turning) * 0.15; o.ticks > 10 && std::abs(o.turning) > 1e-5)
            {
                faces(b, o.in, *o.world, -o.turning * Whole::TICK); // Nothing pushes him round: it's his own way of going that is suddenly wrong
            }
            o.surprise = o.ticks > 6 && o.does != Stops ? Expectation::all(s) : 0;
            o.at = known->after(o.at), ++o.ticks;
            const Rig::Part &h = b.rig().parts[0];
            o.far = along(o.world->out(h.at));
            if (!o.lies) o.lane = beside(o.world->out(h.at));
            if (!o.lies && !(h.at.y >= known->high[static_cast<size_t>(o.at)] - 4 + b.rig().ground(h.at.x, h.at.z) - 0.9)) o.lies = 1, ++o.falls;
            if (o.lies && ++o.lies > 75) begins(o, std::max(3.0, o.far)); // Up again where it's level
            const Quat way = about(Vec3{0, 1, 0}, o.world->round);
            for (const Rig::Part &p : b.rig().parts) { const Vec3 v = o.world->out(p.at); const Quat t = way * p.turn; for (double q : {v.x, v.y, v.z, t.x, t.y, t.z, t.w}) places[n++] = static_cast<float>(q); }
        }
        return places.data();
    }
    EMSCRIPTEN_KEEPALIVE double nervesTook() { return spent; }
    EMSCRIPTEN_KEEPALIVE double far(int i) { return all[static_cast<size_t>(i)].far; }
    EMSCRIPTEN_KEEPALIVE void steer(double degrees) { wants = degrees / 57.29578; } // A second, to the right
    EMSCRIPTEN_KEEPALIVE double walked(int i) { return all[static_cast<size_t>(i)].walked; }
    EMSCRIPTEN_KEEPALIVE double heading(int i) { const One &o = all[static_cast<size_t>(i)]; return -(o.world->round + (o.does == Stops ? apart : 0)); }
    EMSCRIPTEN_KEEPALIVE int lives(int i) { return all[static_cast<size_t>(i)].lives; }
    EMSCRIPTEN_KEEPALIVE double surprise(int i) { return all[static_cast<size_t>(i)].surprise; }
    EMSCRIPTEN_KEEPALIVE int falls(int i) { return all[static_cast<size_t>(i)].falls; }
}
