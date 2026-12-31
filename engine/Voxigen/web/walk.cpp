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
    struct One { std::unique_ptr<Whole> body; Inner in; double floor{0}, began{0}, far{0}, surprise{0}; int at{0}, lies{0}, falls{0}, ticks{0}; std::mt19937 chance; };
    std::unique_ptr<Known> known;
    Nerves nerves;
    Expectation usual;
    std::vector<One> all;
    std::vector<float> places, cubes, eyes;
    int coarse = 0; // The first so many faces are for whoever is far away
    double wx = 1, wz = 0, spent = 0;
    bool level = false;
    double along(const One &o) { const Vec3 p = o.body->rig().parts[0].at; return p.x * wx + p.z * wz; }
    void begins(One &o, double d)
    {
        Whole &b = *o.body;
        // Nobody is anybody's copy: each begins at another moment of the stride, and sways in their own way. Where it's level for a while
        o.at = static_cast<int>(o.chance() % static_cast<unsigned>(known->T)), b.returns(known->start[static_cast<size_t>(o.at)]), Known::sways(b, o.chance, 0.4);
        if (!level) for (;; d += 1) { const double h = course(d); bool even = true; for (double u = -4; u < 9; u += 0.5) even &= std::abs(course(d + u) - h) < 0.01; if (even) break; }
        o.began = along(o) - d;
        const double began = o.began, h0 = level ? 0 : course(d);
        for (Rig::Part &p : b.rig().parts) p.at.y += h0;
        for (Rig::Corner &c : b.rig().feet) c.out.y += h0, c.left = c.left < 1e29 ? c.left + h0 : c.left;
        b.rig().ground = [began](double x, double z) { return level ? 0.0 : course(x * wx + z * wz - began); };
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
        // Only what can be seen: each side of a voxel with nothing next to it. Where, whose, its colour, and how large it is with its side: 0 to 5
        const auto face = [&](Vec3 v, size_t p, uint32_t c, double size, int side) { for (double q : {v.x, v.y, v.z, static_cast<double>(p), (c >> 16 & 255) / 255.0, (c >> 8 & 255) / 255.0, (c & 255) / 255.0, size + 10.0 * side}) cubes.push_back(static_cast<float>(q)); };
        constexpr int WAYS[6][3]{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        std::vector<std::vector<Material>> grids;
        std::vector<int> wide;
        for (size_t p = 0; p < parts; ++p) grids.push_back(who.pieces()[w.piece(p)].grid()), wide.push_back(who.pieces()[w.piece(p)].size());
        const auto at = [&](size_t p, int x, int y, int z) { const int n = wide[p]; return x < 0 || y < 0 || z < 0 || x >= n || y >= n || z >= n ? 0U : static_cast<uint32_t>(grids[p][(static_cast<size_t>(z) * n + y) * n + x]); };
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
        const auto shell = [&](auto &&has)
        {
            for (size_t p = 0; p < parts; ++p)
                for (int z = 0; z < wide[p]; ++z) for (int y = 0; y < wide[p]; ++y) for (int x = 0; x < wide[p]; ++x)
                    if (const auto m = at(p, x, y, z); m && has(p, y))
                        for (int side = 0; side < 6; ++side) if (const int *d = WAYS[side]; !(at(p, x + d[0], y + d[1], z + d[2]) && has(p, y + d[1]))) face(Vec3{x + .5, y + .5, z + .5} * w.scale() - w.rig().parts[p].center, p, MATERIAL_COLORS[m], w.scale(), side);
        };
        shell([](size_t, int) { return true; });
        coarse = static_cast<int>(cubes.size() / 8);
        const auto isHead = [&](size_t p) { return w.name(p) == "head" || w.name(p) == "nape" || w.name(p) == "neck"; };
        const auto isHand = [&](size_t p) { return w.name(p).starts_with("hand") || w.name(p).starts_with("forearm"); };
        shell([&](size_t p, int y) { return !isHead(p) && !(isHand(p) && y - shift[1] < voxigen::SKINS[LOOK][w.name(p).ends_with(".l") ? 1 : 2].cut); });
        for (int k = 0; k < 3; ++k) // The head and both hands in finer voxels
        {
            const auto &sk = voxigen::SKINS[LOOK][k];
            const VoxDag tree = Person::growSkin(k, static_cast<Person::Look>(LOOK));
            const auto g = tree.grid();
            const int n = tree.size();
            const auto in = [&](int x, int y, int z) { return x < 0 || y < 0 || z < 0 || x >= n || y >= n || z >= n ? 0U : static_cast<uint32_t>(g[(static_cast<size_t>(z) * n + y) * n + x]); };
            std::vector<size_t> whose;
            size_t main = 0;
            for (size_t p = 0; p < parts; ++p) if (k == 0 ? isHead(p) : isHand(p) && w.name(p).ends_with(k == 1 ? ".l" : ".r")) { whose.push_back(p); if (w.name(p) == "head" || w.name(p).starts_with("hand")) main = p; }
            for (int z = 0; z < n; ++z) for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) if (const auto m = in(x, y, z))
            {
                const Vec3 q{(x + .5) / sk.finer + sk.corner[0] + shift[0], (y + .5) / sk.finer + sk.corner[1] + shift[1], (z + .5) / sk.finer + sk.corner[2] + shift[2]};
                size_t p = main;
                for (const size_t o : whose) if (o != main && at(o, static_cast<int>(q.x), static_cast<int>(q.y), static_cast<int>(q.z))) p = o;
                for (int side = 0; side < 6; ++side) if (const int *d = WAYS[side]; !in(x + d[0], y + d[1], z + d[2])) face(q * w.scale() - w.rig().parts[p].center, p, MATERIAL_COLORS[m], w.scale() / sk.finer, side);
            }
            if (k == 0) for (const auto &e : voxigen::EYES[LOOK])
            {
                const Vec3 v = Vec3{e[0] / sk.finer + sk.corner[0] + shift[0], e[1] / sk.finer + sk.corner[1] + shift[1], e[2] / sk.finer + sk.corner[2] + shift[2]} * w.scale() - w.rig().parts[main].center;
                for (double q : {v.x, v.y, v.z, e[3] / sk.finer * w.scale(), static_cast<double>(main)}) eyes.push_back(static_cast<float>(q));
            }
        }
        return static_cast<int>(w.rig().parts.size());
    }
    EMSCRIPTEN_KEEPALIVE float *cubesAt() { return cubes.data(); }
    EMSCRIPTEN_KEEPALIVE int cubesMany() { return static_cast<int>(cubes.size() / 8); }
    EMSCRIPTEN_KEEPALIVE int coarseMany() { return coarse; }
    EMSCRIPTEN_KEEPALIVE float *eyesAt() { return eyes.data(); }
    EMSCRIPTEN_KEEPALIVE double scale() { return known->bodies[0]->scale(); }
    EMSCRIPTEN_KEEPALIVE double wayX() { return wx; }
    EMSCRIPTEN_KEEPALIVE double wayZ() { return wz; }
    EMSCRIPTEN_KEEPALIVE double high(double d) { return level ? 0 : course(d); }
    EMSCRIPTEN_KEEPALIVE void flat(int yes) { level = yes; double d = 3; for (One &o : all) begins(o, d), d += 4; }
    EMSCRIPTEN_KEEPALIVE void people(int n)
    {
        const Puppet who = Puppet::whole(3);
        while (static_cast<int>(all.size()) > n) all.pop_back();
        while (static_cast<int>(all.size()) < n) { One o; o.chance.seed(static_cast<unsigned>(emscripten_random() * 4e9)); o.body = std::make_unique<Whole>(who, known->lesson.motion), o.body->place(0, 0, 0, 0), o.body->loosens(false), o.body->within(true), o.body->guide({}, 0); all.push_back(std::move(o)), begins(all.back(), 3.0 + 4.0 * static_cast<double>(all.size() - 1)); }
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
            b.act(does.data()), b.feels(o.in);
            o.surprise = o.ticks > 6 ? Expectation::all(s) : 0;
            o.at = known->after(o.at), ++o.ticks;
            const Rig::Part &h = b.rig().parts[0];
            o.far = along(o) - o.began;
            if (!o.lies && !(h.at.y >= known->high[static_cast<size_t>(o.at)] - 4 + b.rig().ground(h.at.x, h.at.z) - 0.9)) o.lies = 1, ++o.falls;
            if (o.lies && ++o.lies > 60) begins(o, std::max(3.0, o.far)); // Up again where it's level
            for (const Rig::Part &p : b.rig().parts) for (double q : {p.at.x, p.at.y, p.at.z, p.turn.x, p.turn.y, p.turn.z, p.turn.w}) places[n++] = static_cast<float>(q);
        }
        return places.data();
    }
    EMSCRIPTEN_KEEPALIVE double nervesTook() { return spent; }
    EMSCRIPTEN_KEEPALIVE double far(int i) { return all[static_cast<size_t>(i)].far; }
    EMSCRIPTEN_KEEPALIVE double began(int i) { return all[static_cast<size_t>(i)].began; }
    EMSCRIPTEN_KEEPALIVE double surprise(int i) { return all[static_cast<size_t>(i)].surprise; }
    EMSCRIPTEN_KEEPALIVE int falls(int i) { return all[static_cast<size_t>(i)].falls; }
}
