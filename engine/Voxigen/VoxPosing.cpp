#include "include/VoxPosing.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "include/VoxTurns.hpp"

namespace voxigen
{
    using namespace turns;

    namespace
    {
        constexpr double SAME = 0.012; // Moments closer than this are the same one

        // Smoothly through these places, without going past any of them
        double through(const std::vector<double> &when, const std::vector<double> &what, double u)
        {
            const size_t n = when.size();
            if (n == 1 || u <= when.front()) return what.front();
            if (u >= when.back()) return what.back();
            const auto k = static_cast<size_t>(std::upper_bound(when.begin(), when.end(), u) - when.begin()) - 1;
            const auto slope = [&](size_t i) { return (what[i + 1] - what[i]) / (when[i + 1] - when[i]); };
            const auto tangent = [&](size_t i)
            {
                if (i == 0 || i + 1 == n) return 0.0;
                const double a = slope(i - 1), b = slope(i);
                return a * b <= 0 ? 0.0 : 2 * a * b / (a + b);
            };
            const double h = when[k + 1] - when[k], s = (u - when[k]) / h, s2 = s * s, s3 = s2 * s;
            return what[k] * (2 * s3 - 3 * s2 + 1) + h * tangent(k) * (s3 - 2 * s2 + s) + what[k + 1] * (3 * s2 - 2 * s3) + h * tangent(k + 1) * (s3 - s2);
        }
    }

    Posing::Posing(Puppet puppet, Motion motion) : m_puppet(std::move(puppet)), m_motion(std::move(motion)), m_flew(m_motion.flies)
    {
        m_keys.push_back({0, std::vector<Vec3>(m_puppet.m_pieces.size()), {}});
    }

    Posing::Key Posing::between(double u) const
    {
        Key out{u, std::vector<Vec3>(m_puppet.m_pieces.size()), {}};
        // In a loop, two of them on either side, so that it goes through the start like through any other moment
        std::vector<double> when;
        std::vector<const Key *> keys;
        const int n = static_cast<int>(m_keys.size()), more = m_motion.loops && n > 1 ? 2 : 0;
        for (int i = -more; i < n + more; ++i)
        {
            const int turns = i < 0 ? -((-i + n - 1) / n) : i / n;
            const Key &k = m_keys[static_cast<size_t>(i - turns * n)];
            when.push_back(k.moment + turns), keys.push_back(&k);
        }
        std::vector<double> what(keys.size());
        const auto one = [&](const auto &of) { for (size_t i = 0; i < keys.size(); ++i) what[i] = of(*keys[i]); return through(when, what, u); };
        for (size_t p = 0; p < out.turns.size(); ++p)
        {
            if (std::all_of(m_keys.begin(), m_keys.end(), [&](const Key &k) { return length(k.turns[p]) < 1e-9; })) continue;
            out.turns[p] = {one([&](const Key &k) { return k.turns[p].x; }), one([&](const Key &k) { return k.turns[p].y; }), one([&](const Key &k) { return k.turns[p].z; })};
        }
        out.moves = {one([](const Key &k) { return k.moves.x; }), one([](const Key &k) { return k.moves.y; }), one([](const Key &k) { return k.moves.z; })};
        return out;
    }

    std::vector<Quat> Posing::turnsOf(const Key &key, double u) const
    {
        const std::vector<Quat> was = m_puppet.turns(m_motion, u * m_motion.seconds);
        std::vector<Quat> out(was.size());
        for (int i : m_puppet.m_order)
        {
            const auto p = static_cast<size_t>(i);
            const Quat mine = fromVector(key.turns[p]);
            if (const int above = m_puppet.m_above[p]; above >= 0)
                out[p] = straight(out[static_cast<size_t>(above)] * mine * back(was[static_cast<size_t>(above)]) * was[p]);
            else
                out[p] = straight(mine * was[p]);
        }
        return out;
    }

    void Posing::take(Key &key, const std::vector<Quat> &wanted, double u) const
    {
        const std::vector<Quat> was = m_puppet.turns(m_motion, u * m_motion.seconds);
        for (size_t p = 0; p < was.size(); ++p)
        {
            const int above = m_puppet.m_above[p];
            const auto a = static_cast<size_t>(std::max(0, above));
            const Vec3 v = asVector(above >= 0 ? back(wanted[a]) * wanted[p] * back(was[p]) * was[a] : wanted[p] * back(was[p]));
            key.turns[p] = length(v) < 1e-6 ? Vec3{} : v;
        }
    }

    Posing::State Posing::state(const Key &key, double u) const
    {
        State s;
        s.turns = this->turnsOf(key, u);
        const Vec3 moves = m_motion.move(u * m_motion.seconds) + key.moves;
        s.poses = m_puppet.placed(s.turns, moves * m_puppet.m_height, m_motion.flies, &s.joints);
        return s;
    }

    std::vector<Rig::Pose> Posing::pose(double u) const { return this->state(this->between(u), u).poses; }

    int Posing::next(int piece) const
    {
        const auto &names = m_puppet.m_names;
        const std::string &name = names[static_cast<size_t>(piece)], side = limb(name) || plain(name) == "foot" ? name.substr(name.size() - 2) : "";
        int only = -1, middle = -1, many = 0;
        for (size_t c = 0; c < names.size(); ++c)
        {
            if (m_puppet.m_above[c] != piece || names[c].empty()) continue;
            if (!side.empty() && (names[c] == after(name) + side || (plain(name) == "foot" && names[c] == "toes" + side))) return static_cast<int>(c);
            ++many, only = static_cast<int>(c);
            if (plain(names[c]) == names[c]) middle = static_cast<int>(c);
        }
        return many == 1 && !finger(names[static_cast<size_t>(only)]) ? only : middle;
    }

    Vec3 Posing::end(int piece, const State &s) const
    {
        const auto p = static_cast<size_t>(piece);
        if (m_puppet.m_above[p] < 0) return s.joints[p];
        if (const int c = this->next(piece); c >= 0) return s.joints[static_cast<size_t>(c)];
        return s.joints[p] + turned(s.turns[p], (m_puppet.m_centers[p] - m_puppet.m_pivots[p]) * 1.8);
    }

    std::vector<Posing::Handle> Posing::handles(double u) const
    {
        const State s = this->state(this->between(u), u);
        std::vector<Handle> out;
        for (int i : m_puppet.m_order)
            if (const auto p = static_cast<size_t>(i); !m_puppet.m_names[p].empty() && !m_puppet.m_corners[p].empty())
                out.push_back({i, this->end(i, s), s.joints[p]});
        return out;
    }

    Posing::Key &Posing::at(double u)
    {
        if (m_motion.loops && u > 1 - SAME) u = 0;
        for (Key &k : m_keys)
            if (std::abs(k.moment - u) < SAME) return k;
        Key made = this->between(u);
        return *m_keys.insert(std::find_if(m_keys.begin(), m_keys.end(), [&](const Key &k) { return k.moment > u; }), std::move(made));
    }

    int Posing::other(int piece) const
    {
        const std::string &name = m_puppet.m_names[static_cast<size_t>(piece)];
        if (plain(name) == name) return -1;
        const auto t = std::find(m_puppet.m_names.begin(), m_puppet.m_names.end(), plain(name) + (name.back() == 'l' ? ".r" : ".l"));
        return t == m_puppet.m_names.end() ? -1 : static_cast<int>(t - m_puppet.m_names.begin());
    }
    void Posing::alike(Key &key, int piece) const
    {
        if (const int t = this->other(piece); t >= 0)
        {
            const Vec3 side = turned(m_puppet.m_facing, {0, 0, 1}), v = key.turns[static_cast<size_t>(piece)];
            key.turns[static_cast<size_t>(t)] = side * (2 * dot(side, v)) - v;
        }
    }

    void Posing::reach(Key &key, int piece, Vec3 to, double u) const
    {
        const auto p = static_cast<size_t>(piece);
        const std::string kind = plain(m_puppet.m_names[p]);
        const int above = m_puppet.m_above[p];
        const bool two = above >= 0 && ((kind == "forearm" && plain(m_puppet.m_names[static_cast<size_t>(above)]) == "upperarm") || (kind == "shin" && plain(m_puppet.m_names[static_cast<size_t>(above)]) == "thigh"));
        const State s = this->state(key, u);
        const Vec3 tip = this->end(piece, s);
        std::vector<Quat> turns = s.turns;
        std::vector<char> goes(turns.size(), 0); // Those that turn along with it
        const auto along = [&](size_t root, Quat by)
        {
            std::fill(goes.begin(), goes.end(), 0), goes[root] = 1;
            for (int i : m_puppet.m_order)
                if (const int a = m_puppet.m_above[static_cast<size_t>(i)]; a >= 0 && goes[static_cast<size_t>(a)]) goes[static_cast<size_t>(i)] = 1;
            for (size_t i = 0; i < turns.size(); ++i)
                if (goes[i]) turns[i] = straight(by * turns[i]);
        };
        if (!two)
            along(p, voxigen::turns::between(tip - s.joints[p], to - s.joints[p]));
        else
        {
            const auto upper = static_cast<size_t>(above);
            const Vec3 root = s.joints[upper], bend = s.joints[p];
            const double a = length(bend - root), b = length(tip - bend), far = std::clamp(length(to - root), std::abs(a - b) * 1.02 + 1e-3, (a + b) * 0.999);
            const Vec3 way = unit(to - root);
            // It bends the way that it is bent already, or else as elbows and knees do
            Vec3 out = bend - root - unit(tip - root) * dot(bend - root, unit(tip - root));
            const bool leg = kind == "shin";
            if (length(out) < 0.04 * a) out = turned(m_puppet.m_facing, {leg ? 1.0 : -1.0, 0, 0}) + Vec3{0, leg ? 0.0 : -0.3, 0};
            else out = turned(voxigen::turns::between(tip - root, to - root), out);
            out = out - way * dot(out, way);
            if (length(out) < 1e-6) out = cross(way, turned(m_puppet.m_facing, {0, 0, 1}));
            const double in = (a * a + far * far - b * b) / (2 * far), high = std::sqrt(std::max(0.0, a * a - in * in));
            const Vec3 knee = root + way * in + unit(out) * high, there = root + way * far;
            const Quat first = voxigen::turns::between(bend - root, knee - root);
            along(upper, first);
            along(p, voxigen::turns::between(turned(first, tip - bend), there - knee));
            if (leg) // The foot stays as level as it was
                for (size_t i = 0; i < turns.size(); ++i)
                    if (const int up = m_puppet.m_above[i]; up == piece)
                    {
                        const Quat undo = s.turns[i] * back(turns[i]);
                        along(i, undo);
                    }
        }
        this->take(key, turns, u);
    }

    void Posing::moveHips(Key &key, Vec3 by, double u) const
    {
        const auto root = static_cast<size_t>(m_puppet.m_order[0]);
        const double tall = m_puppet.m_height;
        // Coming down from a jump, before the knees bend
        const double up = m_motion.flies ? std::max(0.0, m_motion.move(u * m_motion.seconds).y + key.moves.y) * tall : 0;
        if (by.y < 0 && up > 0) { const double down = std::min(up, -by.y); key.moves.y -= down / tall, by.y += down; }
        const State s = this->state(key, u);
        struct Foot { int piece; Vec3 at; };
        std::vector<Foot> feet; // Whatever limbs stand on the ground
        for (int i : m_puppet.m_order)
        {
            const std::string kind = plain(m_puppet.m_names[static_cast<size_t>(i)]);
            if (kind != "shin" && kind != "forearm") continue;
            const Vec3 at = this->end(i, s);
            if (at.y - m_puppet.m_low < 0.3 * tall) feet.push_back({i, at});
        }
        const Vec3 flat = turned(back(m_puppet.m_facing), by);
        key.moves.x += flat.x / tall, key.moves.z += flat.z / tall;
        // The hips are pinned while the legs find their way back to where they stood. How high it all is follows from that.
        for (int round = 0; round < 2; ++round)
            for (const Foot &f : feet)
            {
                const State now = this->state(key, u);
                this->reach(key, f.piece, f.at + (now.joints[root] - s.joints[root] - by), u);
            }
        if (by.y > 0) // Further up than its legs are long
        {
            const State now = this->state(key, u);
            const double left = s.joints[root].y + by.y - now.joints[root].y;
            if (left > 0.02 * tall) key.moves.y += left / tall;
        }
    }

    void Posing::pull(int piece, Vec3 to, double u, bool both)
    {
        Key &key = this->at(u);
        const double when = key.moment;
        if (m_puppet.m_above[static_cast<size_t>(piece)] < 0)
        {
            const Vec3 by = to - this->end(piece, this->state(key, when));
            if (!m_motion.flies) key.moves.y = 0;
            this->moveHips(key, by, when);
            if (key.moves.y > 0.02) m_motion.flies = true;
            return;
        }
        for (int round = 0; round < 3; ++round) // Whatever is lowest stands on the ground, so pulling can move everything
        {
            this->reach(key, piece, to, when);
            if (both)
            {
                this->alike(key, piece);
                if (const int above = m_puppet.m_above[static_cast<size_t>(piece)]; above >= 0 && limb(m_puppet.m_names[static_cast<size_t>(above)])) this->alike(key, above);
                for (size_t i = 0; i < m_puppet.m_above.size(); ++i)
                    if (m_puppet.m_above[i] == piece) this->alike(key, static_cast<int>(i));
            }
        }
    }

    void Posing::twist(int piece, double degrees, double u, bool both)
    {
        Key &key = this->at(u);
        const State s = this->state(key, key.moment);
        const auto p = static_cast<size_t>(piece);
        Vec3 way = m_puppet.m_above[p] < 0 ? Vec3{0, 1, 0} : unit(this->end(piece, s) - s.joints[p]);
        if (way.y < 0) way = way * -1; // Always the same way round, seen from above
        std::vector<Quat> turns = s.turns;
        std::vector<char> goes(turns.size(), 0);
        goes[p] = 1;
        for (int i : m_puppet.m_order)
        {
            const auto q = static_cast<size_t>(i);
            if (const int a = m_puppet.m_above[q]; a >= 0 && goes[static_cast<size_t>(a)]) goes[q] = 1;
            if (goes[q]) turns[q] = straight(about(way, degrees * DEGREE) * turns[q]);
        }
        this->take(key, turns, key.moment);
        if (both) this->alike(key, piece);
    }

    void Posing::pin(double u) { this->at(u); }
    bool Posing::unpin(double u)
    {
        if (m_motion.loops && u > 1 - SAME) u = 0;
        const auto k = std::find_if(m_keys.begin(), m_keys.end(), [&](const Key &key) { return std::abs(key.moment - u) < SAME; });
        if (k == m_keys.end()) return false;
        if (m_keys.size() > 1) m_keys.erase(k);
        else *k = {0, std::vector<Vec3>(m_puppet.m_pieces.size()), {}};
        return true;
    }

    void Posing::swapped(double from, double to)
    {
        const State s = this->state(this->between(from), from);
        const Vec3 moved = m_motion.move(from * m_motion.seconds) + this->between(from).moves;
        const Vec3 side = turned(m_puppet.m_facing, {0, 0, 1});
        std::vector<Quat> wanted(s.turns.size());
        for (size_t p = 0; p < wanted.size(); ++p)
        {
            const int t = this->other(static_cast<int>(p));
            const Quat &q = s.turns[t < 0 ? p : static_cast<size_t>(t)];
            const Vec3 v{q.x, q.y, q.z}, m = side * (2 * dot(side, v)) - v;
            wanted[p] = {q.w, m.x, m.y, m.z};
        }
        Key &key = this->at(to);
        this->take(key, wanted, key.moment);
        key.moves = Vec3{moved.x, moved.y, -moved.z} - m_motion.move(key.moment * m_motion.seconds);
    }

    std::vector<double> Posing::moments() const
    {
        std::vector<double> out;
        for (const Key &k : m_keys) out.push_back(k.moment);
        return out;
    }
    bool Posing::undo()
    {
        if (m_past.empty()) return false;
        m_keys = std::move(m_past.back());
        m_past.pop_back();
        return true;
    }

    Motion Posing::written(double close, double *off) const
    {
        const size_t many = m_puppet.m_pieces.size();
        Motion out = m_motion;
        out.flies = m_flew || std::any_of(m_keys.begin(), m_keys.end(), [](const Key &k) { return k.moves.y > 0.02; });
        if (off) *off = 0;
        // Only what a pose has changed, or what hangs on it. All else keeps the words that it had.
        std::vector<char> changed(many, 0);
        bool any{false};
        for (int i : m_puppet.m_order)
        {
            const auto p = static_cast<size_t>(i);
            const int above = m_puppet.m_above[p];
            changed[p] = (above >= 0 && changed[static_cast<size_t>(above)]) || std::any_of(m_keys.begin(), m_keys.end(), [&](const Key &k) { return length(k.turns[p]) > 1e-6; });
            any = any || changed[p];
        }
        const bool recorded = m_motion.recorded();
        const double last = m_motion.m_rate * m_motion.seconds;
        const int frames = recorded ? std::max(1, static_cast<int>(std::lround(last))) : std::clamp(static_cast<int>(std::lround(m_motion.seconds * 30)), 48, 240), count = m_motion.loops ? frames : frames + 1;
        std::vector<std::vector<Quat>> all(many);
        std::array<std::vector<double>, 3> moves;
        for (int f = 0; f <= frames; ++f)
        {
            const double u = static_cast<double>(f) / frames;
            const Key key = this->between(u);
            const std::vector<Quat> turns = this->turnsOf(key, u);
            for (size_t p = 0; p < many; ++p) all[p].push_back(turns[p]);
            const Vec3 m = m_motion.move(u * m_motion.seconds) + key.moves;
            if (f < count) moves[0].push_back(m.x * 100), moves[1].push_back(std::max(0.0, m.y) * 100), moves[2].push_back(m.z * 100);
        }
        for (int i : m_puppet.m_order)
        {
            const auto p = static_cast<size_t>(i);
            const std::string &name = m_puppet.m_names[p];
            if (!changed[p] || name.empty()) continue;
            if (const int was = out.find(name); was >= 0)
                out.m_names.erase(out.m_names.begin() + was), out.m_turns.erase(out.m_turns.begin() + was), out.m_keys.empty() ? void() : void(out.m_keys.erase(out.m_keys.begin() + was));
            double still = 0;
            const int above = m_puppet.m_above[p];
            if (above >= 0)
                for (size_t f = 0; f < all[p].size(); ++f) still = std::max(still, apart(all[p][f], all[static_cast<size_t>(above)][f]));
            if (above >= 0 && still < 1.5 * DEGREE && !m_puppet.m_names[static_cast<size_t>(above)].empty()) continue; // It goes along with the one above
            if (out.m_names.size() >= 100) continue;
            std::vector<Quat> ways;
            for (const Quat &q : all[p]) ways.push_back(straight(back(m_puppet.m_facing) * q * m_puppet.m_facing * back(m_puppet.m_straight[p])));
            out.m_names.push_back(name);
            if (recorded) // It stays a recording
            {
                Motion::Keys own = Motion::keyed(ways, 0.5 * DEGREE, m_motion.loops);
                for (float &t : own.times) t = std::round(t * static_cast<float>(last / frames));
                out.m_turns.emplace_back(), out.m_keys.push_back(std::move(own));
            }
            else out.m_turns.push_back(Motion::fitted(ways, count, close, m_motion.loops));
            if (off)
                for (int f = 0; f < count; ++f)
                    *off = std::max(*off, apart(ways[static_cast<size_t>(f)], out.turn(static_cast<int>(out.m_names.size()) - 1, m_motion.seconds * f / frames)) / DEGREE);
        }
        if (std::any_of(m_keys.begin(), m_keys.end(), [](const Key &k) { return length(k.moves) > 1e-6; }))
            if (recorded)
            {
                std::vector<Vec3> places;
                for (size_t f = 0; f < moves[0].size(); ++f) places.push_back({moves[0][f], moves[1][f], moves[2][f]});
                if (m_motion.loops) places.push_back(places[0]);
                out.m_path = Motion::pathed(places, 0.4);
                for (float &t : out.m_path.times) t = std::round(t * static_cast<float>(last / frames));
            }
            else for (size_t a = 0; a < 3; ++a) out.m_moves[a] = Motion::fitted(moves[a], 1.5, 0, m_motion.loops);
        return out;
    }
}
