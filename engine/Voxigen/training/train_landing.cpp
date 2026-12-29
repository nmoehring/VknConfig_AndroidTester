// Teaches the network that lets people down gently when they fall, and writes it to VoxLandingNetwork.hpp.
//
//   g++ -std=c++20 -Ofast -march=native -I../include train_landing.cpp ../VoxPerson.cpp ../VoxRig.cpp ../VoxShell.cpp ../VoxDag.cpp -pthread -o landing
//   ./landing <minutes> <file to write> [the file to go on from]
//
// A life is one fall. The head should not hit anything, the face least of all, and the chest and
// the hips should come down slowly. Hands, knees, elbows and shoulders are there to be landed on.
#include "VoxPerson.hpp"
#include "evolve.hpp"

using namespace voxigen;

Result live(const LandingNetwork &network, uint32_t seed, double, bool)
{
    std::mt19937 random{seed};
    const auto between = [&](double a, double b) { return a + (b - a) * (random() % 100001) / 100000.0; };
    Person p{[](double, double) { return 0.0; }, static_cast<Person::Look>(random() % Person::Looks)};
    p.lander = &network;
    p.place(0, 0, between(-3, 3));
    const double walks = random() % 2 ? between(0.3, 0.9) : 0;
    for (int i = 0; i < 50; ++i)
        p.order(walks, 0), p.step();
    const double a = between(0, 6.283), fast = between(24, 48);
    p.push({fast * std::cos(a), 0, fast * std::sin(a)}, between(0, 6));
    for (int i = 0; i < 90 && !p.down(); ++i)
        p.step();
    Result out;
    if (!p.down())
        return out;
    while (p.down() && p.downFor() < Person::LANDS + 0.1)
    {
        std::array<double, Person::PARTS> speed;
        for (int i = 0; i < Person::PARTS; ++i)
            speed[i] = length(p.rig().parts[i].speed);
        p.step();
        std::array<double, Person::PARTS> hit{};
        for (const Rig::Corner &c : p.rig().rest)
            if (c.press > 0 && c.pressed == 0)
                hit[c.part] = speed[c.part];
        const bool face = turned(p.pose(Person::Head).turn, {1, 0, 0}).y < -0.5;
        if (hit[Person::Head] > 4)
            out.fell = true;
        out.reward -= hit[Person::Head] * (face ? 3 : 2) + hit[Person::Chest] * 0.5 + hit[Person::Pelvis] * 0.4;
        out.reward -= 0.15 * std::max(0.0, 5 - p.pose(Person::Head).at.y); // Even without a hit it should not lie on it
        for (int part : {Person::Chest, Person::Head, Person::LeftArm, Person::RightArm}) // No flailing
            out.reward -= 0.004 * std::min(40.0, length(p.rig().parts[part].spin));
    }
    return out;
}

int main(int count, char **args)
{
    return evolve(count, args, LandingNetwork::SIZE, "LEARNED_LANDING", "train_landing.cpp", 0.05,
                  [](const std::vector<double> &w)
                  {
                      LandingNetwork n;
                      std::copy_n(w.begin(), LandingNetwork::SIZE, n.weights.begin());
                      return n;
                  },
                  live);
}
