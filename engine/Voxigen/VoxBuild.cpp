#include "include/VoxBuild.hpp"
#include "include/VoxShell.hpp"

#include <algorithm>

namespace voxigen
{
    // As for people. What is larger than they are falls further in the same time, or it would look as light as a balloon.
    static constexpr double GRAVITY = 140, THEIR_HEIGHT = 26;

    Build::Build(std::vector<VoxDag> pieces, std::vector<Link> links, double scale, std::function<double(double, double)> ground, double x, double z, double above, double much)
        : m_links(std::move(links)), m_scale(scale), m_ground(std::move(ground))
    {
        for (VoxDag &t : pieces)
            if (t.root() != EMPTY)
                m_trees.push_back(std::move(t));
        // Links to a piece that isn't there would be links to nothing
        std::erase_if(m_links, [this](const Link &l) { const int n = static_cast<int>(m_trees.size()); return l.a == l.b || l.a < 0 || l.b < 0 || l.a >= n || l.b >= n; });
        m_broken.assign(m_links.size(), 0);
        m_pulls.assign(m_links.size(), 0);
        Rig weighed;
        weighed.parts.resize(m_trees.size());
        double low = 1e9, high = -1e9;
        for (size_t i = 0; i < m_trees.size(); ++i)
        {
            const VoxDag &t = m_trees[i];
            weighed.weigh(static_cast<int>(i), t, scale);
            m_weight += 1 / weighed.parts[i].lighter;
            const int n = static_cast<int>(t.size());
            // The corners it can stand on: the furthest it reaches in each of 26 directions
            std::array<double, 26> most;
            most.fill(-1e9);
            std::array<Vec3, 26> corner;
            int from[3]{n, n, n}, to[3]{0, 0, 0};
            const auto each = [&](auto f)
            {
                t.each([&](uint32_t x, uint32_t y, uint32_t z, Material) { f(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)); });
            };
            each([&](int a, int b, int c)
            {
                const int p[3]{a, b, c};
                for (int d = 0; d < 3; ++d)
                    from[d] = std::min(from[d], p[d]), to[d] = std::max(to[d], p[d] + 1);
                int which = 0;
                for (int dz = -1; dz <= 1; ++dz)
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                        {
                            if (!dx && !dy && !dz)
                                continue;
                            const Vec3 q{static_cast<double>(a + (dx > 0)), static_cast<double>(b + (dy > 0)), static_cast<double>(c + (dz > 0))};
                            // Straight down, the corners of the foot matter, not just any place on it
                            const double far = (q.x * dx + q.y * dy * 1.7 + q.z * dz);
                            if (far > most[which])
                                most[which] = far, corner[which] = q;
                            ++which;
                        }
            });
            low = std::min(low, from[1] * scale), high = std::max(high, to[1] * scale);
            std::vector<Vec3> own;
            for (const Vec3 &c : corner)
                if (std::none_of(own.begin(), own.end(), [&](const Vec3 &o) { return length(o - c * scale) < 0.3; }))
                    own.push_back(c * scale);
            m_corners.push_back(own);
            // And its body, as a few balls
            const int cell = std::max(1, (std::max({to[0] - from[0], to[1] - from[1], to[2] - from[2]}) + 3) / 4);
            std::array<std::array<double, 4>, 64> sums{};
            each([&](int a, int b, int c)
            {
                auto &s = sums[static_cast<size_t>(((c - from[2]) / cell * 4 + (b - from[1]) / cell) * 4 + (a - from[0]) / cell)];
                s[0] += a + 0.5, s[1] += b + 0.5, s[2] += c + 0.5, ++s[3];
            });
            std::vector<Rig::Flesh> flesh;
            for (const auto &s : sums)
                if (s[3] > 0)
                {
                    const Vec3 c = Vec3{s[0], s[1], s[2]} * (scale / s[3]);
                    flesh.push_back({0, c, c, std::max(0.4, std::cbrt(s[3] * 0.75 / 3.14159) * scale * 0.9)});
                }
            m_flesh.push_back(std::move(flesh));
            m_shells.push_back(Shell::of(t, scale));
        }
        m_gravity = GRAVITY * much * std::clamp((high - low) / THEIR_HEIGHT, 1.0, 2.5);
        m_weight *= m_gravity;
        m_parts = weighed.parts;
        const double half = m_trees.empty() ? 0 : m_trees[0].size() * scale / 2;
        const Vec3 corner{x - half, m_ground(x, z) + above - low, z - half};
        for (Rig::Part &p : m_parts)
            p.at = p.oldAt = corner + p.center, p.turn = p.oldTurn = {};
        gather();
    }

    // Works out what hangs together, and makes a body of each
    void Build::gather()
    {
        for (const Body &b : m_bodies)
            for (size_t i = 0; i < b.pieces.size(); ++i)
                m_parts[static_cast<size_t>(b.pieces[i])] = b.rig->parts[i];
        m_bodies.clear();
        std::vector<char> done(m_trees.size());
        std::vector<int> order(m_trees.size());
        for (size_t i = 0; i < order.size(); ++i)
            order[i] = static_cast<int>(i);
        std::sort(order.begin(), order.end(), [this](int a, int b) { return m_parts[static_cast<size_t>(a)].lighter < m_parts[static_cast<size_t>(b)].lighter; }); // The heaviest first
        for (int root : order)
        {
            if (done[static_cast<size_t>(root)])
                continue;
            Body body;
            body.rig = std::make_unique<Rig>();
            body.rig->ground = m_ground;
            body.rig->gravity = m_gravity;
            body.pieces.push_back(root), body.links.push_back(-1);
            done[static_cast<size_t>(root)] = 1;
            Rig &rig = *body.rig;
            rig.joints.push_back({});
            double reach = 0;
            for (size_t i = 0; i < body.pieces.size(); ++i)
            {
                const int piece = body.pieces[i];
                const Rig::Part &part = m_parts[static_cast<size_t>(piece)];
                rig.parts.push_back(part);
                rig.shells.push_back(m_shells[static_cast<size_t>(piece)]);
                for (const Vec3 &c : m_corners[static_cast<size_t>(piece)])
                {
                    Rig::Corner corner;
                    corner.part = static_cast<int>(i), corner.at = c;
                    rig.feet.push_back(corner);
                    reach = std::max(reach, length(part.at + turned(part.turn, c - part.center) - m_parts[static_cast<size_t>(root)].at));
                }
                for (Rig::Flesh f : m_flesh[static_cast<size_t>(piece)])
                    f.part = static_cast<int>(i), rig.flesh.push_back(f);
                for (size_t l = 0; l < m_links.size(); ++l)
                {
                    const Link &link = m_links[l];
                    if (m_broken[l] || (link.a != piece && link.b != piece))
                        continue;
                    const int other = link.a == piece ? link.b : link.a;
                    if (done[static_cast<size_t>(other)])
                        continue;
                    done[static_cast<size_t>(other)] = 1;
                    body.pieces.push_back(other), body.links.push_back(static_cast<int>(l));
                    Rig::Joint joint;
                    joint.above = static_cast<int>(i);
                    joint.on = joint.self = link.at * m_scale;
                    const double firm = std::clamp(link.stiff, 0.0, 1.0), arm = std::max(2.0, m_trees[0].size() * m_scale / 4);
                    joint.strong = m_weight * arm * 6 * firm * firm;
                    joint.stiff = std::max(1.0, joint.strong * 30);
                    joint.damp = 1 + 25 * firm;
                    joint.hold = link.holds > 0 ? link.holds * m_weight : 0;
                    joint.snaps = link.holds > 0 && firm > 0.6 ? 0.6 : 0;
                    rig.joints.push_back(joint);
                }
            }
            rig.reach = reach * 2 + 3; // It may unfold
            if (m_grain > 0) rig.solid = m_solid, rig.grain = m_grain, rig.walled = true;
            rig.feelSelf();
            m_bodies.push_back(std::move(body));
        }
    }

    void Build::step(const std::vector<Rig::Post> &posts)
    {
        std::vector<Rig *> rigs;
        for (Body &b : m_bodies)
            rigs.push_back(b.rig.get()), b.rig->others = m_others;
        Rig::step(rigs, std::vector<char>(rigs.size(), 0), posts, 1.0 / 60, 14);
        bool broke = false;
        for (Body &b : m_bodies)
            for (size_t i = 1; i < b.pieces.size(); ++i)
            {
                const Rig::Joint &j = b.rig->joints[i];
                const auto l = static_cast<size_t>(b.links[i]);
                m_pulls[l] = j.pulled / m_weight;
                if (j.broken)
                    m_broken[l] = 1, m_pulls[l] = 0, broke = true;
            }
        if (broke)
            gather();
    }
    void Build::in(std::function<bool(Vec3)> solid, double grain)
    {
        m_solid = std::move(solid), m_grain = grain;
        for (Body &b : m_bodies) b.rig->solid = m_solid, b.rig->grain = grain, b.rig->walled = grain > 0;
    }
    std::vector<const Rig *> Build::rigs() const
    {
        std::vector<const Rig *> out;
        for (const Body &b : m_bodies) out.push_back(b.rig.get());
        return out;
    }
    void Build::push(int piece, Vec3 speed)
    {
        for (Body &b : m_bodies)
            for (size_t i = 0; i < b.pieces.size(); ++i)
                if (b.pieces[i] == piece)
                    b.rig->push(static_cast<int>(i), speed, 0);
    }
    Rig::Pose Build::pose(int piece) const
    {
        for (const Body &b : m_bodies)
            for (size_t i = 0; i < b.pieces.size(); ++i)
                if (b.pieces[i] == piece)
                    return {b.rig->parts[i].at, b.rig->parts[i].turn};
        return {};
    }

    std::pair<Vec3, int> Build::contact(const VoxDag &a, const VoxDag &b)
    {
        const int n = static_cast<int>(a.size());
        if (b.size() != a.size())
            return {{}, 0};
        Vec3 sum;
        int count = 0;
        const auto box = b.box();
        a.each([&](uint32_t x_, uint32_t y_, uint32_t z_, Material)
        {
            const int x = static_cast<int>(x_), y = static_cast<int>(y_), z = static_cast<int>(z_);
            if (x < box.from[0] - 1 || y < box.from[1] - 1 || z < box.from[2] - 1 || x > box.to[0] || y > box.to[1] || z > box.to[2])
                return;
            for (int d = 0; d < 6; ++d)
            {
                const int s = d % 2 ? -1 : 1, i = x + (d / 2 == 0) * s, j = y + (d / 2 == 1) * s, k = z + (d / 2 == 2) * s;
                if (i < 0 || j < 0 || k < 0 || i >= n || j >= n || k >= n || !b.get(static_cast<uint32_t>(i), static_cast<uint32_t>(j), static_cast<uint32_t>(k)))
                    continue;
                sum = sum + Vec3{(x + i + 1) / 2.0, (y + j + 1) / 2.0, (z + k + 1) / 2.0};
                ++count;
            }
        });
        return {count ? sum * (1.0 / count) : Vec3{}, count};
    }
}
