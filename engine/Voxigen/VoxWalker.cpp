#include "include/VoxWalker.hpp"

#include <algorithm>
#include <cmath>

#include "include/VoxMaterial.hpp"
#include "include/VoxWalkerNetwork.hpp"

namespace voxigen
{
    namespace
    {
        constexpr int SUBSTEPS = 10;
        constexpr double STIFF = 650000, STRONG = 260000, DAMP = 26;
        constexpr double STAND = 0.42;                        // How far a resting leg is folded
        constexpr double HIP_X[4]{12, 12, 4, 4}, HIP_Z[4]{5.5, 10.5, 5.5, 10.5}; // On the trunk
        constexpr Vec3 HIP{1.5, 3.5, 1.5}, KNEE_ABOVE{1.5, 0.25, 1.5}, KNEE_BELOW{1.5, 3.75, 1.5};
        constexpr double TAU = 6.283185307179586;
    }

    const LegNetwork &LegNetwork::learned()
    {
        static const LegNetwork network{{LEARNED}};
        return network;
    }

    VoxDag Walker::growPart(int part, Load load)
    {
        VoxDag tree{4};
        tree.build([&](uint32_t ux, uint32_t uy, uint32_t uz) -> Material
        {
            const int x = static_cast<int>(ux), y = static_cast<int>(uy), z = static_cast<int>(uz);
            if (part > 0) // Legs, with dark feet
                return x < 3 && y < 4 && z < 3 ? (part & 1 ? Icing : y == 0 ? Chocolate : Cream) : 0u;
            if (load == Stone && x >= 5 && x < 11 && y >= 2 && y < 7 && z >= 12 && z < 15)
                return static_cast<Material>(voxigen::Stone);
            const bool corner = (x == 2 || x == 13) && (z == 4 || z == 11);
            if (x < 2 || x > 13 || z < 4 || z > 11 || corner)
                return 0u;
            if (load == Bitten && y > 0 && (x - 3) * (x - 3) + (y - 6) * (y - 6) + (z - 11) * (z - 11) < 30)
                return 0u;
            if (y < 7)
            {
                if (x == 13 && y >= 3 && y <= 4 && (z == 6 || z == 9))
                    return Ink;
                if (x == 13 && y == 2 && (z == 5 || z == 10))
                    return Icing;
                if (y == 6)
                    return Cream;
                return y < 2 ? (x + z) % 4 < 2 ? BottomLight : BottomDark : y < 4 ? MiddleLight : TopLight;
            }
            if (y == 7) // Cream on top, and a strawberry
                return (x + z) % 3 ? static_cast<Material>(Cream) : 0u;
            return y < 11 && std::abs(x - 9) + std::abs(z * 2 - 15) / 2 < 12 - y ? static_cast<Material>(y == 10 ? Matcha : SeedCube) : 0u;
        });
        return tree;
    }

    Walker::Walker(std::function<double(double, double)> ground, const LegNetwork &network) : m_network(network)
    {
        m_rig.ground = std::move(ground);
        m_rig.gravity = GRAVITY;
        m_rig.parts.resize(PARTS);
        m_rig.joints.resize(PARTS);
        for (int i = 0; i < PARTS; ++i)
            m_rig.weigh(i, growPart(i));
        for (int l = 0; l < 4; ++l)
        {
            m_rig.joints[1 + 2 * l] = {0, {HIP_X[l], 0.5, HIP_Z[l]}, HIP, STRONG, STIFF, DAMP};
            m_rig.joints[2 + 2 * l] = {1 + 2 * l, KNEE_ABOVE, KNEE_BELOW, STRONG, STIFF, DAMP};
            for (int c = 0; c < 4; ++c)
                m_rig.feet.push_back({2 + 2 * l, {c & 1 ? 3.0 : 0.0, 0, c & 2 ? 3.0 : 0.0}});
        }
        for (int c = 0; c < 8; ++c)
            m_rig.rest.push_back({0, {c & 1 ? 14.0 : 2.0, c & 4 ? 8.0 : 0.0, c & 2 ? 12.0 : 4.0}});
        for (int l = 0; l < 4; ++l)
            m_rig.rest.push_back({1 + 2 * l, {1.5, 0, 1.5}});
        place(0, 0, 0);
    }

    void Walker::setLoad(Load load)
    {
        const Vec3 before = m_rig.parts[0].center;
        m_rig.weigh(0, growPart(0, load));
        m_rig.parts[0].at = m_rig.parts[0].at + turned(m_rig.parts[0].turn, m_rig.parts[0].center - before); // The voxels stay where they are
    }
    void Walker::unbalance(double heavier, Vec3 shift) { m_rig.unbalance(0, heavier, shift); }
    double Walker::mass() const { return m_rig.mass(); }

    void Walker::place(double x, double z, double way)
    {
        const Quat facing = about({0, 1, 0}, -way);
        m_going = m_turning = m_beat = 0;
        m_jump = -1;
        m_touch.fill(false);
        for (int l = 0; l < 4; ++l)
        {
            m_rig.joints[1 + 2 * l].aim = about({0, 0, 1}, STAND);
            m_rig.joints[2 + 2 * l].aim = about({0, 0, 1}, -2 * STAND);
        }
        const double leg = 2 * 3.4 * std::cos(STAND) + 0.6;
        m_rig.assemble(Vec3{x, m_rig.ground(x, z) + leg, z} + turned(facing, m_rig.parts[0].center - Vec3{8, 0.5, 8}), facing);
        decide();
    }

    double Walker::upright() const { return turned(m_rig.parts[0].turn, {0, 1, 0}).y; }
    double Walker::height() const { return m_rig.parts[0].at.y - m_rig.ground(m_rig.parts[0].at.x, m_rig.parts[0].at.z); }
    double Walker::way() const
    {
        const Vec3 f = turned(m_rig.parts[0].turn, {1, 0, 0});
        return std::atan2(f.z, f.x);
    }
    bool Walker::fallen() const { return upright() < 0.35 || height() < 4.5; }

    void Walker::jump()
    {
        if (m_jump < 0 && !fallen())
            m_jump = m_gather = 0;
    }
    void Walker::push(Vec3 speed, double above) { m_rig.push(0, speed, above); }

    void Walker::decide()
    {
        const Rig::Part &trunk = m_rig.parts[0];
        const Quat home = back(trunk.turn);
        const Vec3 up = turned(home, {0, 1, 0}), speed = turned(home, trunk.speed), spin = turned(home, trunk.spin);
        const double tall = height();

        // Orders are followed gently
        m_going += std::clamp(m_forward - m_going, -0.05, 0.05);
        m_turning += std::clamp(m_turn - m_turning, -0.06, 0.06);
        m_beat = std::fmod(m_beat + 3.0 * FRAME, 1.0);

        // The jump: fold, stretch, tuck in the air, and reach for the ground
        double fold = STAND, lean = 0, crouch = 0, air = 0;
        if (m_jump >= 0)
        {
            m_jump += FRAME;
            const auto feet = std::count(m_touch.begin(), m_touch.end(), true);
            const bool down = feet > 0;
            if (m_jump >= 0.24 && m_jump < 0.24 + FRAME && feet < 3 && m_gather < 0.5)
                m_jump -= FRAME, m_gather += FRAME; // Stays folded until it has something to push against
            if (m_jump < 0.24)
                fold = STAND + 0.32 * std::min(1.0, m_jump / 0.15), crouch = 1;
            else if (m_jump < 0.36)
                fold = 0.42, lean = -0.22 * m_going, crouch = 1;
            else
                fold = trunk.speed.y > 0 ? 0.8 : 0.5, lean = 0.12 * m_going, air = 1;
            if ((m_jump > 0.5 && down) || m_jump > 1.6)
                m_jump = -1;
        }

        // Being pushed or tipped is enough to start the legs stepping
        const double stumble = 1.6 * std::max(0.0, std::hypot(speed.x - 20 * m_going, speed.z) / 12 + std::hypot(up.x, up.z) * 1.5 - 0.35);
        m_effort = 0;
        for (int l = 0; l < 4; ++l)
        {
            // The legs of one side are the mirror image of the other's
            const double side = l & 1 ? 1 : -1, front = l < 2 ? 1 : -1;
            const double beat = TAU * (m_beat + (l == 0 || l == 3 ? 0 : 0.5));
            const double stride = std::clamp(m_going - 0.75 * side * m_turning, -1.2, 1.2);
            const double stepping = std::min(1.0, std::max(1.5 * std::max(std::abs(m_going), std::abs(m_turning)), stumble));
            double hip = fold + lean, out = 0.14, knee = -2 * fold;
            if (m_jump < 0)
            {
                const double lift = stepping * std::max(0.0, std::sin(beat));
                hip += -0.32 * stride * std::cos(beat) + 0.35 * lift;
                knee -= 0.75 * lift;
            }
            if (reflexes)
            {
                const Rig::Part &shin = m_rig.parts[2 + 2 * l];
                const Vec3 foot = turned(home, shin.at - trunk.at) - (Vec3{HIP_X[l], -6, HIP_Z[l]} - trunk.center);
                const auto fix = m_network.think({up.x * 2, up.z * side * 2, (tall - 9) / 4, speed.x / 20, speed.y / 20, speed.z * side / 20,
                                                  spin.x * side / 4, spin.y * side / 4, spin.z / 4, std::sin(beat), std::cos(beat), m_going, m_turning * side,
                                                  m_touch[l] ? 1.0 : 0.0, front, foot.x / 4, foot.z * side / 4 + crouch, air});
                const double say = crouch > 0 ? 0.08 : 1; // While it folds and stretches to jump, rhythm has the last word
                hip += 0.7 * say * fix[0];
                out += 0.8 * say * fix[1];
                knee += 0.7 * say * fix[2];
                m_effort += (std::abs(fix[0]) + std::abs(fix[1]) + std::abs(fix[2])) / 12;
            }
            m_rig.joints[1 + 2 * l].aim = about({1, 0, 0}, -side * out) * about({0, 0, 1}, std::clamp(hip, -1.4, 1.6));
            m_rig.joints[2 + 2 * l].aim = about({0, 0, 1}, std::clamp(knee, -2.4, 0.1));
        }
    }

    void Walker::step()
    {
        decide();
        m_rig.step(FRAME, SUBSTEPS, upright() < 0.8 || height() < 7);
        for (int l = 0; l < 4; ++l)
            m_touch[l] = std::any_of(&m_rig.feet[4 * l], &m_rig.feet[4 * l] + 4, [](const Rig::Corner &c) { return c.press > 0; });
    }

}
