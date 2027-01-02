#include "include/VoxFollow.hpp"
#include "include/VoxShell.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <sstream>

#include "include/VoxFollowNetwork.hpp"
#include "include/VoxTurns.hpp"

namespace voxigen
{
    using namespace turns;

    namespace
    {
        constexpr Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
        double wrapped(double a) { return a - std::round(a / (2 * PI)) * 2 * PI; }
        Quat blend(Quat a, Quat b, double t) // Part of the way from one to the other
        {
            if (a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z < 0) b = {-b.w, -b.x, -b.y, -b.z};
            return straight({a.w + (b.w - a.w) * t, a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t});
        }
        double near(double off, double wide) { return std::exp(-off * off / (wide * wide)); }

        // What a part weighs, of all of it, and how strong the muscle above it is, for bodies like ours
        struct Like { const char *name; double share, strong, stiff, drag; };
        constexpr std::array<Like, 22> LIKE{{{"hips", 0.145, 0, 0, 0}, {"belly", 0.12, 6, 40, 2.5}, {"chest", 0.25, 6, 40, 2.5}, {"spine", 0.12, 6, 40, 2.5}, {"neck", 0.02, 1.5, 9, 0.15}, {"nape", 0.01, 1.3, 8, 0.14}, {"head", 0.07, 1, 6, 0.12},
                                             {"thigh", 0.12, 6.5, 42, 0.7}, {"shin", 0.048, 6, 42, 0.45}, {"foot", 0.013, 3, 26, 0.28}, {"toes", 0.005, 0.7, 3, 0.05},
                                             {"collar", 0.02, 1.5, 9, 0.15}, {"upperarm", 0.028, 1, 5, 0.06}, {"forearm", 0.018, 0.6, 3, 0.03}, {"hand", 0.007, 0.2, 1, 0.01},
                                             {"bigtoe", 0.003, 0.7, 3, 0.05}, {"thumb1", 0.0007, 0.12, 0.7, 0.012}, {"thumb2", 0.0005, 0.09, 0.5, 0.008}, {"index1", 0.0006, 0.1, 0.6, 0.01}, {"index2", 0.0005, 0.07, 0.4, 0.007}, {"middle1", 0.0015, 0.2, 1.2, 0.02}, {"middle2", 0.0011, 0.14, 0.8, 0.014}}};
        const Like *like(const std::string &name)
        {
            const std::string p = plain(name);
            const auto at = std::find_if(LIKE.begin(), LIKE.end(), [&](const Like &l) { return p == l.name; });
            return at == LIKE.end() ? nullptr : &*at;
        }

        struct Habit { double first, wide; };
        constexpr std::array<Habit, 4> UNSTEADY{{
            {0.7, 0.5},     // How far the arms go out when it is unsteady
            {0.15, 0.3},    // How much the knees bend then
            {0.4, 0.4},     // How soon someone who stands takes a step to catch it
            {0.3, 0.4}}};   // How much more the arm goes up that is away from where it falls
        constexpr std::array<Habit, FollowNetwork::HABITS> HABIT{{
            {0.45, 0.4},  // 0 A leg in the air goes further, the faster the body does than it should
            {0.7, 0.5},   // 1 And sideways
            {0.7, 0.3},   // 2 It points where the motion says in the world, and not as seen from the hips
            {0.6, 0.3},   // 3 A leg that carries keeps the hips upright
            {0.8, 0.8},   // 4 Its ankle presses the toes down when the weight goes ahead
            {0.8, 0.8},   // 5 And to the side
            {0.6, 0.3},   // 6 The back stays as upright as the motion says
            {0.0, 0.3},   // 7 It leans against going too fast
            {0.12, 0.3},  // 8 Knees bend more in the air
            {0.4, 0.4},   // 9 The hips turn towards where they should face
            {0.0, 0.4},   // 10 A leg that carries pushes sideways
            {0.0, 0.4},   // 11 And ahead
            {0.5, 0.4},   // 12 A foot in the air is held level
            {0.0, 0.3},   // 13 Everything bends a little more
            {0.9, 0.3},   // 14 How stiff a leg in the air is, of all it could be
            {0.7, 0.3},   // 15 A knee that carries
            {0.6, 0.3},   // 16 And an ankle
            {0.4, 0.4},   // 17 A foot that lands early or late takes the motion along
            {1.4, 0.9},   // 18 How much a leg that carries takes the bounce out of it
            {0.15, 0.15}}}; // 19 And one in the air
        constexpr double LEAD = 0.05;
        constexpr double WIDEST = 3; // Of any number of the network, when it is written down
    }

    std::vector<float> FollowNetwork::numbers() const
    {
        std::vector<float> out(weights.begin(), weights.end());
        out.insert(out.end(), habits.begin(), habits.end());
        return out;
    }
    FollowNetwork FollowNetwork::from(const std::vector<float> &all)
    {
        FollowNetwork n;
        for (size_t i = 0; i < all.size() && i < static_cast<size_t>(ALL); ++i)
            (i < static_cast<size_t>(SIZE) ? n.weights[i] : n.habits[i - SIZE]) = all[i];
        return n;
    }
    // Ninety signs that mean nothing to a recipe, finer close to nothing, where most of them are
    static constexpr char FIRST = '%';
    static constexpr int SIGNS = 89;
    static std::string letters(const std::vector<float> &all);
    std::string FollowNetwork::write() const
    {
        return letters(this->numbers());
    }
    static std::string letters(const std::vector<float> &all)
    {
        std::string out;
        for (float v : all)
        {
            const double s = std::sqrt(std::min(1.0, std::abs(v) / WIDEST)) * (v < 0 ? -1 : 1);
            out += static_cast<char>(FIRST + std::lround((s + 1) / 2 * (SIGNS - 1)));
        }
        return out;
    }
    static std::optional<std::vector<float>> unlettered(const std::string &letters);
    std::optional<FollowNetwork> FollowNetwork::read(const std::string &letters)
    {
        const auto all = unlettered(letters);
        if (!all || all->size() != static_cast<size_t>(ALL)) return std::nullopt;
        return from(*all);
    }
    static std::optional<std::vector<float>> unlettered(const std::string &letters)
    {
        std::vector<float> all;
        for (char c : letters)
        {
            if (c < FIRST || c >= FIRST + SIGNS) return std::nullopt;
            const double s = 2.0 * (c - FIRST) / (SIGNS - 1) - 1;
            all.push_back(static_cast<float>(s * std::abs(s) * WIDEST));
        }
        return all;
    }

    std::string Skill::write() const
    {
        std::string out = name + " " + std::to_string(neurons) + " links";
        for (int l : links) out += " " + std::to_string(l);
        return out + " " + letters(weights);
    }
    std::optional<Skill> Skill::read(const std::string &words)
    {
        std::istringstream in{words};
        std::vector<std::string> w;
        for (std::string one; in >> one;) w.push_back(one);
        if (w.size() < 4 || w[2] != "links" || w.size() > 4 + static_cast<size_t>(LINKS)) return std::nullopt;
        Skill s;
        s.name = w[0];
        const auto count = [](const std::string &t) { return t.size() < 4 && !t.empty() && std::all_of(t.begin(), t.end(), [](char c) { return c >= '0' && c <= '9'; }) ? std::stoi(t) : -1; };
        s.neurons = count(w[1]);
        if (s.neurons < 1 || s.neurons > MOST) return std::nullopt;
        for (size_t i = 3; i + 1 < w.size(); ++i) if (s.links.push_back(count(w[i])); s.links.back() < 0) return std::nullopt;
        const auto all = unlettered(w.back());
        for (const int before : {WILLLESS, HANDLESS, EARLIER}) if (all && static_cast<int>(all->size()) != s.size()) s.more = before;
        if (!all || static_cast<int>(all->size()) != s.size()) return std::nullopt;
        s.weights = *all;
        return s;
    }

    std::vector<float> Knowledge::numbers() const
    {
        std::vector<float> out = first.numbers();
        for (const Skill &s : skills) out.insert(out.end(), s.weights.begin(), s.weights.end());
        return out;
    }
    void Knowledge::numbers(const std::vector<float> &all)
    {
        first = FollowNetwork::from(all);
        size_t at = FollowNetwork::ALL;
        for (Skill &s : skills)
        {
            s.weights.assign(static_cast<size_t>(s.size()), 0);
            for (float &w : s.weights) { if (at < all.size()) w = all[at]; ++at; }
        }
    }
    void Knowledge::write(Motion &into) const
    {
        into.learned = first.write(), into.skills.clear();
        for (const Skill &s : skills) into.skills.push_back(s.write());
    }
    std::optional<Knowledge> Knowledge::read(const Motion &motion)
    {
        if (motion.learned.empty()) return std::nullopt;
        const auto first = FollowNetwork::read(motion.learned);
        if (!first) return std::nullopt;
        Knowledge out{*first};
        for (const std::string &words : motion.skills)
        {
            auto s = Skill::read(words);
            if (!s || std::any_of(s->links.begin(), s->links.end(), [&](int l) { return l >= out.neurons(); })) return std::nullopt;
            out.skills.push_back(std::move(*s));
        }
        return out;
    }
    int Knowledge::neurons() const
    {
        int n = FollowNetwork::NEURONS;
        for (const Skill &s : skills) n += s.neurons;
        return n;
    }
    Knowledge::Out Knowledge::think(const std::array<double, FollowNetwork::SENSES> &senses, const std::array<double, Skill::MORE> &more, std::vector<double> *inside) const
    {
        std::array<double, FollowNetwork::NEURONS + MOST * Skill::MOST> said{};
        std::array<double, FollowNetwork::NEURONS> own;
        Out out = first.think(senses, &own);
        std::copy(own.begin(), own.end(), said.begin());
        size_t many = own.size();
        for (const Skill &s : skills)
        {
            const float *w = s.weights.data();
            const size_t start = many;
            for (int n = 0; n < s.neurons; ++n)
            {
                double sum = *w++;
                for (double v : senses) sum += *w++ * v;
                for (int m = 0; m < s.more; ++m) sum += *w++ * more[static_cast<size_t>(m)];
                for (int l : s.links) sum += *w++ * said[static_cast<size_t>(l)];
                said[many++] = std::tanh(sum);
            }
            for (double &o : out)
            {
                double sum = *w++;
                for (size_t n = start; n < many; ++n) sum += *w++ * said[n];
                o += std::tanh(sum);
            }
        }
        if (inside) inside->insert(inside->end(), said.begin(), said.begin() + static_cast<std::ptrdiff_t>(many));
        return out;
    }

    const FollowNetwork &FollowNetwork::learned(int legs)
    {
        static const FollowNetwork two = read(LEARNED_FOLLOW).value_or(FollowNetwork{}), four = read(LEARNED_FOUR).value_or(FollowNetwork{});
        return legs > 2 ? four : two;
    }

    Follower::Follower(const Puppet &puppet, const Motion &motion, std::function<double(double, double)> ground, double scale)
        : m_facing(puppet.m_facing), m_scale(scale > 0 ? scale : TALL / puppet.m_height), m_tall(m_scale * puppet.m_height), m_seconds(motion.seconds), m_go(motion.go / 100 * m_tall), m_side(motion.side / 100 * m_tall), m_turn(motion.turns * DEGREE), m_loops(motion.loops), m_free(motion.free), m_practice(motion.practice)
    {
        const size_t many = puppet.m_pieces.size();
        m_rig.gravity = GRAVITY;
        m_rig.ground = ground ? std::move(ground) : [](double, double) { return 0.0; };
        m_partOf.assign(many, 0);
        const auto &names = puppet.m_names;
        for (int i : puppet.m_order)
            m_partOf[static_cast<size_t>(i)] = static_cast<int>(m_pieceOf.size()), m_pieceOf.push_back(i);
        m_rig.parts.resize(many), m_rig.joints.resize(many);
        // Weight. A body like ours is as heavy as ours is, everywhere, however large it is drawn.
        for (size_t p = 0; p < many; ++p)
        {
            const auto piece = static_cast<size_t>(m_pieceOf[p]);
            if (puppet.m_corners[piece].empty()) { m_rig.parts[p] = {}; m_rig.parts[p].center = puppet.m_centers[piece] * m_scale; m_rig.parts[p].lighter = 1, m_rig.parts[p].inertia = m_rig.parts[p].ease = {1, 1, 1, 0, 0, 0}; continue; }
            m_rig.weigh(static_cast<int>(p), puppet.m_pieces[piece], m_scale, 1.1);
        }
        const auto has = [&](const char *name) { return std::any_of(names.begin(), names.end(), [&](const std::string &n) { return plain(n) == name && !n.empty(); }); };
        const bool ours = has("thigh") && has("shin") && has("chest") && (has("head") || has("neck"));
        // On all fours: what would be its arms reaches the ground when it only stands there. Those are legs, then, and made like them.
        bool fours = false;
        for (size_t piece = 0; piece < names.size(); ++piece)
            if (const std::string kind = plain(names[piece]); kind == "forearm" || kind == "hand")
                for (const Vec3 &c : puppet.m_corners[piece]) fours |= c.y - puppet.m_low < 0.1 * puppet.m_height;
        const auto as = [&](const std::string &name)
        {
            const std::string kind = plain(name);
            return !fours ? name : kind == "upperarm" ? std::string{"thigh"} : kind == "forearm" ? std::string{"shin"} : kind == "hand" ? std::string{"foot"} : name;
        };
        const double all = m_rig.mass();
        const auto less = [&](const std::string &name) // What weighs on its own takes that from what is beside it, and what isn't there gives it to that
        {
            if (!puppet.m_newer) return 0.0;
            return name == "chest" ? (has("collar") ? 0.03 : 0) - (has("spine") ? 0 : 0.12) - (has("belly") ? 0 : 0.12) : name == "head" ? -(has("neck") ? 0 : 0.02) - (has("nape") ? 0 : 0.01) : name.starts_with("hand") && has("thumb1") ? 0.0035 : name.starts_with("toes") && has("bigtoe") ? 0.0025 : 0.0;
        };
        for (size_t p = 0; p < many; ++p)
        {
            const Like *l = ours && !fours ? like(names[static_cast<size_t>(m_pieceOf[p])]) : nullptr;
            const double share = l ? l->share - less(names[static_cast<size_t>(m_pieceOf[p])]) : std::max(0.004, 1 / m_rig.parts[p].lighter / all);
            m_rig.unbalance(static_cast<int>(p), share * all * m_rig.parts[p].lighter, {});
            // Something thin is hard to hold still. It counts as a little thicker.
            Rig::Part &part = m_rig.parts[p];
            for (size_t a = 0; a < 3; ++a) part.inertia[a] += 0.12 / part.lighter;
            const Rig::Part was = part;
            const auto &m = was.inertia;
            const double a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], f = m[5], k = 1 / (a * (b * c - e * e) - d * (d * c - e * f) + f * (d * e - b * f));
            part.ease = {(b * c - e * e) * k, (a * c - f * f) * k, (a * b - d * d) * k, (f * e - d * c) * k, (d * f - a * e) * k, (d * e - b * f) * k};
        }
        const double weight = m_rig.mass() * GRAVITY;
        // What hangs below each
        std::vector<double> below(many);
        for (size_t p = many; p-- > 0;)
        {
            below[p] += 1 / m_rig.parts[p].lighter;
            if (p) below[static_cast<size_t>(m_partOf[static_cast<size_t>(puppet.m_above[static_cast<size_t>(m_pieceOf[p])])])] += below[p];
        }
        const Joints joints = Joints::read(motion.bends); // Of whoever this is
        m_matters.assign(many, 0.4), m_ranges.assign(many, {}), m_sides.assign(many, 1);
        for (size_t p = 0; p < many; ++p)
        {
            const auto piece = static_cast<size_t>(m_pieceOf[p]);
            if (const std::string kind = plain(names[piece]); !fours && (kind == "hand" || kind == "forearm"))
                if (int &h = m_hands[names[piece].ends_with(".l") ? 0 : 1]; !h || kind == "hand") h = static_cast<int>(p);
            if (plain(names[piece]) == "head") m_head = static_cast<int>(p);
            if (names[piece] == "chest" || (names[piece] == "belly" && m_chest == 0)) m_chest = static_cast<int>(p);
            if (finger(names[piece]) || plain(names[piece]) == "toes" || plain(names[piece]) == "bigtoe" || plain(names[piece]) == "hand") m_matters[p] = 0.1;
            else if (limb(names[piece]) || p == 0) m_matters[p] = 1;
            if (p == 0) continue;
            m_sides[p] = names[piece].size() > 2 && names[piece].ends_with(".l") ? -1 : 1;
            if ((ours && !fours) || motion.bends.find("bend " + plain(names[piece]) + ' ') != std::string::npos)
                if (const Reach *b = joints.of(plain(names[piece])))
                {
                    for (size_t a = 0; a < 6; ++a) m_ranges[p].easy[a] = b->easy[a] * DEGREE, m_ranges[p].can[a] = b->can[a] * DEGREE, m_ranges[p].most[a] = b->most[a] * DEGREE;
                    m_ranges[p].known = true;
                }
            const double heavy = below[p] / m_rig.mass();
            const Like *l = like(as(names[piece]));
            Rig::Joint &j = m_rig.joints[p];
            j.above = m_partOf[static_cast<size_t>(puppet.m_above[piece])];
            j.on = j.self = puppet.m_pivots[piece] * m_scale;
            const double strong = l ? l->strong : std::clamp(heavy * 14, 0.15, 6.0), stiff = l ? l->stiff : std::clamp(heavy * 90, 0.8, 40.0);
            j.strong = strong * weight, j.stiff = stiff * weight, j.damp = 12, j.drag = (l ? l->drag : std::clamp(heavy * 1.5, 0.008, 0.9)) * weight;
        }

        if (fours) // A back holds what lies between the legs, which takes more the longer it is
        {
            double from = 1e9, to = -1e9;
            for (size_t p = 1; p < many; ++p)
                if (plain(as(names[static_cast<size_t>(m_pieceOf[p])])) == "thigh") { const double x = turned(back(m_facing), m_rig.joints[p].self).x; from = std::min(from, x), to = std::max(to, x); }
            for (size_t p = 1; p < many; ++p)
                if (const std::string kind = plain(names[static_cast<size_t>(m_pieceOf[p])]); kind == "chest" || kind == "belly") { Rig::Joint &j = m_rig.joints[p]; const double more = std::max(1.0, 0.8 * (to - from) * weight / j.strong); j.strong *= more, j.stiff *= more; }
        }
        for (const Rig::Joint &j : m_rig.joints) m_stiff.push_back(j.stiff), m_strong.push_back(j.strong);

        // Its parts don't go through each other, beyond where they are in the model
        if (puppet.m_shells.size() != many || puppet.m_shellsAt != m_scale)
        {
            puppet.m_shells.clear(), puppet.m_shellsAt = m_scale;
            for (const VoxDag &t : puppet.m_pieces) puppet.m_shells.push_back(Shell::of(t, m_scale));
        }
        for (size_t p = 0; p < many; ++p)
        {
            m_rig.shells.push_back(puppet.m_shells[static_cast<size_t>(m_pieceOf[p])]);
            m_rig.parts[p].at = m_rig.parts[p].center, m_rig.parts[p].turn = {};
        }
        m_rig.feelSelf(SOFT);

        // The motion, as it should be at every moment
        const int steps = std::max(2, static_cast<int>(std::lround(m_seconds / FRAME)));
        const Quat home = back(m_facing);
        const auto low = [&](size_t part, const Moment &m)
        {
            double y = 1e9;
            const auto piece = static_cast<size_t>(m_pieceOf[part]);
            for (const Vec3 &c : puppet.m_corners[piece]) y = std::min(y, (m.at[part] + turned(m.turns[part], turned(home, (c - puppet.m_centers[piece]) * m_scale))).y);
            return y;
        };
        const double half = static_cast<double>(puppet.m_pieces.empty() ? 0 : puppet.m_pieces[0].size()) / 2;
        for (int s = 0; s <= steps; ++s)
        {
            const double t = m_seconds * s / steps;
            const std::vector<Quat> world = puppet.turns(motion, t);
            const auto poses = puppet.placed(world, motion.move(t) * puppet.m_height, motion.flies);
            Moment m;
            double heavy = 0;
            for (size_t p = 0; p < many; ++p)
            {
                const auto piece = static_cast<size_t>(m_pieceOf[p]);
                m.turns.push_back(straight(home * world[piece] * m_facing));
                m.at.push_back(turned(home, poses[piece].at - Vec3{half, puppet.m_low, half}) * m_scale);
                const double w = 1 / m_rig.parts[p].lighter;
                m.middle = m.middle + m.at.back() * w, heavy += w;
            }
            m.middle = m.middle * (1 / heavy);
            m_moments.push_back(std::move(m));
        }
        if (motion.flies) // In a recording, whatever is lowest is seldom right on the ground: other legs, other shoes. It is brought down there, but for real jumps.
        {
            const int many_ = static_cast<int>(m_moments.size()), last = many_ - 1, wide = std::max(1, static_cast<int>(std::lround(0.3 / (m_seconds / steps))));
            std::vector<double> lows, least;
            for (const Moment &m : m_moments)
            {
                double y = 1e9;
                for (size_t p = 0; p < many; ++p) if (!puppet.m_corners[static_cast<size_t>(m_pieceOf[p])].empty()) y = std::min(y, low(p, m));
                lows.push_back(y);
            }
            const auto at = [&](const std::vector<double> &v, int k) { return v[static_cast<size_t>(m_loops ? ((k % last) + last) % last : std::clamp(k, 0, last))]; };
            for (int k = 0; k < many_; ++k)
            {
                double y = 1e9;
                for (int d = -wide; d <= wide; ++d) y = std::min(y, at(lows, k + d));
                least.push_back(y);
            }
            for (int k = 0; k < many_; ++k)
            {
                double y = 0;
                for (int d = -wide; d <= wide; ++d) y += at(least, k + d) / (2 * wide + 1);
                Moment &m = m_moments[static_cast<size_t>(k)];
                for (Vec3 &v : m.at) v.y -= y;
                m.middle.y -= y;
            }
        }
        this->travel();
        for (Moment &m : m_moments) m.up = turned(m.turns[static_cast<size_t>(m_chest)], Y), m.hips = m.at[0].y;
        if (!m_free)
        {
            std::vector<double> low;
            for (const Moment &m : m_moments) low.push_back(std::clamp(std::max((0.62 - m.hips / m_tall) / 0.2, (0.62 - m.up.y) / 0.3), 0.0, 1.0));
            const int wide = std::max(1, static_cast<int>(std::lround(0.12 / (m_seconds / steps)))), many_ = static_cast<int>(low.size());
            for (int k = 0; k < many_; ++k) // A little before and after as well
                for (int i = std::max(0, k - wide); i <= std::min(many_ - 1, k + wide); ++i) m_moments[static_cast<size_t>(k)].low = std::max(m_moments[static_cast<size_t>(k)].low, low[static_cast<size_t>(i)] * (1 - std::abs(i - k) / (wide + 1.0)));
        }

        for (const Moment &m : m_moments) m_hasLow = m_hasLow || m.low > 0.3;
        // Legs are whatever limbs come to the ground in it. On all fours it is all of them, even if the motion is a little off for how long they are.
        std::vector<double> levels;
        for (size_t p = 1; p < many; ++p)
        {
            const std::string &name = names[static_cast<size_t>(m_pieceOf[p])], kind = plain(name);
            if (kind != "thigh" && kind != "upperarm") continue;
            Leg leg;
            leg.thigh = static_cast<int>(p), leg.side = name.back() == 'l' ? -1 : 1, leg.front = kind == "upperarm" ? 1 : 0;
            const auto next = [&](int from, std::initializer_list<const char *> any) { for (size_t q = 1; q < many; ++q) if (from >= 0 && m_rig.joints[q].above == from) for (const char *k : any) if (plain(names[static_cast<size_t>(m_pieceOf[q])]) == k) return static_cast<int>(q); return -1; };
            leg.shin = next(leg.thigh, {"shin", "forearm"}), leg.foot = next(leg.shin, {"foot", "hand"}), leg.toes = next(leg.foot, {"toes"});
            const int last = leg.foot >= 0 ? leg.foot : leg.shin >= 0 ? leg.shin : leg.thigh;
            double lowest = 1e9;
            for (const Moment &m : m_moments) lowest = std::min({lowest, low(static_cast<size_t>(last), m), leg.toes >= 0 ? low(static_cast<size_t>(leg.toes), m) : 1e9});
            if (!fours && lowest > (motion.recorded() && kind == "thigh" ? 0.35 : 0.06) * m_tall) // Recordings are not always right about where the floor is
            {
                if (kind == "upperarm") m_arms.push_back(static_cast<int>(p));
                continue;
            }
            levels.push_back(fours ? std::max(0.0, lowest) : 0);
            for (int part : {last, leg.toes})
            {
                if (part < 0) continue;
                // The furthest it reaches along the ground, to the four corners
                const auto piece = static_cast<size_t>(m_pieceOf[static_cast<size_t>(part)]);
                double bottom = 1e9;
                for (const Vec3 &c : puppet.m_corners[piece]) bottom = std::min(bottom, c.y);
                std::vector<Vec3> own;
                for (int k = 0; k < 4; ++k)
                {
                    double most = -1e9;
                    Vec3 best;
                    for (const Vec3 &c : puppet.m_corners[piece])
                    {
                        const Vec3 q = turned(home, c - puppet.m_centers[piece]);
                        const double far = (k & 1 ? q.x : -q.x) + (k & 2 ? q.z : -q.z) - 3 * (c.y - bottom);
                        if (far > most) most = far, best = c;
                    }
                    if (std::none_of(own.begin(), own.end(), [&](const Vec3 &o) { return length(o - best) * m_scale < 0.1; })) own.push_back(best);
                }
                for (const Vec3 &c : own) leg.corners.push_back(static_cast<int>(m_rig.feet.size())), m_rig.feet.push_back({part, turned(Quat{}, c * m_scale)});
            }
            m_legs.push_back(leg);
        }
        // What it stands on when it only stands there is made for that, and holds on: feet, paws, or stumps. Everything else is skin and cloth, which slides, and hurts.
        const auto skin = [&](int part)
        {
            const auto piece = static_cast<size_t>(m_pieceOf[static_cast<size_t>(part)]);
            const std::string kind = plain(names[piece]);
            if (!ours || kind == "foot" || kind == "toes" || kind == "bigtoe") return 1.0;
            double bottom = 1e9;
            for (const Vec3 &c : puppet.m_corners[piece]) bottom = std::min(bottom, c.y);
            return bottom - puppet.m_low < 0.1 * puppet.m_height ? 1.0 : kind == "hand" ? 0.6 : 0.5;
        };
        for (Rig::Corner &c : m_rig.feet) c.skin = skin(c.part);
        m_rig.rubs = 0.75, m_rig.calm = true;
        m_rig.steps.assign(many, 0);
        for (const Rig::Corner &c : m_rig.feet) m_rig.steps[static_cast<size_t>(c.part)] = 1;
        // Everything else is only felt for once it is down
        for (size_t p = 0; p < many; ++p)
        {
            const auto &corners = puppet.m_corners[static_cast<size_t>(m_pieceOf[p])];
            std::vector<Vec3> own;
            for (size_t k = 0; k < corners.size(); k += 3)
                if (std::none_of(own.begin(), own.end(), [&](const Vec3 &o) { return length(o - corners[k]) * m_scale < 0.6; })) own.push_back(corners[k]);
            const double holds = skin(static_cast<int>(p));
            for (const Vec3 &c : own) (m_legs.empty() ? m_rig.feet : m_rig.rest).push_back({static_cast<int>(p), c * m_scale}), (m_legs.empty() ? m_rig.feet : m_rig.rest).back().skin = holds;
        }
        for (Moment &m : m_moments)
            for (size_t k = 0; k < m_legs.size(); ++k)
            {
                const Leg &l = m_legs[k];
                const auto last = static_cast<size_t>(l.foot >= 0 ? l.foot : l.shin >= 0 ? l.shin : l.thigh);
                m.feet.push_back(m.at[last] - m.middle);
                m.down.push_back(std::min(low(last, m), l.toes >= 0 ? low(static_cast<size_t>(l.toes), m) : 1e9) - levels[k] < 0.025 * m_tall);
            }
        std::vector<std::vector<char>> touches;
        for (Moment &m : m_moments)
        {
            touches.emplace_back(many, 0);
            for (size_t l = 0; l < m_legs.size(); ++l)
                if (m.down[l]) touches.back()[static_cast<size_t>(m_legs[l].foot >= 0 ? m_legs[l].foot : m_legs[l].shin >= 0 ? m_legs[l].shin : m_legs[l].thigh)] = 1;
            if (m.low > 0.3) for (size_t p = 0; p < many; ++p) if (!puppet.m_corners[static_cast<size_t>(m_pieceOf[p])].empty() && low(p, m) < 0.04 * m_tall) touches.back()[p] = 1;
            m.bends = this->bends([&](int p) { return m.turns[static_cast<size_t>(p)]; });
        }
        this->measure(touches);
        double reach = 0;
        for (const Moment &m : m_moments) for (const Vec3 &a : m.at) reach = std::max(reach, length(a - m.at[0]));
        m_rig.reach = reach * 2 + 3;
        this->place(0, 0, 0, 0);
    }

    // Someone who is recorded goes here and there and turns round. That is taken out of the motion, as where it should go and
    // face at every moment, so that what is left is how it moves as seen from itself.
    // How far something is turned about straight up, however much it leans besides. Upside down there is no answer, and it stays as it was.
    double Follower::yawOf(Quat q, double was) { return q.y * q.y + q.w * q.w > 0.02 ? -2 * std::atan2(q.y, q.w) : was; }
    void Follower::travel()
    {
        const size_t many = m_moments.size();
        const double each = m_seconds / static_cast<double>(many - 1);
        std::vector<double> yaw(many);
        double was = 0;
        for (size_t s = 0; s < many; ++s)
        {
            const double now = yawOf(m_moments[s].turns[0], was);
            was = yaw[s] = s ? was + wrapped(now - was) : now;
        }
        double least = 1e9, most = -1e9, far = 0;
        for (size_t s = 0; s < many; ++s)
        {
            least = std::min(least, yaw[s]), most = std::max(most, yaw[s]);
            const Vec3 d = m_moments[s].at[0] - m_moments[0].at[0];
            far = std::max(far, std::hypot(d.x, d.z));
        }
        m_travels = most - least > 0.45 || (!m_loops && far > 0.35 * m_tall);
        for (Moment &m : m_moments) m.goes = {m_go, 0, m_side};
        if (!m_travels) return;
        // A third of a second round each moment, so that every sway of the hips doesn't count as going somewhere
        const int wide = std::max(1, static_cast<int>(std::lround(0.17 / each)));
        const auto smooth = [&](auto of, size_t s)
        {
            auto sum = of(s) * 0.0;
            double all = 0;
            for (int k = -wide; k <= wide; ++k)
            {
                const auto i = static_cast<std::ptrdiff_t>(s) + k;
                if (i < 0 || i >= static_cast<std::ptrdiff_t>(many)) continue;
                const double w = 1 + std::cos(PI * k / (wide + 1));
                sum = sum + of(static_cast<size_t>(i)) * w, all += w;
            }
            return sum * (1 / all);
        };
        std::vector<double> faces(many);
        std::vector<Vec3> places(many);
        for (size_t s = 0; s < many; ++s)
            faces[s] = smooth([&](size_t i) { return yaw[i]; }, s), places[s] = smooth([&](size_t i) { return Vec3{m_moments[i].at[0].x, 0, m_moments[i].at[0].z}; }, s);
        for (size_t s = 0; s < many; ++s)
        {
            Moment &m = m_moments[s];
            const size_t a = s ? s - 1 : 0, b = std::min(many - 1, s + 1);
            const Quat back_ = about(Y, faces[s]);
            m.yaw = faces[s];
            m.goes = turned(back_, (places[b] - places[a]) * (1 / (each * static_cast<double>(std::max<size_t>(1, b - a)))) + Vec3{m_go, 0, m_side});
            for (Quat &q : m.turns) q = straight(back_ * q);
            for (Vec3 &p : m.at) p = turned(back_, p - places[s]);
            m.middle = turned(back_, m.middle - places[s]);
        }
        m_turned = m_loops ? faces.back() - faces.front() : 0;
        m_go = 0, m_side = 0;
        for (const Moment &m : m_moments) m_go = std::max(m_go, 0.5 * length(m.goes)); // Only to say that it goes somewhere
    }
    double Follower::yawAt(double t) const
    {
        if (!m_travels) return 0;
        return this->moment(t).yaw - m_moments.front().yaw + (m_loops ? std::floor(t / m_seconds) * m_turned : 0);
    }
    void Follower::load(double left, double right, double back)
    {
        if (m_bare.empty()) m_bare = m_rig.parts;
        m_loads = {left, right, back};
        const double all = [&] { double sum = 0; for (const Rig::Part &p : m_bare) sum += 1 / p.lighter; return sum; }();
        for (size_t p = 0; p < m_bare.size(); ++p)
            m_rig.parts[p].lighter = m_bare[p].lighter, m_rig.parts[p].inertia = m_bare[p].inertia, m_rig.parts[p].ease = m_bare[p].ease, m_rig.parts[p].center = m_bare[p].center;
        const auto put = [&](int part, double much, Vec3 off) // It hangs from there, so it pulls, but it is not hard to turn round
        {
            if (part <= 0 || much <= 0) return;
            const double own = 1 / m_bare[static_cast<size_t>(part)].lighter, more = 1 + much * all / own;
            m_rig.unbalance(part, more, off * (1 - 1 / more));
        };
        put(m_hands[0], left, {}), put(m_hands[1], right, {});
        put(m_chest, back, turned(m_facing, Vec3{-0.22 * m_tall, 0, 0}));
    }

    void Follower::ground(Motion::Practice::Ground kind, double much, uint32_t seed)
    {
        using enum Motion::Practice::Ground;
        std::mt19937 random{seed * 2654435761u + 9u};
        const auto any = [&](double a, double b) { return a + (b - a) * static_cast<double>(random() % 10001) / 10000; };
        const double a = any(0, 6.28), b = any(0, 6.28), c = any(0, 6.28), way = any(0, 6.28);
        const auto start = [](double x, double z) { return std::clamp((std::hypot(x, z) - 4) / 8, 0.0, 1.0); };
        const auto rolling = [=](double x, double z) { return (std::sin(x * 0.13 + a) + std::sin(z * 0.16 + b) + 0.6 * std::sin((x + z) * 0.23 + c)) / 2.6; };
        if (kind == Hills)
            m_rig.ground = [=](double x, double z) { return 3.4 * much * start(x, z) * (rolling(x, z) + 1); };
        else if (kind == Steps) // Terraces, each as high as a stair
            m_rig.ground = [=](double x, double z) { return 1.1 * much * std::floor(start(x, z) * (rolling(x, z) + 1) * 3.5); };
        else if (kind == Rubble)
            m_rig.ground = [=](double x, double z)
            {
                const auto i = static_cast<uint32_t>(static_cast<int>(std::floor(x / 2.6))), k = static_cast<uint32_t>(static_cast<int>(std::floor(z / 2.6)));
                uint32_t h = (i * 374761393u + k * 668265263u + seed * 2246822519u);
                h = (h ^ (h >> 13)) * 1274126177u;
                return 1.5 * much * start(x, z) * static_cast<double>((h ^ (h >> 16)) % 4) / 3;
            };
        else if (kind == Slope)
            m_rig.ground = [=](double x, double z) { return 0.28 * much * (x * std::cos(way) + z * std::sin(way)); };
        else
            m_rig.ground = [](double, double) { return 0.0; };
    }

    double Field::avoid(double x, double z, double way, double step) const
    {
        const double here = this->height(x, z);
        const auto blocked = [&](double w, double far)
        {
            for (const double beside : {0.0, 2.6, -2.6}) // As wide as whoever walks there
            {
                const double a = x + std::cos(w) * far - std::sin(w) * beside, b = z + std::sin(w) * far + std::cos(w) * beside;
                if (a < 4 || b < 4 || a > wide * cell - 4 || b > wide * cell - 4 || std::abs(this->height(a, b) - here) > step) return true;
            }
            return false;
        };
        const double much = blocked(way, 4) || blocked(way, 7) ? 1 : blocked(way, 10) || blocked(way, 13) ? 0.7 : blocked(way, 17) || blocked(way, 21) || blocked(way, 26) ? 0.4 : 0; // The sooner, the more gently
        if (much == 0) return 0;
        for (double off = 0.4; off < 3.2; off += 0.4) // The first way out, to either side
            for (double s : {1.0, -1.0})
                if (!blocked(way + s * off, 4) && !blocked(way + s * off, 7) && !blocked(way + s * off, 13) && !blocked(way + s * off, 20)) return s * much;
        return much;
    }
    std::array<double, 3> Field::start(uint32_t seed) const
    {
        std::mt19937 random{seed};
        const auto &at = starts[random() % starts.size()];
        double way = 0;
        for (int i = 0; i < 12; ++i)
            if (way = (static_cast<double>(random() % 10001) / 5000 - 1) * PI; this->avoid(at[0], at[1], way, 2.6) == 0) break;
        return {at[0], at[1], way};
    }
    void Follower::in(std::shared_ptr<const Field> field, double rough, double x, double z)
    {
        m_field = std::move(field);
        const double here = m_field->height(x, z);
        m_rig.ground = [f = m_field, here, rough](double a, double b) { return here + (f->height(a, b) - here) * rough; };
        m_rig.slick = [f = m_field, rough](double a, double b) { return 1 + (f->grip[f->at(a, b)] - 1) * rough; };
    }
    // Between doing nothing and doing all of it. A small will takes small, slow steps.
    const Follower::Moment &Follower::moment(double t) const
    {
        if (m_still.empty() || m_will >= 1) return this->moving(t);
        const std::array<double, 3> key{t, m_will, m_clock};
        for (size_t i = 0; i < m_mixed.size(); ++i)
            if (m_mixedAt[i] == key && !m_mixed[i].turns.empty()) return m_mixed[i];
        const double u = (m_clock + t - m_time) / m_stillSeconds;
        const Moment &a = m_still[static_cast<size_t>(std::lround((u - std::floor(u)) * static_cast<double>(m_still.size() - 1)))], &b = this->moving(t);
        const size_t i = m_mixes++ % m_mixed.size();
        const double w = m_will;
        const auto mix = [w](Vec3 p, Vec3 q) { return p + (q - p) * w; };
        Moment &m = m_mixed[i];
        m_mixedAt[i] = key, m = a;
        for (size_t p = 0; p < m.turns.size(); ++p) m.turns[p] = blend(a.turns[p], b.turns[p], w), m.at[p] = mix(a.at[p], b.at[p]);
        m.middle = mix(a.middle, b.middle), m.up = mix(a.up, b.up), m.goes = b.goes * w, m.yaw = b.yaw * w;
        m.up = m.up * (1 / std::max(1e-9, length(m.up)));
        m.low = a.low + (b.low - a.low) * w, m.hips = a.hips + (b.hips - a.hips) * w, m.bends = a.bends + (b.bends - a.bends) * w;
        for (size_t l = 0; l < m.feet.size(); ++l) m.feet[l] = mix(a.feet[l], b.feet[l]), m.down[l] = w < 0.12 ? a.down[l] : b.down[l];
        return m;
    }
    void Follower::willing()
    {
        if (m_still.empty()) return;
        if (m_will < 0.02 && m_wills > 0.05 && m_legs.size() == 2) // The foot that carries less goes first: the moment just before it leaves the ground
        {
            const size_t first = m_legs[0].press < m_legs[1].press ? 0 : 1, last = m_moments.size() - 1;
            for (size_t k = 1; k <= last; ++k)
                if (m_moments[k - 1].down[first] && !m_moments[k % last].down[first]) { m_time = m_seconds * static_cast<double>(k) / static_cast<double>(last) - 0.12; break; }
        }
        m_will += std::clamp(m_wills - m_will, -1.8 * FRAME, 2.2 * FRAME);
    }
    const Follower::Moment &Follower::moving(double t) const
    {
        const auto last = static_cast<double>(m_moments.size() - 1);
        double u = t / m_seconds;
        u = m_loops ? u - std::floor(u) : std::clamp(u, 0.0, 1.0);
        return m_moments[static_cast<size_t>(std::lround(u * last))];
    }

    // The nearest one jumps by a frame or by none now and then, and a body that follows that shakes
    void Follower::between(double t, Moment &out) const
    {
        const auto last = static_cast<double>(m_moments.size() - 1);
        double u = t / m_seconds;
        u = (m_loops ? u - std::floor(u) : std::clamp(u, 0.0, 1.0)) * last;
        const auto i = std::min(static_cast<size_t>(u), m_moments.size() - 2);
        const Moment &a = m_moments[i], &b = m_moments[i + 1];
        out.turns.resize(a.turns.size());
        for (size_t p = 0; p < a.turns.size(); ++p) out.turns[p] = blend(a.turns[p], b.turns[p], u - static_cast<double>(i));
        if (m_still.empty() || m_will >= 1) return;
        const auto end = static_cast<double>(m_still.size() - 1);
        double v = (m_clock + t - m_time) / m_stillSeconds;
        v = (v - std::floor(v)) * end;
        const auto k = std::min(static_cast<size_t>(v), m_still.size() - 2);
        for (size_t p = 0; p < out.turns.size(); ++p) out.turns[p] = blend(blend(m_still[k].turns[p], m_still[k + 1].turns[p], v - static_cast<double>(k)), out.turns[p], m_will);
    }

    void Follower::fresh(double way, double time)
    {
        m_way = way, m_time = time, m_fallen = false, m_effort = 0, m_run = {}, m_veer = m_heeds = m_beat = m_held = 0, m_clock = m_unsteady = 0, m_wrong = m_wasLow = 0, m_catches = false, m_rig.drift = m_blows = {}, m_energy = 1, m_pain = m_spends = 0, m_aches = {}, m_fixes.clear(), m_paces = 1, m_late = 0, m_itches.clear(), m_leans = m_leansTo = m_tired = 0, m_fear = m_floats = 0, m_holds = {}, m_grips = {}, m_needs = 0, m_rig.grasps.clear();
        if (!m_still.empty()) m_will = m_wills;
        m_way = m_base = way - this->yawAt(m_time); // It faces that way now, wherever in the motion this is
    }
    // The moment of the motion that is most like how this body is and moves, and how far from it that is: in radians, more or less, for a limb that matters
    std::pair<double, double> Follower::nearest(const std::vector<Rig::Part> &pieces, double way) const
    {
        std::pair<double, double> best{0, 1e9};
        if (pieces.size() != m_partOf.size()) return best;
        const Quat home = back(about(Y, -way));
        const auto last = m_moments.size() - 1;
        std::vector<Quat> turns;
        for (size_t p = 0; p < m_partOf.size(); ++p) turns.push_back(straight(home * pieces[static_cast<size_t>(m_pieceOf[p])].turn * m_facing));
        const auto spin = [&](size_t p) { return turned(home, pieces[static_cast<size_t>(m_pieceOf[p])].spin); };
        for (size_t k = 0; k < last; k += 2)
        {
            const Moment &m = m_moments[k], &next = m_moments[std::min(k + 2, last)];
            double sum = 0, all = 0;
            for (const Leg &l : m_legs)
                for (const auto &[part, much] : {std::pair{l.thigh, 1.0}, std::pair{l.shin, 0.6}})
                {
                    if (part < 0) continue;
                    const auto p = static_cast<size_t>(part);
                    const Vec3 off = asVector(straight(turns[p] * back(m.turns[p]))), fast = spin(p) - asVector(straight(next.turns[p] * back(m.turns[p]))) * (1 / (2 * m_seconds / static_cast<double>(last)));
                    sum += much * (dot(off, off) + 0.01 * dot(fast, fast)), all += much;
                }
            if (const double far = std::sqrt(sum / std::max(all, 1e-9)); far < best.second) best = {m_seconds * static_cast<double>(k) / static_cast<double>(last), far};
        }
        return best;
    }
    void Follower::take(const std::vector<Rig::Part> &pieces, double way, double time, const std::vector<double> &press)
    {
        this->fresh(way, time);
        for (size_t p = 0; p < m_partOf.size(); ++p)
        {
            const Rig::Part &from = pieces[static_cast<size_t>(m_pieceOf[p])];
            Rig::Part &to = m_rig.parts[p];
            to.at = to.oldAt = from.at, to.turn = to.oldTurn = from.turn, to.speed = from.speed, to.spin = from.spin;
        }
        for (auto *corners : {&m_rig.feet, &m_rig.rest})
            for (Rig::Corner &c : *corners) c.press = c.pressed = 0, c.holds = false;
        for (size_t l = 0; l < m_legs.size(); ++l) m_legs[l].press = press[m_legs[l].side < 0 ? 0 : 1];
    }
    void Follower::give(std::vector<Rig::Part> &pieces, std::vector<double> &press) const
    {
        for (size_t p = 0; p < m_partOf.size(); ++p)
        {
            const Rig::Part &from = m_rig.parts[p];
            Rig::Part &to = pieces[static_cast<size_t>(m_pieceOf[p])];
            to.at = to.oldAt = from.at, to.turn = to.oldTurn = from.turn, to.speed = from.speed, to.spin = from.spin;
        }
        for (const Leg &l : m_legs) press[l.side < 0 ? 0 : 1] = l.press;
    }

    void Follower::place(double x, double z, double way, double when, bool moving)
    {
        this->fresh(way, when * m_seconds);
        const Moment &now = this->moment(m_time), &next = this->moment(m_time + 2 * FRAME);
        const bool moves = moving && (m_loops || m_time + 2 * FRAME <= m_seconds);
        const Quat facing = about(Y, -way);
        const Vec3 middle{x - turned(facing, now.at[0]).x, m_rig.ground(x, z), z - turned(facing, now.at[0]).z};
        for (size_t p = 0; p < m_rig.parts.size(); ++p)
        {
            Rig::Part &part = m_rig.parts[p];
            part.at = part.oldAt = middle + turned(facing, now.at[p] + (m_bare.empty() ? Vec3{} : turned(now.turns[p] * back(m_facing), part.center - m_bare[p].center)));
            // Pieces are turned from how they lie in their tree, which faces its own way
            part.turn = part.oldTurn = straight(facing * now.turns[p] * back(m_facing));
            part.speed = moves ? turned(facing, (next.at[p] - now.at[p]) * (1 / (2 * FRAME)) + now.goes) : Vec3{};
            part.spin = moves ? turned(facing, asVector(next.turns[p] * back(now.turns[p])) * (1 / (2 * FRAME))) : Vec3{};
        }
        for (auto *corners : {&m_rig.feet, &m_rig.rest})
            for (Rig::Corner &c : *corners) c.press = c.pressed = 0, c.holds = false;
        for (size_t l = 0; l < m_legs.size(); ++l) m_legs[l].press = now.down[l] ? 1.0 / static_cast<double>(m_legs.size()) : 0;
    }

    void Follower::push(Vec3 speed)
    {
        m_rig.push(m_chest, speed, 0);
        const double much = std::hypot(speed.x, speed.z), yield = m_practice.yield / 100.0;
        if (yield <= 0 || much < 1) return;
        // Where it leads is where it wants to be now, more or less, and it only comes back to what it did little by little
        const double hard = std::min(1.5, much / 8), run = yield * hard * (3 + 9 * m_practice.urge / 100.0);
        m_run = m_run + Vec3{speed.x, 0, speed.z} * (run / much);
        m_heeds = std::min(1.0, std::max(m_heeds, yield * hard)), m_held = 0.7;
        if (yield > 0.5) m_veer = wrapped(std::atan2(m_run.z, m_run.x) - m_way) * std::min(1.0, (yield - 0.5) * 2 * hard);
    }
    Vec3 Follower::at() const { return m_rig.parts[0].at; }
    double Follower::way() const
    {
        return yawOf(straight(m_rig.parts[0].turn * m_facing) * back(this->moment(m_time).turns[0]), m_way);
    }
    Rig::Pose Follower::pose(int piece) const
    {
        const Rig::Part &p = m_rig.parts[static_cast<size_t>(m_partOf[static_cast<size_t>(piece)])];
        return {p.at, p.turn};
    }

    Puppet::Floor Follower::floor() const
    {
        const Vec3 hips = m_rig.parts[0].at;
        const Quat out = back(m_facing * back(about(Y, -m_way)));
        return [this, hips, out, under = m_rig.ground(hips.x, hips.z)](double x, double z) -> std::pair<double, Material>
        {
            const Vec3 at = turned(out, Vec3{x, 0, z}) * m_scale + hips;
            const int square = static_cast<int>(std::floor(at.x / 6)) + static_cast<int>(std::floor(at.z / 6));
            return {(m_rig.ground(at.x, at.z) - under) / m_scale, m_field ? static_cast<Material>(m_field->made[m_field->at(at.x, at.z)]) : square & 1 ? Paper : Plate};
        };
    }

    std::vector<Rig::Pose> Follower::drawn(double half, double low) const
    {
        std::vector<Rig::Pose> out;
        Vec3 hips = m_rig.parts[0].at;
        low -= m_rig.ground(hips.x, hips.z) / m_scale;
        const Quat home = back(about(Y, -m_way));
        for (int p : m_partOf)
        {
            const Rig::Part &part = m_rig.parts[static_cast<size_t>(p)];
            out.push_back({turned(m_facing * home, (part.at - Vec3{hips.x, 0, hips.z}) * (1 / m_scale)) + Vec3{half, low, half}, straight(m_facing * home * part.turn)});
        }
        return out;
    }

    static constexpr double LEANS = 0.6; // How far the weight goes to one side at ease
    static constexpr double TOES = 1.4, GRIPS = 1, EASY = 0.3; // Feet go astray 40% less with them
    void Follower::step(const Knowledge &knows)
    {
        this->begin(knows);
        Rig::step({&m_rig}, {this->lies()}, m_posts, FRAME, 10);
        this->end();
    }
    void Follower::begin(const Knowledge &knows)
    {
        const FollowNetwork &network = knows.first;
        if (listens) listens->clear();
        this->willing();
        const double towards = m_way + this->yawAt(m_time) + m_veer;
        const Moment &want = this->moment(m_time), &soon = this->moment(m_time + 0.12), &aims = m_aims;
        this->between(m_time + LEAD, m_aims); // Muscles take a moment
        std::array<double, FollowNetwork::HABITS> habits;
        for (size_t i = 0; i < habits.size(); ++i)
        {
            double moved = network.habits[i];
            for (const Skill &s : knows.skills) moved += s.habits()[i];
            habits[i] = HABIT[i].first + HABIT[i].wide * moved;
        }
        std::array<double, 4> unsteadily{};
        if (!knows.skills.empty())
            for (size_t i = 0; i < 4; ++i)
            {
                double moved = 0;
                for (const Skill &s : knows.skills) moved += s.habits()[FollowNetwork::HABITS + i];
                unsteadily[i] = std::max(0.0, UNSTEADY[i].first + UNSTEADY[i].wide * moved);
            }
        m_clock += FRAME;
        m_rig.drift = {};
        if (m_sways > 0) // On a deck that tips, what pulls down pulls to the side as well
        {
            const double a = 0.24 * m_sways * (0.7 * std::sin(m_clock * 2.1 + m_waves[0]) + 0.3 * std::sin(m_clock * 1.3 + m_waves[1])), b = 0.24 * m_sways * (0.7 * std::sin(m_clock * 1.7 + m_waves[2]) + 0.3 * std::sin(m_clock * 2.6 + m_waves[3]));
            const double begins = std::min(1.0, m_clock);
            m_rig.drift = Vec3{std::sin(a), 0, std::sin(b)} * (m_rig.gravity * begins);
        }
        if (m_wind.x != 0 || m_wind.z != 0)
        {
            const double gust = 0.6 + 0.4 * std::sin(m_clock * 1.1 + m_waves[0]) * std::sin(m_clock * 2.7 + m_waves[2]);
            m_blows = m_wind * (gust * std::min(1.0, m_clock * 2));
            m_rig.drift = m_rig.drift + m_blows * m_rig.gravity;
        }
        // Dizzy: what it takes for upright is not, and turns slowly
        const Quat skewed = m_dizzy > 0 ? about(X, 0.2 * m_dizzy * std::sin(m_clock * 1.9 + m_waves[1])) * about(Z, 0.2 * m_dizzy * std::sin(m_clock * 1.4 + m_waves[3])) : Quat{};
        const auto habit = [&](size_t i) { return habits[i]; };
        const Quat facing = about(Y, -towards), home = back(facing);
        const auto turnOf = [&](int p) { return straight(m_rig.parts[static_cast<size_t>(p)].turn * m_facing); }; // As the motion counts them
        const auto wanted = [&](int p) { return skewed * facing * aims.turns[static_cast<size_t>(p)]; };

        const Vec3 middle = m_rig.center(), speed = turned(home, m_rig.speed()), spin = turned(home, m_rig.parts[static_cast<size_t>(m_chest)].spin);
        const Vec3 up = turned(home, turned(back(skewed) * turnOf(m_chest), Y)) - want.up, hipsUp = turned(home, turned(back(skewed) * turnOf(0), Y)) - turned(want.turns[0], Y);
        const Vec3 run = turned(home, m_run);
        const double pace_ = this->fast();
        const double on = this->ended() ? 0 : 1, goes = on * want.goes.x * (1 - 0.6 * m_heeds) + run.x, sides = on * want.goes.z * (1 - 0.6 * m_heeds) + run.z, urge = m_practice.urge / 100.0;
        const double low = want.low, held = 1 - low, weight_ = m_rig.mass() * GRAVITY;
        const double heading = wrapped(towards - this->way()), fast = speed.x - goes, aside = speed.z - sides;
        bool runs = length(m_run) > 2.5; // Then it needs to step, whatever the motion does
        const double ground = m_rig.ground(m_rig.parts[0].at.x, m_rig.parts[0].at.z), tall = m_rig.parts[0].at.y - ground - want.hips;
        const double sway = std::sqrt(std::max(4.0, middle.y - ground) / m_rig.gravity), legLong = m_tall;
        const double u = m_time / m_seconds, phase = m_loops ? 2 * PI * u : PI * std::min(1.0, u);

        if (help > 0)
        {
            // A hand on its back: turns it upright and carries a part of its speed
            Rig::Part &hips = m_rig.parts[0];
            const Vec3 off = asVector(wanted(0) * back(turnOf(0)));
            hips.spin = hips.spin + (off * 160 - hips.spin * 18) * (help * FRAME);
            Rig::Part &chest = m_rig.parts[static_cast<size_t>(m_chest)];
            chest.spin = chest.spin + (asVector(wanted(m_chest) * back(turnOf(m_chest))) * 160 - chest.spin * 18) * (help * FRAME);
            const Vec3 by = turned(facing, Vec3{-fast, 0, -aside}) * (help * 4 * FRAME) + Vec3{0, (m_hasLow ? std::clamp(-tall * 60 - m_rig.speed().y * 14, 0.0, 1.7 * m_rig.gravity) : std::clamp(-tall * 30, 0.0, 60.0)) * help * FRAME, 0}; // To get up takes more of it
            for (Rig::Part &p : m_rig.parts) p.speed = p.speed + by;
        }

        // Every joint aims for what the motion says, as seen from the part above it
        for (size_t p = 1; p < m_rig.parts.size(); ++p)
        {
            Rig::Joint &j = m_rig.joints[p];
            const auto a = static_cast<size_t>(j.above);
            j.aim = m_facing * back(aims.turns[a]) * aims.turns[p] * back(m_facing);
        }
        // From how it is counted to how the pieces lie, which is the same but for where the model faces
        const auto aim = [&](int p, Quat q) { m_rig.joints[static_cast<size_t>(p)].aim = straight(m_facing * this->within(p, q) * back(m_facing)); };
        const auto relative = [&](int p) { return back(aims.turns[static_cast<size_t>(m_rig.joints[static_cast<size_t>(p)].above)]) * aims.turns[static_cast<size_t>(p)]; };

        const size_t legs = m_legs.size();
        std::vector<Vec3> feet(legs);
        for (size_t l = 0; l < legs; ++l)
        {
            const Leg &leg = m_legs[l];
            const int last = leg.foot >= 0 ? leg.foot : leg.shin >= 0 ? leg.shin : leg.thigh;
            feet[l] = turned(home, m_rig.parts[static_cast<size_t>(last)].at - middle);
        }
        Vec3 tips; // Where it is about to fall, as seen from between its feet
        if (!knows.skills.empty() && legs)
        {
            Vec3 between, should;
            for (size_t l = 0; l < legs; ++l) between = between + feet[l] * (1 / static_cast<double>(legs)), should = should + want.feet[l] * (1 / static_cast<double>(legs));
            tips = Vec3{(should.x - between.x) * (pace_ > 1 ? 0 : 1) + fast * sway, 0, (should.z - between.z) * (pace_ > 1 ? 0 : 1) + aside * sway};
            const double off = std::clamp((length(tips) - 1) / 4, 0.0, 1.0);
            m_unsteady += (off - m_unsteady) * (off > m_unsteady ? 0.25 : 0.03); // Quickly there, and slowly gone
            // Someone who stands steps to where they fall, with the foot that is free to go there, until it is over
            m_unsteady *= held;
            const bool stands = low < 0.05 && pace_ < 1 && !runs && std::abs(m_turn) < 0.1 && std::all_of(want.down.begin(), want.down.end(), [](auto d) { return d != 0; });
            if (!stands) m_catches = false;
            else if (!m_catches && length(tips) > std::max(1.2, 4.5 - 3 * unsteadily[2]))
            {
                m_catches = true;
                // The leg that carries less goes first
                size_t light = 0;
                for (size_t l = 1; l < legs; ++l) if (m_legs[l].press < m_legs[light].press) light = l;
                m_beat = (m_legs[light].side > 0) != (m_legs[light].front > 0) ? 0.4 - PI : 0.4;
            }
            else if (m_catches && length(tips) < 0.9 && m_unsteady < 0.3) m_catches = false;
            runs = runs || m_catches;
        }
        double leanX = 0, leanZ = 0, tempo = 1;
        m_effort = 0;
        const double loose = habit(13), beats = m_still.empty() || runs ? 1 : std::min(1.0, m_will * 3); // Whoever stands has no beat
        for (size_t l = 0; l < legs; ++l)
        {
            const Leg &leg = m_legs[l];
            const double s = leg.side;
            Vec3 others, othersWant;
            double othersPress = 0, othersDown = 0;
            for (size_t k = 0; k < legs; ++k)
                if (k != l) others = others + feet[k], othersWant = othersWant + want.feet[k], othersPress += m_legs[k].press, othersDown += want.down[k];
            const double n = std::max<double>(1, static_cast<double>(legs) - 1);
            // Without a motion there is only a beat. One side has it when the other does not, and front legs when hind ones do not.
            const bool finds = (m_free && (this->fast() > 0 || std::abs(m_turn) > 0.1)) || runs;
            const double own = runs ? m_beat : phase, beat = finds && (leg.side > 0) != (leg.front > 0) ? own + PI : own, bold = m_free ? 1.8 : 1;
            const bool down = finds ? std::sin(beat) < 0.35 : want.down[l] != 0, downSoon = finds ? std::sin(beat + 0.12 / m_seconds * 2 * PI) < 0.35 : soon.down[l] != 0;
            const Vec3 off = feet[l] - want.feet[l] + Vec3{0, 0, m_leans * LEANS}, offOthers = (others - othersWant) * (1 / n);
            const std::array<double, FollowNetwork::SENSES> feels{up.x * 3, up.z * s * 3, hipsUp.x * 3, hipsUp.z * s * 3, spin.x * s / 3, spin.y * s / 3, spin.z / 3, fast / 10, aside * s / 8,
                                                             off.x / 4, off.z * s / 4, offOthers.x / 4, offOthers.z * s / 4, leg.press * 2 - 0.5, othersPress * 2 - 0.5,
                                                             down ? 1.0 : 0.0, downSoon ? 1.0 : 0.0, othersDown / n, std::sin(beat) * beats, std::cos(beat) * beats, std::sin(2 * beat) * beats, heading * 2 * s, tall / 3,
                                                             leg.front, speed.x / 15, s};
            std::array<double, Skill::MORE> more{};
            if (!knows.skills.empty())
            {
                // It sees how high the ground is where this foot might go: under it, and one, two and three short steps ahead of where it is going
                const Vec3 foot = m_rig.parts[static_cast<size_t>(leg.foot >= 0 ? leg.foot : leg.thigh)].at;
                const double pace = std::hypot(goes, sides), ax = pace > 1 ? goes / pace : 1, az = pace > 1 ? sides / pace : 0;
                const Vec3 along = turned(facing, Vec3{ax, 0, az});
                for (size_t k = 0; k < 4; ++k) more[k] = std::clamp((m_rig.ground(foot.x + along.x * 3.2 * static_cast<double>(k), foot.z + along.z * 3.2 * static_cast<double>(k)) - ground) / 2, -2.0, 2.0);
                more[4] = goes / 15, more[5] = sides * s / 10, more[6] = std::clamp(m_turn, -3.0, 3.0) * s, more[7] = m_heeds, more[8] = urge;
                // What it feels of all that pulls on it: the wind, something heavy in the hand on this side and in the other, and on its shoulders
                const Vec3 blows = turned(home, m_blows);
                more[9] = blows.x * 4, more[10] = blows.z * s * 4;
                more[11] = m_loads[s < 0 ? 0 : 1] * 5, more[12] = m_loads[s < 0 ? 1 : 0] * 5, more[13] = m_loads[2] * 4;
                // What its hands hold on to, on this side and on the other, and which leg is no good
                const size_t near = s < 0 ? 0 : 1, l_ = l & 1;
                more[14] = m_grips[near].has ? 1 : 0, more[15] = m_grips[near].load * 4, more[16] = m_grips[1 - near].load * 4, more[17] = m_weak[l_] * 2, more[18] = m_weak[1 - l_] * 2;
                // And what it wants: how much it goes, and how much more or less it is about to
                more[19] = m_still.empty() ? 0 : m_will, more[20] = m_still.empty() ? 0 : (m_wills - m_will) * 2;
            }
            std::array<double, 8> fix = knows.think(feels, more, listens);
            for (double &f : fix) f *= bold;
            for (double f : fix) m_effort += std::abs(f) / (8.0 * static_cast<double>(legs));
            // A foot that brushes the ground on its way ahead goes on, as long as there is another to stand on
            const bool brushes = leg.press > 0.06 && !down && !downSoon && othersPress > 0.3, carries = leg.press > 0.06 && !brushes;
            const double catchX = fast * sway, catchZ = aside * sway;

            const int above = m_rig.joints[static_cast<size_t>(leg.thigh)].above;
            const Quat over = turnOf(above), rel = relative(leg.thigh);
            Quat hip;
            double swing = 0.45 * fix[0], out = 0.35 * fix[1], turn = 0.35 * fix[2] * s;
            if (carries)
            {
                hip = blend(rel, back(wanted(above)) * turnOf(leg.thigh), std::clamp(habit(3), 0.0, 0.95));
                swing += habit(11) * catchX / legLong, out += habit(10) * s * catchZ / legLong, turn -= habit(9) * heading;
            }
            else
            {
                hip = blend(rel, back(over) * wanted(leg.thigh), std::clamp(habit(2), 0.0, 1.0));
                swing += habit(0) * catchX / legLong, out += habit(1) * s * catchZ / legLong, turn += 0.5 * habit(9) * heading;
            }
            out -= s * m_leans * LEANS / legLong;
            swing = std::clamp(swing, -0.9, 0.9), out = std::clamp(out, -0.6, 0.6);
            const Quat bend = facing * about(Y, -turn) * about(X, -s * out) * about(Z, swing) * home;
            aim(leg.thigh, low > 0 ? blend(back(over) * bend * over * hip, about(X, -s * 0.35 * fix[1]) * about(Z, 0.45 * fix[0]) * rel, low) : back(over) * bend * over * hip);
            const auto stiffly = [&](int p, double much) { m_rig.joints[static_cast<size_t>(p)].stiff = m_stiff[static_cast<size_t>(p)] * std::clamp(much, 0.15, 1.6); };
            for (int p : {leg.thigh, leg.shin, leg.foot})
                if (p >= 0) m_rig.joints[static_cast<size_t>(p)].drag = std::max(0.05, habit(carries ? 18 : 19)) * (p == leg.foot ? 0.6 : 1) * m_rig.mass() * GRAVITY;
            stiffly(leg.thigh, carries ? 1 : habit(14));
            if (leg.foot >= 0) stiffly(leg.foot, habit(16));
            if (carries && !down && downSoon) tempo += held * habit(17);
            if (!finds && !carries && want.down[l] && !this->moment(m_time - 0.12).down[l]) tempo -= held * habit(17);
            if (leg.shin >= 0)
            {
                stiffly(leg.shin, carries ? habit(15) : habit(14));
                // Knees and elbows only bend one way, which is about the axis that the motion bends them about
                const double more = 0.5 * fix[3] + held * (loose * 0.3 + (carries ? 0 : habit(8)) + (brushes ? 0.35 : 0) + 0.6 * unsteadily[1] * m_unsteady);
                aim(leg.shin, relative(leg.shin) * about(Z, (leg.front > 0 ? 1 : -1) * more));
            }
            if (leg.foot >= 0)
            {
                const Quat shin = turnOf(leg.shin);
                Quat sole = relative(leg.foot);
                const double ahead = middle.y > 0 ? (-off.x + catchX) / legLong : 0, aside = (-off.z + catchZ) / legLong;
                double toe = -0.4 * fix[4], edge = 0.3 * fix[5] * s;
                if (carries) toe += habit(4) * ahead, edge += habit(5) * aside;
                else sole = blend(sole, back(shin) * wanted(leg.foot), std::clamp(habit(12), 0.0, 1.0));
                const Quat press = facing * about(X, std::clamp(edge, -0.4, 0.4)) * about(Z, -std::clamp(toe, -0.6, 0.6)) * home;
                aim(leg.foot, low > 0 ? blend(back(shin) * press * shin * sole, relative(leg.foot) * about(Z, 0.4 * fix[4]), low) : back(shin) * press * shin * sole);
                // Toes push back where the weight goes ahead, and let go where it goes back, with the ankle. That is most of what it takes to stand
                // at ease. Beyond that it takes a step, and they would only push it over.
                if (leg.toes >= 0 && carries)
                {
                    const double eases = held * std::clamp((EASY - std::abs(toe)) / EASY * 2, 0.0, 1.0);
                    aim(leg.toes, relative(leg.toes) * about(Z, -eases * TOES * toe)), stiffly(leg.toes, 1 + eases * GRIPS * std::max(0.0, toe));
                }
            }
            leanX += fix[6] / static_cast<double>(legs), leanZ += fix[7] * s / static_cast<double>(legs);
        }
        if (m_chest && legs)
        {
            const int above = m_rig.joints[static_cast<size_t>(m_chest)].above;
            const Quat over = turnOf(above), 
                // Whoever is in a hurry falls to where they want to be: the head leads, and to turn, a shoulder does
                       lean = facing * about(Y, -0.6 * urge * std::clamp(heading, -1.0, 1.0)) * about(X, 0.3 * leanZ - 0.55 * urge * std::clamp(aside / 12, -1.0, 1.0)) * about(Z, 0.4 * leanX + habit(7) * fast / 20 + 0.55 * urge * std::clamp(fast / 12, -1.0, 1.0)) * home;
            aim(m_chest, blend(relative(m_chest), back(over) * lean * wanted(m_chest), std::clamp(habit(6), 0.0, 1.0) * (1 - 0.6 * low)));
            if (m_head && urge > 0)
            {
                const Quat neck = turnOf(m_rig.joints[static_cast<size_t>(m_head)].above), to = facing * about(Y, -0.8 * urge * std::clamp(heading, -1.2, 1.2)) * about(X, -0.4 * urge * std::clamp(aside / 12, -1.0, 1.0)) * about(Z, 0.4 * urge * std::clamp(fast / 12, -1.0, 1.0)) * home;
                aim(m_head, blend(relative(m_head), back(neck) * to * wanted(m_head), 0.7));
            }
        }

        if (m_unsteady > 0.02) // Spread out, it is harder to tip over
            for (int arm : m_arms)
            {
                const double s = m_sides[static_cast<size_t>(arm)], out = m_unsteady * (1.1 * unsteadily[0] + unsteadily[3] * std::clamp(-tips.z * s / 3, -1.0, 1.0));
                aim(arm, about(X, -s * std::clamp(out, 0.0, 1.7)) * relative(arm));
            }
        // Down there, arms carry weight as well, and everybody puts more into it
        for (size_t p = 1; p < m_rig.joints.size(); ++p)
        {
            Rig::Joint &j = m_rig.joints[p];
            const double more = 1 + low * (m_strong[p] < 3 * weight_ ? 2.2 : 0.4);
            j.strong = m_strong[p] * more;
            if (low > 0) j.stiff = m_stiff[p] * more;
            else if (m_wasLow > 0) j.stiff = m_stiff[p];
        }
        m_wasLow = low;
        this->fidget(low < 0.05 && pace_ < 1 && !runs && std::abs(m_turn) < 0.1 && std::all_of(want.down.begin(), want.down.end(), [](auto d) { return d != 0; }));
        this->fear(want, low, m_free);
        if (legs == 2)
            for (size_t l = 0; l < 2; ++l)
                if (m_weak[l] > 0)
                    for (int p : {m_legs[l].thigh, m_legs[l].shin, m_legs[l].foot, m_legs[l].toes})
                        if (p > 0) m_rig.joints[static_cast<size_t>(p)].strong *= 1 - 0.65 * m_weak[l], m_rig.joints[static_cast<size_t>(p)].stiff *= 1 - 0.4 * m_weak[l];
        this->soften(aims);
        this->resist(aims);
        this->giving();
        m_tempo = std::clamp(tempo, 0.4, 1.8);
    }
    void Follower::end()
    {
        this->feel();
        m_time += FRAME * m_tempo;
        m_beat += FRAME * 2 * PI / (length(m_run) > 9 ? 0.7 : 0.9);
        if (m_held > 0) m_held -= FRAME;
        else if (m_heeds > 0)
        {
            const double keeps = std::exp(-FRAME / 0.9);
            m_run = m_run * keeps, m_veer *= keeps, m_heeds *= keeps;
            if (m_heeds < 0.02) m_run = {}, m_veer = m_heeds = 0;
        }
        const double weight = m_rig.mass() * m_rig.gravity;
        for (Leg &leg : m_legs)
        {
            double press = 0;
            for (int c : leg.corners) press += m_rig.feet[static_cast<size_t>(c)].press;
            leg.press += (std::min(2.0, press / weight) - leg.press) * 0.5;
        }
        if (!m_legs.empty())
        {
            const Moment &now = this->moment(m_time);
            const Vec3 stands = turned(back(about(Y, -this->way())), turned(straight(m_rig.parts[static_cast<size_t>(m_chest)].turn * m_facing), Y));
            const double high = m_rig.parts[0].at.y - m_rig.ground(m_rig.parts[0].at.x, m_rig.parts[0].at.z);
            // Fallen is whoever is down when they should be up. On the way up or down there is a little time to make up for it.
            const bool wrong = dot(stands, now.up) < 0.45 - 0.45 * now.low || high < 0.6 * std::min(now.hips, m_tall) - 1.5 * now.low;
            const bool stretch = m_hasLow;
            m_wrong = wrong ? m_wrong + FRAME : 0;
            m_fallen = m_fallen || (wrong && (!stretch || m_wrong > 0.5));
        }
    }

    void Follower::sways(double much, double dizzy, uint32_t seed)
    {
        m_sways = much, m_dizzy = dizzy;
        std::mt19937 random{seed * 97u + 5u};
        for (double &w : m_waves) w = 2 * PI * static_cast<double>(random() % 1000) / 1000;
    }
    static std::array<double, 3> bent(Quat q, double side) // Swing, lean away from the middle, twist
    {
        const Vec3 v = asVector(q);
        return {v.z, -v.x * side, v.y * side};
    }
    Quat Follower::within(int part, Quat bend) const
    {
        const Range &r = m_ranges[static_cast<size_t>(part)];
        if (!r.known) return bend;
        const double side = m_sides[static_cast<size_t>(part)];
        auto b = bent(bend, side);
        bool out = false;
        for (size_t a = 0; a < 3; ++a)
        {
            const double v = std::clamp(b[a], r.most[2 * a], r.most[2 * a + 1]);
            out |= v != b[a], b[a] = v;
        }
        if (!out) return bend;
        const Vec3 v{-b[1] * side, b[2] * side, b[0]};
        const double angle = length(v);
        return angle < 1e-9 ? Quat{} : about(v * (1 / angle), angle);
    }
    // What every joint has to turn with, so that everything beyond it moves as it does: its weight, how it is sped up, and what the ground
    // gives back, which is shared by whatever touches it, more by what is under the middle. Then what that takes, as the rig counts it.
    void Follower::measure(const std::vector<std::vector<char>> &touches)
    {
        const int last = static_cast<int>(m_moments.size()) - 1, many = static_cast<int>(m_rig.parts.size());
        const double each = m_seconds / last;
        const int wide = std::max(1, static_cast<int>(std::lround(0.05 / each))); // Recordings shake
        const auto at = [&](int s) -> const Moment & { return m_moments[static_cast<size_t>(m_loops ? ((s % last) + last) % last : std::clamp(s, 0, last))]; };
        std::vector<Vec3> force(static_cast<size_t>(many)), turn(static_cast<size_t>(many));
        double sum = 0;
        const double weight = m_rig.mass() * GRAVITY, dt = wide * each;
        for (int s = 0; s < last; ++s)
        {
            const Moment &now = at(s), &before = at(s - wide), &after = at(s + wide);
            Vec3 all;
            for (int p = 0; p < many; ++p)
            {
                const auto i = static_cast<size_t>(p);
                const Rig::Part &part = m_rig.parts[i];
                const Vec3 speeds = (after.at[i] + before.at[i] - now.at[i] * 2) * (1 / (dt * dt)) + (after.goes - before.goes) * (1 / (2 * dt));
                force[i] = (speeds + Vec3{0, GRAVITY, 0}) * (1 / part.lighter), all = all + force[i];
                const Vec3 a = asVector(now.turns[i] * back(before.turns[i])) * (1 / dt), b = asVector(after.turns[i] * back(now.turns[i])) * (1 / dt);
                turn[i] = (b - a) * ((part.inertia[0] + part.inertia[1] + part.inertia[2]) / 3 / dt);
            }
            std::vector<double> share(static_cast<size_t>(many), 0);
            double shares = 0;
            for (int p = 0; p < many; ++p)
                if (touches[static_cast<size_t>(m_loops ? s % last : s)][static_cast<size_t>(p)]) { const Vec3 d = now.at[static_cast<size_t>(p)] - now.middle; shares += share[static_cast<size_t>(p)] = 1 / (0.05 * m_tall * m_tall + d.x * d.x + d.z * d.z); }
            // From the ends inwards: what each joint holds is what the part beyond it needs, and what that holds in turn. As a force, and as a turn about 0.
            std::vector<Vec3> pulls(static_cast<size_t>(many)), twists(static_cast<size_t>(many));
            for (int p = many; p-- > 1;)
            {
                const auto i = static_cast<size_t>(p);
                const Vec3 gives = shares > 0 ? all * (share[i] / shares) : Vec3{}, foot{now.at[i].x, 0, now.at[i].z};
                pulls[i] = pulls[i] + force[i] - gives, twists[i] = twists[i] + cross(now.at[i], force[i]) + turn[i] - cross(foot, gives);
                const Rig::Joint &j = m_rig.joints[i];
                const Vec3 joint = now.at[i] + turned(now.turns[i] * back(m_facing), j.self - m_rig.parts[i].center), torque = twists[i] - cross(joint, pulls[i]);
                const auto a = static_cast<size_t>(j.above);
                pulls[a] = pulls[a] + pulls[i], twists[a] = twists[a] + twists[i];
                const Quat was = back(before.turns[a]) * before.turns[i], is = back(after.turns[a]) * after.turns[i];
                const Vec3 spin = turned(now.turns[a], asVector(is * back(was))) * (1 / (2 * dt));
                const double hard = std::min(length(torque), j.strong), does = hard > 1e-9 ? dot(torque, spin) / length(torque) * hard : 0;
                sum += std::max(does, -Rig::SLOWS * does) + Rig::HOLDS * hard;
            }
        }
        m_takes = sum / last / (weight * m_tall);
    }
    double Follower::bends(const std::function<Quat(int)> &turnOf) const
    {
        double sum = 0;
        for (size_t p = 1; p < m_ranges.size(); ++p)
        {
            const Range &r = m_ranges[p];
            if (!r.known) continue;
            const auto above = static_cast<size_t>(m_rig.joints[p].above);
            const auto b = bent(back(turnOf(static_cast<int>(above))) * turnOf(static_cast<int>(p)), m_sides[p]);
            for (size_t a = 0; a < 3; ++a) // Nothing at the end of what is comfortable, and all of it where the joint ends
            {
                const double over = b[a] > r.easy[2 * a + 1] ? (b[a] - r.easy[2 * a + 1]) / (r.most[2 * a + 1] - r.easy[2 * a + 1]) : b[a] < r.easy[2 * a] ? (r.easy[2 * a] - b[a]) / (r.easy[2 * a] - r.most[2 * a]) : 0;
                sum += std::min(2.0, over * over);
            }
        }
        return sum / 4;
    }
    double Follower::hurts() const { return std::min(1.0, this->bends([&](int p) { return straight(m_rig.parts[static_cast<size_t>(p)].turn * m_facing); })); }
    void Follower::feel()
    {
        const double weight = m_rig.mass() * GRAVITY;
        static constexpr double SAVES = 3; // Seconds of it, or of a slow walk. Whoever stands can still take a few steps when shoved.
        m_spends = m_rig.spent / FRAME / (weight * m_tall);
        double rubbed = 0, lands = 0;
        for (const auto *corners : {&m_rig.feet, &m_rig.rest})
            for (const Rig::Corner &c : *corners)
                rubbed += c.rubbed * (c.skin < 1 ? 1 : 0.08), lands += c.skin < 1 ? c.press : 0; // Soles feel less
        // How fast it is, on the whole, next to how fast it should be. Steps come as often as the motion has them, so whoever is slow takes small ones.
        const Moment &now = this->moment(m_time);
        const double pace = std::hypot(now.goes.x, now.goes.z);
        if (pace > 3 && m_heeds <= 0 && !this->ended())
        {
            const Vec3 v = turned(back(about(Y, -(m_way + this->yawAt(m_time) + m_veer))), m_rig.speed());
            m_paces += ((v.x * now.goes.x + v.z * now.goes.z) / (pace * pace) - m_paces) * 0.025;
        }
        else m_paces += (1 - m_paces) * 0.025;
        m_late = m_practice.pace < 100 && std::abs(m_paces - 1) > m_practice.pace * 0.04 * m_spare ? m_late + FRAME : 0;
        // The motion's own way is not held against it: whoever wants a split gets one
        m_aches = {std::max(0.0, this->hurts() - std::min(1.0, this->moment(m_time).bends) - 0.05), rubbed / FRAME / (weight * m_tall), std::max(0.0, lands / weight - 1.2)};
        if (m_legs.size() == 2) for (size_t l = 0; l < 2; ++l) m_aches[0] += 0.5 * m_weak[l] * std::max(0.0, m_legs[l].press - 0.45);
        if (m_practice.pain < 100)
            m_pain = std::clamp(m_pain + FRAME * ((0.9 * m_aches[0] + 4 * m_aches[1] + 1.5 * m_aches[2]) / (m_practice.pain / 50.0 * m_spare) - 0.15), 0.0, 1.0);
        if (const double needs = this->needs(); m_practice.energy < 400) // As much comes in as it may spend, and some of it can be saved for when it is needed
            m_energy = std::clamp(m_energy + FRAME * (needs * m_practice.energy / 100.0 * m_spare - m_spends) / (std::max(needs, 1.5) * SAVES), 0.0, 1.0);
    }
    double Follower::needs() const { return (0.3 + 2.6 * m_takes) * std::max(0.6, m_rig.gravity / GRAVITY) * (1 + m_loads[0] + m_loads[1] + m_loads[2]); }
    // What is decided from one frame to the next, as which foot carries, must not jerk at the joints: a muscle takes a while to do something else.
    // The motion itself is known in advance, so that is not late.
    // An arm that bumps into something goes limp for a moment, or the wall would push all of the body by it
    void Follower::giving()
    {
        if (!m_rig.walled) { m_gives.clear(); return; }
        m_gives.resize(m_rig.parts.size());
        for (const int arm : m_arms)
        {
            bool hit = false;
            for (size_t p = 1; p < m_rig.parts.size(); ++p)
                if ((static_cast<int>(p) == arm || m_rig.joints[p].above == arm || (m_rig.joints[p].above && m_rig.joints[static_cast<size_t>(m_rig.joints[p].above)].above == arm)) && p < m_rig.hits.size()) hit = hit || m_rig.hits[p] > 0;
            double &gives = m_gives[static_cast<size_t>(arm)];
            gives = hit ? 1 : std::max(0.0, gives - FRAME / 0.4);
            if (gives <= 0) continue;
            for (size_t p = 1; p < m_rig.parts.size(); ++p)
                if (static_cast<int>(p) == arm || m_rig.joints[p].above == arm)
                    m_rig.joints[p].strong *= 1 - 0.93 * gives, m_rig.joints[p].stiff *= 1 - 0.85 * gives;
        }
    }
    void Follower::soften(const Moment &aims)
    {
        static constexpr double SOON = 0.5; // Of the rest of the way in each frame
        const bool fresh = m_fixes.size() != m_rig.joints.size();
        if (fresh) m_fixes.assign(m_rig.joints.size(), {}), m_firm.assign(m_rig.joints.size(), 0);
        for (size_t p = 1; p < m_rig.joints.size(); ++p)
        {
            Rig::Joint &j = m_rig.joints[p];
            const Quat shown = m_facing * back(aims.turns[static_cast<size_t>(j.above)]) * aims.turns[p] * back(m_facing), fix = straight(j.aim * back(shown));
            m_fixes[p] = fresh ? fix : blend(m_fixes[p], fix, SOON), j.aim = straight(m_fixes[p] * shown);
            m_firm[p] = fresh ? j.stiff : m_firm[p] + (j.stiff - m_firm[p]) * SOON, j.stiff = m_firm[p];
        }
    }
    static constexpr double PACES = 0.15; // How far beyond that is only half as good, more or less
    double Follower::strays() const { return m_practice.pace >= 100 ? 0 : std::max(0.0, std::abs(m_paces - 1) - m_practice.pace / 100.0); }
    // Whoever is unsteady, dizzy or hurt, and has a wall within reach, puts a hand on it
    void Follower::steady(double low)
    {
        // It is felt in how fast the weight goes where it shouldn't, long before anything tips
        const Moment &now = this->moment(m_time);
        const Vec3 off = turned(back(about(Y, -this->way())), m_rig.speed()) - now.goes;
        const double sways = std::clamp((std::hypot(off.x, off.z) * std::sqrt(m_tall / m_rig.gravity) - 1.2) / 1.2, 0.0, 1.0) * (std::hypot(now.goes.x, now.goes.z) > 3 ? 0.5 : 1);
        // Not on the way, though: an arm that goes for a wall at every step only trips whoever walks
        const double wants = m_rig.solid && m_still.empty() && std::hypot(now.goes.x, now.goes.z) < 3 && !(m_hasLow && now.low > 0) ? (1 - low) * std::clamp(std::max({m_fear * 1.5, m_unsteady - 0.15, sways, m_dizzy * 1.5, m_weak[0], m_weak[1], m_pain - 0.3}), 0.0, 1.0) : 0;
        m_needs += (wants - m_needs) * (wants > m_needs ? 0.3 : 0.008); // It lets go a while after it feels better
        const double needs = m_needs;
        const bool goes = std::hypot(now.goes.x, now.goes.z) > 3;
        for (size_t h = 0; h < 2; ++h) m_grips[h].load = 0;
        for (const Rig::Grasp &g : m_rig.grasps) m_grips[static_cast<size_t>(m_sides[static_cast<size_t>(g.part)] > 0)].load += g.load / FRAME / (m_rig.mass() * m_rig.gravity);
        m_rig.grasps.clear();
        if (needs < 0.05 && m_holds[0] < 0.02 && m_holds[1] < 0.02) { m_grips[0].has = m_grips[1].has = false; return; }
        const Quat chest = straight(m_rig.parts[static_cast<size_t>(m_chest)].turn * m_facing), out = about(Y, -this->way());
        for (int arm : m_arms)
        {
            const double s = m_sides[static_cast<size_t>(arm)];
            const auto which = static_cast<size_t>(s > 0);
            double &holds = m_holds[which];
            Hand &hand = m_grips[which];
            const Rig::Joint &j = m_rig.joints[static_cast<size_t>(arm)];
            const Rig::Part &on = m_rig.parts[static_cast<size_t>(j.above)];
            const Vec3 shoulder = on.at + turned(on.turn, j.on - on.center);
            const auto beyond = [&](int of) { for (size_t p = 1; p < m_rig.joints.size(); ++p) if (m_rig.joints[p].above == of) return static_cast<int>(p); return 0; };
            const int fore = beyond(arm), last = fore ? fore : arm, palm = fore ? beyond(fore) : 0;
            const double upper = fore ? length(m_rig.joints[static_cast<size_t>(fore)].on - j.self) : 0.3 * m_tall;
            const Rig::Part &end = m_rig.parts[static_cast<size_t>(palm ? palm : last)];
            const Vec3 self = palm ? end.center : end.center * 2 - m_rig.joints[static_cast<size_t>(last)].self, at = end.at + turned(end.turn, self - end.center);
            const double lower = std::max(1.0, length(at - (m_rig.parts[static_cast<size_t>(last)].at + turned(m_rig.parts[static_cast<size_t>(last)].turn, m_rig.joints[static_cast<size_t>(last)].self - m_rig.parts[static_cast<size_t>(last)].center)))), reach = fore ? (upper + lower) * 0.97 : upper;
            hand.waits = std::max(0.0, hand.waits - FRAME);
            if (hand.has && (needs < 0.05 || length(hand.on - at) > 2.5 || length(hand.on - shoulder) > reach * 1.2)) hand.has = false, hand.waits = 0.25; // Lets go, or it is torn off
            if (hand.has && goes) hand.on = at + hand.out * dot(hand.on - at, hand.out); // Whoever walks lets it slide along
            if (hand.has && !m_rig.solid(hand.on - hand.out * 1.6)) hand.has = false; // It ends there
            bool found = hand.has;
            if (!found && needs > 0.05 && hand.waits <= 0)
            {
                double best = 1e9;
                for (const Vec3 &flat : {Vec3{0, 0, s}, Vec3{0.7, 0, 0.7 * s}, Vec3{1, 0, 0.15 * s}, Vec3{-0.4, 0, 0.9 * s}})
                    for (const double sinks : {0.3, 0.7, 1.2, 2.0})
                    {
                        const Vec3 to = flat - Vec3{0, sinks, 0}, way = turned(out, to * (1 / length(to)));
                        for (double far = 0.4 * upper; far < reach; far += 0.5)
                        {
                            const Vec3 spot = shoulder + way * far;
                            if (!m_rig.solid(spot)) continue;
                            const Vec3 level = turned(out, flat * (1 / length(flat)));
                            if (const double costs = std::abs(far - 0.75 * reach) + 1.5 * std::abs(sinks - 0.7); costs < best)
                            {
                                best = costs, found = true, hand.on = shoulder + way * (far - 0.4), hand.out = level * -1;
                                double most = -1;
                                for (const Vec3 &side : {X, Z, X * -1, Z * -1}) if (m_rig.solid(hand.on + side * 1.2) && dot(side, level) > most) most = dot(side, level), hand.out = side * -1;
                                const Vec3 from = turned(back(out), hand.on - shoulder);
                                hand.there = from * (std::clamp(length(from), 0.5 * reach, 0.9 * reach) / length(from));
                            }
                            break;
                        }
                    }
                // Wherever it touches is where it holds on
                if (found)
                    for (const Vec3 &side : {hand.out * -1, Vec3{0, -1, 0}})
                        if (m_rig.solid(at + side * 1.4))
                        {
                            hand.has = true, hand.on = at;
                            if (side.y < 0) hand.out = Y;
                            const Vec3 from = turned(back(out), at - shoulder);
                            hand.there = from * (std::clamp(length(from), 0.5 * reach, 0.9 * reach) / length(from));
                            break;
                        }
            }
            holds += ((found ? std::min(1.0, 0.3 + needs) : 0) - holds) * (found ? 0.15 : 0.06);
            if (holds < 0.02) continue;
            if (hand.has) m_rig.grasps.push_back({palm ? palm : last, self, hand.on, hand.out, 0.6 * m_rig.mass() * m_rig.gravity, goes ? 0.15 : 0.8});
            // The shoulder and the elbow, so that the hand gets there: a triangle with two sides that are known. Once it holds, they keep the body where it was from there.
            const Vec3 to = turned(back(chest), hand.has ? turned(out, hand.there) : hand.on - shoulder);
            const double far = std::clamp(length(to), std::abs(upper - lower) + 0.5, reach), bend = fore ? std::acos(std::clamp((upper * upper + far * far - lower * lower) / (2 * upper * far), -1.0, 1.0)) : 0,
                         elbow = PI - std::acos(std::clamp((upper * upper + lower * lower - far * far) / (2 * upper * lower), -1.0, 1.0));
            const Vec3 way = to * (1 / std::max(1e-6, length(to))), down{0, -1, 0}, axis = cross(down, way);
            const double sine = length(axis), angle = std::atan2(sine, dot(down, way));
            const Quat point = (sine > 1e-6 ? about(axis * (1 / sine), angle) : Quat{}) * about(Z, -bend);
            const auto set = [&](int p, Quat q) { Rig::Joint &k = m_rig.joints[static_cast<size_t>(p)]; k.aim = blend(k.aim, straight(m_facing * this->within(p, q) * back(m_facing)), holds), k.stiff = m_stiff[static_cast<size_t>(p)] * (1 + (hand.has ? 4 * holds : 0)), k.strong = m_strong[static_cast<size_t>(p)] * (1 + (hand.has ? 3 * holds : 0)); };
            set(arm, point);
            if (fore) set(fore, about(Z, elbow));
        }
    }
    // What it feels like to fall: up is not where it should be, or nothing carries it any more. Then the arms go up and out to where it falls, to hold on to something
    // or to land on. Whoever is lying down has nothing to fear, and whoever jumps knows that they fly.
    void Follower::fear(const Moment &want, double low, bool flies)
    {
        double carried = 0;
        for (const auto *corners : {&m_rig.feet, &m_rig.rest}) for (const Rig::Corner &c : *corners) carried += c.press;
        const bool light = carried < 0.15 * m_rig.mass() * m_rig.gravity && !flies && std::any_of(want.down.begin(), want.down.end(), [](auto d) { return d != 0; });
        m_floats = light ? m_floats + FRAME : 0;
        const Vec3 up = turned(back(about(Y, -this->way())), turned(straight(m_rig.parts[static_cast<size_t>(m_chest)].turn * m_facing), Y)) - want.up;
        const double tips = std::hypot(up.x, up.z), scared = (1 - low) * std::max(std::clamp((tips - 0.3) / 0.35, 0.0, 1.0), std::clamp((m_floats - 0.08) / 0.12, 0.0, 1.0));
        m_fear += (scared - m_fear) * (scared > m_fear ? 0.35 : 0.04); // At once, and it takes a while to calm down
        if (scared > 0.02 && tips > 0.05) m_tips = up * (1 / tips);
        this->steady(low);
        if (m_fear < 0.02) return;
        static constexpr double FIRM = 3; // Fear lends strength
        if (m_head) // Away from the ground
        {
            Rig::Joint &j = m_rig.joints[static_cast<size_t>(m_head)];
            j.aim = blend(j.aim, straight(m_facing * this->within(m_head, about(X, -0.6 * m_tips.z) * about(Z, 0.8 * m_tips.x)) * back(m_facing)), m_fear);
            j.stiff = m_stiff[static_cast<size_t>(m_head)] * (1 + 2 * m_fear), j.strong = m_strong[static_cast<size_t>(m_head)] * (1 + 2 * m_fear);
        }
        for (int arm : m_arms)
        {
            if (m_holds[static_cast<size_t>(m_sides[static_cast<size_t>(arm)] > 0)] > 0.1) continue; // That one has something to hold on to
            const double s = m_sides[static_cast<size_t>(arm)], towards = m_tips.z * s; // Whether it falls to the side of this arm
            // As people do: ahead of them if they fall ahead, out and back if they fall back, and the arm on that side further
            const double swing = m_fear * (m_tips.x > 0 ? 1.25 * m_tips.x : 0.5 * m_tips.x), out = m_fear * (0.45 + 0.75 * std::max(0.0, towards) + 0.3 * std::max(0.0, -m_tips.x));
            const auto set = [&](int p, Quat q, double much) { Rig::Joint &j = m_rig.joints[static_cast<size_t>(p)]; j.aim = blend(j.aim, straight(m_facing * this->within(p, q) * back(m_facing)), much), j.stiff = m_stiff[static_cast<size_t>(p)] * (1 + FIRM * much), j.strong = m_strong[static_cast<size_t>(p)] * (1 + FIRM * much); };
            set(arm, about(X, -s * out) * about(Z, swing), m_fear);
            for (size_t p = 1; p < m_rig.joints.size(); ++p) if (m_rig.joints[p].above == arm) { set(static_cast<int>(p), about(Z, 0.35), 0.8 * m_fear); break; } // Not quite straight, so that they give
        }
    }
    // Nobody stands like a statue. A joint that isn't used gets stiff, and then it wants to be somewhere else. So does the weight, on the leg that has carried it for long.
    // To keep the balance meanwhile is up to the network.
    void Follower::fidget(bool stands)
    {
        const double much = m_practice.fidget / 40.0;
        if (much <= 0 || m_legs.size() != 2) return;
        const auto any = [&] { m_itch = m_itch * 1664525u + 1013904223u; return static_cast<double>(m_itch >> 8 & 0xffff) / 65535; };
        if (m_itches.empty())
        {
            m_itch = static_cast<uint32_t>(std::abs(m_rig.parts[0].at.x * 977 + m_rig.parts[0].at.z * 353 + m_time * 7919)) * 2 + 1;
            m_itches.resize(m_rig.parts.size());
            for (Itch &i : m_itches) i.stiff = any();
            m_tired = any();
        }
        const auto go = [&](double &at, double to, double fast) { at += (to - at) * fast * FRAME; };
        for (size_t p = 1; p < m_itches.size(); ++p)
        {
            const Range &r = m_ranges[p];
            if (!r.known || std::any_of(m_legs.begin(), m_legs.end(), [&](const Leg &l) { return static_cast<int>(p) == l.thigh || static_cast<int>(p) == l.shin || static_cast<int>(p) == l.foot || static_cast<int>(p) == l.toes; })) continue;
            Itch &i = m_itches[p];
            const double moves = length(m_rig.parts[p].spin - m_rig.parts[static_cast<size_t>(m_rig.joints[p].above)].spin);
            i.stiff = std::max(0.0, i.stiff + FRAME * (much / 6 - 0.15 * std::min(2.0, moves)));
            if (!stands) i.to = {};
            else if (i.stiff > 1) // Somewhere else within what is comfortable, and often back to where it was
            {
                const auto some = [&](size_t a) { return (any() - 0.5) * 0.3 * std::min(0.9, r.easy[2 * a + 1] - r.easy[2 * a]) * std::min(1.5, much); };
                i.stiff = 0, i.to = any() < 0.3 ? Vec3{} : Vec3{some(1), some(2), some(0)};
            }
            go(i.at.x, i.to.x, 2.2), go(i.at.y, i.to.y, 2.2), go(i.at.z, i.to.z, 2.2);
            const double far = length(i.at);
            if (far > 1e-4) m_rig.joints[p].aim = straight(m_rig.joints[p].aim * m_facing * about(i.at * (1 / far), far) * back(m_facing));
        }
        m_tired += FRAME * much * std::abs(m_legs[0].press - m_legs[1].press + 0.4) / 5;
        if (!stands) m_leansTo = 0;
        else if (m_tired > 1) m_tired = 0, m_leansTo = m_leansTo == 0 ? (any() < 0.5 ? -1 : 1) * (0.5 + 0.5 * any()) : any() < 0.4 ? 0 : -m_leansTo;
        go(m_leans, m_leansTo * std::min(1.5, much), 0.7);
    }
    // Past what is comfortable a joint gets stiff, and gives way less the further it goes. That is how the body is made, and not something it learns.
    void Follower::resist(const Moment &aims)
    {
        for (size_t p = 1; p < m_ranges.size(); ++p)
        {
            const Range &r = m_ranges[p];
            if (!r.known) continue;
            Rig::Joint &j = m_rig.joints[p];
            const auto above = static_cast<size_t>(j.above);
            const Quat home = m_facing;
            const double side = m_sides[p];
            const auto is = bent(back(straight(m_rig.parts[above].turn * home)) * straight(m_rig.parts[p].turn * home), side), shown = bent(back(aims.turns[above]) * aims.turns[p], side);
            auto to = bent(straight(back(home) * j.aim * home), side);
            double most = 0;
            bool moved = false;
            j.home = home, j.firm = PERSON_FIRM * m_strong[p];
            for (size_t a = 0; a < 3; ++a)
            {
                const double low = std::min(r.easy[2 * a], shown[a]), high = std::max(r.easy[2 * a + 1], shown[a]); // As far as it is shown is fine
                const double over = is[a] > high ? (is[a] - high) / std::max(0.05, r.most[2 * a + 1] - high) : is[a] < low ? (low - is[a]) / std::max(0.05, low - r.most[2 * a]) : 0;
                most = std::max(most, std::min(over, 1.5));
                const double from = low, till = high, had = std::min(r.can[2 * a], low), has = std::max(r.can[2 * a + 1], high), least = std::min(r.most[2 * a], had - 0.05), end = std::max(r.most[2 * a + 1], has + 0.05);
                const size_t at = a == 0 ? 0 : a == 1 ? 2 : 4; // Swing about z, leaning about x, twist about y
                const bool turns = (a == 1 && side > 0) || (a == 2 && side < 0);
                j.most[at] = turns ? -end : least, j.most[at + 1] = turns ? -least : end;
                j.can[at] = turns ? -has : had, j.can[at + 1] = turns ? -had : has;
                j.soft[at] = turns ? -till : from, j.soft[at + 1] = turns ? -from : till;
                // Aims beyond that are taken back by half, and by more the more it hurts already
                const double keeps = 0.5 * (1 - std::min(1.0, over)), v = to[a] > high ? high + (to[a] - high) * keeps : to[a] < low ? low - (low - to[a]) * keeps : to[a];
                moved |= v != to[a], to[a] = v;
            }
            if (moved)
            {
                const Vec3 v{-to[1] * side, to[2] * side, to[0]};
                const double angle = length(v);
                j.aim = straight(home * (angle < 1e-9 ? Quat{} : about(v * (1 / angle), angle)) * back(home));
            }
            m_rig.joints[p].slow = 1 + 5 * most * most;
        }
    }

    double Follower::off() const
    {
        const Moment &want = this->moment(m_time);
        const Quat facing = about(Y, -this->way());
        double sum = 0, all = 0;
        for (size_t p = 0; p < m_rig.parts.size(); ++p)
            sum += m_matters[p] * apart(straight(m_rig.parts[p].turn * m_facing), facing * want.turns[p]), all += m_matters[p];
        return sum / all / DEGREE;
    }

    double Follower::well() const
    {
        const Moment &want = this->moment(m_time);
        const double towards = m_way + this->yawAt(m_time) + m_veer, keeps = 1 - m_heeds; // Whoever goes with a push need not do the motion at the time
        const Quat home = back(about(Y, -towards));
        const Vec3 speed = turned(home, m_rig.speed()), run = turned(home, m_run);
        const double on = this->ended() ? 0 : 1, goes = on * want.goes.x * (1 - 0.6 * m_heeds) + run.x, sides = on * want.goes.z * (1 - 0.6 * m_heeds) + run.z, pace = std::hypot(goes, sides);
        const double wideness = m_hasLow ? std::max(1.5, 0.5 * pace) : std::max(5.0, 0.35 * pace), // Crawling is slow, so standing still would pass for it
                     tall = m_rig.parts[0].at.y - m_rig.ground(m_rig.parts[0].at.x, m_rig.parts[0].at.z) - want.hips;
        const double faces = near(wrapped(towards - this->way()), 0.4);
        double feet = 0; // Whether the right ones are on the ground
        for (size_t l = 0; l < m_legs.size(); ++l) feet += (m_legs[l].press > 0.05) == (want.down[l] != 0);
        feet = m_legs.empty() ? 1 : feet / static_cast<double>(m_legs.size());
        if (m_free) // It may do it as it likes, as long as it stays up, gets on, and looks where it goes
        {
            const double along = pace > 1 ? (speed.x * goes + speed.z * sides) / pace : 0, across = pace > 1 ? (speed.z * goes - speed.x * sides) / pace : 0;
            const double gets = pace < 1 ? near(length(Vec3{speed.x, 0, speed.z}), 4) : std::clamp(along / pace, -0.5, 1.0) - 0.5 * std::clamp(along / pace - 1.3, 0.0, 1.0);
            return 0.3 + 0.42 * gets + 0.05 * near(across, 6) + 0.08 * near(wrapped(towards - this->way()), 0.5) + 0.06 * near(tall, 3) + 0.12 * near(this->off(), 45) - 0.03 * m_effort;
        }
        const double off = this->off(), turning = std::abs(m_turn) > 0.1 ? 0.12 : 0; // If turning is the point, facing the right way counts for more
        // To stay up comes first, always: nothing counts once it has fallen. Then to get where it goes, then comfort. How much
        // it should look like the motion besides is up to whoever teaches it.
        const double match = m_practice.match / 50.0, share = keeps * std::min(1.0, match), extra = keeps * std::max(0.0, match - 1), rest = 1 - share;
        const double does = 0.32 * near(off, 22) + 0.12 * feet, stays = 0.3 * near(tall, 3) + 0.14 * near(off, 60);
        const double gets = (m_hasLow ? 0.2 * near(speed.x - goes, wideness) : 0.03 * near(speed.x - goes, wideness) + 0.22 * near(this->strays(), PACES)) + 0.05 * near(speed.z - sides, std::max(5.0, 0.35 * std::abs(sides)));
        return 0.14 + (does * (share + 0.5 * extra) + (0.6 * stays + 0.4 * gets / 0.3 * 0.44) * rest) * (1 - turning) + 0.44 * turning * faces + gets + 0.08 * faces + 0.09 * near(tall, 1.3) - 0.05 * m_effort - 0.12 * std::min(1.0, m_aches[0] * 1.5) - (m_practice.pain < 100 ? 0.08 * m_pain : 0) - (m_practice.energy < 400 ? 0.1 * std::clamp(m_spends / this->needs() * 100 / m_practice.energy - 0.8, 0.0, 1.0) : 0);
    }

    // --- learning

    static constexpr double FRESH = 0.8, PACE = 1;     // How far the numbers of a new network are changed at a time, and how fast they go
    static constexpr uint32_t PATIENCE = 60;           // Rounds without getting further, before it grows
    Teacher::Teacher(std::vector<float> from, int pairs) : m_mean(std::move(from)), m_pairs(pairs), m_new(m_mean.empty())
    {
        if (m_mean.empty()) m_mean.assign(FollowNetwork::ALL, 0);
        else m_level = 0.8; // It can do something already
        m_mean.resize(FollowNetwork::ALL);
        m_fast.assign(m_mean.size(), 0), m_wild.assign(m_mean.size(), 0);
        this->shape();
    }
    Teacher::Teacher(Knowledge knows, double loose, int most, double level) : m_knows(std::move(knows)), m_pairs(PAIRS), m_new(false), m_level(level), m_most(std::min(most, Skill::MOST)), m_loose(loose), m_apart(true)
    {
        m_mean = m_knows.numbers();
        m_fast.assign(m_mean.size(), 0), m_wild.assign(m_mean.size(), 0);
        this->shape();
    }
    void Teacher::shape()
    {
        if (!m_knows.skills.empty()) m_fresh = static_cast<float>(FRESH * std::sqrt(std::min(1.0, 300.0 / m_knows.skills.back().size()))); // The more numbers, the less each changes at a time
        const float below = m_knows.skills.empty() ? 1.0f : static_cast<float>(m_loose);
        m_scale.assign(m_mean.size(), below);
        for (size_t i = FollowNetwork::SIZE; i < static_cast<size_t>(FollowNetwork::ALL); ++i) m_scale[i] = 3 * below; // Rules of thumb count for more
        if (!m_knows.skills.empty())
            for (size_t i = m_mean.size() - static_cast<size_t>(m_knows.skills.back().size()); i < m_mean.size(); ++i) m_scale[i] = i + Skill::HABITS >= m_mean.size() ? 3.0f : m_fresh;
    }
    // Which neurons below do the most here: how much each changes while it tries, times how far that reaches. One that
    // always says the same tells the new network nothing, however strong it is.
    Knowledge Teacher::onTop(Knowledge below, const std::string &name, int neurons, Follower &body, std::vector<int> *ranked)
    {
        const auto many = static_cast<size_t>(below.neurons());
        std::vector<double> sum(many), squares(many), heard, reach(many);
        size_t times = 0;
        body.listens = &heard;
        for (uint32_t k = 0; k < 6; ++k)
        {
            const double level = 0.3 + 0.1 * k;
            std::mt19937 random{k * 77u + 3u};
            prepare(body, k, 0, level, random);
            for (int f = 0; f < 150 && !body.fallen(); ++f)
            {
                body.steer(body.turns() * f * Follower::FRAME + body.base());
                body.step(below);
                for (size_t i = 0; i < heard.size(); ++i) sum[i % many] += heard[i], squares[i % many] += heard[i] * heard[i];
                times += heard.size() / many;
            }
        }
        body.listens = nullptr;
        const auto outwards = [&](const float *w, int inputs, int own, size_t from) // How much its muscles listen to each
        {
            const float *muscles = w + own * inputs;
            for (int m = 0; m < FollowNetwork::MUSCLES; ++m)
                for (int n = 0; n < own; ++n) reach[from + static_cast<size_t>(n)] += std::abs(muscles[m * (own + 1) + 1 + n]);
        };
        outwards(below.first.weights.data(), FollowNetwork::SENSES + 1, FollowNetwork::NEURONS, 0);
        size_t at = FollowNetwork::NEURONS;
        for (const Skill &s : below.skills) outwards(s.weights.data(), s.inputs(), s.neurons, at), at += static_cast<size_t>(s.neurons);
        std::vector<double> matters(many);
        for (size_t i = 0; i < many; ++i)
        {
            const double mean = sum[i] / std::max<size_t>(1, times);
            matters[i] = std::sqrt(std::max(0.0, squares[i] / std::max<size_t>(1, times) - mean * mean)) * (0.1 + reach[i]);
        }
        std::vector<int> order(many);
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return matters[static_cast<size_t>(a)] > matters[static_cast<size_t>(b)]; });
        if (ranked) *ranked = order;
        Skill s;
        s.name = name, s.neurons = std::clamp(neurons, 1, Skill::MOST);
        s.links.assign(order.begin(), order.begin() + std::min<std::ptrdiff_t>(Skill::LINKS, static_cast<std::ptrdiff_t>(many)));
        s.weights.assign(static_cast<size_t>(s.size()), 0);
        std::mt19937 random{static_cast<uint32_t>(many * 31 + below.skills.size())};
        std::normal_distribution<float> normal{0, 0.35f};
        for (int i = 0; i < s.neurons * s.inputs(); ++i) s.weights[static_cast<size_t>(i)] = normal(random); // They feel something from the start, but the muscles don't listen yet
        below.skills.push_back(std::move(s));
        return below;
    }
    void Teacher::grow()
    {
        m_knows.numbers(m_mean);
        Skill &s = m_knows.skills.back(), was = s;
        const int in = s.inputs(), more = std::min(2, m_most - s.neurons), n = was.neurons;
        if (more <= 0) return;
        // The link that is listened to least makes room for the next in the ranking
        if (!s.links.empty() && !m_ranked.empty())
        {
            std::vector<double> heard(s.links.size());
            for (int k = 0; k < n; ++k)
                for (size_t l = 0; l < heard.size(); ++l) heard[l] += std::abs(was.weights[static_cast<size_t>(k * in + 1 + FollowNetwork::SENSES + s.more) + l]);
            const auto least = static_cast<size_t>(std::min_element(heard.begin(), heard.end()) - heard.begin());
            const auto next = std::find_if(m_ranked.begin(), m_ranked.end(), [&](int i) { return std::find(s.links.begin(), s.links.end(), i) == s.links.end(); });
            if (next != m_ranked.end())
            {
                s.links[least] = *next, m_ranked.erase(next);
                for (int k = 0; k < n; ++k) was.weights[static_cast<size_t>(k * in + 1 + FollowNetwork::SENSES + s.more) + least] = 0;
            }
        }
        s.neurons += more;
        s.weights.assign(static_cast<size_t>(s.size()), 0);
        std::copy_n(was.weights.begin(), n * in, s.weights.begin());
        std::mt19937 random{m_round * 13u + 1u};
        std::normal_distribution<float> normal{0, 0.35f};
        for (int i = n * in; i < s.neurons * in; ++i) s.weights[static_cast<size_t>(i)] = normal(random);
        for (int m = 0; m < Skill::MUSCLES; ++m)
            std::copy_n(was.weights.begin() + n * in + m * (n + 1), n + 1, s.weights.begin() + s.neurons * in + m * (s.neurons + 1));
        std::copy_n(was.habits(), Skill::HABITS, s.weights.end() - Skill::HABITS);
        m_mean = m_knows.numbers();
        const size_t own = m_mean.size() - static_cast<size_t>(s.size());
        m_fast.resize(m_mean.size()), m_wild.resize(m_mean.size());
        std::fill(m_fast.begin() + static_cast<std::ptrdiff_t>(own), m_fast.end(), 0.0f), std::fill(m_wild.begin() + static_cast<std::ptrdiff_t>(own), m_wild.end(), 1e-4f);
        this->shape();
        ++m_grown;
    }
    static constexpr double STEP = 0.07;
    static constexpr uint32_t THUMBS = 80; // Rounds for the rules of thumb alone. There are only a few of them, so that is quick.
    std::vector<float> Teacher::noise(int pair) const
    {
        std::mt19937 random{m_round * 7919u + static_cast<uint32_t>(pair) * 104729u + 17u};
        std::normal_distribution<float> normal;
        std::vector<float> out(m_mean.size());
        for (size_t i = 0; i < out.size(); ++i) out[i] = normal(random) * (m_new && m_round < THUMBS && i < static_cast<size_t>(FollowNetwork::SIZE) ? 0.0f : m_scale[i]);
        return out;
    }
    std::vector<float> Teacher::attempt(int which) const
    {
        std::vector<float> out = m_mean;
        const std::vector<float> by = this->noise(which / 2);
        for (size_t i = 0; i < out.size(); ++i) out[i] += static_cast<float>((which % 2 ? -STEP : STEP) * (m_new ? 1 : 0.6)) * by[i];
        return out;
    }
    // How it starts a try. The ground, what pulls it down, and whether it is on its way already are different every time.
    double Teacher::prepare(Follower &body, uint32_t round, int life, double level, std::mt19937 &random)
    {
        const auto any = [&](double a, double b) { return a + (b - a) * static_cast<double>(random() % 10001) / 10000; };
        body.help = std::clamp(1 - level, 0.0, 1.0), body.spare(1 + 2 * body.help);
        // It gets as rough as it should be little by little. With one kind of ground, one time in four it is level.
        const Motion::Practice &as = body.practice();
        const double rough = std::clamp((level - 0.3) / 0.9, 0.0, 1.0); // All of it at 1.2, so that it can stand alone somewhere easier first
        auto kind = as.ground;
        if (as.also)
        {
            std::vector<int> kinds{static_cast<int>(as.ground)};
            for (int k = 0; k < 5; ++k) if (as.also >> k & 1) kinds.push_back(k);
            kind = static_cast<Motion::Practice::Ground>(kinds[random() % kinds.size()]);
        }
        else if (random() % 4 == 0) kind = Motion::Practice::Flat;
        const auto &field = body.field();
        // Something to hold on to, as for those who learn to walk: always at first, and then less and less
        bool beside = false;
        if (as.hold >= 0 && !field)
        {
            body.help *= 0.6; // It has its own hands for some of that
            const double keeps = as.hold / 100.0;
            beside = any(0, 1) < std::max(keeps, 1 - (1 - keeps) * std::clamp((level - 0.5) / 0.8, 0.0, 1.0));
            const double side = random() % 2 ? 1 : -1, far = any(3.5, 8);
            if (beside) body.amid([=](Vec3 p) { return p.z * side > far; }, 0.8);
            else body.amid(nullptr, 0);
        }
        body.limps(0, 0);
        if (as.limp && random() % 3) body.limps(static_cast<int>(random() % 2), as.limp / 100.0 * rough * any(0.3, 1));
        if (!field) body.ground(kind, as.much / 100.0 * rough, round * 3 + static_cast<uint32_t>(life));
        const double gravity = field ? 100 : as.most ? as.gravity * std::pow(static_cast<double>(as.most) / as.gravity, any(0, 1)) : as.gravity;
        body.gravity(1 + (gravity / 100.0 - 1) * rough);
        body.grip(1 + (as.grip / 100.0 - 1) * rough), body.sways(std::max(as.sway / 100.0, field ? field->sway : 0) * rough, as.dizzy / 100.0 * rough, round * 3 + static_cast<uint32_t>(life));
        // Each of the things that pull on it is there in two tries out of three, and as strong as it happens to be, up to what was asked for.
        // So it learns each by itself, and all of them together.
        const auto some = [&](int much) { return much && random() % 3 ? much / 100.0 * rough * any(0.3, 1) : 0.0; };
        const double from_ = any(0, 2 * PI), blows = 0.25 * some(std::max(as.wind, field ? static_cast<int>(field->wind * 100) : 0)), holds = some(as.carry), shared = random() % 3 ? 0 : 0.5;
        const bool leftHand = random() % 2;
        body.wind({std::cos(from_) * blows, 0, std::sin(from_) * blows});
        if (as.carry || as.pack) body.load(holds * (leftHand ? 1 - shared : shared), holds * (leftHand ? shared : 1 - shared), some(as.pack));
        const double when = any(0, 1);
        // Now and then it has to get going by itself. Those with an urge always practise that.
        const bool still = body.fast() > 1 && level > 0.5 && as.urge > 0 && random() % 2;
        if (!field) body.place(0, 0, 0, when, !still);
        else
        {
            const auto at = field->start(static_cast<uint32_t>(random()));
            body.in(field, rough, at[0], at[1]), body.place(at[0], at[1], at[2], when, !still);
        }
        if (std::abs(body.turns()) > 0.1) return body.turns() * (random() % 2 ? 1 : -1) * std::clamp(0.3 + level * 0.8, 0.0, 1.0);
        // Those that go somewhere have to be able to turn
        if (beside) return 0; // Along it
        return body.fast() > 3 && random() % 3 ? any(-0.55, 0.55) * std::clamp(level * 1.2, 0.0, 1.0) : 0;
    }
    double Teacher::live(Follower &body, const Knowledge &knows, uint32_t round, double level, double *lasted)
    {
        std::mt19937 random{round * 31337u + 5u};
        const auto any = [&](double a, double b) { return a + (b - a) * static_cast<double>(random() % 10001) / 10000; };
        double sum = 0, stood = 0;
        // Whoever stands alone has to for longer, as what goes wrong late is another thing to learn
        const int LIVES = level > 0.9 ? 1 : 2, FRAMES = level > 0.9 ? LONG : 210;
        for (int life = 0; life < LIVES; ++life)
        {
            const double turns = prepare(body, round, life, level, random);
            const Motion::Practice &as = body.practice();
            double way = 0;
            // To go along with a push has to be learned from the start
            const double shoved = std::max(std::clamp(level - 0.9, 0.0, 1.1), as.yield / 100.0 * std::clamp(level * 0.7, 0.0, 0.6)) * 8 * as.shoves / 100.0;
            int next = 20 + static_cast<int>(random() % 50);
            for (int f = 0; f < FRAMES; ++f)
            {
                if (f == next && shoved > 0)
                {
                    const double a = any(0, 2 * PI), much = any(0.4, 1) * shoved;
                    body.push({std::cos(a) * much, 0, std::sin(a) * much}), next += (as.yield > 40 ? 120 : 60) + static_cast<int>(random() % 60);
                }
                if (body.ended()) // Another go, from somewhere else in it
                {
                    way = 0;
                    const auto &field = body.field();
                    const auto at = field ? field->start(static_cast<uint32_t>(random())) : std::array<double, 3>{};
                    body.place(at[0], at[1], at[2], any(0, 0.9));
                }
                if (body.field() && f % 6 == 0) way += 0.1 * body.field()->avoid(body.at().x, body.at().z, body.way(), 2.6); // Nobody has to walk into a wall
                body.steer((way += turns * Follower::FRAME) + body.base());
                body.step(knows);
                if (body.fallen() || body.givesUp()) break; // Too tired, or it hurts too much
                sum += body.well(), stood += 1;
            }
        }
        if (lasted) *lasted = stood / (LIVES * FRAMES);
        return sum / (LIVES * FRAMES);
    }
    void Teacher::learn(const std::vector<float> &scores, double lasted)
    {
        const size_t many = std::min(scores.size() & ~size_t{1}, static_cast<size_t>(2 * m_pairs));
        std::vector<size_t> order(many);
        std::iota(order.begin(), order.end(), size_t{0});
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return scores[a] < scores[b]; });
        std::vector<double> rank(many);
        for (size_t i = 0; i < many; ++i) rank[order[i]] = static_cast<double>(i) / static_cast<double>(many - 1) - 0.5;
        std::vector<double> way(m_mean.size()), by_(many / 2);
        // How much better one of a pair was than the other, next to how that differs between pairs
        double wide = 1e-9;
        for (size_t p = 0; p < many / 2; ++p) by_[p] = scores[2 * p] - scores[2 * p + 1], wide += by_[p] * by_[p];
        wide = std::sqrt(wide / (static_cast<double>(many) / 2));
        for (size_t p = 0; p < many / 2; ++p)
        {
            const double better = m_apart ? std::clamp(by_[p] / wide, -2.0, 2.0) * 0.4 : rank[2 * p] - rank[2 * p + 1];
            const std::vector<float> by = this->noise(static_cast<int>(p));
            for (size_t i = 0; i < way.size(); ++i) way[i] += better * by[i] / (static_cast<double>(many) / 2);
        }
        ++m_round;
        const double rate = (m_new ? m_round <= THUMBS ? 0.09 : 0.03 : m_pairs > PAIRS ? 0.025 : 0.012) / (1 + m_round / (m_pairs > PAIRS ? 1500.0 : 400.0)), b1 = 0.9, b2 = 0.98;
        for (size_t i = 0; i < way.size(); ++i)
        {
            if (m_scale[i] == 0) continue;
            const double g = way[i] - 0.004 * m_mean[i];
            m_fast[i] = static_cast<float>(b1 * m_fast[i] + (1 - b1) * g), m_wild[i] = static_cast<float>(b2 * m_wild[i] + (1 - b2) * g * g);
            m_mean[i] += static_cast<float>(rate * (m_scale[i] == m_fresh ? PACE : m_scale[i] < 1 ? m_scale[i] : 1.0) * (m_fast[i] / (1 - std::pow(b1, m_round))) / (std::sqrt(m_wild[i] / (1 - std::pow(b2, m_round))) + 1e-8));
            m_mean[i] = std::clamp(m_mean[i], -3.0f, 3.0f);
        }
        m_level = std::clamp(m_level + (lasted > 0.85 ? 0.03 : lasted > 0.7 ? 0.01 : lasted < 0.4 ? -0.02 : 0), 0.0, 2.0);
        // When it gets no further, it gets more neurons
        if (m_knows.skills.empty() || m_most <= m_knows.skills.back().neurons) return;
        const double score = std::accumulate(scores.begin(), scores.begin() + static_cast<std::ptrdiff_t>(many), 0.0) / static_cast<double>(many) + m_level; // Harder counts, too
        m_usual = m_usual < 0 ? score : m_usual * 0.9 + score * 0.1;
        if (m_usual > m_best + 0.01) m_best = m_usual, m_since = m_round;
        if (m_round - m_since >= PATIENCE) this->grow(), m_since = m_round, m_best = m_usual;
    }
}
