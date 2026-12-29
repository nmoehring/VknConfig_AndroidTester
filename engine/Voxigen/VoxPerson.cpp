#include "include/VoxPerson.hpp"
#include "include/VoxShell.hpp"

#include <algorithm>

#include "include/VoxMaterial.hpp"
#include "include/VoxLandingNetwork.hpp"
#include "include/VoxPeople.hpp"
#include "include/VoxPersonNetwork.hpp"
#include "include/VoxRisePlan.hpp"
#include "include/VoxSkins.hpp"
#include "include/VoxTightPlan.hpp"

namespace voxigen
{
    namespace
    {
        constexpr double PI = 3.14159265358979;
        constexpr Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
        double wrapped(double a) { return a - std::round(a / (2 * PI)) * 2 * PI; }
        double smooth(double t)
        {
            t = std::clamp(t, 0.0, 1.0);
            return t * t * (3 - 2 * t);
        }
        constexpr std::array<int, Person::PARTS> ABOVE{0, Person::Pelvis, Person::Chest, Person::Pelvis, Person::LeftThigh, Person::LeftShin, Person::LeftFoot,
                                                       Person::Pelvis, Person::RightThigh, Person::RightShin, Person::RightFoot, Person::Chest, Person::LeftArm, Person::Chest, Person::RightArm};
    }
    // Of all their weight. Measured on people, by others.
    static constexpr std::array<double, Person::PARTS> SHARE{0.145, 0.345, 0.075, 0.120, 0.048, 0.013, 0.005, 0.120, 0.048, 0.013, 0.005, 0.028, 0.0245, 0.028, 0.0245};
    const double Person::SCALE = 1.0 / PEOPLE_FINE;

    const BalanceNetwork &BalanceNetwork::learned()
    {
        static const BalanceNetwork network = []
        {
            BalanceNetwork n;
            std::copy_n(LEARNED_BALANCE.begin(), SIZE, n.weights.begin());
            std::copy_n(LEARNED_BALANCE.begin() + SIZE, HABITS, n.habits.begin());
            return n;
        }();
        return network;
    }

    const LandingNetwork &LandingNetwork::learned()
    {
        static const LandingNetwork network = []
        {
            LandingNetwork n;
            std::copy_n(LEARNED_LANDING.begin(), SIZE, n.weights.begin());
            return n;
        }();
        return network;
    }
    const RisePlan &RisePlan::learned()
    {
        static const RisePlan plan{LEARNED_RISE};
        return plan;
    }
    const RisePlan &RisePlan::tight()
    {
        static const RisePlan plan{LEARNED_TIGHT};
        return plan;
    }

    VoxDag Person::growPart(int part, Look look)
    {
        const PersonPart &p = PEOPLE[look][part];
        const int nx = p.size[0], ny = p.size[1], nz = p.size[2];
        std::vector<uint8_t> all;
        for (const uint8_t *run = p.runs; static_cast<int>(all.size()) < nx * ny * nz; run += 2)
            all.insert(all.end(), run[0], run[1]);
        VoxDag tree{6};
        tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
                   { return static_cast<int>(x) < nx && static_cast<int>(y) < ny && static_cast<int>(z) < nz ? all[(z * ny + y) * nx + x] : 0u; });
        return tree;
    }

    Person::Skin Person::skin(int which, Look look)
    {
        const PersonSkin &s = voxigen::SKINS[look][which];
        const int *c = PEOPLE[look][s.part].corner;
        return {s.part, s.finer, {static_cast<double>(s.corner[0] - c[0]), static_cast<double>(s.corner[1] - c[1]), static_cast<double>(s.corner[2] - c[2])}};
    }
    const float *Person::eyes(Look look) { return voxigen::EYES[look][0]; }
    VoxDag Person::growSkin(int which, Look look)
    {
        const PersonSkin &s = voxigen::SKINS[look][which];
        const int nx = s.size[0], ny = s.size[1], nz = s.size[2];
        std::vector<uint8_t> all;
        for (const uint8_t *run = s.runs; static_cast<int>(all.size()) < nx * ny * nz; run += 2) all.insert(all.end(), run[0], run[1]);
        VoxDag tree{std::max({nx, ny, nz}) > 64 ? 7u : 6u};
        tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
                   { return static_cast<int>(x) < nx && static_cast<int>(y) < ny && static_cast<int>(z) < nz ? all[(z * ny + y) * nx + x] : 0u; });
        return tree;
    }
    VoxDag Person::growBare(int part, Look look)
    {
        const VoxDag whole = growPart(part, look);
        for (const PersonSkin &s : voxigen::SKINS[look])
            if (s.part == part)
            {
                const auto grid = whole.grid();
                const int from = s.cut - PEOPLE[look][part].corner[1];
                VoxDag tree{6};
                tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material { return static_cast<int>(y) >= from ? grid[(static_cast<size_t>(z) * 64 + y) * 64 + x] : 0; });
                return tree;
            }
        return whole;
    }

    Person::Place Person::place(int part, Look look)
    {
        const PersonPart &p = PEOPLE[look][part];
        return {{p.corner[0], p.corner[1], p.corner[2]}, {p.joint[0], p.joint[1], p.joint[2]}, part ? ABOVE[part] : -1};
    }

    Person::Person(std::function<double(double, double)> ground, Look look, const BalanceNetwork &network) : m_network(network)
    {
        m_rig.ground = std::move(ground);
        m_rig.gravity = GRAVITY;
        m_rig.parts.resize(PARTS);
        m_rig.joints.resize(PARTS);
        const auto corner = [&](int i) { const int *c = PEOPLE[look][i].corner; return Vec3{c[0] * SCALE, c[1] * SCALE, c[2] * SCALE}; };
        const auto joint = [&](int i) { const double *j = PEOPLE[look][i].joint; return Vec3{j[0] * SCALE, j[1] * SCALE, j[2] * SCALE}; };
        const auto size = [&](int i) { const int *s = PEOPLE[look][i].size; return Vec3{s[0] * SCALE, s[1] * SCALE, s[2] * SCALE}; };
        // Weighing a body takes longer than building it, and there are only so many
        static const std::array<std::vector<Rig::Part>, Looks> WEIGHED = []
        {
            std::array<std::vector<Rig::Part>, Looks> out;
            for (int who = 0; who < Looks; ++who)
            {
                Rig rig;
                rig.parts.resize(PARTS);
                for (int i = 0; i < PARTS; ++i)
                    rig.weigh(i, growPart(i, static_cast<Look>(who)), SCALE, 1.1);
                // Drawn large or small, a part weighs its share of a real body, or a big head would topple them
                const double all = rig.mass();
                for (int i = 0; i < PARTS; ++i)
                    rig.unbalance(i, SHARE[i] * all * rig.parts[i].lighter, {});
                out[who] = rig.parts;
            }
            return out;
        }();
        m_rig.parts = WEIGHED[look];
        static const std::array<std::vector<std::shared_ptr<const Shell>>, Looks> SHELLS = []
        {
            std::array<std::vector<std::shared_ptr<const Shell>>, Looks> out;
            for (int who = 0; who < Looks; ++who)
                for (int i = 0; i < PARTS; ++i) out[who].push_back(Shell::of(growPart(i, static_cast<Look>(who)), SCALE));
            return out;
        }();
        m_rig.shells = SHELLS[look];
        m_rig.steps.assign(PARTS, 0);
        for (int l = 0; l < 2; ++l) m_rig.steps[LeftFoot + LEG * l] = m_rig.steps[LeftFoot + 1 + LEG * l] = 1;
        // Muscles for a body of this weight: strong at the hip and the knee, less so further out
        const double w = m_rig.mass() * GRAVITY;
        const auto muscle = [&](int i, double strong, double stiff, double drag)
        { m_rig.joints[i] = {ABOVE[i], joint(i) - corner(ABOVE[i]), joint(i) - corner(i), strong * w, stiff * w, 12, {}, drag * w}; };
        muscle(Chest, 6, 40, 0.9);
        muscle(Head, 1, 6, 0.12);
        for (int l = 0; l < 2; ++l)
        {
            const int leg = LeftThigh + LEG * l, arm = LeftArm + 2 * l;
            muscle(leg, 6.5, 42, 0.7);
            muscle(leg + 1, 6, 42, 0.45);
            muscle(leg + 2, 3, 26, 0.28);
            muscle(leg + 3, 0.7, 3, 0.05);
            muscle(arm, 0.5, 1.6, 0.05);
            muscle(arm + 1, 0.3, 1.0, 0.02);
            const Vec3 foot = size(leg + 2), toes = size(leg + 3), ball = joint(leg + 3) - corner(leg + 2);
            for (int c = 0; c < 4; ++c)
                m_rig.feet.push_back({leg + 2, {c & 1 ? ball.x : 0.15, 0, c & 2 ? foot.z : 0.0}});
            for (int c = 0; c < 2; ++c)
                m_rig.feet.push_back({leg + 3, {toes.x, 0, c ? toes.z : 0.0}});
            m_rig.rest.push_back({leg + 1, joint(leg + 1) - corner(leg + 1) + Vec3{1, 0, 0}});
            m_rig.rest.push_back({arm + 1, joint(arm + 1) - corner(arm + 1)});
            m_rig.rest.push_back({arm + 1, {size(arm + 1).x / 2, 0, size(arm + 1).z / 2}});
        }
        if (PERSON_STOPS) this->reaches(Joints::people());
        for (int part : {Pelvis, Chest, Head})
            for (int c = 0; c < 8; ++c)
                m_rig.rest.push_back({part, {c & 1 ? size(part).x : 0.0, c & 4 ? size(part).y : 0.0, c & 2 ? size(part).z : 0.0}});
        for (int i = 0; i < PARTS; ++i)
            m_stiff[i] = m_rig.joints[i].stiff, m_strong[i] = m_rig.joints[i].strong, m_drag[i] = m_rig.joints[i].drag;
        // What others can bump into. The toes are too small to matter.
        const auto flesh = [&](int part, Vec3 from, Vec3 to, double wide) { m_rig.flesh.push_back({part, from, to, wide}); };
        for (int part : {Pelvis, Chest})
        { // Wide from side to side
            const Vec3 s = size(part);
            const double r = s.x / 2;
            flesh(part, {r, r, r}, {r, r, s.z - r}, r);
            if (part == Chest)
                flesh(part, {r, s.y - r, r}, {r, s.y - r, s.z - r}, r);
        }
        for (int part : {Head, LeftThigh, LeftShin, RightThigh, RightShin, LeftArm, LeftHand, RightArm, RightHand})
        {
            const Vec3 s = size(part);
            const double r = std::min(2.0, (s.x + s.z) / 4);
            flesh(part, {s.x / 2, r, s.z / 2}, {s.x / 2, std::max(r, s.y - r), s.z / 2}, r);
        }
        for (int part : {LeftFoot, RightFoot})
        {
            const Vec3 s = size(part);
            flesh(part, {0.6, 0.7, s.z / 2}, {s.x - 0.6, 0.7, s.z / 2}, 0.7);
        }
        m_ankle = joint(LeftFoot).y - corner(LeftFoot).y;
        m_leg = joint(LeftThigh).y - joint(LeftFoot).y;
        m_wide = (joint(RightThigh).z - joint(LeftThigh).z) / 2;
        place(0, 0, 0);
        m_rig.feelSelf(SOFT);
        m_rig.calm = PERSON_CALM;
    }

    void Person::reaches(const Joints &how)
    {
        // Two bones of the back are one part here, so what they do adds up
        for (const auto &[part, name, sided] : {std::tuple{Chest, "chest", false}, {Head, "head", false}, {LeftThigh, "thigh", true}, {LeftShin, "shin", true}, {LeftFoot, "foot", true}, {LeftToes, "toes", true}, {LeftArm, "upperarm", true}, {LeftHand, "forearm", true}})
            for (int l = 0; l < (sided ? 2 : 1); ++l)
                if (const Reach *r = how.of(name))
                    m_rig.joints[static_cast<size_t>(part + l * (part >= LeftArm ? 2 : LEG))].reaches(*r, sided && !l ? -1 : 1, PERSON_FIRM);
    }
    void Person::stand(double way)
    {
        for (Rig::Corner &c : m_rig.rest) c.skin = 1;
        for (Rig::Corner &c : m_rig.feet) c.skin = 1;
        m_facing = way;
        m_going = m_turning = m_shift = m_rested = m_arms = m_swing = m_sets = 0;
        m_swings = -1, m_since = 1;
        m_planted = {way, way};
        m_down = -1, m_up = 0;
        for (int i = 0; i < PARTS; ++i)
            m_rig.joints[i].stiff = m_stiff[i], m_rig.joints[i].strong = m_strong[i], m_rig.joints[i].drag = m_drag[i];
    }
    void Person::place(double x, double z, double way)
    {
        stand(way);
        m_press = {0.5, 0.5};
        m_along = m_across = {};
        for (Rig::Joint &joint : m_rig.joints)
            joint.aim = {};
        const Quat facing = about(Y, -way);
        const Vec3 hips = m_rig.joints[LeftThigh].on; // From the corner of the pelvis
        m_rig.assemble(Vec3{x, m_rig.ground(x, z) + m_leg + m_ankle, z} + turned(facing, m_rig.parts[Pelvis].center - Vec3{hips.x, hips.y, hips.z + m_wide}), facing);
    }
    double Person::height() const { return m_rig.parts[Pelvis].at.y - m_rig.ground(m_rig.parts[Pelvis].at.x, m_rig.parts[Pelvis].at.z); }
    double Person::way() const
    {
        const Vec3 f = turned(m_rig.parts[Pelvis].turn, X);
        return std::atan2(f.z, f.x);
    }

    void Person::lift(int l)
    {
        const Vec3 leg = turned(about(Y, m_facing), turned(m_rig.parts[LeftThigh + LEG * l].turn, Y));
        m_from[l] = std::atan2(-leg.x, leg.y);
        m_fromOut[l] = std::atan2(-leg.z, leg.y);
        m_swings = l;
        m_swing = 0;
    }

    void Person::decide()
    {
        const auto habit = [&](int i, double first, double wide) { return first + wide * m_network.habits[i]; };
        const Rig::Part &pelvis = m_rig.parts[Pelvis], &chest = m_rig.parts[Chest];
        m_going += std::clamp(m_forward - m_going, -0.04, 0.04);
        m_turning += std::clamp(m_turn - m_turning, -0.05, 0.05);
        // The way they mean to face goes round a little ahead of them, never far
        const double actual = way();
        m_facing = actual + std::clamp(wrapped(m_facing + 2.0 * m_turning * FRAME - actual), -0.5, 0.5);
        const Quat facing = about(Y, -m_facing), home = back(facing);
        // A foot that carries stays as it was put down, and the hip turns over it
        std::array<Quat, 2> planted;
        for (int l = 0; l < 2; ++l)
        {
            const Vec3 toe = turned(m_rig.parts[LeftFoot + LEG * l].turn, X);
            if (m_press[l] < 0.1)
                m_planted[l] = std::atan2(toe.z, toe.x);
            planted[l] = about(Y, -m_planted[l]);
        }

        // What they feel, as seen from the way they face
        const Vec3 up = turned(home, turned(chest.turn, Y)), hips = turned(home, turned(pelvis.turn, Y)), spin = turned(home, chest.spin);
        const Vec3 middle = m_rig.center(), speed = turned(home, m_rig.speed());
        std::array<Vec3, 2> foot; // Each ankle, next to the middle of their weight
        for (int l = 0; l < 2; ++l)
        {
            const Rig::Part &f = m_rig.parts[LeftFoot + LEG * l];
            foot[l] = turned(home, f.at + turned(f.turn, m_rig.joints[LeftFoot + LEG * l].self - f.center) - middle);
        }
        const double wanted = PACE * m_going, tall = middle.y - m_rig.ground(middle.x, middle.z);
        const double swayTime = std::sqrt(std::max(4.0, tall) / GRAVITY); // How long a fall takes to get going

        // Where their weight is about to be. Whatever is past their feet, they fall to.
        const double catchX = speed.x * swayTime, catchZ = speed.z * swayTime;
        const int ahead = foot[1].x > foot[0].x;
        const double between = (foot[0].x + foot[1].x) / 2, spread = foot[1].z - foot[0].z;
        const bool tipping = catchX > foot[ahead].x + 2.9 || catchX < foot[1 - ahead].x - 1.0 || catchZ > foot[1].z + 0.9 || catchZ < foot[0].z - 0.9 || std::hypot(up.x, up.z) > 0.4;
        const bool untidy = std::abs(foot[0].x - foot[1].x) > 2.4 || spread < 2.2 || spread > 5.5 || std::abs(between) > 2.8 || std::abs(wrapped(m_facing - actual)) > 0.3;
        const bool walks = std::abs(m_going) > 0.05, turns = std::abs(m_turning) > 0.05;

        m_since += FRAME;
        if (m_swings >= 0)
        {
            m_swing += FRAME / habit(0, 0.34, 0.10);
            const bool down = m_swing > 0.55 && m_press[m_swings] > 0.12;
            if (down || m_swing > 1.25)
                m_swings = -1, m_since = 0;
        }
        if (m_swings < 0 && (walks || turns || tipping || (untidy && m_since > 0.12)))
        {
            // The foot behind may go once their weight has rolled over the one ahead. From standing,
            // that means leaning until they begin to fall.
            const bool apart = std::abs(foot[0].x - foot[1].x) > 1.2;
            int first = apart ? 1 - ahead : std::abs(catchZ) > 1.6 ? catchZ > 0 : m_press[0] > m_press[1] ? 1 : 0;
            const double other = foot[1 - first].x;
            // Before the first step their weight goes over the foot that stays
            if (!apart && !tipping && m_since > 0.3)
                m_favourite = m_press[1] >= m_press[0] ? 1 : -1, m_sets = std::min(1.0, m_sets + 2 * FRAME);
            const bool ready = apart || m_since <= 0.3 || m_press[m_favourite > 0] > 0.72 || m_sets >= 1;
            const bool over = m_going >= 0 ? catchX > other + habit(1, -0.6, 1.5) : catchX < other + 1;
            if (m_sets > 0 && !tipping)
                first = m_favourite < 0;
            if (tipping || (ready && ((m_since > habit(2, 0.05, 0.05) && over) || (!walks && m_since > 0.1) || (m_since > 0.7 && m_since < 0.9) || m_sets >= 1)))
                lift(first), m_sets = 0;
        }
        if (!walks && !turns)
            m_sets = 0;
        const bool still = !stepping() && ((!walks && !turns) || m_sets > 0);

        // Resting: most of the weight on one leg, until it has had enough
        if (still && m_sets == 0 && (m_rested += FRAME) > m_stay)
        {
            m_favourite = -m_favourite;
            m_rested = 0;
            m_stay = 3 + std::fmod(m_stay * 7.3 + 1.7, 5); // Never quite the same
        }
        m_shift += ((still ? m_favourite : 0) - m_shift) * (m_sets > 0 ? 0.10 : still ? 0.03 : 0.15);
        m_arms += ((tipping && std::hypot(up.x, up.z) > 0.2 ? 1 : 0) - m_arms) * (tipping ? 0.15 : 0.04);

        std::array<std::array<double, 8>, 2> fixes{};
        m_effort = 0;
        for (int l = 0; l < 2 && reflexes; ++l)
        {
            const double side = l ? 1 : -1;
            const Vec3 ankle = m_rig.parts[LeftFoot + LEG * l].at;
            const double here = m_rig.ground(middle.x, middle.z);
            const auto sight = [&](double far) { const Vec3 p = ankle + turned(facing, {far, 0, 0}); return std::clamp((m_rig.ground(p.x, p.z) - here) / 2, -2.0, 2.0); };
            fixes[l] = m_network.think({up.x * 3, up.z * side * 3, hips.x * 3, hips.z * side * 3, spin.x * side / 3, spin.y * side / 3, spin.z / 3,
                                        speed.x / 15, speed.z * side / 8, (speed.x - wanted) / 10, foot[l].x / 5, foot[l].z * side / 4 - 0.5, foot[1 - l].x / 5, -foot[1 - l].z * side / 4 - 0.5,
                                        m_press[l], m_along[l], m_across[l] * side, m_press[1 - l],
                                        m_swings == l ? 1.0 : 0.0, m_swings == l ? m_swing : 0.0, m_swings == 1 - l ? 1.0 : 0.0, m_swings == 1 - l ? m_swing : 0.0, std::min(1.0, m_since * 2),
                                        m_going, m_turning * side, m_shift * side, tall / m_leg - 1.3,
                                        sight(0), sight(5), std::sin(m_facing - actual) * 2 * side});
            for (double f : fixes[l])
                m_effort += std::abs(f) / 16;
        }

        // The hips stay level over the leg that carries. The chest leans to where they want to go, and
        // that takes everything else along.
        const double hurry = std::clamp((wanted - speed.x) / PACE, -0.6, 0.6);
        const double lean = habit(3, 0.10, 0.12) * m_going + habit(4, 0.16, 0.2) * hurry + 0.15 * (fixes[0][6] + fixes[1][6]);
        const double bow = 0.12 * (fixes[1][7] - fixes[0][7]);
        const Quat hipsAim = facing * about(Z, -0.4 * lean), chestAim = facing * about(Z, -lean) * about(X, bow - 0.05 * m_shift);
        m_rig.joints[Chest].aim = back(pelvis.turn) * chestAim;

        std::array<double, 2> pitch{};
        for (int l = 0; l < 2; ++l)
        {
            const int thigh = LeftThigh + LEG * l;
            const double side = l ? 1 : -1;
            const std::array<double, 8> &fix = fixes[l];
            Quat &hip = m_rig.joints[thigh].aim, &knee = m_rig.joints[thigh + 1].aim, &sole = m_rig.joints[thigh + 2].aim, &toe = m_rig.joints[thigh + 3].aim;
            const Quat shin = back(m_rig.parts[thigh + 1].turn);
            const Vec3 limb = turned(home, turned(m_rig.parts[thigh].turn, Y));
            pitch[l] = std::atan2(-limb.x, limb.y);
            toe = {};
            const bool swings = m_swings == l;
            // A leg in the air is loose, so that its weight carries it, and it tugs on the hips
            const double loose = swings ? habit(5, 0.45, 0.25) : 1;
            for (int i = 0; i < 2; ++i)
                m_rig.joints[thigh + i].stiff = m_stiff[thigh + i] * std::clamp(loose, 0.1, 1.0);

            if (swings)
            { // Towards the place that will catch them
                const double u = m_swing;
                const double toX = habit(6, 0.75, 0.4) * speed.x * swayTime + habit(7, 0.20, 0.3) * (speed.x - wanted) * swayTime + habit(8, 0.4, 1.5) * m_going - 0.4;
                const double toZ = side * (habit(9, 0.9, 0.8) + 0.35) + habit(10, 0.95, 0.4) * speed.z * swayTime;
                const double reach = std::clamp(toX / m_leg, -0.7, 0.8), wide = std::clamp((toZ - side * m_wide) / m_leg, -0.5, 0.5);
                const double t = smooth(u / habit(11, 0.8, 0.15)), lift = std::sin(PI * std::clamp(u / 0.85, 0.0, 1.0));
                const double bend = std::max(0.03, habit(12, 1.05, 0.4) * lift + 0.08 + 0.4 * fix[2]);
                const double ahead_ = m_from[l] + (reach - m_from[l]) * t + 0.5 * bend + 0.45 * fix[0];
                const double out = m_fromOut[l] + (wide - m_fromOut[l]) * t + 0.3 * fix[1] * side;
                hip = back(pelvis.turn) * facing * about(X, -out) * about(Z, ahead_);
                knee = about(Z, -bend);
                sole = shin * facing * about(Z, habit(13, 0.12, 0.2) + 0.3 * fix[3]) * about(X, 0.2 * fix[4]);
                continue;
            }
            // A foot on the ground. The hip holds the pelvis up over it. The sole rests flat, and presses
            // with its front or its heel to move their weight.
            const bool trails = m_swings < 0 ? foot[l].x < foot[1 - l].x - 1.5 && walks : false;
            const double push = trails ? habit(14, 0.35, 0.3) * std::abs(m_going) : std::clamp((-foot[l].x - 2) / 4, 0.0, 1.0) * habit(15, 0.30, 0.3) * std::abs(m_going);
            const double slack = still ? std::max(0.0, -m_shift * side) * habit(16, 0.28, 0.1) : 0;
            const Quat over = hipsAim * about(Z, 0.3 * fix[0]) * about(X, 0.3 * fix[1] * side + 0.06 * m_shift);
            hip = back(over) * m_rig.parts[thigh].turn;
            if (still) // The hips go sideways until they rest on one leg
            {
                const double sway = habit(17, 0.115, 0.08) * m_shift - side * 0.02 + 0.15 * fix[1] * side;
                hip = back(hipsAim * about(X, 0.06 * m_shift)) * facing * about(X, sway) * about(Z, slack * 0.55 + 0.02 + 0.2 * fix[0]);
            }
            knee = about(Z, -habit(18, 0.06, 0.1) - slack + 0.25 * fix[2]);
            const double lead = walks ? habit(19, 1.2, 1.2) * hurry * 2 : 0; // To set off, let go in front
            const double along = std::clamp(habit(20, 0.11, 0.1) * (foot[l].x + 1.0 + lead - catchX) + 0.25 * fix[3], -0.4, 0.3);
            const double across = std::clamp(habit(21, 0.10, 0.1) * (catchZ - foot[l].z) * (still ? 0.3 : 1) + 0.25 * fix[4] * side, -0.25, 0.25);
            sole = shin * planted[l] * about(Z, along - push) * about(X, across);
            toe = about(Z, 0.7 * push + 0.2 * fix[5]);
        }

        // Each arm goes with the other leg. It hangs, mostly, and goes out when falling.
        for (int l = 0; l < 2; ++l)
        {
            const double side = l ? 1 : -1;
            m_rig.joints[LeftArm + 2 * l].aim = about(X, -side * (0.16 + 0.8 * m_arms)) * about(Z, habit(22, 0.75, 0.3) * pitch[1 - l] - 0.08);
            m_rig.joints[LeftHand + 2 * l].aim = about(Z, 0.16 + 0.45 * std::abs(m_going) + 0.3 * m_arms);
        }
        m_looking += std::clamp(m_look - m_looking, -0.05, 0.05);
        Quat level = back(chest.turn) * about(Y, -(actual + m_looking)) * about(Z, -0.3 * lean);
        if (level.w < 0)
            level = {-level.w, -level.x, -level.y, -level.z};
        m_rig.joints[Head].aim = level.w > 0.8 ? level : Quat{};

        // Too far over for a step to save them: what is left is to land well
        const double tilt = std::hypot(up.x, up.z);
        if (rises && braces && tilt > 0.55 && up.x * speed.x + up.z * speed.z > 0)
            m_down = 0;
    }

    // Hip, hip outwards, knee, ankle, shoulder, shoulder outwards, elbow, back, back sideways
    static constexpr std::array<double, 9> LEAST{-0.5, -0.8, 0, -0.7, -1.0, -1.1, 0, -0.4, -0.5}, MOST{2.4, 0.9, 2.6, 0.8, 3.0, 1.4, 2.3, 1.2, 0.5};

    void Person::bend(const std::array<std::array<double, 9>, 2> &to, double fast)
    {
        for (int l = 0; l < 2; ++l)
            for (size_t i = 0; i < to[l].size(); ++i) // Muscles take their time
                m_bends[l][i] += std::clamp(std::clamp(to[l][i], LEAST[i], MOST[i]) - m_bends[l][i], -fast, fast);
        const double lean = (m_bends[0][7] + m_bends[1][7]) / 2, bow = (m_bends[1][8] - m_bends[0][8]) / 2;
        m_rig.joints[Chest].aim = about(Z, -lean) * about(X, bow);
        for (int l = 0; l < 2; ++l)
        {
            const std::array<double, 9> &b = m_bends[l];
            const double side = l ? 1 : -1;
            const int thigh = LeftThigh + LEG * l, arm = LeftArm + 2 * l;
            m_rig.joints[thigh].aim = about(X, -side * b[1]) * about(Z, b[0]);
            m_rig.joints[thigh + 1].aim = about(Z, -b[2]);
            m_rig.joints[thigh + 2].aim = about(Z, b[3]);
            m_rig.joints[thigh + 3].aim = {};
            m_rig.joints[arm].aim = about(X, -side * b[5]) * about(Z, b[4]);
            m_rig.joints[arm + 1].aim = about(Z, b[6]);
        }
    }

    // A network that feels how they fall changes the plan of how to land
    void Person::land(const std::array<std::array<double, 9>, 2> &plan, double t)
    {
        const Rig::Part &pelvis = m_rig.parts[Pelvis], &chest = m_rig.parts[Chest];
        const Vec3 up = turned(back(chest.turn), Y), hips = turned(back(pelvis.turn), Y), spin = turned(back(chest.turn), chest.spin);
        const Vec3 middle = m_rig.center(), speed = turned(back(pelvis.turn), m_rig.speed());
        std::array<Vec3, 2> foot;
        for (int l = 0; l < 2; ++l)
            foot[l] = turned(back(pelvis.turn), m_rig.parts[LeftFoot + LEG * l].at - middle);
        std::array<std::array<double, 9>, 2> to = plan;
        for (int l = 0; l < 2; ++l)
        {
            const double side = l ? 1 : -1;
            const auto will = lander->think({up.x, up.y, up.z * side, hips.x, hips.y, hips.z * side, spin.x * side / 4, spin.y * side / 4, spin.z / 4,
                                             height() / tall(), foot[l].x / 8, foot[l].y / 8, foot[1 - l].x / 8, foot[1 - l].y / 8, m_press[l], m_press[1 - l],
                                             speed.x / 15, speed.y / 15, std::min(1.0, t), std::clamp(t - 1, 0.0, 1.0), std::clamp(t - 2, 0.0, 1.0), foot[l].z * side / 4 - 0.5});
            constexpr std::array<double, 9> FREE{1.3, 0.6, 1.4, 0.6, 1.8, 0.8, 1.2, 0.9, 0.5};
            for (size_t i = 0; i < FREE.size(); ++i)
                to[l][i] += FREE[i] * will[i];
        }
        bend(to, 0.2);
    }

    void Person::strain()
    {
        const bool lands = m_down < LANDS;
        for (int i = 1; i < PARTS; ++i)
        { // Arms are strong enough to lean on
            const bool arm = i >= LeftArm, leg = i >= LeftThigh && !arm;
            m_rig.joints[i].stiff = m_stiff[i] * (arm ? lands ? 5 : 10 : lands && leg ? 0.4 : 1);
            m_rig.joints[i].strong = m_strong[i] * (arm ? 5 : lands && leg ? 0.5 : 1);
            m_rig.joints[i].drag = m_drag[i] * (arm ? 3 : 1);
        }
    }

    // First they land: hands out to where they fall, knees and elbows that give, and the head kept
    // away from the ground. Then they get up the way anyone would. From the front: hands under them,
    // onto their knees, feet in, and up. From the back or a side they roll over first.
    void Person::rise()
    {
        const double before = m_down;
        m_down += FRAME;
        m_effort = 1;
        if (before == 0)
        { // From how they were
            for (int l = 0; l < 2; ++l)
            {
                const auto forward = [&](int part, int from) { const Vec3 u = turned(back(m_rig.parts[from].turn), turned(m_rig.parts[part].turn, Y)); return std::atan2(-u.x, u.y); };
                m_bends[l] = {std::clamp(forward(LeftThigh + LEG * l, Pelvis), -0.5, 1.5), 0.1, std::clamp(-forward(LeftShin + LEG * l, LeftThigh + LEG * l), 0.0, 2.0), 0,
                              std::clamp(forward(LeftArm + 2 * l, Chest), -1.0, 2.0), 0.2, 0.3, 0, 0};
            }
            const Vec3 up = turned(about(Y, way()), turned(m_rig.parts[Chest].turn, Y));
            m_falls = Vec3{up.x, 0, up.z} * (1 / std::max(1e-6, std::hypot(up.x, up.z)));
            m_lies = 0, m_tries = m_settled = 0, m_pose = 0;
            m_stretch = 0, m_failed = 0;
            strain();
        }
        const double ahead = std::max(0.0, m_falls.x), behind = std::max(0.0, -m_falls.x);
        std::array<std::array<double, 9>, 2> to{};
        if (m_down < LANDS)
        {
            for (int l = 0; l < 2; ++l)
            {
                const double there = std::max(0.0, m_falls.z * (l ? 1 : -1));
                to[l] = {0.5 + 0.5 * behind, 0.2, 0.9, 0, 1.4 * ahead + 0.5 * there - 0.7 * behind, 0.25 + 0.9 * there + 0.3 * behind, 0.35, 0.1 + 0.5 * behind, 0};
            }
            m_rig.joints[Head].aim = about(Z, braces ? 0.5 * ahead - 0.8 * behind : 0);
            if (braces)
                land(to, m_down);
            else // Like a sack
            {
                for (auto &b : to)
                    b = {0.4, 0.1, 0.6, 0, 0.3, 0.2, 0.4, 0, 0};
                bend(to, 0.2);
            }
            return;
        }
        if (before < LANDS)
            strain();
        const Rig::Part &pelvis = m_rig.parts[Pelvis], &chest = m_rig.parts[Chest];
        static constexpr double STRETCH = 1.2;
        const RisePlan &way_ = m_failed & 1 ? *squeezes : *riser; // Where that didn't do, the way for tight spots, and then in turns
        // Lying folded up gets uncomfortable. Whoever couldn't get up stretches out first, arms and legs long and
        // light enough to slide, which also pushes them off whatever they lie against. Then they try again.
        const auto slides = [&](double much) { for (Rig::Corner &c : m_rig.rest) c.skin = much; for (Rig::Corner &c : m_rig.feet) c.skin = much; };
        const auto stretches = [&] { ++m_failed, m_stretch = STRETCH, m_lies = 0, m_pose = 0, m_tries = m_settled = 0; };
        if (m_stretch > 0)
        {
            m_stretch -= FRAME;
            slides(m_stretch > 0 ? 0.25 : 1);
            const bool over = m_failed & 1; // Arms over the head, or beside them
            for (auto &b : to)
                b = {0, 0.12, 0, 0, over ? 2.8 : 0.1, over ? 0.2 : 0.5, 0.1, 0, 0};
            m_rig.joints[Head].aim = {};
            bend(to, 0.12);
            return;
        }
        if (m_lies == 0)
        {
            const double face = turned(chest.turn, X).y, side = turned(chest.turn, Z).y;
            m_settled = face < (m_settled > 0 ? -0.45 : -0.6) ? m_settled + FRAME : 0;
            if (m_settled == 0 && upright() < 0.7)
            { // On the back or a side: an arm and a leg go over, the back twists after them, and they lie on their front
                if (m_pose == 0 && (m_tries == 0 || std::abs(side) > 0.35))
                    m_rolls = side > 0 ? 1 : -1; // The side that is on top, or will be
                m_tries += FRAME;
                // The arm and the leg on top: hip, hip outwards, knee, shoulder, shoulder outwards. Those
                // below: hip, knee, shoulder. How far the back twists and bends, and for how long to try.
                static constexpr std::array<double, 11> ROLL{1.6, -0.7, 1.2, 1.5, -1.0, -0.2, 0.1, 2.8, 1.0, 0.3, 1.5};
                std::array<double, 11> r;
                for (size_t i = 0; i < r.size(); ++i)
                    r[i] = ROLL[i] + 0.5 * way_.numbers[RisePlan::ROLL + i];
                const double rests = m_pose ? 0.5 : 0; // Flat on the ground again first
                if (m_tries > std::clamp(r[10], 0.5, 2.5) + rests)
                {
                    m_tries = 0, ++m_pose, m_rolls = -m_rolls; // Not that way, then
                    if (m_pose == 3) return stretches();
                }
                const int top = m_rolls > 0;
                m_rig.joints[Head].aim = about(Y, 0.6 * m_rolls);
                if (m_tries < rests)
                {
                    for (auto &b : to)
                        b = {0, 0.1, 0.1, 0, 0.2, 0.5, 0.2, 0, 0};
                    bend(to, 0.2);
                    return;
                }
                to[top] = {r[0], r[1], r[2], 0, r[3], r[4], 0.2, r[9], 0};
                to[1 - top] = {r[5], 0, r[6], 0, r[7], 0, 0.1, r[9], 0};
                bend(to, 0.16);
                m_rig.joints[Chest].aim = m_rig.joints[Chest].aim * about(Y, std::clamp(r[8], -1.2, 1.2) * m_rolls);
                return;
            }
            if (m_settled > 0 && m_settled < 0.3 && upright() < 0.7)
            { // Arms out, or they would roll on
                for (auto &b : to)
                    b = {0, 0.2, 0.1, 0, 0.9, 0.9, 1.0, 0, 0};
                m_rig.joints[Head].aim = {};
                bend(to, 0.2);
                return;
            }
            m_lies = 1, m_settled = 0;
            m_tries = 0, m_pose = 0, m_were = m_bends;
        }
        constexpr int POSES = RisePlan::POSES, BENDS = RisePlan::BENDS;
        // How long, and then hip, hip outwards, knee, ankle, shoulder, shoulder outwards, elbow, back
        static constexpr double FIRST[POSES][BENDS + 1]{
            {0.4, 0.0, 0.10, 0.2, 0.0, 0.9, 0.5, 2.0, 0.0},   // Hands beside the chest
            {0.6, 1.5, 0.15, 1.6, 0.5, 1.6, 0.2, 0.2, 0.0},   // Hands and knees
            {0.5, 2.2, 0.20, 2.3, 0.6, 1.7, 0.2, 0.1, 0.2},   // Feet in
            {0.4, 2.0, 0.20, 2.2, 0.6, 1.2, 0.3, 0.3, 0.4},   // Weight over them
            {0.5, 1.0, 0.10, 1.2, 0.3, 0.6, 0.2, 0.3, 0.3},   // Up
            {0.6, 0.0, 0.05, 0.05, 0.0, 0.0, 0.1, 0.2, 0.0}};
        const float *learned = way_.numbers.data();
        const auto &first = FIRST;
        const double lasts = std::clamp(first[m_pose][0] + 0.2 * learned[m_pose * (BENDS + 1)], 0.1, 1.5);
        m_tries += FRAME;
        const double u = smooth(m_tries / lasts);
        // Where their weight is, from between their feet
        const Quat home = about(Y, way());
        const Vec3 middle = m_rig.center(), under = (m_rig.parts[LeftFoot].at + m_rig.parts[RightFoot].at) * 0.5;
        const Vec3 off = turned(home, middle - under), speed = turned(home, m_rig.speed());
        const float *keep = learned + POSES * (BENDS + 1);
        const double steady = std::min(1.0, m_press[0] + m_press[1]); // Only feet that carry can do anything about it
        const double tips = std::clamp(off.x / 5, -1.0, 1.0), rush = std::clamp(speed.x / 12, -1.0, 1.0);
        for (int l = 0; l < 2; ++l)
        {
            for (int b = 0; b < BENDS; ++b)
                to[l][b] = m_were[l][b] + (first[m_pose][b + 1] + 0.5 * learned[m_pose * (BENDS + 1) + b + 1] - m_were[l][b]) * u;
            to[l][3] += steady * ((-0.35 + 0.3 * keep[0]) * tips + (-0.3 + 0.3 * keep[1]) * rush);
            to[l][0] += steady * ((0.0 + 0.4 * keep[2]) * tips + (0.0 + 0.4 * keep[3]) * rush);
            to[l][7] += steady * ((-0.2 + 0.4 * keep[4]) * tips + (-0.2 + 0.4 * keep[5]) * rush);
        }
        m_rig.joints[Head].aim = {};
        bend(to, 0.16);
        if (m_tries >= lasts)
        {
            m_were = to, m_tries = 0;
            if (++m_pose == POSES) // Not up yet: have another look at how they lie, and try again
                return stretches();
        }
        // Up, with their weight on their feet: from here on they balance as they always do
        const bool stands = upright() > 0.88 && turned(pelvis.turn, Y).y > 0.8 && height() > 0.86 * tall() && m_press[0] + m_press[1] > 0.4;
        m_up = stands ? m_up + FRAME : 0;
        if (m_up > 0.03)
            stand(way());
    }

    void Person::step() { step({this}); }
    void Person::step(const std::vector<Person *> &people, const std::vector<Rig::Post> &posts)
    {
        std::vector<Rig *> rigs;
        std::vector<char> lying;
        for (Person *p : people)
        {
            if (p->rises && !p->down() && p->fallen())
                p->m_down = 0;
            p->down() ? p->rise() : p->decide();
            rigs.push_back(&p->m_rig);
            lying.push_back(p->lies());
        }
        Rig::step(rigs, lying, posts, FRAME, 14);
        for (Person *p : people)
            p->feel();
    }
    void Person::feel()
    {
        const double weight = m_rig.mass() * GRAVITY;
        m_rig.bumped /= 14 * weight, m_rig.bumpedBy = m_rig.bumpedBy * (1 / (14 * weight));
        for (int l = 0; l < 2; ++l)
        {
            const Rig::Corner *c = &m_rig.feet[CORNERS * l];
            double sum = 0, front = 0, edge = 0;
            for (int i = 0; i < CORNERS; ++i)
            {
                sum += c[i].press;
                front += c[i].press * (i > 3 ? 1.0 : i & 1 ? 0.5 : -1.0);
                edge += c[i].press * ((i > 3 ? i & 1 : i & 2) ? 1.0 : -1.0);
            }
            const double soft = 0.4;
            m_press[l] += (std::min(2.5, sum / weight) - m_press[l]) * soft;
            m_along[l] += ((sum > 0 ? front / sum : 0) - m_along[l]) * soft;
            m_across[l] += ((sum > 0 ? edge / sum : 0) - m_across[l]) * soft;
        }
    }
}
