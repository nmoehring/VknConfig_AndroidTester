// The other way round: left is right. What a body does, seen in a mirror that stands along x and up, is what another one does
#pragma once
#include "known.hpp"
#include "VoxShell.hpp"
struct Mirror
{
    std::vector<size_t> twin;                  // Of each part
    std::array<std::vector<size_t>, 2> corner; // Of each corner, of soles and of the rest
    double apart{0};                           // How far twins' corners are from being the same, at most, and how much their weights differ
    double heavier{0};
    static Vec3 at(Vec3 v) { return {v.x, v.y, -v.z}; }
    static Vec3 spin(Vec3 v) { return {-v.x, -v.y, v.z}; } // What turns goes the other way
    static Quat turn(Quat q) { return {q.w, -q.x, -q.y, q.z}; }
    explicit Mirror(Whole &b)
    {
        const Rig &r = b.rig();
        for (size_t p = 0; p < r.parts.size(); ++p)
        {
            std::string n = b.name(p);
            if (n.ends_with(".l")) n.back() = 'r'; else if (n.ends_with(".r")) n.back() = 'l';
            size_t t = p;
            for (size_t q = 0; q < r.parts.size(); ++q) if (b.name(q) == n) t = q;
            twin.push_back(t), heavier = std::max(heavier, std::abs(r.parts[t].lighter / r.parts[p].lighter - 1));
        }
        for (int s = 0; s < 2; ++s)
        {
            const auto &c = s ? r.rest : r.feet;
            for (const auto &a : c)
            {
                double least = 1e9;
                size_t is = 0;
                for (size_t k = 0; k < c.size(); ++k) if (c[k].part == static_cast<int>(twin[static_cast<size_t>(a.part)])) if (const double d = length(at(a.at - r.parts[static_cast<size_t>(a.part)].center) - (c[k].at - r.parts[static_cast<size_t>(c[k].part)].center)); d < least) least = d, is = k;
                corner[static_cast<size_t>(s)].push_back(is), apart = std::max(apart, least);
            }
        }
    }
    // How `from` lies and moves and what its muscles do, seen in the mirror, onto `to`. What a body is made of stays its own
    void shows(const Rig &from, Rig &to, bool muscles) const
    {
        for (size_t p = 0; p < twin.size(); ++p)
        {
            const Rig::Part &f = from.parts[p];
            Rig::Part &t = to.parts[twin[p]];
            if (!muscles) t.at = at(f.at), t.oldAt = at(f.oldAt), t.speed = at(f.speed), t.spin = spin(f.spin), t.turn = turn(f.turn), t.oldTurn = turn(f.oldTurn);
            if (!p) continue;
            const Rig::Joint &j = from.joints[p];
            Rig::Joint &u = to.joints[twin[p]];
            if (muscles) u.aim = turn(j.aim), u.strong = j.strong, u.stiff = j.stiff;
            else u.did = spin(j.did), u.pulls = spin(j.pulls);
        }
        for (size_t s = 0; s < 2 && !muscles; ++s)
        {
            const auto &f = s ? from.rest : from.feet;
            auto &t = s ? to.rest : to.feet;
            for (size_t k = 0; k < t.size(); ++k)
            {
                const Rig::Corner &c = f[corner[s][k]];
                Rig::Corner &u = t[k];
                u.press = c.press, u.pressed = c.pressed, u.hold = at(c.hold), u.out = at(c.out), u.was = c.was, u.holds = c.holds, u.slides = c.slides, u.left = c.left, u.soft = c.soft, u.rubbed = c.rubbed;
            }
        }
    }
    // Makes `to` of what `from` is made of, seen in the mirror. Nobody is quite the same on both sides, and soles are fitted to a motion
    void makes(const Rig &from, Rig &to) const
    {
        const double wide = 2 * from.parts[0].center.z; // Parts lie in a box: its middle is where the mirror stands
        const auto in = [&](Vec3 v) { return Vec3{v.x, v.y, wide - v.z}; };
        const auto tensor = [](std::array<double, 6> t) { t[4] = -t[4], t[5] = -t[5]; return t; }; // xx yy zz xy and those with z
        to.feet = from.feet, to.rest = from.rest;
        for (size_t p = 0; p < twin.size(); ++p)
        {
            const Rig::Part &f = from.parts[p];
            Rig::Part &t = to.parts[twin[p]];
            t.center = in(f.center), t.lighter = f.lighter, t.inertia = tensor(f.inertia), t.ease = tensor(f.ease);
            const Rig::Joint &j = from.joints[p];
            Rig::Joint &u = to.joints[twin[p]];
            const int above = u.above;
            u = j, u.above = above, u.on = in(j.on), u.self = in(j.self), u.rest = spin(j.rest), u.home = turn(j.home), u.aim = turn(j.aim), u.glides = spin(j.glides), u.pulls = spin(j.pulls), u.did = spin(j.did), u.frames = spin(j.frames);
            for (auto *m : {&u.most, &u.soft, &u.can}) *m = {(*m)[0], (*m)[1], -(*m)[3], -(*m)[2], -(*m)[5], -(*m)[4]};
        }
        if (!from.shells.empty())
        {
            const auto shells = from.shells; // Somebody else may use them
            to.shells.assign(shells.size(), nullptr);
            for (size_t p = 0; p < shells.size(); ++p)
            {
                if (!shells[p]) continue;
                auto s = std::make_shared<Shell>(*shells[p]);
                s->low.z = wide - (s->low.z + (s->many[2] - 1) * s->cell), s->middle = in(s->middle);
                for (Vec3 &v : s->points) v = in(v);
                const size_t X = static_cast<size_t>(s->many[0]), Y = static_cast<size_t>(s->many[1]), Z = static_cast<size_t>(s->many[2]);
                for (size_t z = 0; z < Z; ++z) for (size_t y = 0; y < Y; ++y) for (size_t x = 0; x < X; ++x) s->deep[(z * Y + y) * X + x] = shells[p]->deep[((Z - 1 - z) * Y + y) * X + x];
                to.shells[twin[p]] = s;
            }
        }
        to.looksOutAs(from, twin), to.flesh = from.flesh;
        for (Rig::Flesh &f : to.flesh) f.part = static_cast<int>(twin[static_cast<size_t>(f.part)]), f.from = in(f.from), f.to = in(f.to);
        for (auto *c : {&to.feet, &to.rest}) for (Rig::Corner &k : *c) k.part = static_cast<int>(twin[static_cast<size_t>(k.part)]), k.at = in(k.at), k.hold = at(k.hold), k.out = at(k.out);
    }
    void same() { for (auto &c : corner) for (size_t i = 0; i < c.size(); ++i) c[i] = i; } // After that, corners are in the same order
};
