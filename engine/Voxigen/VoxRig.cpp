#include "include/VoxRig.hpp"
#include "include/VoxShell.hpp"

#include <algorithm>

#include "include/VoxMaterial.hpp"

namespace voxigen
{
    namespace
    {
        void spinBy(Quat &q, Vec3 a) // A small turn
        {
            const Quat d = Quat{0, a.x, a.y, a.z} * q;
            q = {q.w + d.w / 2, q.x + d.x / 2, q.y + d.y / 2, q.z + d.z / 2};
            const double over = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z - 1;
            const double k = std::abs(over) < 0.02 ? 1 - over * (0.5 - 0.375 * over) : 1 / std::sqrt(over + 1); // Nearly always it is nearly there
            q = {q.w * k, q.x * k, q.y * k, q.z * k};
        }
        Vec3 times(const std::array<double, 6> &m, Vec3 v) // xx, yy, zz, xy, yz, zx
        {
            return {m[0] * v.x + m[3] * v.y + m[5] * v.z, m[3] * v.x + m[1] * v.y + m[4] * v.z, m[5] * v.x + m[4] * v.y + m[2] * v.z};
        }
        std::array<double, 6> inverse(const std::array<double, 6> &m)
        {
            const double a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], f = m[5];
            const double k = 1 / (a * (b * c - e * e) - d * (d * c - e * f) + f * (d * e - b * f));
            return {(b * c - e * e) * k, (a * c - f * f) * k, (a * b - d * d) * k, (f * e - d * c) * k, (d * f - a * e) * k, (d * e - b * f) * k};
        }
        template <class P>
        Vec3 exactly(const P &p, Vec3 v) { return turned(p.turn, times(p.ease, turned(back(p.turn), v))); }
        // Within a part of a frame nobody turns far enough for it to matter
        template <class P>
        Vec3 ease(const P &p, Vec3 v) { return times(p.eased, v); }
        template <class P>
        void lay(P &p)
        {
            const Vec3 x = exactly(p, {1, 0, 0}), y = exactly(p, {0, 1, 0}), z = exactly(p, {0, 0, 1});
            p.eased = {x.x, y.y, z.z, x.y, y.z, z.x};
        }

    }

    Vec3 Rig::easily(const Part &p, Vec3 v) { return exactly(p, v); }

    void Rig::weigh(int part, const VoxDag &voxels, double scale, double heaviest)
    {
        const Moments m = voxels.weigh([heaviest](Material material) { return std::min(densityOf(material), heaviest); });
        const auto c = m.center();
        Part &p = parts[part];
        p.center = {c[0] * scale, c[1] * scale, c[2] * scale};
        p.lighter = 1 / (m.mass * scale * scale * scale);
        p.inertia = m.inertia();
        for (double &i : p.inertia)
            i *= scale * scale * scale * scale * scale;
        p.ease = inverse(p.inertia);
    }
    void Rig::unbalance(int part, double heavier, Vec3 shift)
    {
        Part &p = parts[part];
        p.lighter /= heavier;
        for (double &i : p.inertia)
            i *= heavier;
        p.ease = inverse(p.inertia);
        p.center = p.center + shift;
        p.at = p.at + turned(p.turn, shift);
    }
    double Rig::mass() const
    {
        double sum = 0;
        for (const Part &p : parts)
            sum += 1 / p.lighter;
        return sum;
    }
    Vec3 Rig::center() const
    {
        Vec3 sum;
        for (const Part &p : parts)
            sum = sum + p.at * (1 / p.lighter);
        return sum * (1 / mass());
    }
    Vec3 Rig::speed() const
    {
        Vec3 sum;
        for (const Part &p : parts)
            sum = sum + p.speed * (1 / p.lighter);
        return sum * (1 / mass());
    }
    void Rig::assemble(Vec3 at, Quat turn)
    {
        parts[0].at = at;
        parts[0].turn = turn;
        for (auto *corners : {&feet, &rest})
            for (Corner &c : *corners)
                c.press = c.pressed = 0, c.holds = false;
        for (size_t i = 0; i < parts.size(); ++i)
        {
            Part &p = parts[i];
            p.speed = p.spin = {};
            if (i == 0)
                continue;
            const Part &a = parts[joints[i].above];
            p.turn = a.turn * joints[i].aim;
            p.at = a.at + turned(a.turn, joints[i].on - a.center) + turned(p.turn, p.center - joints[i].self);
        }
    }
    void Rig::push(int part, Vec3 speed, double above)
    {
        Part &p = parts[part];
        p.speed = p.speed + speed;
        p.spin = p.spin + exactly(p, cross(Vec3{0, above, 0}, speed * (1 / p.lighter)));
    }
    void Rig::begin()
    {
        for (Corner &c : feet)
            c.pressed = c.press, c.press = c.rubbed = 0;
        for (Corner &c : rest)
            c.pressed = c.press, c.press = c.rubbed = 0;
        for (Joint &j : joints)
            j.pulled = 0;
        for (Grasp &g : grasps) g.load = 0;
        bumped = 0, bumpedBy = {}, spent = 0;
    }
    void Rig::finish(int substeps)
    {
        for (size_t i = 1; i < parts.size(); ++i) // What they did in this frame
        {
            Joint &j = joints[i];
            const double done = dot(j.frames, parts[i].spin - parts[static_cast<size_t>(j.above)].spin);
            (done > 0 ? j.worked : j.slowed) += std::abs(done), j.held += length(j.frames), j.did = j.frames, j.frames = {};
        }
        for (auto *corners : {&feet, &rest})
            for (Corner &c : *corners)
                c.press /= substeps;
        for (size_t i = 1; i < joints.size(); ++i)
        {
            Joint &j = joints[i];
            j.pulled /= substeps;
            if (j.hold > 0 && j.pulled > j.hold)
                j.broken = true;
        }
    }
    void Rig::step(double frame, int substeps, bool lying)
    {
        step({this}, {static_cast<char>(lying)}, {}, frame, substeps);
    }
    void Rig::step(const std::vector<Rig *> &rigs, const std::vector<char> &lying, const std::vector<Post> &posts, double frame, int substeps)
    {
        std::vector<std::pair<Rig *, Rig *>> pairs;
        std::vector<std::pair<Rig *, const Post *>> met;
        const auto close = [](Vec3 a, Vec3 b, double far) { return std::hypot(a.x - b.x, a.z - b.z) < far; };
        for (size_t i = 0; i < rigs.size(); ++i)
        {
            rigs[i]->begin();
            for (size_t j = i + 1; j < rigs.size(); ++j)
                if (close(rigs[i]->parts[0].at, rigs[j]->parts[0].at, rigs[i]->reach + rigs[j]->reach))
                    pairs.emplace_back(rigs[i], rigs[j]);
            for (const Post &post : posts)
                if (close(rigs[i]->parts[0].at, post.foot, rigs[i]->reach + post.wide))
                    met.emplace_back(rigs[i], &post);
        }
        const double dt = frame / substeps;
        std::vector<Contact> contacts;
        const auto both = [](const Rig &a, const Rig &b) { return !a.shells.empty() && !b.shells.empty(); };
        for (auto [a, b] : pairs)
            if (both(*a, *b)) find(*a, *b, frame, true, contacts);
        std::erase_if(pairs, [&](const auto &p) { return both(*p.first, *p.second); });
        for (Rig *r : rigs)
        {
            for (const Rig *o : r->others)
                if (both(*r, *o) && close(r->parts[0].at, o->parts[0].at, r->reach + o->reach)) find(*r, *o, frame, false, contacts);
            for (const Pair &p : r->m_self)
            {
                const Part &one = r->parts[static_cast<size_t>(p.a)], &two = r->parts[static_cast<size_t>(p.b)];
                const auto &s = r->shells[static_cast<size_t>(p.a)], &t = r->shells[static_cast<size_t>(p.b)];
                const double near = (length(one.speed - two.speed) + length(one.spin) * s->reach + length(two.spin) * t->reach) * frame + 0.1;
                find(*r, p.a, *r, p.b, near, p.slack, true, contacts), find(*r, p.b, *r, p.a, near, p.slack, true, contacts);
            }
            if (r->walled && r->solid && r->grain > 0) r->findWalls(frame);
        }
        for (int i = 0; i < substeps; ++i)
        {
            for (Rig *r : rigs)
                r->move(dt);
            for (auto [a, b] : pairs)
                touch(*a, *b, dt);
            for (const Contact &c : contacts)
                meet(c, dt);
            for (auto [a, post] : met)
                touch(*a, *post, dt);
            for (size_t k = 0; k < rigs.size(); ++k)
                rigs[k]->settle(dt, lying[k]);
        }
        for (Rig *r : rigs)
            r->finish(substeps);
    }

    namespace
    {
        // The two nearest places on two lines
        std::pair<Vec3, Vec3> nearest(Vec3 a, Vec3 a1, Vec3 b, Vec3 b1)
        {
            const Vec3 u = a1 - a, v = b1 - b, w = a - b;
            const double uu = dot(u, u) + 1e-12, vv = dot(v, v) + 1e-12, uv = dot(u, v), uw = dot(u, w), vw = dot(v, w), all = uu * vv - uv * uv;
            double s = all > 1e-9 ? std::clamp((uv * vw - vv * uw) / all, 0.0, 1.0) : 0.5;
            const double t = std::clamp((uv * s + vw) / vv, 0.0, 1.0);
            s = std::clamp((uv * t - uw) / uu, 0.0, 1.0);
            return {a + u * s, b + v * t};
        }
    }

    // Two pieces of flesh that are too close are moved apart, each by its weight, and rub on each other
    bool Rig::press(Rig *a, const Flesh &f, Vec3 p, Rig *b, const Flesh *g, Vec3 q, Vec3 moved, double wide, double dt)
    {
        const Vec3 gap = p - q;
        const double far = length(gap);
        if (far >= wide || far < 1e-6)
            return false;
        shove(a, f.part, b, g ? g->part : 0, p, q, moved, gap * (1 / far), wide - far, dt);
        return true;
    }
    void Rig::Joint::reaches(const Reach &how, double side, double firm_)
    {
        constexpr double DEGREE = 3.14159265358979 / 180;
        const auto turned_ = [&](const std::array<double, 6> &v)
        {
            const auto way = [&](size_t least, double sign) { return sign > 0 ? std::pair{v[least], v[least + 1]} : std::pair{-v[least + 1], -v[least]}; };
            const auto lean = way(2, -side), twist = way(4, side); // Leaning away is -x on the right
            return std::array<double, 6>{v[0] * DEGREE, v[1] * DEGREE, lean.first * DEGREE, lean.second * DEGREE, twist.first * DEGREE, twist.second * DEGREE};
        };
        soft = turned_(how.easy), can = turned_(how.can), most = turned_(how.most);
        rest = Vec3{-side * how.rest[1], side * how.rest[2], how.rest[0]} * DEGREE;
        stops = true, firm = firm_ * strong;
    }
    // p on part i of a is that deep in q on part j of b, or in something that moved that much and gives way to nobody. n is the way out for a.
    double Rig::shove(Rig *a, int i, Rig *b, int j, Vec3 p, Vec3 q, Vec3 moved, Vec3 n, double deep, double dt, double rubs)
    {
        Part &one = a->parts[static_cast<size_t>(i)];
        Part *other = b ? &b->parts[static_cast<size_t>(j)] : nullptr;
        const Vec3 r = p - one.at, s = other ? q - other->at : Vec3{};
        // How far they came towards each other since just before
        const Vec3 was = one.oldAt + turned(one.oldTurn, turned(back(one.turn), r));
        const Vec3 wasOther = other ? other->oldAt + turned(other->oldTurn, turned(back(other->turn), s)) : q - moved;
        const Vec3 slid = (p - was) - (q - wasOther);
        const auto shove = [&](Vec3 way, double much, double most)
        {
            const Vec3 ra = cross(r, way), sa = cross(s, way);
            double loose = one.lighter + dot(ra, ease(one, ra));
            if (other)
                loose += other->lighter + dot(sa, ease(*other, sa));
            const double k = std::min(most, much / loose);
            const Vec3 by = way * k;
            one.at = one.at + by * one.lighter;
            spinBy(one.turn, ease(one, cross(r, by)));
            if (other)
            {
                other->at = other->at - by * other->lighter;
                spinBy(other->turn, ease(*other, cross(s, by)) * -1);
            }
            return k;
        };
        // Those who are inside each other are let out gently
        const double held = shove(n, std::min(deep, std::max(0.0, -dot(slid, n)) + (rubs < 0 ? std::min(10.0, 12 * deep) : 10) * dt), 1e30);
        const Vec3 rub = slid - n * dot(slid, n);
        if (const double much = length(rub); much > 1e-9)
            shove(rub * (-1 / much), much, std::abs(rubs) * held);
        if (a->calm && held > 0 && (!b || b == a)) a->m_met.push_back({i, b ? j : -1, turned(back(one.turn), p - one.at), other ? turned(back(other->turn), q - other->at) : Vec3{}, n, held, b ? 0 : dot(moved, n) / dt});
        const double hard = held / (dt * dt);
        a->bumped += hard, a->bumpedBy = a->bumpedBy + n * hard;
        if (b)
            b->bumped += hard, b->bumpedBy = b->bumpedBy - n * hard;
        return held;
    }
    void Rig::touch(Rig &a, Rig &b, double dt)
    {
        for (Rig *r : {&a, &b})
        {
            r->m_lines.resize(r->flesh.size());
            for (size_t i = 0; i < r->flesh.size(); ++i)
            {
                const Flesh &f = r->flesh[i];
                const Part &p = r->parts[f.part];
                r->m_lines[i] = {p.at + turned(p.turn, f.from - p.center), p.at + turned(p.turn, f.to - p.center)};
            }
        }
        for (size_t i = 0; i < a.flesh.size(); ++i)
            for (size_t j = 0; j < b.flesh.size(); ++j)
            {
                const auto &[p, p1] = a.m_lines[i];
                const auto &[q, q1] = b.m_lines[j];
                const double wide = a.flesh[i].wide + b.flesh[j].wide;
                if (std::min(p.x, p1.x) > std::max(q.x, q1.x) + wide || std::min(q.x, q1.x) > std::max(p.x, p1.x) + wide
                    || std::min(p.z, p1.z) > std::max(q.z, q1.z) + wide || std::min(q.z, q1.z) > std::max(p.z, p1.z) + wide
                    || std::min(p.y, p1.y) > std::max(q.y, q1.y) + wide || std::min(q.y, q1.y) > std::max(p.y, p1.y) + wide)
                    continue;
                const auto [u, v] = nearest(p, p1, q, q1);
                press(&a, a.flesh[i], u, &b, &b.flesh[j], v, {}, wide, dt);
            }
    }
    // Each end of each piece of flesh feels in four directions. A wall there pushes it back, and is rubbed on.
    void Rig::lean(double dt)
    {
        constexpr std::array<Vec3, 4> AROUND{Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}};
        for (const Flesh &f : flesh)
            for (const Vec3 &end : {f.from, f.to})
                for (const Vec3 &way : AROUND)
                {
                    const Part &p = parts[f.part];
                    const Vec3 at = p.at + turned(p.turn, end - p.center);
                    if (!solid(at + way * f.wide))
                        continue;
                    double deep = 0.25; // How far in, to a quarter
                    while (deep < f.wide + 1.5 && solid(at + way * (f.wide - deep)))
                        deep += 0.25;
                    if (deep >= f.wide + 1.5) // No way out over here
                        continue;
                    const Vec3 edge = at + way * (f.wide - deep + 0.125);
                    if (press(this, f, at, nullptr, nullptr, edge, {}, f.wide, dt))
                        break;
                }
    }
    // Whatever may touch in this frame is looked for once, and only that is felt for in each part of it
    void Rig::find(Rig &a, int i, const Rig &b, int j, double near, double slack, bool moves, std::vector<Contact> &out)
    {
        const Shell *s = a.shells[static_cast<size_t>(i)].get(), *t = b.shells[static_cast<size_t>(j)].get();
        if (!s || !t) return;
        const Part &p = a.parts[static_cast<size_t>(i)], &q = b.parts[static_cast<size_t>(j)];
        const Vec3 one = p.at + turned(p.turn, s->middle - p.center), two = q.at + turned(q.turn, t->middle - q.center);
        const double far = s->reach + t->reach + near;
        if (const Vec3 d = one - two; dot(d, d) > far * far) return;
        const Quat home = back(q.turn), way = home * p.turn;
        const Vec3 from = turned(home, p.at - q.at) + q.center - turned(way, p.center);
        const Vec3 x = turned(way, {1, 0, 0}), y = turned(way, {0, 1, 0}), z = turned(way, {0, 0, 1}), of = t->middle; // Cheaper than a turn for each
        const double wide = (t->reach + s->round + near) * (t->reach + s->round + near);
        for (const Vec3 &at : s->points)
            if (const Vec3 q{from.x + x.x * at.x + y.x * at.y + z.x * at.z, from.y + x.y * at.x + y.y * at.y + z.y * at.z, from.z + x.z * at.x + y.z * at.y + z.z * at.z}; dot(q - of, q - of) < wide && t->feel(q) + s->round > slack - near) out.push_back({&a, &b, i, j, at, slack, moves});
    }
    void Rig::find(Rig &a, const Rig &b, double frame, bool moves, std::vector<Contact> &out)
    {
        for (size_t i = 0; i < a.parts.size(); ++i)
            for (size_t j = 0; j < b.parts.size(); ++j)
            {
                const double near = (length(a.parts[i].speed - b.parts[j].speed) + (a.shells[i] ? length(a.parts[i].spin) * a.shells[i]->reach : 0) + (b.shells[j] ? length(b.parts[j].spin) * b.shells[j]->reach : 0)) * frame + 0.15;
                find(a, static_cast<int>(i), b, static_cast<int>(j), near, 0, moves, out);
                // And the points of the other. They push the same way, only seen from there.
                if (moves) find(const_cast<Rig &>(b), static_cast<int>(j), a, static_cast<int>(i), near, 0, true, out);
            }
    }
    void Rig::meet(const Contact &c, double dt)
    {
        Rig &a = *c.a;
        Rig &b = const_cast<Rig &>(*c.b); // Only changed if it moves
        const Part &p = a.parts[static_cast<size_t>(c.i)], &q = b.parts[static_cast<size_t>(c.j)];
        const Shell &s = *a.shells[static_cast<size_t>(c.i)], &t = *b.shells[static_cast<size_t>(c.j)];
        const Vec3 at = p.at + turned(p.turn, c.at - p.center);
        Vec3 way;
        const Vec3 there = turned(back(q.turn), at - q.at) + q.center;
        const double deep = t.feel(there) + s.round - c.slack;
        if (deep <= 0) return;
        t.feel(there, &way);
        const Vec3 moved = c.moves ? Vec3{} : (q.speed + cross(q.spin, at - q.at)) * dt;
        shove(&a, c.i, c.moves ? &b : nullptr, c.j, at, at, moved, turned(q.turn, way), deep, dt, &a == &b ? -0.02 : -0.35); // Clothes slide on each other
    }
    void Rig::feelSelf(double soft)
    {
        m_self.clear();
        const auto joined = [&](int a, int b) { return joints[static_cast<size_t>(b)].above == a; }; // b is never the first
        for (int b = 1; b < static_cast<int>(parts.size()); ++b)
            for (int a = 0; a < b; ++a)
            {
                if (joined(a, b) || !shells[static_cast<size_t>(a)] || !shells[static_cast<size_t>(b)]) continue;
                // Where two hang on the same one, or one on what hangs on the other, flesh gives way when they bend
                const int up = joints[static_cast<size_t>(b)].above, high = a ? joints[static_cast<size_t>(a)].above : -1;
                if (up > 0 && joints[static_cast<size_t>(up)].above == a) continue;
                if (up == high && (up == 0 ? parts[static_cast<size_t>(a)].at.y > parts[0].at.y != parts[static_cast<size_t>(b)].at.y > parts[0].at.y : false)) continue;
                double deep = -1e9;
                for (const auto &[i, j] : {std::pair{a, b}, std::pair{b, a}})
                {
                    const Part &p = parts[static_cast<size_t>(i)], &q = parts[static_cast<size_t>(j)];
                    for (const Vec3 &at : shells[static_cast<size_t>(i)]->points)
                        deep = std::max(deep, shells[static_cast<size_t>(j)]->feel(turned(back(q.turn), p.at + turned(p.turn, at - p.center) - q.at) + q.center) + shells[static_cast<size_t>(i)]->round);
                }
                m_self.push_back({a, b, std::max(0.0, deep) + soft});
            }
    }
    static double deepest(const Rig &a, size_t i, const Rig &b, size_t j)
    {
        double deep = 0;
        if (!a.shells[i] || !b.shells[j]) return 0;
        const Rig::Part &p = a.parts[i], &q = b.parts[j];
        for (const Vec3 &at : a.shells[i]->points)
            deep = std::max(deep, b.shells[j]->feel(turned(back(q.turn), p.at + turned(p.turn, at - p.center) - q.at) + q.center) + a.shells[i]->round);
        return deep;
    }
    double Rig::inside(const Rig &b) const
    {
        double deep = 0;
        for (size_t i = 0; i < parts.size() && !shells.empty() && !b.shells.empty(); ++i)
            for (size_t j = 0; j < b.parts.size(); ++j) deep = std::max({deep, deepest(*this, i, b, j), deepest(b, j, *this, i)});
        return deep;
    }
    double Rig::insideSelf() const
    {
        double deep = 0;
        for (const Pair &p : m_self) deep = std::max({deep, deepest(*this, static_cast<size_t>(p.a), *this, static_cast<size_t>(p.b)) - p.slack, deepest(*this, static_cast<size_t>(p.b), *this, static_cast<size_t>(p.a)) - p.slack});
        return deep;
    }
    // The world's voxels are felt with the same points
    static constexpr std::array<Vec3, 6> SIDES{Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}, Vec3{0, 1, 0}, Vec3{0, -1, 0}};
    void Rig::findWalls(double frame)
    {
        m_near.clear();
        hits.assign(parts.size(), 0);
        for (size_t i = 0; i < parts.size(); ++i)
        {
            if (!shells[i]) continue;
            const Part &p = parts[i];
            const double near = shells[i]->round + 0.2 + (length(p.speed) + length(p.spin) * shells[i]->reach) * frame * 1.5;
            for (const Vec3 &c : shells[i]->points)
            {
                const Vec3 at = p.at + turned(p.turn, c - p.center);
                bool any = solid(at);
                for (double far = std::min(near, grain); !any && far <= near + grain; far += grain)
                    for (const Vec3 &way : SIDES)
                        if (solid(at + way * std::min(far, near))) { any = true; break; }
                if (any) m_near.emplace_back(static_cast<int>(i), c);
            }
        }
    }
    void Rig::meetWalls(double dt)
    {
        for (const auto &[i, c] : m_near)
        {
            const Part &p = parts[static_cast<size_t>(i)];
            const double round = shells[static_cast<size_t>(i)]->round;
            const bool stepping = !steps.empty() && steps[static_cast<size_t>(i)];
            Vec3 at = p.at + turned(p.turn, c - p.center);
            const auto along = [](Vec3 a, Vec3 w) { return dot(a, w); };
            if (solid(at)) // Out by the nearest side that has nothing behind it, and towards the rest of the body, or a hand would leave a thin wall on the other side
            {
                const Vec3 home = parts[i ? 0 : std::min<size_t>(1, parts.size() - 1)].at - at;
                double least = 1e9;
                Vec3 out;
                for (const Vec3 &way : SIDES)
                {
                    if (stepping && way.y != 0) continue;
                    const double v = along(at, way) / grain, edge = (std::floor(v) + 1 - v) * grain; // To the side of this voxel
                    for (int more = 0; more < 4; ++more)
                        if (const double far = edge + more * grain + (dot(way, home) < 0 ? 3 : 0); far >= least) break;
                        else if (!solid(at + way * (edge + (more + 0.5) * grain))) { least = far, out = way; break; }
                }
                if (least < 1e9 && dot(out, home) < 0) least -= 3;
                if (least < 1e9) hits[static_cast<size_t>(i)] += shove(this, i, nullptr, 0, at, at, {}, out, least + round, dt);
                continue;
            }
            for (const Vec3 &way : SIDES)
            {
                if (stepping && way.y != 0) continue;
                at = p.at + turned(p.turn, c - p.center);
                if (!solid(at + way * round)) continue;
                const double v = along(at + way * round, way) / grain, deep = (v - std::floor(v)) * grain;
                hits[static_cast<size_t>(i)] += shove(this, i, nullptr, 0, at, at, {}, way * -1, std::min(deep, round), dt);
            }
        }
    }
    void Rig::touch(Rig &a, const Post &post, double dt)
    {
        const Vec3 low = post.foot + Vec3{0, post.wide, 0}, high = post.foot + Vec3{0, std::max(post.wide, post.tall - post.wide), 0};
        for (size_t i = 0; i < a.shells.size(); ++i)
        {
            if (!a.shells[i]) continue;
            const Shell &s = *a.shells[i];
            const Part &p = a.parts[i];
            const Vec3 middle = p.at + turned(p.turn, s.middle - p.center);
            if (std::hypot(middle.x - post.foot.x, middle.z - post.foot.z) > s.reach + post.wide) continue;
            double deep = 0;
            Vec3 at, way;
            for (const Vec3 &c : s.points) // The one that is furthest in
            {
                const Vec3 q = p.at + turned(p.turn, c - p.center), on{post.foot.x, std::clamp(q.y, low.y, high.y), post.foot.z}, off = q - on;
                if (const double far = length(off), in = post.wide + s.round - far; in > deep && far > 1e-6) deep = in, at = q, way = off * (1 / far);
            }
            if (deep > 0) shove(&a, static_cast<int>(i), nullptr, 0, at, at, post.speed * dt, way, deep, dt);
        }
        if (!a.shells.empty()) return;
        for (const Flesh &f : a.flesh)
        {
            const Part &p = a.parts[f.part];
            const auto [u, v] = nearest(p.at + turned(p.turn, f.from - p.center), p.at + turned(p.turn, f.to - p.center), post.foot + Vec3{0, post.wide, 0}, post.foot + Vec3{0, post.tall - post.wide, 0});
            press(&a, f, u, nullptr, nullptr, v, post.speed * dt, f.wide + post.wide, dt);
        }
    }

    static const double HARD = std::getenv("HARDLY") ? std::atof(std::getenv("HARDLY")) : 8, SOFT = std::getenv("SOFT") ? std::atof(std::getenv("SOFT")) : 0.4; // How fast is a hard landing, and for how long it gives
    // Moves a corner that has gone into the ground back out, and holds it there by friction
    void Rig::pushApart(Corner &c, double dt)
    {
        Part &p = parts[c.part];
        const Vec3 &corner = c.at;
        Vec3 r = turned(p.turn, corner - p.center);
        const Vec3 now = p.at + r;
        const double deep = ground(now.x, now.z) + c.ball - now.y;
        if (deep <= 0)
        {
            c.holds = c.holds && deep > -0.06, c.slides = c.slides && c.holds; // Rests are full of tiny hops
            c.out = now, c.was = true, c.left = now.y, c.soft = std::max(0.0, c.soft - dt / SOFT);
            return;
        }
        const auto shove = [&](Vec3 n, double most, double far)
        {
            const Vec3 a = cross(r, n);
            const double k = std::min(most, far / (p.lighter + dot(a, ease(p, a))));
            const Vec3 by = n * k;
            p.at = p.at + by * p.lighter;
            spinBy(p.turn, ease(p, cross(r, by)));
            return k;
        };
        // An edge has a side. What comes at it from below its top is stopped there, and not lifted onto it,
        // but for the last bit, where a round toe slides up and over.
        constexpr double ROUND = 0.6;
        if (c.was && deep > ROUND && c.out.y < now.y + deep - ROUND)
        {
            const double top = now.y + deep - ROUND;
            const Vec3 to = c.out - now;
            // The side it went through: along x, along z, or at a corner of the edge, where it came from
            const bool x = ground(c.out.x, now.z) < top, z = ground(now.x, c.out.z) < top;
            const Vec3 back = x && (!z || std::abs(to.x) < std::abs(to.z)) ? Vec3{to.x, 0, 0} : z ? Vec3{0, 0, to.z} : Vec3{to.x, 0, to.z};
            if (const double far = length(back); far > 1e-9 && far < 3)
            {
                double in = 0, clear = 1; // Just out of it, and not all the way back
                for (int i = 0; i < 5; ++i) { const double half = (in + clear) / 2; (ground(now.x + back.x * half, now.z + back.z * half) < top ? clear : in) = half; }
                shove(back * (1 / far), 1e30, std::min(far * clear + 0.01, 40 * dt));
                c.holds = false;
                return;
            }
        }
        // Ground stops what comes down, and lets what is in it out again slowly. Let out fast, it throws whoever lands back up like a trampoline
        const double fell = (p.oldAt + turned(p.oldTurn, corner - p.center)).y - now.y;
        c.soft = !c.holds && fell > HARD * dt ? 1 : std::max(0.0, c.soft - dt / SOFT);
        const double pressed = std::max(0.0, c.left < 1e29 ? c.left - now.y : fell);
        const double came = lets > 0 ? pressed + (std::max(0.0, fell) - pressed) * c.soft + lets * dt : 40 * dt;
        const double held = shove({0, 1, 0}, 1e30, std::min(deep * c.give, came));
        c.press += held / (dt * dt);
        c.left = (p.at + turned(p.turn, corner - p.center)).y;
        c.out = {now.x, now.y + deep, now.z};
        if (calm && held > 0) m_met.push_back({c.part, -1, corner - p.center, {}, {0, 1, 0}, held, 0});
        // It holds on to the place where it touched down, and not only to where it was a moment ago,
        // or it would creep. Pulled harder than friction can hold, it slides, and holds on again there.
        if (!c.holds)
            c.hold = p.oldAt + turned(p.oldTurn, corner - p.center), c.holds = true;
        r = turned(p.turn, corner - p.center);
        if (c.rolls > 0) // The middle of a ball moves on as it rolls
        {
            const Quat d = p.turn * back(p.oldTurn);
            c.hold = c.hold + cross(Vec3{d.x, 0, d.z} * (d.w < 0 ? -2 : 2), Vec3{0, c.rolls, 0});
        }
        Vec3 slid = p.at + r - c.hold;
        slid.y = 0;
        r.y -= c.rolls; // It holds on where it touches
        const double far = length(slid), most = grip * (slick ? slick(now.x, now.z) : 1) * c.skin * (c.slides ? rubs : 1) * std::max(held, std::min(0.5 * (held + c.pressed * dt * dt), rubs < 1 ? 3 * held : 1e30));
        c.slides = far > 1e-9 && shove(slid * (-1 / far), most, far) >= most;
        if (!c.slides) return;
        const Vec3 now_ = p.at + turned(p.turn, corner - p.center);
        c.rubbed += most / (dt * dt) * std::hypot(now_.x - c.hold.x, now_.z - c.hold.z);
        c.hold = now_;
    }

    // Extended position-based dynamics: move everything as if it were loose, put right what that
    // broke, a little at a time, and take the speeds from where things ended up.
    void Rig::move(double dt)
    {
        for (Part &p : parts)
        {
            p.oldAt = p.at;
            p.oldTurn = p.turn;
            p.speed.y -= gravity * dt, p.speed.x += drift.x * dt, p.speed.z += drift.z * dt;
            p.at = p.at + p.speed * dt;
            const Vec3 own = turned(back(p.turn), p.spin);
            p.spin = p.spin + turned(p.turn, times(p.ease, cross(times(p.inertia, own), own))) * dt;
            spinBy(p.turn, p.spin * dt);
            lay(p);
        }
        for (size_t i = 1; i < parts.size(); ++i) // Muscles
        {
            joints[i].pulls = {};
            if (const Vec3 g = joints[i].glides; g.x != 0 || g.y != 0 || g.z != 0) { const Quat q = joints[i].aim * Quat{1, g.x / 2, g.y / 2, g.z / 2}; const double l = 1 / std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z); joints[i].aim = {q.w * l, q.x * l, q.y * l, q.z * l}; }
            if (joints[i].broken)
                continue;
            Part &a = parts[joints[i].above], &b = parts[i];
            Quat off = a.turn * joints[i].aim * back(b.turn);
            if (off.w < 0)
                off = {-off.w, -off.x, -off.y, -off.z};
            const Vec3 v{off.x, off.y, off.z};
            const double s = length(v);
            if (s < 1e-9)
                continue;
            const Vec3 axis = v * (1 / s);
            const double angle = 2 * std::atan2(s, off.w);
            if (joints[i].snaps > 0 && angle > joints[i].snaps)
                joints[i].broken = true;
            const double k = std::min(joints[i].strong * dt * dt, angle / (dot(axis, ease(a, axis)) + dot(axis, ease(b, axis)) + 1 / (joints[i].stiff * dt * dt)));
            const double turns = dot(b.spin - a.spin, axis);
            spent += k / dt * (std::max(turns, -SLOWS * turns) + HOLDS);
            joints[i].pulls = axis * (k / dt);
            spinBy(b.turn, ease(b, axis * k));
            spinBy(a.turn, ease(a, axis * -k));
        }
        for (size_t i = 1; i < parts.size(); ++i) // Where bone meets bone
        {
            if ((!joints[i].stops && joints[i].firm <= 0 && joints[i].tone <= 0) || joints[i].broken)
                continue;
            Part &a = parts[joints[i].above], &b = parts[i];
            const auto way = [](Quat q) // The axis, as long as the angle
            {
                if (q.w < 0) q = {-q.w, -q.x, -q.y, -q.z};
                const double s = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z), k = s < 1e-9 ? 2 : 2 * std::atan2(s, q.w) / s;
                return Vec3{q.x * k, q.y * k, q.z * k};
            };
            const auto &m = joints[i].most;
            const Vec3 bent = turned(back(joints[i].home), way(back(a.turn) * b.turn)), can{std::clamp(bent.x, m[2], m[3]), std::clamp(bent.y, m[4], m[5]), std::clamp(bent.z, m[0], m[1])};
            if (joints[i].tone > 0) // A body at rest is a little curled up
            {
                const double to = length(joints[i].rest);
                const Vec3 off = way(a.turn * (to < 1e-9 ? Quat{} : about(turned(joints[i].home, joints[i].rest) * (1 / to), to)) * back(b.turn));
                if (const double angle = length(off); angle > 1e-6)
                {
                    const Vec3 axis = off * (1 / angle);
                    const double k = std::min(joints[i].tone * std::min(1.0, angle) * dt * dt, 0.5 * angle / (dot(axis, ease(a, axis)) + dot(axis, ease(b, axis))));
                    spinBy(b.turn, ease(b, axis * k));
                    spinBy(a.turn, ease(a, axis * -k));
                }
            }
            if (joints[i].firm > 0) // Flesh and sinews: harder the closer it is to the end
            {
                const auto &s = joints[i].soft;
                const Vec3 eased{std::clamp(bent.x, s[2], s[3]), std::clamp(bent.y, s[4], s[5]), std::clamp(bent.z, s[0], s[1])};
                const auto &c = joints[i].can;
                // From 0 where it goes freely to HOLDS at what muscles can do, and to 1 at the end
                constexpr double HOLD = 0.35, SHORT = 0.12; // What ends within so little would only kick: a straight knee rests there
                double hurts = 0;
                const auto past = [&](double is, size_t e)
                {
                    const double sign = e & 1 ? 1 : -1, over = sign * (is - s[e]), all = sign * (m[e] - s[e]), own = std::clamp(sign * (c[e] - s[e]), 0.0, all);
                    if (over <= 0 || all < SHORT) return 0.0;
                    if (over <= own) return HOLD * over * over / std::max(1e-6, own * own);
                    const double u = (over - own) / std::max(0.03, all - own);
                    hurts = std::max(hurts, std::min(1.0, u));
                    return std::min(1.2, HOLD + (1 - HOLD) * u);
                };
                const double much = std::max({past(bent.x, 2), past(bent.x, 3), past(bent.y, 4), past(bent.y, 5), past(bent.z, 0), past(bent.z, 1)});
                joints[i].strained = hurts;
                if (much > 0)
                {
                    const double to = length(eased);
                    const Vec3 off = way(a.turn * (to < 1e-9 ? Quat{} : about(turned(joints[i].home, eased) * (1 / to), to)) * back(b.turn));
                    if (const double angle = length(off); angle > 1e-6)
                    {
                        const Vec3 axis = off * (1 / angle);
                        // It resists like a door closer, and is no spring: whatever is on its way back already isn't pushed any more
                        const double gently = std::clamp(1.5 - dot(b.spin - a.spin, axis) / 2, 0.0, 1.0);
                        const double k = std::min(joints[i].firm * much * gently * dt * dt, 0.5 * angle / (dot(axis, ease(a, axis)) + dot(axis, ease(b, axis))));
                        spinBy(b.turn, ease(b, axis * k));
                        spinBy(a.turn, ease(a, axis * -k));
                    }
                }
            }
            if (!joints[i].stops || (bent.x == can.x && bent.y == can.y && bent.z == can.z))
                continue;
            const double far = length(can);
            const Vec3 over = way(a.turn * (far < 1e-9 ? Quat{} : about(turned(joints[i].home, can) * (1 / far), far)) * back(b.turn));
            const double angle = length(over);
            if (angle < 1e-9)
                continue;
            const Vec3 axis = over * (1 / angle);
            const double k = angle / (dot(axis, ease(a, axis)) + dot(axis, ease(b, axis)));
            spinBy(b.turn, ease(b, axis * k));
            spinBy(a.turn, ease(a, axis * -k));
        }
        this->join(dt);
    }
    void Rig::join(double dt)
    {
        for (size_t i = 1; i < parts.size(); ++i) // Joints
        {
            if (joints[i].broken)
                continue;
            Part &a = parts[joints[i].above], &b = parts[i];
            const Vec3 ra = turned(a.turn, joints[i].on - a.center), rb = turned(b.turn, joints[i].self - b.center);
            const Vec3 gap = a.at + ra - b.at - rb;
            const double far = length(gap);
            if (far < 1e-9)
                continue;
            const Vec3 n = gap * (1 / far), na = cross(ra, n), nb = cross(rb, n);
            const Vec3 by = n * (far / (a.lighter + b.lighter + dot(na, ease(a, na)) + dot(nb, ease(b, nb))));
            joints[i].pulled += length(by) / (dt * dt);
            b.at = b.at + by * b.lighter;
            spinBy(b.turn, ease(b, cross(rb, by)));
            a.at = a.at - by * a.lighter;
            spinBy(a.turn, ease(a, cross(ra, by)) * -1);
        }
    }
    void Rig::grasp(Grasp &g, double dt)
    {
        Part &p = parts[static_cast<size_t>(g.part)];
        const auto pull = [&](Vec3 off, double most)
        {
            const double far = length(off);
            if (far < 1e-6 || most <= 0) return 0.0;
            const Vec3 n = off * (1 / far), r = turned(p.turn, g.self - p.center), t = cross(r, n);
            const double loose = p.lighter + dot(t, ease(p, t)), k = std::min(far / loose, most * dt * dt);
            p.at = p.at + n * (k * p.lighter), spinBy(p.turn, ease(p, t * k));
            return k / (dt * dt);
        };
        const Vec3 off = g.on - (p.at + turned(p.turn, g.self - p.center));
        const double away = dot(off, g.out); // Above 0, it is pushed into what it holds on to
        double took = 0;
        if (away > 0) took = pull(g.out * away, g.strong), pull(off - g.out * away, g.rubs * took);
        g.load += took * dt;
    }
    void Rig::quiet(double dt)
    {
        for (const Met &m : m_met)
        {
            Part &p = parts[static_cast<size_t>(m.i)], *q = m.j < 0 ? nullptr : &parts[static_cast<size_t>(m.j)];
            const Vec3 r = turned(p.turn, m.at), s = q ? turned(q->turn, m.on) : Vec3{};
            const double fast = dot(p.speed + cross(p.spin, r), m.way) - (q ? dot(q->speed + cross(q->spin, s), m.way) : m.goes);
            if (fast <= 0) continue;
            const Vec3 a = cross(r, m.way), b = cross(s, m.way);
            const double loose = p.lighter + dot(a, ease(p, a)) + (q ? q->lighter + dot(b, ease(*q, b)) : 0), k = std::min(fast / loose, m.held / dt); // No more than it was given
            p.speed = p.speed - m.way * (k * p.lighter), p.spin = p.spin - ease(p, a * k);
            if (q) q->speed = q->speed + m.way * (k * q->lighter), q->spin = q->spin + ease(*q, b * k);
        }
        m_met.clear();
    }
    void Rig::settle(double dt, bool lying)
    {
        // Taking turns at who goes first, or those standing still would slowly be turned round
        m_odd = !m_odd;
        for (size_t i = 0; i < feet.size(); ++i)
            pushApart(feet[m_odd ? i : feet.size() - 1 - i], dt);
        if (lying)
            for (Corner &c : rest)
                pushApart(c, dt);
        if (walled && solid)
            grain > 0 && !shells.empty() ? meetWalls(dt) : lean(dt);
        for (Grasp &g : grasps) grasp(g, dt);
        if (calm) this->join(dt); // Whatever was pushed is put back together, or it snaps back at the next step
        for (Part &p : parts)
        {
            p.speed = (p.at - p.oldAt) * (1 / dt);
            const Quat d = p.turn * back(p.oldTurn);
            p.spin = Vec3{d.x, d.y, d.z} * ((d.w < 0 ? -2 : 2) / dt);
        }
        if (calm) this->quiet(dt);
        for (size_t i = 1; i < parts.size(); ++i) // Muscles also resist being moved
        {
            if (joints[i].broken)
                continue;
            Part &a = parts[joints[i].above], &b = parts[i];
            const Vec3 off = b.spin - a.spin - (joints[i].knows > 0 ? turned(a.turn * joints[i].aim, joints[i].glides) * (joints[i].knows / dt) : Vec3{});
            const double fast = length(off);
            if (fast < 1e-9)
            {
                joints[i].frames = joints[i].frames + joints[i].pulls;
                continue;
            }
            const Vec3 n = off * (1 / fast);
            const double loose = dot(n, ease(a, n)) + dot(n, ease(b, n));
            const Vec3 by = n * (std::min(fast * std::min(1.0, joints[i].damp * dt) / loose + std::min(fast * joints[i].drag * joints[i].slow, joints[i].strong) * dt, fast / loose));
            a.spin = a.spin + ease(a, by);
            b.spin = b.spin - ease(b, by);
            joints[i].frames = joints[i].frames + joints[i].pulls - by; // A muscle does what is left of pulling and of steadying, not both
        }
    }
}
