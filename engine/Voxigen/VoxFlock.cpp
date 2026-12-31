#include "include/VoxFlock.hpp"

namespace voxigen
{
    using F = Flock::F;
    using I = Flock::I;

    void Flock::take()
    {
        const Rig &r = *rigs[0];
        const size_t n = r.parts.size();
        const bool fresh = parts.size() != n || feet.size() != r.feet.size() || rest.size() != r.rest.size();
        if (fresh) parts.resize(n), joints.resize(n), feet.resize(r.feet.size()), rest.resize(r.rest.size());
        shells.resize(n);
        for (size_t p = 0; p < n; ++p)
        {
            shells[p] = r.shells[p].get();
            Part &to = parts[p];
            const auto of = [&](int i) -> const Rig::Part & { return rigs[static_cast<size_t>(i)]->parts[p]; };
            to.at = eachV([&](int i) { return of(i).at; }), to.speed = eachV([&](int i) { return of(i).speed; }), to.spin = eachV([&](int i) { return of(i).spin; }), to.center = eachV([&](int i) { return of(i).center; });
            to.turn = eachQ([&](int i) { return of(i).turn; }), to.lighter = each([&](int i) { return of(i).lighter; });
            to.inertia = eachM([&](int i) -> const auto & { return of(i).inertia; }), to.ease = eachM([&](int i) -> const auto & { return of(i).ease; });
            if (!p) continue;
            Joint &j = joints[p];
            const auto jo = [&](int i) -> const Rig::Joint & { return rigs[static_cast<size_t>(i)]->joints[p]; };
            j.above = jo(0).above, j.stops = jo(0).stops;
            j.on = eachV([&](int i) { return jo(i).on; }), j.self = eachV([&](int i) { return jo(i).self; }), j.rest = eachV([&](int i) { return jo(i).rest; });
            j.aim = eachQ([&](int i) { return jo(i).aim; }), j.home = eachQ([&](int i) { return jo(i).home; });
            j.strong = each([&](int i) { return jo(i).strong; }), j.stiff = each([&](int i) { return jo(i).stiff; }), j.damp = each([&](int i) { return jo(i).damp; }), j.drag = each([&](int i) { return jo(i).drag; }), j.slow = each([&](int i) { return jo(i).slow; });
            j.tone = each([&](int i) { return jo(i).tone; }), j.firm = each([&](int i) { return jo(i).firm; }), j.strained = each([&](int i) { return jo(i).strained; }), j.pulled = f(0);
            j.tone_ = any(j.tone > 0), j.firm_ = any(j.firm > 0);
            for (size_t k = 0; k < 6; ++k) j.most[k] = each([&](int i) { return jo(i).most[k]; }), j.soft[k] = each([&](int i) { return jo(i).soft[k]; }), j.can[k] = each([&](int i) { return jo(i).can[k]; });
        }
        const auto corners = [&](std::vector<Corner> &to, std::vector<Rig::Corner> Rig::*which)
        {
            for (size_t c = 0; c < to.size(); ++c)
            {
                const auto of = [&](int i) -> const Rig::Corner & { return (rigs[static_cast<size_t>(i)]->*which)[c]; };
                Corner &k = to[c];
                k.part = of(0).part, k.at = eachV([&](int i) { return of(i).at; }), k.hold = eachV([&](int i) { return of(i).hold; });
                k.pressed = each([&](int i) { return of(i).press; }), k.left = each([&](int i) { return of(i).left; }), k.press = k.rubbed = f(0), k.skin = each([&](int i) { return of(i).skin; }), k.ball = each([&](int i) { return of(i).ball; }), k.rolls = each([&](int i) { return of(i).rolls; }), k.give = each([&](int i) { return of(i).give; });
                for (int i = 0; i < N; ++i) k.holds[i] = of(i).holds ? -1 : 0, k.slides[i] = of(i).slides ? -1 : 0;
            }
        };
        corners(feet, &Rig::feet), corners(rest, &Rig::rest);
        self.resize(r.m_self.size());
        for (size_t s = 0; s < self.size(); ++s) self[s] = {r.m_self[s].a, r.m_self[s].b, each([&](int i) { return rigs[static_cast<size_t>(i)]->m_self[s].slack; })};
        gravity = each([&](int i) { return rigs[static_cast<size_t>(i)]->gravity; }), grip = each([&](int i) { return rigs[static_cast<size_t>(i)]->grip; }), rubs = each([&](int i) { return rigs[static_cast<size_t>(i)]->rubs; }), lets = each([&](int i) { return rigs[static_cast<size_t>(i)]->lets; });
        spent = f(0);
    }
    void Flock::give(int substeps)
    {
        for (int i = 0; i < N; ++i)
        {
            Rig &r = *rigs[static_cast<size_t>(i)];
            for (size_t p = 0; p < parts.size(); ++p)
            {
                const Part &from = parts[p];
                Rig::Part &to = r.parts[p];
                to.at = one(from.at, i), to.speed = one(from.speed, i), to.spin = one(from.spin, i), to.turn = one(from.turn, i), to.oldAt = one(from.oldAt, i), to.oldTurn = one(from.oldTurn, i);
                if (p) r.joints[p].strained = joints[p].strained[i], r.joints[p].pulled = joints[p].pulled[i] / static_cast<float>(substeps);
            }
            const auto corners = [&](const std::vector<Corner> &from, std::vector<Rig::Corner> &to)
            {
                for (size_t c = 0; c < from.size(); ++c)
                {
                    const Corner &k = from[c];
                    Rig::Corner &t = to[c];
                    t.hold = one(k.hold, i), t.out = one(k.out, i), t.left = k.left[i], t.pressed = k.pressed[i], t.press = k.press[i] / static_cast<float>(substeps), t.rubbed = k.rubbed[i], t.holds = k.holds[i], t.slides = k.slides[i], t.was = true;
                }
            };
            corners(feet, r.feet), corners(rest, r.rest);
            r.spent = spent[i], r.bumped = 0, r.bumpedBy = {};
        }
    }
    void Flock::step(const std::array<Rig *, N> &who, double frame, int substeps, int frames, int again)
    {
        rigs = who;
        this->take();
        if (!again) this->find(static_cast<float>(frame * frames), substeps * frames);
        const F dt = f(static_cast<float>(frame / substeps)), over = f(static_cast<float>(substeps / frame));
        for (int i = 0; i < substeps; ++i)
        {
            met.clear();
            this->move(dt, over);
            this->meet(i + again * substeps, dt);
            this->settle(dt);
        }
        this->give(substeps);
    }
    // How deep that is, in cells whose corners are read for each of them
    bool Flock::nothing(const Shell &s, V at, F more, I in)
    {
        const float k = static_cast<float>(1 / s.cell);
        const F x = (at.x - static_cast<float>(s.low.x)) * k, y = (at.y - static_cast<float>(s.low.y)) * k, z = (at.z - static_cast<float>(s.low.z)) * k;
        in &= (x >= 0) & (y >= 0) & (z >= 0) & (x < static_cast<float>(s.many[0] - 1)) & (y < static_cast<float>(s.many[1] - 1)) & (z < static_cast<float>(s.many[2] - 1));
        if (!any(in)) return true;
        const I at_ = in & ((__builtin_convertvector(only(in, z), I) * s.many[1] + __builtin_convertvector(only(in, y), I)) * s.many[0] + __builtin_convertvector(only(in, x), I));
        F d;
        for (int i = 0; i < N; ++i) d[i] = s.deep[static_cast<size_t>(at_[i])];
        return !any(in & (d + static_cast<float>(1.75 * s.cell) + more > 0));
    }
    F Flock::feel(const Shell &s, V at, V *out)
    {
        const float k = static_cast<float>(1 / s.cell);
        const F x = (at.x - static_cast<float>(s.low.x)) * k, y = (at.y - static_cast<float>(s.low.y)) * k, z = (at.z - static_cast<float>(s.low.z)) * k;
        const I in = (x >= 0) & (y >= 0) & (z >= 0) & (x < static_cast<float>(s.many[0] - 1)) & (y < static_cast<float>(s.many[1] - 1)) & (z < static_cast<float>(s.many[2] - 1));
        if (!any(in)) return f(-1e9f);
        const I a = in & __builtin_convertvector(only(in, x), I), b = in & __builtin_convertvector(only(in, y), I), c = in & __builtin_convertvector(only(in, z), I);
        const F u = x - __builtin_convertvector(a, F), v = y - __builtin_convertvector(b, F), w = z - __builtin_convertvector(c, F);
        const int up = s.many[0], deep = s.many[0] * s.many[1];
        const I base = (c * s.many[1] + b) * s.many[0] + a;
        F p[8];
        for (int i = 0; i < N; ++i)
        {
            const float *d = &s.deep[static_cast<size_t>(base[i])];
            p[0][i] = d[0], p[1][i] = d[1], p[2][i] = d[up], p[3][i] = d[up + 1], p[4][i] = d[deep], p[5][i] = d[deep + 1], p[6][i] = d[deep + up], p[7][i] = d[deep + up + 1];
        }
        const F f00 = p[0] + (p[1] - p[0]) * u, f10 = p[2] + (p[3] - p[2]) * u, f01 = p[4] + (p[5] - p[4]) * u, f11 = p[6] + (p[7] - p[6]) * u, g0 = f00 + (f10 - f00) * v, g1 = f01 + (f11 - f01) * v;
        if (out)
        {
            const V g{((p[1] - p[0]) + ((p[3] - p[2]) - (p[1] - p[0])) * v) * (1 - w) + ((p[5] - p[4]) + ((p[7] - p[6]) - (p[5] - p[4])) * v) * w, (f10 - f00) * (1 - w) + (f11 - f01) * w, g1 - g0};
            const F far = length(g);
            const I some = far > 1e-9f;
            const F l = -1 / max(far, f(1e-20f));
            *out = pick(some, g * l, V{f(0), f(1), f(0)});
        }
        return pick(in, g0 + (g1 - g0) * w, f(-1e9f));
    }
    void Flock::find(float frame, int substeps)
    {
        contacts.clear();
        for (const Pair &pair : self)
        {
            const Part &a_ = parts[static_cast<size_t>(pair.a)], &b_ = parts[static_cast<size_t>(pair.b)];
            const Shell &sa = *shells[static_cast<size_t>(pair.a)], &sb = *shells[static_cast<size_t>(pair.b)];
            const F near = (length(a_.speed - b_.speed) + length(a_.spin) * static_cast<float>(sa.reach) + length(b_.spin) * static_cast<float>(sb.reach)) * frame + 0.1f;
            for (const bool other : {false, true})
            {
                const int i = other ? pair.b : pair.a, j = other ? pair.a : pair.b;
                const Part &p = other ? b_ : a_, &q = other ? a_ : b_;
                const Shell &s = other ? sb : sa, &t = other ? sa : sb;
                const auto v = [](Vec3 k) { return V{f(static_cast<float>(k.x)), f(static_cast<float>(k.y)), f(static_cast<float>(k.z))}; };
                const V one = p.at + turned(p.turn, v(s.middle) - p.center), two = q.at + turned(q.turn, v(t.middle) - q.center), d = one - two;
                const F far = static_cast<float>(s.reach + t.reach) + near;
                const I close = dot(d, d) <= far * far;
                if (!any(close)) continue;
                const Q home = back(q.turn), way_ = home * p.turn;
                const V from = turned(home, p.at - q.at) + q.center - turned(way_, p.center), x = turned(way_, {f(1), f(0), f(0)}), y = turned(way_, {f(0), f(1), f(0)}), z = turned(way_, {f(0), f(0), f(1)}), of = v(t.middle);
                const F wide = static_cast<float>(t.reach + s.round) + near;
                for (const Vec3 &at : s.points)
                {
                    const V k = from + x * f(static_cast<float>(at.x)) + y * f(static_cast<float>(at.y)) + z * f(static_cast<float>(at.z)), off = k - of;
                    I in = close & (dot(off, off) < wide * wide);
                    if (!any(in)) continue;
                    if (nothing(t, k, static_cast<float>(s.round) - pair.slack + near, in)) continue;
                    const F missing = pair.slack - static_cast<float>(s.round) - feel(t, k, nullptr);
                    in &= missing < near;
                    if (!any(in)) continue;
                    // near is how far they could come in all of the frame, and 0.1 more
                    contacts.push_back({i, j, v(at), pair.slack, in, static_cast<float>(substeps) / max(near - 0.1f, f(0.02f)), 0});
                    contacts.back().from = soon(contacts.back(), missing);
                }
            }
        }
    }
    F Flock::shove(Part &a, V r, V way_, F much, F most, I in)
    {
        const V ra = cross(r, way_);
        const F k = only(in, min(most, much / (a.lighter + dot(ra, times(a.eased, ra)))));
        a.at = a.at + way_ * (k * a.lighter);
        spinBy(a.turn, times(a.eased, cross(r, way_ * k)));
        return k;
    }
    F Flock::shove(Part &a, V r, Part &b, V s, V way_, F much, F most, I in)
    {
        const V ra = cross(r, way_), sa = cross(s, way_);
        const F k = only(in, min(most, much / (a.lighter + dot(ra, times(a.eased, ra)) + b.lighter + dot(sa, times(b.eased, sa)))));
        const V by = way_ * k;
        a.at = a.at + by * a.lighter, b.at = b.at - by * b.lighter;
        spinBy(a.turn, times(a.eased, cross(r, by))), spinBy(b.turn, times(b.eased, cross(s, by)) * f(-1));
        return k;
    }
    int Flock::soon(const Contact &c, F missing) // With a little to spare, as nobody knows what the muscles will do
    {
        const F when = pick(c.in, (missing - 0.06f) * c.slow, f(1e6f));
        float first = when[0];
        for (int l = 1; l < N; ++l) first = std::min(first, when[l]);
        return static_cast<int>(std::max(0.0f, first));
    }
    void Flock::meet(int now, F dt)
    {
        // Points of the same part at the same other one lie next to each other here. How the two lie is worked out once, until one of them is moved
        for (size_t a = 0, b; a < contacts.size(); a = b)
        {
            const int i = contacts[a].i, j = contacts[a].j;
            for (b = a; b < contacts.size() && contacts[b].i == i && contacts[b].j == j;) ++b;
            const Part &p = parts[static_cast<size_t>(i)], &q = parts[static_cast<size_t>(j)];
            const Shell &s = *shells[static_cast<size_t>(i)], &t = *shells[static_cast<size_t>(j)];
            V from, x, y, z;
            bool known = false;
            for (size_t k = a; k < b; ++k)
            {
                Contact &c = contacts[k];
                if (c.from > now) continue;
                if (!known)
                {
                    const Q home = back(q.turn), way_ = home * p.turn;
                    from = turned(home, p.at - q.at) + q.center - turned(way_, p.center), x = turned(way_, {f(1), f(0), f(0)}), y = turned(way_, {f(0), f(1), f(0)}), z = turned(way_, {f(0), f(0), f(1)}), known = true;
                }
                const V there = from + x * c.at.x + y * c.at.y + z * c.at.z;
                const F more = static_cast<float>(s.round) - c.slack;
                const F deep = feel(t, there, nullptr) + more;
                if (!any(c.in & (deep > 0))) { c.from = now + soon(c, -deep); continue; }
                this->meet(c, dt), known = false;
            }
        }
    }
    void Flock::meet(const Contact &c, F dt)
    {
        Part &p = parts[static_cast<size_t>(c.i)], &q = parts[static_cast<size_t>(c.j)];
        const Shell &s = *shells[static_cast<size_t>(c.i)], &t = *shells[static_cast<size_t>(c.j)];
        const V at = p.at + turned(p.turn, c.at - p.center), there = turned(back(q.turn), at - q.at) + q.center;
        const F deep = feel(t, there, nullptr) + static_cast<float>(s.round) - c.slack;
        const I in = c.in & (deep > 0);
        if (!any(in)) return;
        V out;
        feel(t, there, &out);
        const V n = turned(q.turn, out), r = at - p.at, o = at - q.at;
        const V was = p.oldAt + turned(p.oldTurn, turned(back(p.turn), r)), wasOther = q.oldAt + turned(q.oldTurn, turned(back(q.turn), o));
        const V slid = (at - was) - (at - wasOther);
        const F along = dot(slid, n), held = this->shove(p, r, q, o, n, min(deep, max(f(0), -along) + min(f(10), 12 * deep) * dt), f(1e30f), in);
        const V rub = slid - n * along;
        const F much = length(rub);
        const I rubbed = in & (much > 1e-9f);
        this->shove(p, r, q, o, rub * (-1 / max(much, f(1e-20f))), much, 0.02f * held, rubbed);
        met.push_back({c.i, c.j, turned(back(p.turn), at - p.at), turned(back(q.turn), at - q.at), n, held});
    }
    void Flock::pushApart(Corner &c, F dt)
    {
        Part &p = parts[static_cast<size_t>(c.part)];
        const V arm = c.at - p.center;
        V r = turned(p.turn, arm);
        const V now = p.at + r;
        const F deep = c.ball - now.y;
        const I in = deep > 0;
        c.holds = in ? c.holds : c.holds & (deep > -0.06f);
        c.slides = in ? c.slides : c.slides & c.holds;
        c.out = {now.x, pick(in, c.ball, now.y), now.z};
        const F had = c.left;
        c.left = now.y;
        if (!any(in)) return;
        const F came = pick(lets > 0, max(f(0), pick(had < 1e29f, had, (p.oldAt + turned(p.oldTurn, arm)).y) - now.y) + lets * dt, 40 * dt); // As in Rig::pushApart
        const F dt2 = dt * dt, held = this->shove(p, r, {f(0), f(1), f(0)}, min(deep * c.give, came), f(1e30f), in);
        c.left = (p.at + turned(p.turn, arm)).y;
        c.press += held / dt2;
        met.push_back(Met{c.part, -1, arm, V{}, V{f(0), f(1), f(0)}, held});
        c.hold = pick(in & ~c.holds, p.oldAt + turned(p.oldTurn, arm), c.hold), c.holds |= in;
        r = turned(p.turn, arm);
        const auto d = p.turn * back(p.oldTurn);
        const F twice = pick(d.w < 0, f(-2), f(2)) * only(in, c.rolls);
        c.hold.x -= d.z * twice, c.hold.z += d.x * twice; // The middle of a ball moves on as it rolls
        V slid = p.at + r - c.hold;
        slid.y = f(0);
        r.y -= c.rolls;
        const F far = length(slid), most = grip * c.skin * pick(c.slides, rubs, f(1)) * max(held, min(0.5f * (held + c.pressed * dt2), pick(rubs < 1, 3 * held, f(1e30f))));
        const I moves = in & (far > 1e-9f);
        const F took = this->shove(p, r, slid * (-1 / max(far, f(1e-20f))), far, most, moves);
        const I slides = moves & (took >= most);
        c.slides = in ? slides : c.slides;
        if (!any(slides)) return;
        const V then = p.at + turned(p.turn, arm);
        const F u = then.x - c.hold.x, w = then.z - c.hold.z;
        c.rubbed += only(slides, most / dt2 * root(u * u + w * w));
        c.hold = pick(slides, then, c.hold);
    }
    void Flock::move(F dt, F over)
    {
        const F dt2 = dt * dt;
        for (Part &p : parts)
        {
            p.oldAt = p.at, p.oldTurn = p.turn;
            p.speed.y -= gravity * dt;
            p.at = p.at + p.speed * dt;
            const V own = turned(back(p.turn), p.spin);
            p.spin = p.spin + turned(p.turn, times(p.ease, cross(times(p.inertia, own), own))) * dt;
            spinBy(p.turn, p.spin * dt);
            const V x = turned(p.turn, {f(1), f(0), f(0)}), y = turned(p.turn, {f(0), f(1), f(0)}), z = turned(p.turn, {f(0), f(0), f(1)}); // R M R^T
            const M &m = p.ease;
            const V a = x * m.a + y * m.d + z * m.g, b = x * m.d + y * m.b + z * m.e, c = x * m.g + y * m.e + z * m.c;
            p.eased = {a.x * x.x + b.x * y.x + c.x * z.x, a.y * x.y + b.y * y.y + c.y * z.y, a.z * x.z + b.z * y.z + c.z * z.z, a.x * x.y + b.x * y.y + c.x * z.y, a.y * x.z + b.y * y.z + c.y * z.z, a.z * x.x + b.z * y.x + c.z * z.x};
        }
        for (size_t i = 1; i < parts.size(); ++i) // Muscles
        {
            const Joint &j = joints[i];
            Part &a = parts[static_cast<size_t>(j.above)], &b = parts[i];
            Q off = a.turn * j.aim * back(b.turn);
            off = pick(off.w < 0, Q{-off.w, -off.x, -off.y, -off.z}, off);
            const V v{off.x, off.y, off.z};
            const F s = length(v);
            const I some = s > 1e-7f;
            const V axis = v * (1 / max(s, f(1e-20f)));
            const F k = only(some, min(j.strong * dt2, 2 * angle(s, off.w) / (stiffness(a, b, axis) + 1 / (j.stiff * dt2))));
            const F turns = dot(b.spin - a.spin, axis);
            spent += only(some, k * over * (max(turns, -static_cast<float>(Rig::SLOWS) * turns) + static_cast<float>(Rig::HOLDS)));
            this->twist(a, b, axis, k);
        }
        for (size_t i = 1; i < parts.size(); ++i) // Where bone meets bone
        {
            Joint &j = joints[i];
            if (!j.stops && !j.firm_ && !j.tone_) continue;
            Part &a = parts[static_cast<size_t>(j.above)], &b = parts[i];
            const auto bends = [&] { return turned(back(j.home), way(back(a.turn) * b.turn)); };
            const auto towards = [&](V to) { const F l = length(to); return way(a.turn * about(turned(j.home, to) * (1 / max(l, f(1e-9f))), l) * back(b.turn)); };
            const V bent = bends();
            const auto within = [&](const F *m) { return V{clamp(bent.x, m[2], m[3]), clamp(bent.y, m[4], m[5]), clamp(bent.z, m[0], m[1])}; };
            const V can = within(j.most);
            if (j.tone_)
            {
                const V off = towards(j.rest);
                const F much = length(off);
                const V axis = off * (1 / max(much, f(1e-20f)));
                this->twist(a, b, axis, only((much > 1e-6f) & (j.tone > 0), min(j.tone * min(f(1), much) * dt2, 0.5f * much / stiffness(a, b, axis))));
            }
            if (j.firm_)
            {
                constexpr float HOLD = 0.35f, SHORT = 0.12f;
                const V eased = within(j.soft);
                F hurts = f(0), much = f(0);
                const auto past = [&](F is, size_t e)
                {
                    const float sign = e & 1 ? 1.f : -1.f;
                    const F over_ = sign * (is - j.soft[e]), all = sign * (j.most[e] - j.soft[e]), own = clamp(sign * (j.can[e] - j.soft[e]), f(0), all);
                    const I none = (over_ <= 0) | (all < SHORT), soft = over_ <= own;
                    const F u = (over_ - own) / max(f(0.03f), all - own);
                    hurts = max(hurts, only(~none & ~soft, min(f(1), u)));
                    much = max(much, only(~none, pick(soft, HOLD * over_ * over_ / max(f(1e-6f), own * own), min(f(1.2f), HOLD + (1 - HOLD) * u))));
                };
                past(bent.x, 2), past(bent.x, 3), past(bent.y, 4), past(bent.y, 5), past(bent.z, 0), past(bent.z, 1);
                j.strained = pick(j.firm > 0, hurts, j.strained);
                if (const I some = (much > 0) & (j.firm > 0); any(some))
                {
                    const V off = towards(eased);
                    const F far = length(off);
                    const V axis = off * (1 / max(far, f(1e-20f)));
                    const F gently = clamp(1.5f - dot(b.spin - a.spin, axis) * 0.5f, f(0), f(1));
                    this->twist(a, b, axis, only(some & (far > 1e-6f), min(j.firm * much * gently * dt2, 0.5f * far / stiffness(a, b, axis))));
                }
            }
            if (!j.stops) continue;
            const I beyond = (bent.x != can.x) | (bent.y != can.y) | (bent.z != can.z);
            if (!any(beyond)) continue;
            const V off = towards(can);
            const F far = length(off);
            const V axis = off * (1 / max(far, f(1e-20f)));
            this->twist(a, b, axis, only(beyond & (far > 1e-7f), far / stiffness(a, b, axis)));
        }
        this->join(dt);
    }
    void Flock::join(F dt)
    {
        const F dt2 = dt * dt;
        for (size_t i = 1; i < parts.size(); ++i)
        {
            Joint &j = joints[i];
            Part &a = parts[static_cast<size_t>(j.above)], &b = parts[i];
            const V ra = turned(a.turn, j.on - a.center), rb = turned(b.turn, j.self - b.center), gap = (a.at - b.at) + (ra - rb);
            const F far = length(gap);
            const V n = gap * (1 / max(far, f(1e-20f))), na = cross(ra, n), nb = cross(rb, n);
            const F k = only(far > 1e-9f, far / (a.lighter + b.lighter + dot(na, times(a.eased, na)) + dot(nb, times(b.eased, nb))));
            const V by = n * k;
            j.pulled += k / dt2;
            b.at = b.at + by * b.lighter, a.at = a.at - by * a.lighter;
            spinBy(b.turn, times(b.eased, cross(rb, by))), spinBy(a.turn, times(a.eased, cross(ra, by)) * f(-1));
        }
    }
    void Flock::settle(F dt)
    {
        odd = !odd;
        for (size_t i = 0; i < feet.size(); ++i) this->pushApart(feet[odd ? i : feet.size() - 1 - i], dt);
        for (Corner &c : rest) this->pushApart(c, dt);
        this->join(dt);
        const F over = 1 / dt;
        for (Part &p : parts)
        {
            p.speed = (p.at - p.oldAt) * over;
            const Q d = p.turn * back(p.oldTurn);
            p.spin = V{d.x, d.y, d.z} * (pick(d.w < 0, f(-2), f(2)) * over);
        }
        for (const Met &m : met)
        {
            Part &p = parts[static_cast<size_t>(m.i)], *q = m.j < 0 ? nullptr : &parts[static_cast<size_t>(m.j)];
            const V r = turned(p.turn, m.at), a = cross(r, m.way);
            F fast = dot(p.speed + cross(p.spin, r), m.way), loose = p.lighter + dot(a, times(p.eased, a));
            V b{};
            if (q)
            {
                const V s = turned(q->turn, m.on);
                b = cross(s, m.way), fast -= dot(q->speed + cross(q->spin, s), m.way), loose += q->lighter + dot(b, times(q->eased, b));
            }
            const F k = only((fast > 0) & (m.held > 0), min(fast / loose, m.held * over));
            p.speed = p.speed - m.way * (k * p.lighter), p.spin = p.spin - times(p.eased, a * k);
            if (q) q->speed = q->speed + m.way * (k * q->lighter), q->spin = q->spin + times(q->eased, b * k);
        }
        for (size_t i = 1; i < parts.size(); ++i) // Muscles also resist being moved
        {
            const Joint &j = joints[i];
            Part &a = parts[static_cast<size_t>(j.above)], &b = parts[i];
            const V off = b.spin - a.spin;
            const F fast = length(off);
            const V n = off * (1 / max(fast, f(1e-20f)));
            const F loose = stiffness(a, b, n);
            const V by = n * only(fast > 1e-7f, min(fast * min(f(1), j.damp * dt) / loose + min(fast * j.drag * j.slow, j.strong) * dt, fast / loose));
            a.spin = a.spin + times(a.eased, by), b.spin = b.spin - times(b.eased, by);
        }
    }
}
