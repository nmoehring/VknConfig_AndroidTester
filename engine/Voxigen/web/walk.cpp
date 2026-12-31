#include "../training/known.hpp"
#include "../training/course.hpp"
#include <emscripten.h>
#include <string>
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
    // For him ahead is always the same way, and the world goes round him. This is how his world lies in ours
    struct Lies { double round{0}, x{0}, z{0}; Vec3 out(Vec3 v) const { const Vec3 w = turned(about(Vec3{0, 1, 0}, round), Vec3{v.x, 0, v.z}); return {w.x + x, v.y, w.z + z}; } };
    struct One { std::unique_ptr<Whole> body; Inner in; std::shared_ptr<Lies> world = std::make_shared<Lies>(); double floor{0}, lane{0}, turning{0}, walked{0}, far{0}, surprise{0}; int at{0}, lies{0}, falls{0}, ticks{0}, lives{0}; std::mt19937 chance; };
    std::unique_ptr<Known> known;
    Nerves nerves;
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
        o.turning = 0, ++o.lives;
        o.in = {}, b.feels(o.in), o.floor = h0, o.lies = 0, o.ticks = 0;
    }
}
extern "C"
{
    EMSCRIPTEN_KEEPALIVE int start(int seed)
    {
        ways = std::make_unique<Course>(static_cast<uint32_t>(seed));
        const Puppet who = Puppet::whole(3);
        if (!nerves.read("/nerves")) return -1;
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
                if (const int p = own(x, y, z); p >= 0 && (k == 0 ? isHead(static_cast<size_t>(p)) : isHand(static_cast<size_t>(p)) && w.name(static_cast<size_t>(p)).ends_with(k == 1 ? ".l" : ".r"))) near.push_back({Vec3{x + .5, y + .5, z + .5}, p});
            size_t at = 0;
            for (int z = 0; z < f.n; ++z) for (int y = 0; y < f.n; ++y) for (int x = 0; x < f.n; ++x, ++at) if (f.has[at])
            {
                const Vec3 q = Vec3{x + .5, y + .5, z + .5} * (1 / f.finer) + f.at;
                if (const int p = own(static_cast<int>(q.x), static_cast<int>(q.y), static_cast<int>(q.z)); p >= 0 && (k == 0 ? isHead(static_cast<size_t>(p)) : isHand(static_cast<size_t>(p)))) { f.whose[at] = p; continue; }
                double best = 1e9;
                for (const auto &[v, p] : near) if (const Vec3 d = v - q; dot(d, d) < best) best = dot(d, d), f.whose[at] = p;
            }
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
        const auto &joints = who.joints();
        const auto hangs = [&](int a, int b) -> const Puppet::Joint * { for (const auto &t : joints) { const int u = static_cast<int>(w.piece(static_cast<size_t>(a))), v = static_cast<int>(w.piece(static_cast<size_t>(b))); if ((t.a == u && t.b == v) || (t.a == v && t.b == u)) return &t; } return nullptr; };
        const auto meets = [&](int a, int b, const Vec3 *corners)
        {
            const Puppet::Joint *t = hangs(a, b);
            if (!t) return;
            for (int c = 0; c < 4; ++c) if (const Vec3 d = corners[c] - t->at; dot(d, d) < 8 * 8) seams[static_cast<size_t>(a)][static_cast<size_t>(b)].push_back(corners[c]), seams[static_cast<size_t>(b)][static_cast<size_t>(a)].push_back(corners[c]);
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
        // Where, whose; its colour, and how large it is with its side: 0 to 5; which way the cloth really lies here, and the other part; how much each corner is the other's
        const auto face = [&](Vec3 low, double size, int side, int whose, uint32_t c, Vec3 lies)
        {
            const auto p = static_cast<size_t>(whose);
            square(low, size, side, four);
            const Vec3 middle = low + Vec3{.5, .5, .5} * size, flat = (four[0] + four[3]) * .5;
            size_t other = p;
            double least = 1e9;
            for (size_t q = 0; q < parts; ++q) if (!seams[p][q].empty()) if (const double d = apart(seams[p][q], flat) / reach[p][q]; d < least) least = d, other = q;
            const Vec3 a = middle * unit - w.rig().parts[p].center;
            double share[4]{0, 0, 0, 0};
            if (other != p && least < 1.6) for (int k = 0; k < 4; ++k) share[k] = 0.5 * std::max(0.0, 1 - apart(seams[p][other], four[k]) / reach[p][other]);
            for (double q : {a.x, a.y, a.z, static_cast<double>(p), (c >> 16 & 255) / 255.0, (c >> 8 & 255) / 255.0, (c & 255) / 255.0, size * unit + 10.0 * side, lies.x, lies.y, lies.z, static_cast<double>(other), share[0], share[1], share[2], share[3]}) cubes.push_back(static_cast<float>(q));
        };
        // Away from what is full nearby
        const auto lie = [](int side, int far, auto &&full)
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
                if (const int p = own(x, y, z); p >= 0 && has(p, y))
                    for (int side = 0; side < 6; ++side)
                    {
                        const int *d = WAYS[side], q = own(x + d[0], y + d[1], z + d[2]);
                        if (q < 0 || !has(q, y + d[1]) || (q != p && !hangs(p, q))) face(Vec3{double(x), double(y), double(z)}, 1, side, p, MATERIAL_COLORS[all[cell(x, y, z)]], lie(side, 3, [&](int a, int b, int c) { const int o = own(x + a, y + b, z + c); return o >= 0 && (o == p || hangs(o, p)); }));
                    }
        };
        shell([](int, int) { return true; });
        coarse = static_cast<int>(cubes.size() / 16);
        shell([&](int o, int y) { const auto p = static_cast<size_t>(o); return !isHead(p) && !(isHand(p) && y - shift[1] < voxigen::SKINS[LOOK][w.name(p).ends_with(".l") ? 1 : 2].cut); });
        for (const Fine &f : fines)
            for (int z = 0; z < f.n; ++z) for (int y = 0; y < f.n; ++y) for (int x = 0; x < f.n; ++x)
                if (const size_t at = (static_cast<size_t>(z) * f.n + y) * f.n + x; f.has[at])
                    for (int side = 0; side < 6; ++side)
                    {
                        const int *d = WAYS[side], u = x + d[0], v = y + d[1], t = z + d[2];
                        if (u < 0 || v < 0 || t < 0 || u >= f.n || v >= f.n || t >= f.n || !f.has[(static_cast<size_t>(t) * f.n + v) * f.n + u]) face(Vec3{double(x), double(y), double(z)} * (1 / f.finer) + f.at, 1 / f.finer, side, f.whose[at], MATERIAL_COLORS[f.has[at]], lie(side, 2, [&](int a, int b, int c) { const int i = x + a, j = y + b, k = z + c; return i >= 0 && j >= 0 && k >= 0 && i < f.n && j < f.n && k < f.n && f.has[(static_cast<size_t>(k) * f.n + j) * f.n + i]; }));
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
    EMSCRIPTEN_KEEPALIVE int cubesMany() { return static_cast<int>(cubes.size() / 16); }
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
        while (static_cast<int>(all.size()) < n) { One o; o.chance.seed(static_cast<unsigned>(emscripten_random() * 4e9)); o.body = std::make_unique<Whole>(who, known->lesson.motion), o.body->place(0, 0, 0, 0), o.body->loosens(false), o.body->within(true), o.body->guide({}, 0); const int i = static_cast<int>(all.size());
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
            Whole &b = *o.body;
            const double before = emscripten_get_now();
            double y = 1e9;
            for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; const Vec3 v = q.at + turned(q.turn, c.at - q.center); y = std::min(y, b.rig().ground(v.x, v.z)); }
            if (y < 1e8) o.floor += (y - o.floor) * 0.3;
            std::vector<double> x = known->feels(b, o.at);
            x[2] -= 0.3 * o.floor;
            std::vector<float> asked = known->asked(x, o.at);
            const auto s = usual.surprises(static_cast<size_t>(o.at), o.in);
            for (float f : o.in.feels) asked.push_back(f);
            for (double q : s) asked.push_back(static_cast<float>(std::clamp(q / 5, -3.0, 3.0)));
            std::vector<float> does = known->calm;
            const std::vector<float> a = nerves.think(std::move(asked));
            for (size_t m = 0; m < a.size(); ++m) does[m] = o.lies ? 0 : std::clamp(a[m] + 0.012F * std::normal_distribution<float>{}(o.chance), -1.5F, 1.5F);
            spent += emscripten_get_now() - before;
            const Vec3 from = b.rig().parts[0].at;
            b.act(does.data()), b.feels(o.in);
            if (!o.lies) o.walked += (b.rig().parts[0].at.x - from.x) * wx + (b.rig().parts[0].at.z - from.z) * wz;
            if (o.turning += ((o.lies ? 0 : wants) - o.turning) * 0.15; o.ticks > 10 && std::abs(o.turning) > 1e-5)
            {
                const double by = -o.turning * Whole::TICK; // Nothing pushes him round: it's his own way of going that is suddenly wrong
                Lies &l = *o.world;
                const Vec3 before = l.out(b.rig().parts[0].at);
                faces(b, o.in, by), l.round += by;
                const Vec3 after = l.out(b.rig().parts[0].at);
                l.x += before.x - after.x, l.z += before.z - after.z;
            }
            o.surprise = o.ticks > 6 ? Expectation::all(s) : 0;
            o.at = known->after(o.at), ++o.ticks;
            const Rig::Part &h = b.rig().parts[0];
            o.far = along(o.world->out(h.at));
            if (!o.lies) o.lane = beside(o.world->out(h.at));
            if (!o.lies && !(h.at.y >= known->high[static_cast<size_t>(o.at)] - 4 + b.rig().ground(h.at.x, h.at.z) - 0.9)) o.lies = 1, ++o.falls;
            if (o.lies && ++o.lies > 60) begins(o, std::max(3.0, o.far)); // Up again where it's level
            const Quat way = about(Vec3{0, 1, 0}, o.world->round);
            for (const Rig::Part &p : b.rig().parts) { const Vec3 v = o.world->out(p.at); const Quat t = way * p.turn; for (double q : {v.x, v.y, v.z, t.x, t.y, t.z, t.w}) places[n++] = static_cast<float>(q); }
        }
        return places.data();
    }
    EMSCRIPTEN_KEEPALIVE double nervesTook() { return spent; }
    EMSCRIPTEN_KEEPALIVE double far(int i) { return all[static_cast<size_t>(i)].far; }
    EMSCRIPTEN_KEEPALIVE void steer(double degrees) { wants = degrees / 57.29578; } // A second, to the right
    EMSCRIPTEN_KEEPALIVE double walked(int i) { return all[static_cast<size_t>(i)].walked; }
    EMSCRIPTEN_KEEPALIVE double heading(int i) { return -all[static_cast<size_t>(i)].world->round; }
    EMSCRIPTEN_KEEPALIVE int lives(int i) { return all[static_cast<size_t>(i)].lives; }
    EMSCRIPTEN_KEEPALIVE double surprise(int i) { return all[static_cast<size_t>(i)].surprise; }
    EMSCRIPTEN_KEEPALIVE int falls(int i) { return all[static_cast<size_t>(i)].falls; }
}
