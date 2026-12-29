// Teaches the network and the habits in VoxPerson.hpp, and writes them to VoxPersonNetwork.hpp.
//
//   g++ -std=c++20 -Ofast -march=native -I../include train_person.cpp ../VoxPerson.cpp ../VoxRig.cpp ../VoxShell.cpp ../VoxDag.cpp -pthread -o train
//   ./train <minutes> <file to write> [the file to go on from]
//
// See evolve.hpp for how. In a life someone is told to stand, walk and turn, on ground that may be
// uneven, with more weight on one side, and is pushed now and then.
#include "VoxPerson.hpp"
#include "evolve.hpp"
#ifdef HANDED // With this, and all of the engine: in half of their lives a learned walk takes the body over now and then, and what is learned here has to go on from there
#include "VoxFolk.hpp"
using Body = voxigen::Folk;
static const std::array<std::shared_ptr<const voxigen::Folk::Gait>, 4> &gaits()
{
    static const auto all = []
    {
        std::ifstream in{std::getenv("GAIT")};
        const voxigen::Motion m = voxigen::Motion::read({std::istreambuf_iterator<char>(in), {}});
        std::array<std::shared_ptr<const voxigen::Folk::Gait>, 4> out;
        for (int l = 0; l < 4; ++l) out[static_cast<size_t>(l)] = voxigen::Folk::Gait::of(m, static_cast<voxigen::Person::Look>(l));
        return out;
    }();
    return all;
}
#else
using Body = voxigen::Person;
#endif

using namespace voxigen;

Result live(const BalanceNetwork &network, uint32_t seed, double hard, bool reflexes, int frames = 540)
{
    std::mt19937 random{seed};
    const auto between = [&](double a, double b) { return a + (b - a) * (random() % 100001) / 100000.0; };
    const double bumps = random() % 3 == 0 ? between(0, 1.2) * hard : 0;
    const uint32_t land = random();
    const auto post = [&](int x, int z) { uint32_t h = (x * 73856093u) ^ (z * 19349663u) ^ land; h = (h ^ (h >> 13)) * 1274126177u; return bumps * ((h >> 8) % 1000) / 1000.0; };
    const auto look = static_cast<Person::Look>(random() % Person::Looks);
    Body p{[&](double x, double z)
    {
        if (bumps == 0) return 0.0;
        x /= 6, z /= 6;
        const int ix = static_cast<int>(std::floor(x)), iz = static_cast<int>(std::floor(z));
        const double u = x - ix, v = z - iz;
        return (post(ix, iz) * (1 - u) + post(ix + 1, iz) * u) * (1 - v) + (post(ix, iz + 1) * (1 - u) + post(ix + 1, iz + 1) * u) * v;
    }, look, network};
    p.reflexes = reflexes;
    p.unbalance(between(0.9, 1 + 0.3 * hard), {between(-0.5, 0.5) * hard, between(-0.5, 0.5) * hard, between(-0.7, 0.7) * hard});
    p.place(0, 0, between(-3, 3));
#ifdef HANDED
    if (seed % 2) p.walks(gaits()[look]);
#endif

    Result out;
    double forward = 0, turn = 0, along = 0, across = 0, turning = 0, lastWay = p.way(), settled = 0;
    std::array<Vec3, 2> soles{};
    std::array<bool, 2> carried{};
    double told_ = 0, turned_ = 0;
    std::vector<Vec3> spins, spun;
    const double ease = random() % 3 ? between(0.008, 0.03) : 1;
    int next = 20 + random() % 40, shove = 80 + random() % 100;
    const auto near = [](double off, double wide) { return std::exp(-off * off / (wide * wide)); };
    for (int i = 0; i < frames; ++i)
    {
        if (i == next)
        {
            next += 80 + random() % 120;
            const uint32_t what = random() % 10;
            forward = what < 4 ? 0 : what < 8 ? between(0.2, 1) : 0;
            turn = what >= 5 ? between(-1, 1) * (what == 8 ? 0.5 : 1) : 0;
            settled = 0;
        }
        if (i == shove)
        {
            shove += 120 + random() % 120;
            const double a = between(0, 6.283), fast = between(4, 10 + 22 * hard);
            p.push({fast * std::cos(a), 0, fast * std::sin(a)}, between(-1, 4));
            settled = 0;
        }
        // Told all at once, or as slowly as those in charge of a town would
        told_ += std::clamp(forward - told_, -ease, ease), turned_ += std::clamp(turn - turned_, -ease, ease);
        p.order(told_, turned_);
        if (told_ != forward || turned_ != turn)
            settled = 0;
        p.step();
        if (p.down())
        {
            out.fell = true;
            out.reward -= 150; // Worth avoiding, however late
            break;
        }
#ifdef HANDED
        if (p.walking()) { out.reward += 5; lastWay = p.way(), settled = 0, carried = {}, spins.clear(), spun.clear(); continue; } // Somebody else's doing
#endif
        settled += Person::FRAME;
        const double way = p.way(), c = std::cos(way), s = std::sin(way);
        double d = way - lastWay;
        lastWay = way;
        d -= std::round(d / 6.283185) * 6.283185;
        const Vec3 v = p.rig().speed();
        along += (v.x * c + v.z * s - along) * 0.08;
        across += (v.z * c - v.x * s - across) * 0.08;
        turning += (d * 60 - turning) * 0.08;
        // Without the second part it learns to march on the spot, which is the safest way not to fall
        const double told = Person::PACE * told_, kept = told > 0 ? std::clamp(along / told, -0.5, 1.0) : near(along, 4);
        out.reward += 0.6 + 1.0 * near(along - told, 6) + 2.2 * kept + 0.4 * near(across, 4) + 0.7 * near(turning - 1.6 * turned_, 0.7) + 0.6 * near(1 - p.upright(), 0.06)
            + 0.6 * near(p.height() / p.tall() - 0.98, 0.07) - 0.3 * p.effort();
        // What it spends beyond what that takes, and every jerk
        const Rig &rig = p.rig();
        out.reward -= 0.2 * std::clamp(rig.spent / Person::FRAME / (rig.mass() * rig.gravity * p.tall()) - 0.6 - 2.2 * std::max(std::abs(told_), std::abs(turned_)), 0.0, 4.0);
        double jerks = 0;
        spins.resize(rig.parts.size()), spun.resize(rig.parts.size());
        for (size_t k = 0; k < rig.parts.size(); ++k) jerks += length(rig.parts[k].spin - spins[k] * 2 + spun[k]), spun[k] = spins[k], spins[k] = rig.parts[k].spin;
        out.reward -= 0.12 * std::min(6.0, jerks / static_cast<double>(rig.parts.size()));
        // Feet that carry stay where they are, and feet that don't are lifted clear
        for (int l = 0; l < 2; ++l)
        {
            const int f = Person::LeftFoot + Person::LEG * l;
            const auto &foot = p.rig().parts[f];
            const Vec3 sole = foot.at + turned(foot.turn, p.rig().feet[Person::CORNERS * l + 1].at - foot.center);
            double load = 0;
            for (int k = 0; k < Person::CORNERS; ++k)
                load += p.rig().feet[Person::CORNERS * l + k].press;
            const bool carries = load > 0.2 * p.rig().mass() * Person::GRAVITY;
            if (carries && carried[l])
                out.reward -= 0.05 * std::min(12.0, std::hypot(sole.x - soles[l].x, sole.z - soles[l].z) * 60) + 0.08 * std::min(5.0, std::abs(foot.spin.y));
            // Like people do: down with the heel, and off with the toes
            if (told > 5 && carries && !carried[l])
                out.reward += p.rig().feet[Person::CORNERS * l].press + p.rig().feet[Person::CORNERS * l + 2].press > 0.5 * load ? 3 : -2;
            if (told > 5 && !carries && carried[l])
                out.reward += 8 * std::clamp(-turned(foot.turn, {1, 0, 0}).y, -0.2, 0.45);
            carried[l] = carries, soles[l] = sole;
        }
        const Vec3 spin = p.rig().parts[Person::Chest].spin;
        out.reward -= 0.03 * std::min(10.0, length(spin));
        if (told_ == 0 && turned_ == 0 && settled > 1.2) // At rest: feet still, and most of the weight on one of them
        {
            out.reward += (p.stepping() ? -0.4 : 0.3) + 0.4 * near(p.weightOn(p.favourite() > 0) - 0.75, 0.2);
            for (int foot : {Person::LeftFoot, Person::RightFoot})
                out.reward -= 0.05 * std::min(4.0, length(p.rig().parts[foot].speed));
        }
    }
    return out;
}

int main(int count, char **args)
{
    return evolve(count, args, BalanceNetwork::SIZE + BalanceNetwork::HABITS, "LEARNED_BALANCE", "train_person.cpp", 0.05,
                  [](const std::vector<double> &w)
                  {
                      BalanceNetwork n;
                      std::copy_n(w.begin(), BalanceNetwork::SIZE, n.weights.begin());
                      std::copy_n(w.begin() + BalanceNetwork::SIZE, BalanceNetwork::HABITS, n.habits.begin());
                      return n;
                  },
                  [](const BalanceNetwork &n, uint32_t seed, double hard, bool reflexes) { return live(n, seed, hard, reflexes); });
}
