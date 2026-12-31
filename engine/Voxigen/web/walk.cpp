#include "../training/known.hpp"
#include "../training/course.hpp"
#include <emscripten.h>
#include <string>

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
    std::vector<float> places, cubes;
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
        for (size_t p = 0; p < w.rig().parts.size(); ++p)
        {
            const auto &t = who.pieces()[w.piece(p)];
            const auto g = t.grid();
            const int n = t.size();
            const auto at = [&](int x, int y, int z) { return x < 0 || y < 0 || z < 0 || x >= n || y >= n || z >= n ? 0U : static_cast<uint32_t>(g[(static_cast<size_t>(z) * n + y) * n + x]); };
            for (int z = 0; z < n; ++z) for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x)
                if (const auto m = at(x, y, z); m && (!at(x + 1, y, z) || !at(x - 1, y, z) || !at(x, y + 1, z) || !at(x, y - 1, z) || !at(x, y, z + 1) || !at(x, y, z - 1)))
                {
                    const Vec3 v = Vec3{x + .5, y + .5, z + .5} * w.scale() - w.rig().parts[p].center;
                    const uint32_t c = MATERIAL_COLORS[m];
                    for (double q : {v.x, v.y, v.z, static_cast<double>(p), (c >> 16 & 255) / 255.0, (c >> 8 & 255) / 255.0, (c & 255) / 255.0}) cubes.push_back(static_cast<float>(q));
                }
        }
        return static_cast<int>(w.rig().parts.size());
    }
    EMSCRIPTEN_KEEPALIVE float *cubesAt() { return cubes.data(); }
    EMSCRIPTEN_KEEPALIVE int cubesMany() { return static_cast<int>(cubes.size() / 7); }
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
