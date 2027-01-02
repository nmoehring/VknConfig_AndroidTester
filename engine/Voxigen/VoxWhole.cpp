#include "include/VoxWhole.hpp"
#include "include/VoxChords.hpp"
#include "include/VoxFlock.hpp"
#include "include/VoxShell.hpp"
#include "include/VoxTurns.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace voxigen
{
    using namespace turns;
    size_t Brain::size() const
    {
        size_t n = 0;
        for (size_t l = 1; l < sizes.size(); ++l) n += static_cast<size_t>(sizes[l]) * static_cast<size_t>(sizes[l - 1] + 1);
        return n;
    }
    void Brain::think(const float *senses, float *muscles) const
    {
        std::vector<float> in(static_cast<size_t>(sizes[0])), out;
        for (size_t i = 0; i < in.size(); ++i) in[i] = std::clamp((senses[i] - (mean.empty() ? 0 : mean[i])) / (wide.empty() ? 1 : wide[i]), -5.0f, 5.0f);
        const float *w = weights.data();
        for (size_t l = 1; l < sizes.size(); ++l)
        {
            const auto from = static_cast<size_t>(sizes[l - 1]), to = static_cast<size_t>(sizes[l]);
            out.assign(to, 0);
            const float *own = w + from * to;
            for (size_t o = 0; o < to; ++o)
            {
                float sum = own[o];
                for (size_t i = 0; i < from; ++i) sum += w[o * from + i] * in[i];
                out[o] = l + 1 < sizes.size() ? bends(sum) : sum;
            }
            w = own + to;
            in.swap(out);
        }
        std::copy(in.begin(), in.end(), muscles);
    }

    Whole::Whole(const Puppet &puppet, const Motion &motion, std::function<double(double, double)> ground) : m_as(puppet, motion, std::move(ground))
    {
        Rig &rig = m_as.m_rig;
        m_parts = rig.parts.size();
        m_rest.resize(m_parts), m_size.assign(m_parts, 0);
        const auto any = [&](const char *name) { return std::any_of(puppet.names().begin(), puppet.names().end(), [&](const std::string &n) { return plain(n) == name; }); };
        const bool newer = puppet.chosen();
        const Bones bones{any("spine") ? 3 : any("belly") ? 2 : 1, any("nape") ? 2 : any("neck") ? 1 : 0, any("collar"), any("bigtoe") ? 2 : 1, any("index1") ? 3 : any("thumb1") ? 2 : 1};
        const Joints joints = Joints::read(motion.bends, nullptr, newer ? Joints::with(bones) : puppet.names().size() > 18 ? Joints::finely() : Joints::people());
        m_told = m_parts;
        for (size_t p = m_parts; p-- > 1;) if (finger(puppet.names()[static_cast<size_t>(m_as.m_pieceOf[p])])) m_told = p; // They come last, as they are furthest out
        const double weight = rig.mass() * Follower::GRAVITY;
        double all = 0;
        for (size_t p = 0; p < m_parts; ++p)
        {
            m_size[p] = std::sqrt(1 / rig.parts[p].lighter), all += m_size[p];
            if (!p) continue;
            const std::string &name = puppet.names()[static_cast<size_t>(m_as.m_pieceOf[p])], plain = name.substr(0, name.find('.'));
            Rig::Joint &j = rig.joints[p];
            // Arms can carry the body, too
            if (plain == "upperarm") j.strong = 3 * weight, j.stiff = 18 * weight, j.drag = 0.3 * weight;
            if (plain == "forearm") j.strong = 2.4 * weight, j.stiff = 14 * weight, j.drag = 0.2 * weight;
            if (plain == "hand") j.strong = 0.6 * weight, j.stiff = 4 * weight, j.drag = 0.05 * weight;
            if (bones.toes > 1 && newer && (plain == "toes" || plain == "bigtoe")) { const double part = plain == "toes" ? 0.45 : 0.55; j.strong *= part, j.stiff *= part, j.drag *= part; } // Together they are as strong as toes are
            if (plain == "collar") j.strong = 3.5 * weight, j.stiff = 24 * weight, j.drag = 0.5 * weight;
            j.home = m_as.m_facing;
            if (const Reach *r = joints.of(name))
            {
                j.reaches(*r, name.ends_with(".l") ? -1 : 1, PERSON_FIRM);
                m_rest[p] = fromVector(j.rest);
            }
        }
        for (double &s : m_size) s /= all;
        for (size_t p = 0; p < m_parts; ++p)
        {
            const std::string &name = puppet.names()[static_cast<size_t>(m_as.m_pieceOf[p])], plain = name.substr(0, name.find('.'));
            m_names.push_back(name);
            if (plain == "foot") m_feet.push_back(p);
            const bool arm = plain == "collar" || plain == "upperarm" || plain == "forearm" || plain == "hand" || finger(name), ends_ = plain == "foot" || plain == "toes" || plain == "bigtoe";
            m_limb.push_back(!limb(name) && !ends_ && !arm ? 0 : (arm ? 3 : 1) + (name.ends_with(".r") ? 1 : 0));
            // What a body is made of can be tried a little different (BODY, see training/body.py): next to 1, how strong the back, hips and knees,
            // ankles and toes, and arms are, how stiff and how rubbing joints are, how much is lost in them, and how well soles hold
            static const std::vector<double> BODY = [] { std::vector<double> v(8, 1.0); if (const char *t = std::getenv("BODY")) { std::istringstream in{t}; for (double &x : v) in >> x; } return v; }();
            const size_t which = !limb(name) && !ends_ && !arm ? 0 : ends_ ? 2 : plain == "thigh" || plain == "shin" ? 1 : 3;
            rig.joints[p].strong *= BODY[which], rig.joints[p].stiff *= BODY[which] * BODY[4], rig.joints[p].drag *= BODY[5], rig.joints[p].damp *= BODY[6], rig.grip = 0.9 * BODY[7];
            m_strong.push_back(rig.joints[p].strong), m_stiff.push_back(rig.joints[p].stiff);
        }
        // 1 in practice from now on. Whoever learned before that learned on ground that throws back, and stays on it until they learn anew
        rig.lets = ways().lets;
        for (size_t p = m_told; p < m_parts; ++p) rig.shells[p] = nullptr; // Fingers feel the ground with their tips, and don't get caught on their own hand
        if (m_told < m_parts) rig.untouched();
        this->together();
        this->makeSoles(puppet), this->makeRound(puppet);
        if (ways().even) this->evens();
        if (motion.flies) this->fitFeet(puppet);
        this->together();
        static const bool SOLES = !std::getenv("SOLES") || std::atof(std::getenv("SOLES")) > 0;
        if (SOLES) this->fitSoles();
        this->together();
        if (ways().even) this->evens();
        // Someone who lies lies on their back or their side, and not on the one hand that a recording has below the floor
        if (motion.flies && !m_as.m_loops)
        {
            const Quat home = back(m_as.m_facing);
            std::vector<double> lifts;
            for (const Follower::Moment &m : m_as.m_moments)
            {
                double y = 1e9;
                for (size_t p = 0; p < m_parts; ++p)
                {
                    const std::string &name = puppet.names()[static_cast<size_t>(m_as.m_pieceOf[p])];
                    const double may = !limb(name) || name.starts_with("thigh") ? 0 : 3 * m.low;
                    if (rig.shells[p]) for (const Vec3 &c : rig.shells[p]->points) y = std::min(y, (m.at[p] + turned(m.turns[p], turned(home, c - rig.parts[p].center))).y - rig.shells[p]->round + may);
                }
                lifts.push_back(m.low * -y);
            }
            const int many = static_cast<int>(lifts.size()), wide = 6;
            for (int k = 0; k < many; ++k)
            {
                double y = 0;
                for (int d = -wide; d <= wide; ++d) y += lifts[static_cast<size_t>(std::clamp(k + d, 0, many - 1))] / (2 * wide + 1);
                Follower::Moment &m = m_as.m_moments[static_cast<size_t>(k)];
                for (Vec3 &v : m.at) v.y += y;
                m.middle.y += y, m.hips += y;
            }
        }
        if (motion.flies && !m_as.m_loops) this->fitHands();
        this->together();
        std::vector<char> trunk(m_parts, 1);
        for (size_t p = 0; p < m_parts; ++p) trunk[p] = !limb(puppet.names()[static_cast<size_t>(m_as.m_pieceOf[p])]);
        rig.trusts(trunk);
        if (puppet.chosen()) { for (size_t p = 0; p < m_parts; ++p) trunk[p] = m_names[p].starts_with("collar") || m_names[p].starts_with("bigtoe"); rig.apart(trunk); }
    }
    // A big toe does what toes do, and fingers rest as their joints do, wherever foot and hand have been put since
    void Whole::together()
    {
        const Rig &rig = m_as.m_rig;
        const Quat home = back(m_as.m_facing);
        for (size_t p = 1; p < m_parts; ++p)
        {
            const bool big = m_names[p].starts_with("bigtoe");
            if (!big && p < m_told) continue;
            const auto above = static_cast<size_t>(rig.joints[p].above);
            size_t toes = 0;
            if (big) for (size_t q = 1; q < m_parts; ++q) if (m_names[q] == m_names[p].substr(3, 3) + "s" + m_names[p].substr(6)) toes = q;
            const Quat rest = back(m_as.m_facing) * m_rest[p] * m_as.m_facing;
            for (Follower::Moment &m : m_as.m_moments)
            {
                m.turns[p] = toes ? m.turns[toes] : straight(m.turns[above] * rest);
                const Vec3 joint = m.at[above] + turned(m.turns[above], turned(home, rig.joints[p].on - rig.parts[above].center));
                m.at[p] = joint + turned(m.turns[p], turned(home, rig.parts[p].center - rig.joints[p].self));
            }
        }
    }
    Whole::Ways &Whole::ways()
    {
        static Ways w = []
        {
            const auto env = [](const char *n, double other) { const char *v = std::getenv(n); return v ? std::atof(v) : other; };
            const double room = env("ROOM", 0), carries = env("CARRIES", 1);
            return Ways{env("SLOW", 0), env("LETS_OUT", 0), env("WEIGHS", 0) > 0, env("EVEN", 0) > 0, {room * carries, room * carries, room, room}};
        }();
        return w;
    }
    // Nobody who was made from voxels is quite the same on both sides, and nobody who was recorded stands on both feet alike. What is learned on one side only holds on
    // the other if they are. So what is on the right becomes what is on the left, in the mirror, and the middle is in the middle
    void Whole::evens()
    {
        Rig &rig = m_as.m_rig;
        size_t belly = 0;
        std::vector<size_t> twin(m_parts);
        for (size_t p = 0; p < m_parts; ++p)
        {
            twin[p] = p;
            std::string n = m_names[p];
            if (n == "belly" || (n == "chest" && !belly)) belly = p;
            if (!n.ends_with(".l") && !n.ends_with(".r")) continue;
            n.back() = n.back() == 'l' ? 'r' : 'l';
            for (size_t q = 0; q < m_parts; ++q) if (m_names[q] == n) twin[p] = q;
        }
        if (!belly || std::abs(m_as.m_facing.w) < 0.999) return; // Only for those who look along x
        const double wide = 2 * rig.joints[belly].on.z;
        const auto in = [&](Vec3 v) { return Vec3{v.x, v.y, wide - v.z}; };
        const auto spin = [](Vec3 v) { return Vec3{-v.x, -v.y, v.z}; };
        const auto turn = [](Quat q) { return Quat{q.w, -q.x, -q.y, q.z}; };
        for (size_t p = 0; p < m_parts; ++p)
        {
            Rig::Part &to = rig.parts[p];
            const Vec3 was = to.center;
            if (twin[p] == p)
            {
                to.center.z = wide / 2;
                for (auto *t : {&to.inertia, &to.ease}) (*t)[4] = (*t)[5] = 0;
                if (p) for (Vec3 *v : {&rig.joints[p].on, &rig.joints[p].self}) v->z = wide / 2;
            }
            else if (m_names[p].ends_with(".r"))
            {
                const size_t l = twin[p];
                const Rig::Part &from = rig.parts[l];
                to.center = in(from.center), to.lighter = from.lighter, to.inertia = from.inertia, to.ease = from.ease;
                for (auto *t : {&to.inertia, &to.ease}) (*t)[4] = -(*t)[4], (*t)[5] = -(*t)[5];
                const Rig::Joint &f = rig.joints[l];
                Rig::Joint &j = rig.joints[p];
                j.on = in(f.on), j.self = in(f.self), j.strong = f.strong, j.stiff = f.stiff, j.damp = f.damp, j.drag = f.drag, j.slow = f.slow, j.tone = f.tone, j.firm = f.firm, j.stops = f.stops, j.rest = spin(f.rest);
                const auto over = [](const std::array<double, 6> &m) { return std::array<double, 6>{m[0], m[1], -m[3], -m[2], -m[5], -m[4]}; };
                j.most = over(f.most), j.soft = over(f.soft), j.can = over(f.can);
                m_rest[p] = turn(m_rest[l]), m_strong[p] = m_strong[l], m_stiff[p] = m_stiff[l], m_size[p] = m_size[l];
                if (p < rig.shells.size() && rig.shells[l])
                {
                    const Shell &a = *rig.shells[l];
                    auto s = std::make_shared<Shell>(a);
                    s->low.z = wide - (a.low.z + (a.many[2] - 1) * a.cell), s->middle = in(a.middle);
                    for (Vec3 &v : s->points) v = in(v);
                    const size_t X = static_cast<size_t>(a.many[0]), Y = static_cast<size_t>(a.many[1]), Z = static_cast<size_t>(a.many[2]);
                    for (size_t z = 0; z < Z; ++z) std::copy_n(a.deep.begin() + static_cast<std::ptrdiff_t>((Z - 1 - z) * X * Y), X * Y, s->deep.begin() + static_cast<std::ptrdiff_t>(z * X * Y));
                    rig.shells[p] = s;
                }
            }
            // Where a part balances is where a motion has it
            const Vec3 by = to.center - was;
            for (Follower::Moment &m : m_as.m_moments) m.at[p] = m.at[p] + turned(m.turns[p], by);
        }
        for (Rig::Flesh &f : rig.flesh)
            if (const auto p = static_cast<size_t>(f.part); m_names[p].ends_with(".r"))
                for (const Rig::Flesh &l : rig.flesh) if (static_cast<size_t>(l.part) == twin[p]) { f.from = in(l.from), f.to = in(l.to), f.wide = l.wide; break; }
        for (auto *corners : {&rig.feet, &rig.rest})
        {
            std::vector<Rig::Corner> all;
            for (const Rig::Corner &c : *corners)
            {
                const auto p = static_cast<size_t>(c.part);
                if (m_names[p].ends_with(".r")) continue;
                if (twin[p] == p) // In the middle: what is on the left, on both sides
                {
                    if (c.at.z > wide / 2 + 1e-6) continue;
                    all.push_back(c);
                    if (c.at.z < wide / 2 - 1e-6) all.push_back(c), all.back().at = in(c.at);
                    continue;
                }
                all.push_back(c);
                if (twin[p] != p) all.push_back(c), all.back().part = static_cast<int>(twin[p]), all.back().at = in(c.at);
            }
            *corners = std::move(all);
        }
        rig.evens(twin);
    }
    void Whole::goesOnFrom(const Whole &other)
    {
        for (size_t p = 0; p < m_parts; ++p)
        {
            const Rig::Part &o = other.rig().parts[p];
            Rig::Part &mine = m_as.m_rig.parts[p];
            mine.at = o.at, mine.turn = o.turn, mine.speed = o.speed, mine.spin = o.spin;
            m_as.m_rig.joints[p].aim = other.rig().joints[p].aim;
        }
        m_pulls = other.m_pulls, m_pulled = other.m_pulled;
        this->strong(other.m_how);
        m_pain = m_effort = 0;
    }
    std::vector<float> Whole::state() const
    {
        std::vector<float> out;
        for (const Rig::Part &p : m_as.m_rig.parts)
            for (double v : {p.at.x, p.at.y, p.at.z, p.turn.x, p.turn.y, p.turn.z, p.turn.w, p.speed.x, p.speed.y, p.speed.z, p.spin.x, p.spin.y, p.spin.z}) out.push_back(static_cast<float>(v));
        for (double v : {m_from.x, m_from.y, m_from.z}) out.push_back(static_cast<float>(v));
        return out;
    }
    std::vector<double> Whole::differs(const std::vector<float> &s) const
    {
        std::vector<double> out;
        const auto put = [&](Vec3 v, double k) { out.push_back(v.x * k), out.push_back(v.y * k), out.push_back(v.z * k); };
        const auto &parts = m_as.m_rig.parts;
        const auto was = [&](size_t p) { const float *v = &s[13 * p]; Rig::Part o = parts[p]; o.at = {v[0], v[1], v[2]}, o.turn = straight({v[6], v[3], v[4], v[5]}), o.speed = {v[7], v[8], v[9]}, o.spin = {v[10], v[11], v[12]}; return o; };
        const Rig::Part h = was(0);
        put(parts[0].at - h.at, 0.3), put(asVector(straight(parts[0].turn * back(h.turn))), 1), put(parts[0].speed - h.speed, 0.05), put(parts[0].spin - h.spin, 0.1);
        for (size_t p = 1; p < m_told; ++p)
        {
            const auto a = static_cast<size_t>(m_as.m_rig.joints[p].above);
            const Rig::Part mine = was(p), above = was(a);
            const Quat now = straight(back(parts[a].turn) * parts[p].turn), then = straight(back(above.turn) * mine.turn);
            put(asVector(straight(now * back(then))), 1), put(turned(back(parts[a].turn), parts[p].spin - parts[a].spin) - turned(back(above.turn), mine.spin - above.spin), 0.1);
        }
        return out;
    }
    void Whole::place(const std::vector<float> &s, double when)
    {
        this->place(0, 0, 0, 0); // Whatever else there is
        const float *v = s.data();
        for (Rig::Part &p : m_as.m_rig.parts) p.at = {v[0], v[1], v[2]}, p.turn = straight({v[6], v[3], v[4], v[5]}), p.speed = {v[7], v[8], v[9]}, p.spin = {v[10], v[11], v[12]}, v += 13;
        m_from = {v[0], v[1], v[2]}, m_time = when;
    }
    void Whole::strong(const std::array<double, LIMBS> &how)
    {
        m_how = how;
        for (size_t p = 1; p < m_parts; ++p) m_as.m_rig.joints[p].strong = m_strong[p] * how[static_cast<size_t>(m_limb[p])], m_as.m_rig.joints[p].stiff = m_stiff[p] * std::sqrt(how[static_cast<size_t>(m_limb[p])]);
    }
    // What a foot stands on: a heel like a ball, that it rolls over and that holds nothing up sideways, the ball of the foot, which carries inside,
    // in the middle and outside, so that weight can go from one to the other, and toes that bend and push off, the big one apart from the small ones.
    void Whole::makeSoles(const Puppet &puppet)
    {
        Rig &rig = m_as.m_rig;
        std::vector<Rig::Corner> soles;
        for (size_t p = 0; p < m_parts; ++p)
        {
            const std::string &name = puppet.names()[static_cast<size_t>(m_as.m_pieceOf[p])];
            Vec3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
            Rig::Corner like;
            for (const Rig::Corner &c : rig.feet)
                if (c.part == static_cast<int>(p))
                {
                    const Vec3 at = turned(back(m_as.m_facing), c.at); // As seen by someone who faces along x
                    lo = {std::min(lo.x, at.x), std::min(lo.y, at.y), std::min(lo.z, at.z)}, hi = {std::max(hi.x, at.x), std::max(hi.y, at.y), std::max(hi.z, at.z)}, like = c;
                }
            if (lo.x > hi.x || !(name.starts_with("foot") || name.starts_with("toes") || name.starts_with("bigtoe"))) continue; // Hands have palms
            const auto puts = [&](double x, double z, double ball) { Rig::Corner c = like; c.at = turned(m_as.m_facing, Vec3{x, lo.y + ball, z}), c.ball = ball, soles.push_back(c); };
            const double in = std::min(0.3, (hi.z - lo.z) / 3), mid = (lo.z + hi.z) / 2;
            if (name.starts_with("foot"))
            {
                puts(lo.x + 0.55, mid, 0.55);
                for (double z : {lo.z + in, mid, hi.z - in}) puts(hi.x - 0.1, z, 0.25);
            }
            else if (name.starts_with("bigtoe")) puts(hi.x - 0.15, mid, 0.17);
            else if (puppet.chosen() && std::any_of(m_names.begin(), m_names.end(), [](const std::string &n) { return n.starts_with("bigtoe"); })) puts(hi.x - 0.15, mid, 0.15);
            else for (double z : {lo.z + in * 0.7, hi.z - in * 0.7}) puts(hi.x - 0.15, z, 0.15);
        }
        if (!soles.empty()) rig.feet = std::move(soles);
    }
    // What everything else touches the ground with. Bodies are round, and roll over their shoulders, knees and hips, where the corners of voxels
    // would tip and catch. Arms and legs are balls along the bone. A hand carries on the heel of its palm, by the wrist, and its fingers are
    // curled a little: they give, and take some of the weight for balance, as toes do.
    void Whole::makeRound(const Puppet &puppet)
    {
        Rig &rig = m_as.m_rig;
        std::vector<Rig::Corner> round;
        for (size_t p = 0; p < m_parts; ++p)
        {
            const std::string &name = puppet.names()[static_cast<size_t>(m_as.m_pieceOf[p])], plain = name.substr(0, name.find('.'));
            const auto own = std::find_if(rig.rest.begin(), rig.rest.end(), [&](const Rig::Corner &c) { return c.part == static_cast<int>(p); });
            if (finger(name) && own != rig.rest.end()) // Its tip, as it would hang
            {
                double lowest = 1e9;
                Vec3 sum;
                int n = 0;
                for (const Vec3 &c : puppet.corners(static_cast<size_t>(m_as.m_pieceOf[p]))) { const Vec3 at = turned(back(m_as.m_facing), c * m_as.m_scale); lowest = std::min(lowest, at.y), sum = sum + at, ++n; }
                if (!n) continue;
                sum = sum * (1.0 / n);
                Rig::Corner c = *own;
                c.at = turned(m_as.m_facing, Vec3{sum.x, lowest + 0.25, sum.z}), c.ball = c.rolls = 0.25, c.give = 0.3, round.push_back(c);
                continue;
            }
            if (own == rig.rest.end() || !rig.shells[p]) continue;
            Vec3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
            for (const Vec3 &c : rig.shells[p]->points)
            {
                const Vec3 at = turned(back(m_as.m_facing), c); // As seen by someone who faces along x
                lo = {std::min(lo.x, at.x), std::min(lo.y, at.y), std::min(lo.z, at.z)}, hi = {std::max(hi.x, at.x), std::max(hi.y, at.y), std::max(hi.z, at.z)};
            }
            const double skin = rig.shells[p]->round;
            lo = lo - Vec3{skin, skin, skin}, hi = hi + Vec3{skin, skin, skin};
            const Vec3 mid = (lo + hi) * 0.5, size = hi - lo;
            const double in = name.ends_with(".l") ? 1 : -1; // Towards the middle of the body
            const auto puts = [&](Vec3 at, double ball, double give = 1) { Rig::Corner c = *own; c.at = turned(m_as.m_facing, at), c.ball = c.rolls = ball, c.give = give, round.push_back(c); };
            const double thick = std::min(size.x, size.z) / 2;
            if (plain == "shin")
            {
                const double knee = std::min(0.95, thick * 1.05);
                puts({hi.x - knee, hi.y - knee * 0.6, mid.z}, knee);
                puts({mid.x, mid.y, mid.z}, thick * 0.85), puts({mid.x, lo.y + thick * 0.7, mid.z}, thick * 0.7);
            }
            else if (plain == "thigh") puts({mid.x, hi.y - thick, mid.z - in * (size.z / 2 - thick)}, thick), puts({mid.x, mid.y, mid.z}, thick * 0.95), puts({mid.x - 0.15 * thick, lo.y + thick, mid.z}, thick * 0.75);
            else if (plain == "upperarm") puts({mid.x, hi.y - thick, mid.z - in * (size.z / 2 - thick) * 0.5}, thick), puts({mid.x, lo.y + thick * 0.8, mid.z}, thick * 0.8);
            else if (plain == "forearm") puts({mid.x - 0.2 * thick, hi.y - thick * 0.9, mid.z}, thick * 0.9), puts({mid.x, mid.y, mid.z}, thick * 0.8), puts({mid.x, lo.y + thick * 0.8, mid.z}, thick * 0.7);
            else if (plain == "hand")
            {
                const double heel = std::min(0.55, size.x / 2), tip = 0.22; // An arm that hangs shows its palm to the back: that way wrists bend far
                puts({lo.x + heel, hi.y - heel * 1.2, mid.z}, heel);
                for (double z : {-0.3, 0.3}) puts({lo.x + tip, lo.y + tip, mid.z + z * size.z}, tip, m_told < m_parts ? 0.5 : 0.12); // Fingertips, or where fingers begin
                puts({hi.x - 0.3, mid.y - 0.1 * size.y, mid.z}, 0.3); // And its back
            }
            else if (plain == "hips" || plain == "belly" || plain == "spine" || plain == "chest")
            {
                const double ball = std::min({1.2, size.x * 0.4, size.z * 0.3});
                for (double x : {lo.x + ball, hi.x - ball}) for (double z : {lo.z + ball, hi.z - ball}) puts({x, mid.y, z}, ball);
                if (plain == "hips") for (double z : {lo.z + ball, hi.z - ball}) puts({lo.x + ball, lo.y + ball, z}, ball); // To sit on
                if (plain == "chest") for (double z : {lo.z + ball, hi.z - ball}) puts({mid.x, hi.y - ball, z}, ball);
            }
            else if (plain == "foot") puts({hi.x - 0.8, hi.y - 0.4, mid.z}, 0.35), puts({lo.x + 0.6, hi.y - 0.4, mid.z}, 0.35); // Its back, on which it trails in crawling
            else if (plain == "toes" || plain == "bigtoe") puts({mid.x, hi.y - 0.2, mid.z}, 0.2);
            else if (plain == "collar") puts({mid.x - 0.1, hi.y - 0.45, mid.z}, 0.45);
            else for (const Rig::Corner &c : rig.rest) if (c.part == static_cast<int>(p)) round.push_back(c); // A hat is a hat
        }
        rig.rest = std::move(round);
    }
    // Whoever was recorded had other feet and other shoes. Where a foot carries, its sole should be flat, and where someone only stands,
    // their weight should be over the middle of their feet. Both are the same all through a recording, so they are put right all through it.
    void Whole::fitFeet(const Puppet &puppet)
    {
        Rig &rig = m_as.m_rig;
        auto &all = m_as.m_moments;
        const Quat home = back(m_as.m_facing);
        const auto many = all.size();
        const auto arm = [&](size_t p) { return turned(home, rig.parts[p].center - rig.joints[p].self); }; // From the joint to its middle
        const auto lowest = [&](const Follower::Moment &m) { double y = 1e9; for (size_t p = 0; p < m_parts; ++p) if (rig.shells[p]) for (const Vec3 &c : rig.shells[p]->points) y = std::min(y, (m.at[p] + turned(m.turns[p], turned(home, c - rig.parts[p].center))).y - rig.shells[p]->round); return y; };
        const auto named = [&](size_t p) { return puppet.names()[static_cast<size_t>(m_as.m_pieceOf[p])]; };
        std::vector<double> was;
        for (const auto &m : all) was.push_back(lowest(m));
        for (const char *side : {".l", ".r"})
        {
            size_t foot = 0, toes = 0;
            for (size_t p = 1; p < m_parts; ++p) { if (named(p) == std::string{"foot"} + side) foot = p; if (named(p) == std::string{"toes"} + side) toes = p; }
            if (!foot) continue;
            Vec3 up;
            int n = 0;
            for (size_t k = 1; k < many; ++k)
            {
                const Follower::Moment &m = all[k];
                if (m.low > 0.3 || m.at[foot].y - was[k] > 1.6 || length(m.at[foot] - all[k - 1].at[foot] + m.goes * Follower::FRAME) > 3 * Follower::FRAME) continue;
                const Vec3 u = turned(back(m.turns[foot]), Vec3{0, 1, 0});
                if (u.y > 0.8) up = up + u, ++n;
            }
            if (n < 6) continue;
            const Quat flat = between(Vec3{0, 1, 0}, unit(up));
            for (Follower::Moment &m : all)
            {
                const Vec3 ankle = m.at[foot] - turned(m.turns[foot], arm(foot));
                m.turns[foot] = straight(m.turns[foot] * flat), m.at[foot] = ankle + turned(m.turns[foot], arm(foot));
                if (toes) { const Vec3 ball = m.at[foot] + turned(m.turns[foot], turned(home, rig.joints[toes].on - rig.parts[foot].center)); m.turns[toes] = straight(m.turns[toes] * flat), m.at[toes] = ball + turned(m.turns[toes], arm(toes)); }
            }
        }
        // And how far they lean while they only stand
        Vec3 off;
        int n = 0;
        for (size_t k = 15; k + 15 < many; ++k)
        {
            const Follower::Moment &m = all[k];
            if (m.low > 0.1 || length(m.goes) > 0.8 || length(all[k + 15].middle - all[k - 15].middle) > 0.35) continue;
            Vec3 lo{1e9, 0, 1e9}, hi{-1e9, 0, -1e9};
            for (const Rig::Corner &c : rig.feet)
            {
                const auto p = static_cast<size_t>(c.part);
                const Vec3 at = m.at[p] + turned(m.turns[p], turned(home, c.at - rig.parts[p].center));
                if (at.y - was[k] < 1.2) lo = {std::min(lo.x, at.x), 0, std::min(lo.z, at.z)}, hi = {std::max(hi.x, at.x), 0, std::max(hi.z, at.z)};
            }
            if (lo.x > hi.x) continue;
            const Vec3 d = m.middle - (lo + hi) * 0.5;
            off = off + Vec3{d.x, 0, d.z}, ++n;
        }
        if (n > 20)
        {
            off = off * (1.0 / n);
            const double far = std::hypot(off.x, off.z), much = std::min(0.12, far / Follower::TALL);
            const Quat lean = far > 0.05 ? about(cross(Vec3{off.x / far, 0, off.z / far}, Vec3{0, 1, 0}), much) : Quat{};
            for (Follower::Moment &m : all)
            {
                Vec3 ankles;
                int feet = 0;
                for (size_t p = 1; p < m_parts; ++p) if (named(p).starts_with("foot")) ankles = ankles + m.at[p], ++feet;
                ankles = ankles * (1.0 / std::max(1, feet));
                for (size_t p = 0; p < m_parts; ++p) if (!named(p).starts_with("foot") && !named(p).starts_with("toes") && !named(p).starts_with("bigtoe")) m.at[p] = ankles + turned(lean, m.at[p] - ankles), m.turns[p] = straight(lean * m.turns[p]);
            }
        }
        for (size_t k = 0; k < many; ++k)
        {
            Follower::Moment &m = all[k];
            const double up = was[k] - lowest(m);
            m.middle = {};
            double heavy = 0;
            for (size_t p = 0; p < m_parts; ++p) m.at[p].y += up, m.middle = m.middle + m.at[p] * (1 / rig.parts[p].lighter), heavy += 1 / rig.parts[p].lighter;
            m.middle = m.middle * (1 / heavy), m.hips = m.at[0].y;
        }
    }
    // Whoever stands on a foot stands on all of it: heel, ball and toes on the ground, and not one foot on its heel and the other in the air. Recordings are a
    // little off there, as every leg is a little longer or shorter than ours. So a foot that rests is laid flat, and knees bend for that.
    void Whole::fitSoles()
    {
        const Rig &rig = m_as.m_rig;
        const Quat home = back(m_as.m_facing);
        auto &all = m_as.m_moments;
        const int many = static_cast<int>(all.size());
        const auto find = [&](const std::string &name) { for (size_t p = 0; p < m_parts; ++p) if (m_names[p] == name) return p; return size_t{0}; };
        const auto arm = [&](size_t p) { return turned(home, rig.parts[p].center - rig.joints[p].self); };
        const auto smooth = [](double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); };
        struct Leg { size_t thigh, shin, foot, toes, big; }; // The big toe, where it is one of its own
        const std::array<Leg, 2> legs{Leg{find("thigh.l"), find("shin.l"), find("foot.l"), find("toes.l"), find("bigtoe.l")}, Leg{find("thigh.r"), find("shin.r"), find("foot.r"), find("toes.r"), find("bigtoe.r")}};
        for (const Leg &l : legs) if (!l.thigh || !l.shin || !l.foot || !l.toes) return;
        const auto places = [&](const Follower::Moment &m, const Leg &l, auto &&each) { for (const Rig::Corner &c : rig.feet) { const auto p = static_cast<size_t>(c.part); if (p == l.foot || p == l.toes || (l.big && p == l.big)) each(p, c, m.at[p] + turned(m.turns[p], turned(home, c.at - rig.parts[p].center))); } };
        struct On { double ground{0}, flat{0}; };
        std::vector<std::array<On, 2>> on(all.size());
        for (int k = 0; k < many; ++k)
            for (size_t i = 0; i < 2; ++i)
            {
                const auto at = [&](int o) -> const Follower::Moment & { return all[static_cast<size_t>(m_as.m_loops ? (o + many) % many : std::clamp(o, 0, many - 1))]; };
                double slow = 1e9, low = 1e9, high = 0;
                std::vector<Vec3> a, b;
                places(at(k - 1), legs[i], [&](size_t, const Rig::Corner &, Vec3 v) { a.push_back(v); }), places(at(k + 1), legs[i], [&](size_t, const Rig::Corner &, Vec3 v) { b.push_back(v); });
                const double t = 2 * Follower::FRAME * (!m_as.m_loops && (k == 0 || k == many - 1) ? 0.5 : 1);
                size_t n = 0;
                places(at(k), legs[i], [&](size_t p, const Rig::Corner &c, Vec3 v) { slow = std::min(slow, length((b[n] - a[n]) * (1 / t) + at(k).goes)), ++n, low = std::min(low, v.y - c.ball); if (p == legs[i].foot) high = std::max(high, v.y - c.ball); });
                on[static_cast<size_t>(k)][i] = {smooth((4 - slow) / 2.5) * smooth((1.3 - low) / 0.6), smooth((4 - slow) / 2.5) * smooth((1.5 - high) / 0.7)};
            }
        std::vector<double> misses(all.size(), 0); // How far a resting foot still is from the ground, with a straight leg
        const auto lay = [&]
        {
        for (int k = 0; k < many; ++k)
        {
            Follower::Moment &m = all[static_cast<size_t>(k)];
            misses[static_cast<size_t>(k)] = 0;
            constexpr int WIDE = 4;
            for (size_t i = 0; i < 2; ++i)
            {
                On o;
                for (int d = -WIDE; d <= WIDE; ++d) { const auto &q = on[static_cast<size_t>(m_as.m_loops ? (k + d + many) % many : std::clamp(k + d, 0, many - 1))][i]; o.ground += q.ground / (2 * WIDE + 1), o.flat += q.flat / (2 * WIDE + 1); }
                if (o.ground < 0.01) continue;
                const Leg &l = legs[i];
                const Vec3 hip = m.at[l.thigh] - turned(m.turns[l.thigh], arm(l.thigh)), knee = m.at[l.shin] - turned(m.turns[l.shin], arm(l.shin)), ankle = m.at[l.foot] - turned(m.turns[l.foot], arm(l.foot));
                // How the sole lies: from the heel to the ball, and from its inside to its outside
                const Rig::Corner *heel = nullptr;
                std::vector<const Rig::Corner *> balls;
                for (const Rig::Corner &c : rig.feet) if (static_cast<size_t>(c.part) == l.foot) { if (c.ball > 0.4) heel = &c; else balls.push_back(&c); }
                if (!heel || balls.size() < 2) return;
                const auto sole = [&](const Rig::Corner &c) { return turned(home, c.at - rig.parts[l.foot].center) - Vec3{0, c.ball, 0}; };
                const Vec3 ahead = (sole(*balls.front()) + sole(*balls.back())) * 0.5 - sole(*heel), across = sole(*balls.back()) - sole(*balls.front());
                Vec3 up = unit(cross(across, ahead));
                if (up.y < 0) up = up * -1;
                const Quat level = between(turned(m.turns[l.foot], up), Vec3{0, 1, 0});
                Quat foot = straight(level * m.turns[l.foot]);
                foot = straight(m.turns[l.foot] * fromVector(asVector(straight(back(m.turns[l.foot]) * foot)) * o.flat));
                // Toes that carry lie flat as well
                Quat toes = straight(foot * back(m.turns[l.foot]) * m.turns[l.toes]);
                const Quat rests = foot; // In line with the foot
                toes = straight(toes * fromVector(asVector(straight(back(toes) * rests)) * o.flat));
                double low = 1e9;
                const Vec3 ball = ankle + turned(foot, arm(l.foot)) + turned(foot, turned(home, rig.joints[l.toes].on - rig.parts[l.foot].center));
                for (const Rig::Corner &c : rig.feet)
                {
                    if (static_cast<size_t>(c.part) == l.foot) low = std::min(low, (ankle + turned(foot, arm(l.foot) + turned(home, c.at - rig.parts[l.foot].center))).y - c.ball);
                    if (static_cast<size_t>(c.part) == l.toes) low = std::min(low, (ball + turned(toes, arm(l.toes) + turned(home, c.at - rig.parts[l.toes].center))).y - c.ball);
                }
                const Vec3 aim = ankle - Vec3{0, low * o.ground, 0};
                const double u = length(knee - hip), f = length(ankle - knee), far = std::clamp(length(aim - hip), std::abs(u - f) + 0.05, u + f - 0.01);
                const Vec3 way = unit(aim - hip);
                Vec3 out = knee - hip - way * dot(knee - hip, way) + turned(foot, ahead) * 0.05; // Knees go the way that toes point
                out = unit(out - way * dot(out, way));
                const double cosine = std::clamp((u * u + far * far - f * f) / (2 * u * far), -1.0, 1.0);
                const Vec3 bends = hip + (way * cosine + out * std::sqrt(1 - cosine * cosine)) * u, ends = hip + way * far;
                m.turns[l.thigh] = straight(between(unit(knee - hip), unit(bends - hip)) * m.turns[l.thigh]), m.at[l.thigh] = hip + turned(m.turns[l.thigh], arm(l.thigh));
                m.turns[l.shin] = straight(between(unit(ankle - knee), unit(ends - bends)) * m.turns[l.shin]), m.at[l.shin] = bends + turned(m.turns[l.shin], arm(l.shin));
                misses[static_cast<size_t>(k)] = std::max(misses[static_cast<size_t>(k)], ends.y - aim.y);
                m.turns[l.foot] = foot, m.at[l.foot] = ends + turned(foot, arm(l.foot));
                m.turns[l.toes] = toes, m.at[l.toes] = m.at[l.foot] + turned(foot, turned(home, rig.joints[l.toes].on - rig.parts[l.foot].center)) + turned(toes, arm(l.toes));
                if (l.big) m.turns[l.big] = toes, m.at[l.big] = m.at[l.foot] + turned(foot, turned(home, rig.joints[l.big].on - rig.parts[l.foot].center)) + turned(toes, arm(l.big));
            }
        }
        };
        lay();
        // Where a leg is too short for that, the hips come down
        for (int again = 0; again < 2; ++again)
        {
            const std::vector<double> miss = misses;
            for (int k = 0; k < many; ++k)
            {
                double drop = 0;
                for (int d = -4; d <= 4; ++d) drop = std::max(drop, miss[static_cast<size_t>(m_as.m_loops ? (k + d + many) % many : std::clamp(k + d, 0, many - 1))] * (1 - std::abs(d) / 5.0));
                if (drop > 0) for (Vec3 &v : all[static_cast<size_t>(k)].at) v.y -= drop + 0.03;
            }
            lay();
        }
        // While they only stand, their weight is a little ahead of the middle of their feet, where toes can hold it, and not out over the toes
        double far = 0;
        int n = 0;
        const auto stands = [&](int k) { const auto &a = all[static_cast<size_t>(k)]; return a.low < 0.1 && length(a.goes) < 0.8 && on[static_cast<size_t>(k)][0].flat > 0.8 && on[static_cast<size_t>(k)][1].flat > 0.8; };
        const auto weight = [&](const Follower::Moment &m) { Vec3 mid; double heavy = 0; for (size_t p = 0; p < m_parts; ++p) mid = mid + m.at[p] * (1 / rig.parts[p].lighter), heavy += 1 / rig.parts[p].lighter; return mid * (1 / heavy); };
        const auto ahead = [&](const Follower::Moment &m) { Vec3 f = (m.at[legs[0].toes] - m.at[legs[0].foot]) + (m.at[legs[1].toes] - m.at[legs[1].foot]); f.y = 0; return unit(f); };
        for (int k = 0; k < many; ++k)
        {
            if (!stands(k)) continue;
            const Follower::Moment &m = all[static_cast<size_t>(k)];
            const Vec3 f = ahead(m);
            double back_ = 0, front = 0;
            for (const Leg &l : legs) { double lo = 1e9, hi = -1e9; places(m, l, [&](size_t, const Rig::Corner &, Vec3 v) { lo = std::min(lo, dot(v, f)), hi = std::max(hi, dot(v, f)); }); back_ += lo / 2, front += hi / 2; }
            far += dot(weight(m), f) - (back_ + 0.52 * (front - back_)), ++n;
        }
        if (n > 20 && n > many / 4)
        {
            const double lean = std::clamp(far / n / Follower::TALL, -0.12, 0.12);
            for (Follower::Moment &m : all)
            {
                const Vec3 f = ahead(m), about_ = cross(f, Vec3{0, 1, 0});
                const Quat q = turns::straight(voxigen::about(about_, lean));
                const Vec3 ankles = (m.at[legs[0].foot] + m.at[legs[1].foot]) * 0.5;
                for (size_t p = 0; p < m_parts; ++p) if (p != legs[0].foot && p != legs[1].foot && p != legs[0].toes && p != legs[1].toes && (!legs[0].big || (p != legs[0].big && p != legs[1].big))) m.at[p] = ankles + turned(q, m.at[p] - ankles), m.turns[p] = straight(q * m.turns[p]);
            }
            lay(), lay();
        }
        // Whoever was recorded was built differently. Where ground would have to push from outside of these soles for this body to move like that, nobody
        // could balance it, so its weight goes elsewhere, as little and as smoothly as will do. Feet stay where they stand. (WEIGHS=1)
        if (ways().weighs && many > 20)
        {
            constexpr double F_ = Follower::FRAME;
            const auto at = [&](int o) { return static_cast<size_t>(m_as.m_loops ? (o % many + many) % many : std::clamp(o, 0, many - 1)); };
            constexpr int D = 3;
            std::vector<Vec3> mid(all.size()), goes(all.size()), turning(all.size());
            for (size_t k = 0; k < all.size(); ++k) mid[k] = weight(all[k]);
            const auto spans = [&](int k) { return m_as.m_loops ? 2.0 * D : static_cast<double>(std::min(k + D, many - 1) - std::max(k - D, 0)); };
            double heavy = 0;
            for (size_t p = 0; p < m_parts; ++p) heavy += 1 / rig.parts[p].lighter;
            for (int k = 0; k < many; ++k)
            {
                const auto &m = all[static_cast<size_t>(k)], &a = all[at(k - D)], &b = all[at(k + D)];
                const double t = spans(k) * F_;
                const Vec3 own = (mid[at(k + D)] - mid[at(k - D)]) * (1 / t);
                goes[static_cast<size_t>(k)] = own + Vec3{m.goes.x, 0, m.goes.z};
                Vec3 h;
                for (size_t p = 0; p < m_parts; ++p)
                {
                    const Vec3 v = (b.at[p] - a.at[p]) * (1 / t) - own, spin = turned(back(m.turns[p]), asVector(straight(b.turns[p] * back(a.turns[p]))) * (1 / t));
                    const auto &i = rig.parts[p].inertia; // In directions of the part as it is built, which looks the way it faces
                    const Vec3 as = turned(m_as.m_facing, spin), is{i[0] * as.x + i[3] * as.y + i[5] * as.z, i[3] * as.x + i[1] * as.y + i[4] * as.z, i[5] * as.x + i[4] * as.y + i[2] * as.z};
                    h = h + cross(m.at[p] - mid[static_cast<size_t>(k)], v) * (1 / rig.parts[p].lighter) + turned(m.turns[p], turned(home, is));
                }
                turning[static_cast<size_t>(k)] = h * (1 / heavy);
            }
            std::vector<double> long_(all.size(), 0), lo[2], hi[2], push[2], moves[2];
            std::vector<char> stands_(all.size(), 0);
            for (auto *v : {&lo[0], &lo[1], &hi[0], &hi[1], &push[0], &push[1], &moves[0], &moves[1]}) v->assign(all.size(), 0);
            for (int k = 0; k < many; ++k)
            {
                const auto i = static_cast<size_t>(k);
                double l[2]{1e9, 1e9}, h[2]{-1e9, -1e9};
                for (const Leg &leg : legs) places(all[i], leg, [&](size_t, const Rig::Corner &c, Vec3 v) { if (v.y - c.ball < 0.35) l[0] = std::min(l[0], v.x), h[0] = std::max(h[0], v.x), l[1] = std::min(l[1], v.z), h[1] = std::max(h[1], v.z); });
                stands_[i] = h[0] - l[0] > 0.8;
                const double t = spans(k) * F_;
                const Vec3 acc = (goes[at(k + D)] - goes[at(k - D)]) * (1 / t), round = (turning[at(k + D)] - turning[at(k - D)]) * (1 / t);
                const double up = std::max(30.0, Follower::GRAVITY + acc.y);
                long_[i] = mid[i].y / up;
                push[0][i] = mid[i].x + (-round.z - mid[i].y * acc.x) / up, push[1][i] = mid[i].z + (round.x - mid[i].y * acc.z) / up;
                for (int x = 0; x < 2; ++x) { const double in = 0.12 * (h[x] - l[x]); lo[x][i] = l[x] + in, hi[x][i] = h[x] - in; }
            }
            const double F2 = 1 / (F_ * F_);
            for (int x = 0; x < 2; ++x)
            {
                auto &d = moves[x];
                const auto bends = [&](const std::vector<double> &v, int k) { return (v[at(k + 1)] - 2 * v[static_cast<size_t>(k)] + v[at(k - 1)]) * F2; };
                const auto gives = [&](const std::vector<double> &v, std::vector<double> &out) // What it all costs, tipped over: A'A v
                {
                    std::fill(out.begin(), out.end(), 0);
                    for (int k = 0; k < many; ++k)
                    {
                        const auto i = static_cast<size_t>(k);
                        const double b = bends(v, k), r = stands_[i] ? v[i] - long_[i] * b : 0, much = (stands_[i] ? 2e-6 : 1e-3) * b - long_[i] * r;
                        out[i] += r + 0.02 * v[i], out[at(k + 1)] += much * F2, out[i] -= 2 * much * F2, out[at(k - 1)] += much * F2;
                    }
                };
                std::vector<double> rest(all.size()), r(all.size()), q(all.size()), w(all.size());
                for (int outer = 0; outer < 120; ++outer)
                {
                    std::fill(rest.begin(), rest.end(), 0);
                    for (int k = 0; k < many; ++k) if (const auto i = static_cast<size_t>(k); stands_[i])
                    {
                        const double is = push[x][i] + d[i] - long_[i] * bends(d, k), to = std::clamp(is, lo[x][i], hi[x][i]) - push[x][i], much = -long_[i] * to;
                        rest[i] += to, rest[at(k + 1)] += much * F2, rest[i] -= 2 * much * F2, rest[at(k - 1)] += much * F2;
                    }
                    gives(d, w);
                    double rr = 0;
                    for (size_t i = 0; i < r.size(); ++i) r[i] = rest[i] - w[i], q[i] = r[i], rr += r[i] * r[i];
                    for (int step = 0; step < 500 && rr > 1e-10; ++step)
                    {
                        gives(q, w);
                        double qw = 0, next = 0;
                        for (size_t i = 0; i < q.size(); ++i) qw += q[i] * w[i];
                        const double by = rr / std::max(1e-30, qw);
                        for (size_t i = 0; i < q.size(); ++i) d[i] += by * q[i], r[i] -= by * w[i], next += r[i] * r[i];
                        for (size_t i = 0; i < q.size(); ++i) q[i] = r[i] + next / rr * q[i];
                        rr = next;
                    }
                }
                for (double &v : d) v = std::clamp(v, -2.5, 2.5);
            }
            for (int k = 0; k < many; ++k)
            {
                Follower::Moment &m = all[static_cast<size_t>(k)];
                const Vec3 by{moves[0][static_cast<size_t>(k)], 0, moves[1][static_cast<size_t>(k)]};
                for (size_t p = 0; p < m_parts; ++p)
                {
                    double much = 1;
                    for (size_t i = 0; i < 2; ++i) if (p == legs[i].foot || p == legs[i].toes || (legs[i].big && p == legs[i].big)) { double o = 0; for (int d = -4; d <= 4; ++d) o += on[at(k + d)][i].ground / 9; much = 1 - o; }
                    m.at[p] = m.at[p] + by * much;
                }
            }
            lay(), lay();
        }
        for (Follower::Moment &m : all) m.middle = weight(m), m.hips = m.at[0].y;
    }
    // Recordings know where a wrist was, but seldom how it was bent. Who carries on a hand carries on the heel of a flat palm, with the fingers
    // forward, and not on fingertips. Then knees come down to the ground too, where such long hands had held them up, and elbows bend for that.
    void Whole::fitHands()
    {
        const Rig &rig = m_as.m_rig;
        const Quat home = back(m_as.m_facing);
        auto &all = m_as.m_moments;
        const auto find = [&](const std::string &name) { for (size_t p = 0; p < m_parts; ++p) if (m_names[p] == name) return p; return size_t{0}; };
        const size_t chest = find("chest");
        const auto arm = [&](size_t p) { return turned(home, rig.parts[p].center - rig.joints[p].self); }; // From the joint to its middle
        const auto next = [&](size_t p, size_t to) { return turned(home, rig.joints[to].on - rig.parts[p].center); }; // And on to the next joint
        const auto bottom = [&](const Follower::Moment &m, const auto &counts)
        {
            double y = 1e9;
            for (const auto *corners : {&rig.rest, &rig.feet})
                for (const Rig::Corner &c : *corners)
                    if (const auto p = static_cast<size_t>(c.part); counts(p)) y = std::min(y, (m.at[p] + turned(m.turns[p], turned(home, c.at - rig.parts[p].center))).y - c.ball);
            return y;
        };
        const auto smooth = [](double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); };
        struct Arm { size_t upper, fore, hand; };
        const std::array<Arm, 2> arms{Arm{find("upperarm.l"), find("forearm.l"), find("hand.l")}, Arm{find("upperarm.r"), find("forearm.r"), find("hand.r")}};
        for (const Arm &a : arms) if (!a.upper || !a.fore || !a.hand) return;
        std::vector<std::array<double, 2>> much;
        std::vector<double> drops;
        for (const Follower::Moment &m : all)
        {
            std::array<double, 2> on{};
            for (size_t i = 0; i < 2; ++i)
            {
                const Arm &a = arms[i];
                const Vec3 wrist = m.at[a.hand] - turned(m.turns[a.hand], arm(a.hand));
                on[i] = smooth((2.8 - wrist.y) / 1.1) * smooth((-turned(m.turns[a.fore], Vec3{0, -1, 0}).y - 0.35) / 0.35);
            }
            much.push_back(on);
            const double gap = std::max(0.0, bottom(m, [&](size_t p) { return m_limb[p] < 3; }));
            drops.push_back(gap < 2.5 ? std::max(on[0], on[1]) * gap : 0); // More is a handstand
        }
        const int many = static_cast<int>(all.size()), wide = 6;
        for (int k = 0; k < many; ++k)
        {
            Follower::Moment &m = all[static_cast<size_t>(k)];
            std::array<double, 2> on{};
            double drop = 0;
            for (int d = -wide; d <= wide; ++d) { const auto o = static_cast<size_t>(std::clamp(k + d, 0, many - 1)); for (size_t i = 0; i < 2; ++i) on[i] += much[o][i] / (2 * wide + 1); drop += drops[o] / (2 * wide + 1); }
            if (on[0] + on[1] < 0.01) continue;
            for (Vec3 &v : m.at) v.y -= drop;
            const Vec3 ahead = turned(m.turns[chest], Vec3{0, 1, 0});
            for (size_t i = 0; i < 2; ++i)
            {
                if (on[i] < 0.01) continue;
                const Arm &a = arms[i];
                const Vec3 shoulder = m.at[a.upper] - turned(m.turns[a.upper], arm(a.upper)), elbow = m.at[a.fore] - turned(m.turns[a.fore], arm(a.fore)), wrist = m.at[a.hand] - turned(m.turns[a.hand], arm(a.hand));
                // Flat on the palm
                const Vec3 to = unit(Vec3{ahead.x + 0.3 * (wrist.x - elbow.x) / 5 + 1e-4, 0, ahead.z + 0.3 * (wrist.z - elbow.z) / 5});
                const Quat along = between(Vec3{0, -1, 0}, to);
                const Vec3 palm = turned(along, Vec3{-1, 0, 0}), down{0, -1, 0};
                Quat flat = straight(about(to, std::atan2(dot(cross(palm, down), to), dot(palm, down))) * along);
                flat = straight(m.turns[a.hand] * fromVector(asVector(straight(back(m.turns[a.hand]) * flat)) * on[i]));
                double low = 1e9;
                for (const Rig::Corner &c : rig.rest) if (static_cast<size_t>(c.part) == a.hand) low = std::min(low, (wrist + turned(flat, arm(a.hand) + turned(home, c.at - rig.parts[a.hand].center))).y - c.ball);
                // And the arm bends as far as that takes
                const Vec3 aim = wrist - Vec3{0, low * on[i], 0};
                const double u = length(elbow - shoulder), f = length(wrist - elbow), far = std::clamp(length(aim - shoulder), std::abs(u - f) + 0.05, u + f - 0.02);
                const Vec3 way = unit(aim - shoulder);
                Vec3 out = elbow - shoulder - way * dot(elbow - shoulder, way) - ahead * 0.3; // Elbows go towards the feet
                out = unit(out - way * dot(out, way) + Vec3{0, 1e-6, 0});
                const double cosine = std::clamp((u * u + far * far - f * f) / (2 * u * far), -1.0, 1.0);
                const Vec3 bends = shoulder + (way * cosine + out * std::sqrt(1 - cosine * cosine)) * u, ends = shoulder + way * far;
                m.turns[a.upper] = straight(between(unit(elbow - shoulder), unit(bends - shoulder)) * m.turns[a.upper]), m.at[a.upper] = shoulder + turned(m.turns[a.upper], arm(a.upper));
                m.turns[a.fore] = straight(between(unit(wrist - elbow), unit(ends - bends)) * m.turns[a.fore]), m.at[a.fore] = bends + turned(m.turns[a.fore], arm(a.fore));
                m.turns[a.hand] = flat, m.at[a.hand] = ends + turned(flat, arm(a.hand));
            }
            m.middle = {};
            double heavy = 0;
            for (size_t p = 0; p < m_parts; ++p) m.middle = m.middle + m.at[p] * (1 / rig.parts[p].lighter), heavy += 1 / rig.parts[p].lighter;
            m.middle = m.middle * (1 / heavy), m.hips = m.at[0].y;
        }
    }
    Vec3 Whole::placed(double t) const
    {
        const Follower::Moment &m = m_as.moment(t);
        return turned(about(Vec3{0, 1, 0}, -(m_way + m_as.yawAt(t) - m_yaw)), Vec3{m.at[0].x, 0, m.at[0].z});
    }
    Whole::Want Whole::wants(size_t part, double t) const
    {
        const Follower::Moment &m = m_as.moment(t);
        const Quat faces = about(Vec3{0, 1, 0}, -(m_way + m_as.yawAt(t) - m_yaw));
        const Vec3 on = m_from + turned(faces, m_as.m_loops || t < m_as.m_seconds ? m.goes * (t - m_time) : Vec3{}); // As long as it isn't far off
        return {straight(faces * m.turns[part]), on + turned(faces, m.at[part]) + Vec3{0, m_as.m_rig.ground(on.x, on.z), 0}};
    }
    std::vector<Rig::Pose> Whole::ghost(double half, double low, double beside)
    {
        const Rig was = m_as.m_rig;
        const Quat away = back(m_as.m_facing);
        const Want hips = this->wants(0, m_time);
        const Vec3 is = was.parts[0].at;
        for (size_t p = 0; p < m_parts; ++p) { const Want w = this->wants(p, m_time); m_as.m_rig.parts[p].at = w.at + Vec3{is.x - hips.at.x, 0, is.z - hips.at.z}, m_as.m_rig.parts[p].turn = straight(w.turn * away); }
        std::vector<Rig::Pose> out = m_as.drawn(half, low);
        m_as.m_rig = was;
        for (Rig::Pose &p : out) p.at.z += beside;
        return out;
    }
    Quat Whole::bend(size_t p) const
    {
        const Rig &r = m_as.m_rig;
        return straight(back(m_as.m_facing) * back(r.parts[static_cast<size_t>(r.joints[p].above)].turn) * r.parts[p].turn * m_as.m_facing);
    }
    Quat Whole::bent(size_t p, double t) const
    {
        const Follower::Moment &m = m_as.moment(t);
        return straight(back(m.turns[static_cast<size_t>(m_as.m_rig.joints[p].above)]) * m.turns[p]);
    }
    std::vector<Whole::Shown> Whole::shown(double dt) const
    {
        std::vector<Shown> all;
        Vec3 on;
        const Quat away = back(m_as.m_facing);
        const auto faces = [&](double t) { return about(Vec3{0, 1, 0}, -m_as.yawAt(t)); };
        for (double t = 0; t < m_as.m_seconds - 1e-6; t += dt)
        {
            const Follower::Moment &m = m_as.moment(t);
            Shown s;
            for (size_t p = 0; p < m_parts; ++p) s.at.push_back(on + turned(faces(t), m.at[p])), s.turn.push_back(straight(faces(t) * m.turns[p] * away));
            all.push_back(std::move(s));
            on = on + (turned(faces(t), m.goes) + turned(faces(t + dt), m_as.moment(std::min(m_as.m_seconds - 1e-6, t + dt)).goes)) * (0.5 * dt);
        }
        return all;
    }
    void Whole::place(double x, double z, double way, double when)
    {
        m_as.place(x, z, way, std::clamp(when / m_as.m_seconds, 0.0, 1.0));
        m_pulls.clear(), m_loose = 0;
        m_time = when, m_way = way, m_yaw = m_as.yawAt(when), m_pain = m_effort = 0, m_surprised = 0, m_calm = 0, m_caught = false;
        m_from = Vec3{x, 0, z} - this->placed(when);
    }
    void Whole::begins(double when)
    {
        // It turns and moves the motion to where the hips are, so that only what has to change does
        const Rig::Part &hips = m_as.m_rig.parts[0];
        const Quat is = straight(hips.turn * m_as.m_facing), wants_ = m_as.moment(when).turns[0];
        const Quat off = straight(is * back(wants_));
        m_time = when, m_yaw = m_as.yawAt(when);
        m_way = -2 * std::atan2(off.y, off.w); // The part of that which is about up
        m_from = {};
        m_from = Vec3{hips.at.x, 0, hips.at.z} - this->placed(when);
    }
    void Whole::feel(std::vector<float> &out) const
    {
        const Rig &r = m_as.m_rig;
        const Rig::Part &hips = r.parts[0];
        const Quat home = back(straight(hips.turn * m_as.m_facing));
        out.clear();
        const auto put = [&](Vec3 v, double k) { out.push_back(static_cast<float>(v.x * k)), out.push_back(static_cast<float>(v.y * k)), out.push_back(static_cast<float>(v.z * k)); };
        put(turned(home, Vec3{0, 1, 0}), 1), put(turned(home, hips.speed), 0.06), put(turned(home, hips.spin), 0.2);
        out.push_back(static_cast<float>((hips.at.y - r.ground(hips.at.x, hips.at.z)) / Follower::TALL));
        for (double h : m_how) out.push_back(static_cast<float>(h));
        std::vector<double> press(m_parts, 0);
        for (const auto *corners : {&r.feet, &r.rest})
            for (const Rig::Corner &c : *corners) press[static_cast<size_t>(c.part)] += c.press;
        const double weight = r.mass() * Follower::GRAVITY;
        for (size_t p = 0; p < m_told; ++p)
        {
            const Vec3 at = r.parts[p].at;
            out.push_back(static_cast<float>((at.y - r.ground(at.x, at.z)) / Follower::TALL)), out.push_back(static_cast<float>(std::min(2.0, press[p] / weight)));
        }
        for (size_t p = 1; p < m_told; ++p)
        {
            const Rig::Part &above = r.parts[static_cast<size_t>(r.joints[p].above)];
            put(asVector(this->bend(p)), 1), put(turned(back(straight(above.turn * m_as.m_facing)), r.parts[p].spin - above.spin), 0.1);
            const Vec3 at = turned(home, r.parts[p].at - hips.at);
            out.push_back(static_cast<float>(at.y / Follower::TALL)), out.push_back(static_cast<float>(r.joints[p].strained));
        }
        if (m_alone) { out.resize(static_cast<size_t>(this->senses()), 0.0f); return; }
        for (const double later : {TICK, 0.3})
        {
            const double t = m_waits ? m_time : m_as.m_loops ? m_time + later : std::min(m_time + later, m_as.m_seconds);
            for (size_t p = 1; p < m_told; ++p) put(asVector(straight(back(this->bend(p)) * this->bent(p, t))), 1);
            const Want w = this->wants(0, t);
            put(asVector(straight(home * w.turn)), 1), put(turned(home, w.at - hips.at), 0.2);
            out.push_back(static_cast<float>(later));
        }
    }
    void Whole::feels(Inner &in) const
    {
        const Rig &r = m_as.m_rig;
        size_t head = 0, chest = 0;
        for (size_t p = 0; p < m_parts; ++p) if (m_names[p] == "head") head = p; else if (m_names[p] == "chest") chest = p;
        const Rig::Part &h = r.parts[head], &c = r.parts[chest];
        const Quat own = straight(h.turn * m_as.m_facing), body = straight(c.turn * m_as.m_facing), home = back(own), inside = back(body);
        if (!in.knows) in.head = h.speed, in.trunk = c.speed, in.up = turned(home, Vec3{0, 1, 0}), in.before = in.up, in.drift = {};
        const Vec3 up{0, Follower::GRAVITY, 0};
        const auto most = [](Vec3 v, double top) { const double l = length(v); return l > top ? v * (top / l) : v; };
        const Vec3 stones = most(turned(home, (h.speed - in.head) * (1 / TICK) + up) * (1 / Follower::GRAVITY), 5), pull = most(turned(inside, (c.speed - in.trunk) * (1 / TICK) + up) * (1 / Follower::GRAVITY), 5);
        const Vec3 spin = turned(home, h.spin), rings = spin - in.drift;
        in.drift = in.drift + rings * (TICK / 6.0); // Whoever goes round for long stops feeling it
        // Up goes the other way than the head turns. Stones are trusted when they weigh what they always do, and lie still
        in.up = turned(back(fromVector(rings * TICK)), in.up);
        const double heavy = length(stones), odd = std::abs(heavy - 1) + 0.5 * length(stones - in.before), trust = std::exp(-8 * odd * odd);
        if (heavy > 0.2) in.up = in.up + (stones * (1 / heavy) - in.up) * (1 - std::exp(-TICK / 0.8)) * trust;
        in.up = in.up * (1 / std::max(1e-9, length(in.up)));
        const Quat neck = straight(inside * own);
        const Vec3 bends = asVector(neck), trunk = turned(neck, in.up); // The neck tells where the body is
        double press[2]{};
        for (const Rig::Corner &k : r.feet) press[m_names[static_cast<size_t>(k.part)].ends_with(".r")] += k.press;
        const double weight = r.mass() * Follower::GRAVITY;
        size_t i = 0;
        const auto put = [&](double v) { in.feels[i++] = static_cast<float>(v); };
        const auto all = [&](Vec3 v, double k) { put(v.x * k), put(v.y * k), put(v.z * k); };
        all(stones, 1), all(rings, 0.2), all(in.up, 1), all(bends, 1), all(pull, 1), all(trunk, 1);
        put(std::clamp(1 - length(pull), -1.0, 1.0)), put(std::min(3.0, press[0] / weight)), put(std::min(3.0, press[1] / weight)), put(std::min(4.0, length(stones - in.before)));
        const Vec3 goes = turned(back(about(Vec3{0, 1, 0}, 0)), c.speed);
        put(goes.y * 0.05), put(std::hypot(goes.x, goes.z) * 0.05);
        in.head = h.speed, in.trunk = c.speed, in.before = stones, in.knows = true;
    }
    static Vec3 flat(Vec3 v) { return {v.x, 0, v.z}; }
    Vec3 Whole::leans() const
    {
        const Rig &r = m_as.m_rig;
        Vec3 is, goes, feet;
        double all = 0;
        for (const Rig::Part &p : r.parts) is = is + p.at * (1 / p.lighter), goes = goes + p.speed * (1 / p.lighter), all += 1 / p.lighter;
        for (size_t f : m_feet) feet = feet + r.parts[f].at * (1.0 / static_cast<double>(m_feet.size()));
        return flat(turned(about(Vec3{0, 1, 0}, m_way + m_as.yawAt(m_time) - m_yaw), (is + goes * std::sqrt(Follower::TALL / Follower::GRAVITY)) * (1 / all) - feet));
    }
    Vec3 Whole::expects(double t) const
    {
        if (!m_expects.empty()) // Between two moments of the plan
        {
            const double at = std::clamp(t / TICK / m_plan->window, 0.0, static_cast<double>(m_expects.size() - 1));
            const auto k = std::min(m_expects.size() - 1, static_cast<size_t>(at));
            return m_expects[k] + (m_expects[std::min(k + 1, m_expects.size() - 1)] - m_expects[k]) * (at - static_cast<double>(k));
        }
        const Follower::Moment &m = m_as.moment(t);
        Vec3 feet;
        for (size_t f : m_feet) feet = feet + m.at[f] * (1.0 / static_cast<double>(m_feet.size()));
        return flat(m.middle + m.goes * std::sqrt(Follower::TALL / Follower::GRAVITY) - feet);
    }
    void Whole::turns(double by)
    {
        const Vec3 is = m_from + this->placed(m_time);
        m_way += by;
        m_from = is - this->placed(m_time);
    }
    double Whole::startle() const
    {
        const Follower::Moment &m = m_as.moment(m_time);
        const Vec3 goes = m_waits || m_caught || this->ended() ? m.goes * std::sqrt(Follower::TALL / Follower::GRAVITY) : Vec3{};
        return length(this->leans() - this->expects(m_time) + flat(goes));
    }
    void Whole::follows(std::shared_ptr<const Plan> plan)
    {
        m_plan = std::move(plan), m_expects.clear();
        if (!m_plan) return;
        const Kept now = this->keep();
        for (size_t k = 0; k < m_plan->states.size(); ++k) this->place(m_plan->states[k], static_cast<double>(k) * m_plan->window * TICK), m_expects.push_back(this->leans());
        this->returns(now);
    }
    bool Whole::up() const { const Rig::Part &h = m_as.m_rig.parts[0]; return h.at.y - m_as.m_rig.ground(h.at.x, h.at.z) > 9; }
    // Surprise is weight that goes somewhere else than expected, whatever the reason is. It comes at once and goes slowly.
    double Whole::fits() const
    {
        if (!m_plan || m_plan->states.size() < 6) return m_time;
        const auto &parts = m_as.m_rig.parts;
        const Vec3 leans = this->leans();
        double least = 1e18, when = m_time;
        for (size_t k = 0; k + 5 < m_plan->states.size(); ++k)
        {
            const float *v = m_plan->states[k].data();
            const auto turn = [&](size_t p) { return straight(Quat{v[13 * p + 6], v[13 * p + 3], v[13 * p + 4], v[13 * p + 5]}); };
            double off = 0.15 * length(leans - m_expects[k]) + 0.02 * std::abs(parts[0].at.y - v[1]);
            for (size_t p = 1; p < m_parts; ++p)
            {
                const auto a = static_cast<size_t>(m_as.m_rig.joints[p].above);
                const double w = m_limb[p] == 1 || m_limb[p] == 2 ? 1 : 0.3, d = apart(straight(back(parts[a].turn) * parts[p].turn), straight(back(turn(a)) * turn(p)));
                off += w * m_size[p] * d * d * 4;
            }
            if (off < least) least = off, when = static_cast<double>(k) * m_plan->window * TICK;
        }
        return when;
    }
    float Whole::alone(size_t joint) const
    {
        const std::string p = turns::plain(m_names[joint]);
        return p == "thigh" || p == "upperarm" || p == "neck" || p == "nape" || p == "belly" ? 1.0f : 0.35f;
    }
    int Whole::chords() { return static_cast<int>(CHORDS.size()); }
    std::vector<double> Whole::shape(double t) const
    {
        std::vector<double> all;
        for (size_t p = 1; p < m_told; ++p) { const Vec3 v = asVector(this->bent(p, t)); all.insert(all.end(), {v.x, v.y, v.z}); }
        return all;
    }
    void Whole::startles()
    {
        static const double STARTLES = std::getenv("STARTLES") ? std::atof(std::getenv("STARTLES")) : 1.5, CALMS = STARTLES * 0.45;
        const bool low = m_as.moment(m_time).low > 0.4; // Who lies or falls anyway, on purpose, has nothing to catch
        const double tips = low ? 0 : this->startle();
        if (tips > STARTLES) m_caught = true, m_calm = 0;
        else if (m_caught && tips < CALMS && ++m_calm > 6) m_caught = false, this->begins(this->fits()); // And they go on where they fit in best
        else if (tips >= CALMS) m_calm = 0;
        m_surprised = std::clamp(m_surprised + (m_caught ? 0.5 : -0.12), 0.0, 1.0);
        if (m_caught) this->begins(m_time); // It goes on from wherever this ends
    }
    // Fingers need nobody to tell them: they rest a little curled, and whatever presses into the hand, they close around and hold
    void Whole::holds(size_t p, Quat home, Quat away)
    {
        Rig &r = m_as.m_rig;
        const size_t side = m_limb[p] == 4 ? 1 : 0;
        if (p == m_told) // Once for each thought: does something press on palm or fingers?
        {
            std::array<double, 2> press{};
            for (const auto *corners : {&r.rest, &r.feet}) for (const Rig::Corner &c : *corners) if (const auto q = static_cast<size_t>(c.part); q >= m_told || m_names[q].starts_with("hand")) press[m_limb[q] == 4 ? 1 : 0] += c.press;
            const double weight = r.mass() * Follower::GRAVITY;
            for (size_t i = 0; i < 2; ++i)
            {
                const bool carries = press[i] > 0.02 * weight; // Who leans on a hand spreads it, and doesn't make a fist
                const double to = carries ? -1 : m_grip[i];
                m_curl[i] += (to - m_curl[i]) * 0.3;
            }
        }
        const Rig::Joint &j = r.joints[p];
        const double curl = m_curl[side], most = curl > 0 ? 0.85 * j.can[0] : 0.5 * j.can[1];
        const Vec3 rest = asVector(m_rest[p]);
        const Quat does = about(Vec3{0, 0, 1}, rest.z + (most - rest.z) * std::min(1.0, std::abs(curl))) * fromVector({rest.x, rest.y, 0});
        r.joints[p].aim = straight(home * does * away), r.joints[p].glides = {};
        r.joints[p].strong = m_strong[p], r.joints[p].stiff = m_stiff[p];
    }
    void Whole::means(const float *muscles)
    {
        std::vector<float> reflex;
        const bool listens = m_listens && m_born && !m_alone;
        std::array<double, LIMBS> hears{};
        if (listens)
        {
            const bool low = m_as.moment(m_time).low > 0.4;
            const double startled = std::clamp(3 * ((low ? 0 : this->startle() * (1 - m_loose)) - 1.5), -4.0, 4.0); // Off course they no longer expect to be in balance
            const double trusts = std::clamp(1 - 20 * std::max(m_hand, m_guide[0]), 0.0, 1.0); // Whoever is held firmly doesn't catch themselves
            double sum = 0;
            for (size_t l = 0; l < LIMBS; ++l) hears[l] = 1 / (1 + std::exp(-startled - 2 * muscles[this->muscles() + (m_chorded ? chords() : 0) + static_cast<int>(l)])) * trusts, sum += hears[l] / LIMBS;
            m_surprised = sum;
            const bool was = m_caught;
            m_caught = was ? sum > 0.35 : sum > 0.6;
            if (was && !m_caught) this->begins(this->fits());
            else if (m_caught) this->begins(m_time);
        }
        else if (m_born && !m_alone) this->startles();
        if (!listens) hears.fill(m_surprised);
        if (m_born && (listens || m_surprised > 0))
        {
            std::vector<float> senses;
            const bool was = m_alone;
            m_alone = true, this->feel(senses), m_alone = was;
            reflex.resize(static_cast<size_t>(this->muscles())), m_born->think(senses.data(), reflex.data());
        }
        const bool waits = m_waits || m_caught;
        std::vector<float> all(muscles, muscles + this->muscles());
        if (m_chorded)
        {
            const size_t joints = 3 * (m_told - 1);
            for (size_t i = 0; i < joints; ++i) all[i] *= static_cast<const Whole *>(this)->alone(i / 3 + 1);
            for (size_t k = 0; k < CHORDS.size(); ++k)
                if (const float loud = muscles[static_cast<size_t>(this->muscles()) + k]; loud != 0) for (size_t i = 0; i < joints; ++i) all[i] += loud * CHORDS[k][i];
        }
        if (m_loosens && !m_alone)
        {
            const double was = m_loose, far = std::clamp((this->off() - 2.5) / 2.5, 0.0, 1.0);
            m_loose += (far * far * (3 - 2 * far) - m_loose) * 0.25;
            if (m_loose < 0.001) m_loose = 0;
            if (m_loose > 0 && (was <= 0 || m_bent.empty())) { m_bent.assign(m_parts, Quat{}); for (size_t p = 1; p < m_parts; ++p) m_bent[p] = this->bend(p); m_gave = m_as.m_rig.parts[0].at; }
            if (m_loose > 0) for (size_t p = 1; p < m_parts; ++p) m_bent[p] = straight(m_bent[p] * fromVector(asVector(straight(back(m_bent[p]) * this->bend(p))) * 0.08)); // Held, but not like a statue
        }
        if (m_plan && !m_plan->does.empty())
        {
            const auto &d = m_plan->does[std::min(m_plan->does.size() - 1, static_cast<size_t>(m_time / TICK / m_plan->window + 0.01))];
            for (size_t i = 0; i < all.size(); ++i) all[i] += d[i] * static_cast<float>(1 - m_loose);
        }
        muscles = all.data();
        Rig &r = m_as.m_rig;
        const Quat home = m_as.m_facing, away = back(home);
        const double t = m_as.m_loops ? m_time + TICK : std::min(m_time + TICK, m_as.m_seconds);
        const double to = waits ? m_time : t;
        std::array<double, LIMBS> tense; // A muscle that has nothing to do is soft, and then a back lies on whatever is under it
        m_tense = 0;
        for (size_t l = 0; l < tense.size(); ++l)
        {
            const auto how = [&](const float *m) { return 0.1 + 0.9 / (1 + std::exp(-2 + (m_alone ? 0 : 2 * m_loose) - 2 * m[3 * (m_told - 1) + l])); }; // From how they hold a pose to the tone that anybody has
            tense[l] = reflex.empty() ? how(muscles) : how(muscles) * (1 - hears[l]) + how(reflex.data()) * hears[l], m_tense += tense[l] / LIMBS;
        }
        // Nerves can change their mind thirty times a second. Muscles that obeyed at once would make everybody tremble, so they follow
        // with a delay of SLOW seconds. Without it they are as they were for whoever learned before that.
        const double SLOW = ways().slow, FOLLOWS = SLOW > 0 ? 1 - std::exp(-TICK / SLOW) : 1;
        const bool slow = SLOW > 0, pulled = slow && !m_pulls.empty();
        if (pulled) for (size_t l = 0; l < tense.size(); ++l) tense[l] = m_pulled[l] + (tense[l] - m_pulled[l]) * FOLLOWS;
        if (slow) m_pulled = tense, m_pulls.resize(m_parts);
        m_tenses = tense;
        for (size_t p = m_told; p < m_parts; ++p) this->holds(p, home, away);
        for (size_t p = 1; p < m_told; ++p)
        {
            const float *m = muscles + 3 * (p - 1);
            const auto much = [](float v) { return 1.2 * std::tanh(v * 0.5); };
            const auto l = static_cast<size_t>(m_limb[p]);
            r.joints[p].strong = m_strong[p] * m_how[l] * tense[l] * (m_tires ? m_stores.has(p - 1) : 1), r.joints[p].stiff = m_stiff[p] * m_firm * std::sqrt(m_how[l]) * tense[l];
            // EASY: how firmly arms, neck and head (and EASY_ALL: everything) hold to what the motion asks. What doesn't carry anybody needn't be exact
            static const double EASY = std::getenv("EASY") ? std::atof(std::getenv("EASY")) : 1, EASY_ALL = std::getenv("EASY_ALL") ? std::atof(std::getenv("EASY_ALL")) : 1;
            if (const std::string &n = m_names[p]; EASY < 1 && (n.starts_with("upperarm") || n.starts_with("forearm") || n.starts_with("hand") || n == "neck" || n == "nape" || n == "head")) r.joints[p].stiff *= EASY;
            else if (EASY_ALL < 1) r.joints[p].stiff *= EASY_ALL;
            Quat pose = m_alone ? Quat{} : this->bent(p, to);
            if (m_loose > 0 && !m_alone) pose = straight(pose * fromVector(asVector(straight(back(pose) * m_bent[p])) * m_loose));
            // ROOM: what the motion asks is a range, as wide as people differ there when they walk (training/ranges.cpp, in degrees), times this. Inside it, it asks for nothing:
            // the aim is where he is already, and all that pulls is what his own nerves say
            const std::string &named_ = m_names[p];
            const size_t group = named_.starts_with("thigh") || named_.starts_with("shin") || named_.starts_with("foot") || named_.starts_with("toes") || named_.starts_with("bigtoe") ? 0 : named_ == "belly" || named_ == "spine" || named_ == "chest" ? 1 : named_ == "neck" || named_ == "nape" || named_ == "head" ? 3 : 2;
            const double ROOM = ways().room[group];
            if (ROOM > 0 && !m_alone)
            {
                static const std::array<std::pair<const char *, double>, 15> WIDE{{{"collar", 4.0}, {"bigtoe", 2.8}, {"belly", 4.8}, {"thigh", 5.4}, {"spine", 1.9}, {"shin", 2.5}, {"chest", 2.7}, {"foot", 4.7}, {"neck", 7.2}, {"upperarm", 9.3}, {"toes", 2.8}, {"nape", 8.4}, {"forearm", 5.1}, {"head", 4.0}, {"hand", 6.4}}};
                double room = 0;
                for (const auto &[name, wide] : WIDE) if (m_names[p].starts_with(name)) room = wide * ROOM / 57.3;
                const Quat is = straight(back(home) * back(r.parts[static_cast<size_t>(r.joints[p].above)].turn) * r.parts[p].turn * back(away));
                const Vec3 off = asVector(straight(back(pose) * is));
                if (const double far = length(off); far > 1e-9) pose = straight(pose * fromVector(off * std::min(1.0, room / far)));
            }
            Quat does = straight(pose * fromVector({much(m[0]), much(m[1]), much(m[2])}));
            if (!reflex.empty())
            {
                const float *q = &reflex[3 * (p - 1)];
                const Quat own = fromVector({much(q[0]), much(q[1]), much(q[2])});
                does = straight(does * fromVector(asVector(straight(back(does) * own)) * hears[l]));
            }
            if (pulled) does = straight(m_pulls[p] * fromVector(asVector(straight(back(m_pulls[p]) * does)) * FOLLOWS));
            if (slow) m_pulls[p] = does;
            // GLIDE: the aim goes there evenly until the next thought, and what steadies a joint doesn't hold that back
            static const double GLIDE = std::getenv("GLIDE") ? std::atof(std::getenv("GLIDE")) : 0;
            const Quat next = straight(home * does * away);
            if (GLIDE > 0 && pulled) r.joints[p].glides = asVector(straight(back(r.joints[p].aim) * next)) * (1.0 / (FRAMES * 14)), r.joints[p].knows = GLIDE - 1;
            else r.joints[p].aim = next, r.joints[p].glides = {};
        }
        if (m_born && !m_caught) // Where on the ground it happens doesn't matter to them, only how
        {
            const Vec3 off = flat(r.parts[0].at - this->wants(0, m_time).at);
            m_from = m_from + off * 0.04;
        }
        if (!waits)
        {
            const Follower::Moment &m = m_as.moment(m_time);
            m_from = m_from + turned(about(Vec3{0, 1, 0}, -(m_way + m_as.yawAt(m_time) - m_yaw)), m.goes) * (t - m_time);
            m_time = t;
        }
        m_spent = m_hurts = m_helped = 0, m_frame = 0;
        m_hits.assign(m_parts, 0);
        m_falls.resize(r.rest.size() + r.feet.size());
    }
    // As a hand that knows the motion would: each part is taken along to where it should be in the next sixtieth of a second, by that share of the way
    void Whole::guides()
    {
        const int f = m_frame++;
        if (m_hand <= 0 && std::all_of(m_guide.begin(), m_guide.end(), [](double g) { return g <= 0; })) return;
        Rig &r = m_as.m_rig;
        const Quat away = back(m_as.m_facing);
        const double t = m_waits || m_caught || this->ended() ? m_time : m_time - TICK + (f + 1) * Follower::FRAME;
        std::vector<Vec3> goes(m_parts), turns_(m_parts), whole(m_parts), wholeTurns(m_parts);
        for (size_t p = 0; p < m_parts; ++p)
        {
            const double own = m_guide[static_cast<size_t>(m_limb[p])], much = m_within ? own : std::max(own, p == 0 || m_names[p] == "chest" ? m_hand : 0);
            if (much <= 0 && !m_within) continue;
            const Want w = this->wants(p, std::max(0.0, t));
            const Rig::Part &x = r.parts[p];
            const auto most = [](Vec3 v, double top) { const double l = length(v); return l > top ? v * (top / l) : v; };
            const Vec3 speed = most((w.at - x.at) * (1 / Follower::FRAME), 80) + Vec3{0, 0.5 * Follower::GRAVITY * Follower::FRAME, 0}, spin = most(asVector(straight(w.turn * away * back(x.turn))) * (1 / Follower::FRAME), 30);
            whole[p] = speed - x.speed, wholeTurns[p] = spin - x.spin, goes[p] = whole[p] * much, turns_[p] = wholeTurns[p] * much;
        }
        if (m_within) // What moves the whole of them is taken out again, along and about: nobody can lift themselves. A hand does a share of just that
        {
            const auto times = [](const std::array<double, 6> &m, Vec3 v) { return Vec3{m[0] * v.x + m[3] * v.y + m[5] * v.z, m[3] * v.x + m[1] * v.y + m[4] * v.z, m[5] * v.x + m[4] * v.y + m[2] * v.z}; };
            const auto heavy = [&](const Rig::Part &x, Vec3 v) { return turned(x.turn, times(x.inertia, turned(back(x.turn), v))); };
            Vec3 mid;
            double mass = 0;
            for (const Rig::Part &x : r.parts) mid = mid + x.at * (1 / x.lighter), mass += 1 / x.lighter;
            mid = mid * (1 / mass);
            std::array<Vec3, 3> hard{}; // How hard the whole of them is to turn, column by column
            const std::array<Vec3, 3> axes{Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};
            for (const Rig::Part &x : r.parts) for (size_t k = 0; k < 3; ++k) hard[k] = hard[k] + heavy(x, axes[k]) + cross(x.at - mid, cross(axes[k], x.at - mid)) * (1 / x.lighter);
            const double det = dot(hard[0], cross(hard[1], hard[2]));
            const auto sum = [&](const std::vector<Vec3> &a, const std::vector<Vec3> &b)
            {
                Vec3 all, round;
                for (size_t p = 0; p < m_parts; ++p) all = all + a[p] * (1 / r.parts[p].lighter / mass);
                for (size_t p = 0; p < m_parts; ++p) round = round + cross(r.parts[p].at - mid, a[p] - all) * (1 / r.parts[p].lighter) + heavy(r.parts[p], b[p]);
                const Vec3 spin = std::abs(det) > 1e-9 ? Vec3{dot(round, cross(hard[1], hard[2])), dot(hard[0], cross(round, hard[2])), dot(hard[0], cross(hard[1], round))} * (1 / det) : Vec3{};
                return std::pair{all, spin};
            };
            const auto [a, b] = sum(goes, turns_);
            auto [c, d] = sum(whole, wholeTurns);
            c.y = 0; // It steadies, and never lifts: whoever jumps has to jump
            for (size_t p = 0; p < m_parts; ++p)
            {
                const Vec3 from = r.parts[p].at - mid;
                goes[p] = goes[p] - a - cross(b, from) + (c + cross(d, from)) * m_hand, turns_[p] = turns_[p] - b + d * m_hand;
            }
        }
        for (size_t p = 0; p < m_parts; ++p) r.parts[p].speed = r.parts[p].speed + goes[p], r.parts[p].spin = r.parts[p].spin + turns_[p], m_helped += m_size[p] * (length(goes[p]) + length(turns_[p])) / FRAMES;
    }
    void Whole::before()
    {
        this->guides();
        const Rig &r = m_as.m_rig;
        size_t i = 0;
        for (const auto *corners : {&r.rest, &r.feet})
            for (const Rig::Corner &c : *corners) { const Rig::Part &q = r.parts[static_cast<size_t>(c.part)]; m_falls[i++] = c.press > 0 ? 0 : -(q.speed + cross(q.spin, turned(q.turn, c.at - q.center))).y; }
    }
    void Whole::after()
    {
        const Rig &r = m_as.m_rig;
        size_t i = 0;
        for (const auto *corners : {&r.rest, &r.feet})
            for (const Rig::Corner &c : *corners) { double &h = m_hits[static_cast<size_t>(c.part)]; if (c.press > 0) h = std::max(h, m_falls[i]); ++i; }
        m_spent += r.spent;
        for (size_t p = 1; p < m_parts; ++p) m_hurts += r.joints[p].strained / FRAMES;
        m_effort = m_spent / FRAMES / (r.mass() * Follower::GRAVITY * Follower::TALL), m_pain = m_hurts;
    }
    void Whole::tires(bool yes)
    {
        if ((m_tires = yes) && !m_stores.size()) for (size_t p = 1; p < m_parts; ++p) m_stores.add(m_names[p]);
    }
    void Whole::act(const float *muscles)
    {
        if (m_tires) // What the last thought cost is counted before the next
        {
            constexpr double METER = 13.7;
            const double k = 1 / (m_as.m_rig.mass() * METER * METER);
            for (size_t p = 1; p < m_parts; ++p) { Rig::Joint &j = m_as.m_rig.joints[p]; m_stores.pulls(p - 1, j.held * k / TICK, j.slowed * k, TICK), j.held = j.slowed = j.worked = 0; }
        }
        this->means(muscles);
        for (int f = 0; f < FRAMES; ++f) this->before(), Rig::step({&m_as.m_rig}, {1}, {}, Follower::FRAME, 14), this->after();
    }
    void Whole::act(const std::array<Whole *, 8> &who, const std::array<const float *, 8> &muscles, Flock &flock)
    {
        std::array<Rig *, 8> rigs;
        for (size_t i = 0; i < 8; ++i) who[i]->means(muscles[i]), rigs[i] = &who[i]->m_as.m_rig;
        for (int f = 0; f < FRAMES; ++f)
        {
            for (Whole *w : who) w->before();
            flock.step(rigs, Follower::FRAME, 14, FRAMES, f);
            for (Whole *w : who) w->after();
        }
    }
    double Whole::harm() const
    {
        double sum = 0;
        for (size_t p = 0; p < m_parts; ++p)
        {
            const std::string plain = m_names[p].substr(0, m_names[p].find('.'));
            double w = plain == "head" ? 3 : plain == "neck" || plain == "nape" ? 3 : plain == "chest" ? 1 : plain == "spine" || plain == "belly" ? 0.8 : plain == "hips" ? 0.6 : plain == "upperarm" ? 0.3 : plain == "thigh" ? 0.2 : plain == "forearm" || plain == "shin" ? 0.1 : 0.04;
            if (plain == "head" && turned(straight(m_as.m_rig.parts[p].turn * m_as.m_facing), Vec3{1, 0, 0}).y < -0.5) w = 4; // Least of all on the face
            const double hard = std::max(0.0, m_hits[p] - 3) / 30;
            sum += w * hard * (1 + 0.3 * hard);
        }
        return sum;
    }
    double Whole::tips() const
    {
        const Rig &r = m_as.m_rig;
        const Follower::Moment &m = m_as.moment(m_time);
        const Quat faces = about(Vec3{0, 1, 0}, -(m_way + m_as.yawAt(m_time) - m_yaw));
        const double soon = std::sqrt(Follower::TALL / Follower::GRAVITY);
        Vec3 is, goes;
        double all = 0;
        for (const Rig::Part &p : r.parts) is = is + p.at * (1 / p.lighter), goes = goes + p.speed * (1 / p.lighter), all += 1 / p.lighter;
        is = is * (1 / all), goes = goes * (1 / all);
        const Vec3 off = is + goes * soon - (m_from + turned(faces, m.middle)) - (this->ended() || m_waits ? Vec3{} : turned(faces, m.goes) * soon);
        return std::hypot(off.x, off.z);
    }
    double Whole::off() const
    {
        double sum = 0;
        for (size_t p = 0; p < m_parts; ++p) sum += m_size[p] * length(this->wants(p, m_time).at - m_as.m_rig.parts[p].at);
        return sum;
    }
    std::string Whole::why() const
    {
        const Rig::Part &h = m_as.m_rig.parts[0];
        const Want w = this->wants(0, m_time);
        double a = 0;
        for (size_t p = 1; p < m_parts; ++p) a += m_size[p] * apart(this->bend(p), this->bent(p, m_time));
        char out[160];
        std::snprintf(out, sizeof out, "%.1f off: %.1f along the ground, %.1f too high, turned %.0f, bends %.0f", this->off(), std::hypot(h.at.x - w.at.x, h.at.z - w.at.z), h.at.y - w.at.y, apart(straight(h.turn * m_as.m_facing), w.turn) * 57.3, a * 57.3);
        return out;
    }
    double Whole::peace() const
    {
        const Rig &r = m_as.m_rig;
        double moves = 0;
        for (size_t p = 0; p < m_parts; ++p) moves += m_size[p] * (dot(r.parts[p].speed, r.parts[p].speed) + 4 * dot(r.parts[p].spin, r.parts[p].spin));
        const double weight = r.mass() * Follower::GRAVITY, dx = r.parts[0].at.x - m_gave.x, dz = r.parts[0].at.z - m_gave.z;
        double head = 0, strained = 0;
        for (const Rig::Corner &c : r.rest) if (m_names[static_cast<size_t>(c.part)] == "head") head += c.press / weight;
        for (size_t p = 1; p < m_parts; ++p) strained += r.joints[p].strained / static_cast<double>(m_parts - 1);
        const double calm = std::exp(-0.08 * moves), eases = std::exp(-6 * strained) * (1.3 - 0.3 * m_tense) / 1.3;
        return std::clamp(calm * (0.55 + 0.25 * eases + 0.2 * std::exp(-0.03 * (dx * dx + dz * dz))) - 0.3 * std::min(1.0, 4 * head) - std::min(1.0, this->harm()), 0.0, 1.0);
    }
    double Whole::works(size_t limb) const
    {
        const Rig &r = m_as.m_rig;
        double sum = 0;
        int n = 0;
        for (size_t p = 1; p < m_parts; ++p)
        {
            if (static_cast<size_t>(m_limb[p]) != limb) continue;
            const Rig::Joint &j = r.joints[p];
            const double off = apart(straight(back(r.parts[static_cast<size_t>(j.above)].turn) * r.parts[p].turn), j.aim);
            sum += std::min(1.0, j.stiff * off / std::max(1e-9, m_strong[p] * m_how[limb])), ++n;
        }
        return n ? sum / n : 0;
    }
    double Whole::base() const
    {
        const Rig &r = m_as.m_rig;
        const Quat home = back(m_as.m_facing);
        const Want hips = this->wants(0, m_time);
        double sum = 0, all = 0;
        for (size_t p = 1; p < m_parts; ++p)
        {
            const std::string &n = m_names[p];
            if (!n.starts_with("hand") && !n.starts_with("foot") && !n.starts_with("shin")) continue;
            const Want w = this->wants(p, m_time);
            double low = 1e9;
            for (const auto *corners : {&r.rest, &r.feet})
                for (const Rig::Corner &c : *corners)
                    if (c.part == static_cast<int>(p)) low = std::min(low, (w.at + turned(w.turn, turned(home, c.at - r.parts[p].center))).y - c.ball);
            const double much = std::clamp((0.9 - low) / 0.6, 0.0, 1.0); // It carries in the motion
            const Vec3 d = (w.at - hips.at) - (r.parts[p].at - r.parts[0].at);
            sum += much * std::exp(-0.35 * (d.x * d.x + d.z * d.z)), all += much;
        }
        return all > 0.01 ? sum / all : 1;
    }
    double Whole::well() const
    {
        const Rig &r = m_as.m_rig;
        double turns = 0, places = 0;
        const Want hips = this->wants(0, m_time);
        for (size_t p = 0; p < m_parts; ++p)
        {
            const Want w = p ? this->wants(p, m_time) : hips;
            const double a = p ? apart(this->bend(p), this->bent(p, m_time)) : 0;
            const Vec3 d = (w.at - hips.at) - (r.parts[p].at - r.parts[0].at);
            // Where an arm only hangs, it may hang as it likes. That is no less like it
            double matters = 1;
            if (p && m_limb[p] > 2)
            {
                size_t upper = p;
                while (m_limb[static_cast<size_t>(r.joints[upper].above)] == m_limb[p]) upper = static_cast<size_t>(r.joints[upper].above);
                const double hangs = turned(this->wants(upper, m_time).turn, Vec3{0, 1, 0}).y, high = w.at.y;
                matters = 1 - 0.6 * std::clamp((hangs - 0.75) / 0.15, 0.0, 1.0) * std::clamp((high - 3) / 2, 0.0, 1.0);
            }
            turns += matters * m_size[p] * a * a, places += matters * m_size[p] * dot(d, d);
        }
        const double lies = apart(straight(r.parts[0].turn * m_as.m_facing), hips.turn), high = r.parts[0].at.y - hips.at.y, far = std::hypot(r.parts[0].at.x - hips.at.x, r.parts[0].at.z - hips.at.z);
        const Follower::Moment &m = m_as.moment(m_time);
        const Vec3 goes = turned(about(Vec3{0, 1, 0}, -(m_way + m_as.yawAt(m_time) - m_yaw)), this->ended() ? Vec3{} : m.goes), fast = Vec3{r.speed().x, 0, r.speed().z} - goes;
        return (0.7 + 0.3 * this->base()) * (0.35 * std::exp(-4 * turns) + 0.2 * std::exp(-0.12 * places) + 0.2 * std::exp(-2 * lies * lies) + 0.1 * std::exp(-0.15 * high * high) + 0.08 * std::exp(-0.03 * far * far) + 0.07 * std::exp(-0.01 * dot(fast, fast)));
    }
}
