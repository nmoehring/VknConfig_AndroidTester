// Teaches the leg network in VoxWalker.hpp, and writes it to VoxWalkerNetwork.hpp.
//
//   g++ -std=c++20 -Ofast -march=native -I../include train_walker.cpp ../VoxWalker.cpp ../VoxRig.cpp ../VoxShell.cpp ../VoxDag.cpp -pthread -o train
//   ./train <minutes> <file to write> [the file to go on from]
//
// See evolve.hpp for how. A life has bumpy
// ground, a trunk that is heavier on some side, orders that keep changing, jumps and pushes.
#include "VoxWalker.hpp"
#include "evolve.hpp"

using namespace voxigen;

Result live(const LegNetwork &network, uint32_t seed, double hard, bool reflexes = true, int frames = 360)
{
    std::mt19937 random{seed};
    const auto between = [&](double a, double b) { return a + (b - a) * (random() % 100001) / 100000.0; };
    const double bumps = random() % 2 ? between(0, 1.6) * hard : 0;
    const uint32_t land = random();
    const auto post = [&](int x, int z) { uint32_t h = (x * 73856093u) ^ (z * 19349663u) ^ land; h = (h ^ (h >> 13)) * 1274126177u; return bumps * ((h >> 8) % 1000) / 1000.0; };
    Walker w{[&](double x, double z)
    {
        if (bumps == 0) return 0.0;
        x /= 5, z /= 5;
        const int ix = static_cast<int>(std::floor(x)), iz = static_cast<int>(std::floor(z));
        const double u = x - ix, v = z - iz;
        return (post(ix, iz) * (1 - u) + post(ix + 1, iz) * u) * (1 - v) + (post(ix, iz + 1) * (1 - u) + post(ix + 1, iz + 1) * u) * v;
    }, network};
    w.reflexes = reflexes;
    if (random() % 2)
        w.setLoad(static_cast<Walker::Load>(random() % Walker::Loads));
    w.unbalance(between(0.8, 1 + 0.5 * hard), {between(-1, 1) * hard, between(-0.5, 1) * hard, between(-1, 1) * hard});
    w.place(0, 0, between(-3, 3));

    Result out;
    double forward = 0, turn = 0, along = 0, across = 0, turning = 0, lastWay = w.way();
    int next = 40, shove = 60 + random() % 60;
    for (int i = 0; i < frames; ++i)
    {
        if (i == next)
        {
            next += 60 + random() % 60;
            const uint32_t what = random() % 8;
            forward = what < 2 ? 0 : what < 6 ? between(0.4, 1) : what == 6 ? between(-0.8, -0.3) : 0;
            turn = what == 2 || what == 7 ? between(-1, 1) : 0;
            w.order(forward, turn);
            if (random() % 4 == 0)
                w.jump();
        }
        if (i == shove)
        {
            shove += 70 + random() % 80;
            const double a = between(0, 6.283), fast = between(4, 8 + 18 * hard);
            w.push({fast * std::cos(a), 0, fast * std::sin(a)}, between(0, 3));
        }
        w.step();
        if (w.fallen())
        {
            out.fell = true;
            break;
        }
        const double way = w.way(), c = std::cos(way), s = std::sin(way);
        double d = way - lastWay;
        lastWay = way;
        if (d > 3.1416) d -= 6.2832;
        if (d < -3.1416) d += 6.2832;
        const Vec3 v = w.speed();
        along += (v.x * c + v.z * s - along) * 0.12;
        across += (v.z * c - v.x * s - across) * 0.12;
        turning += (d * 60 - turning) * 0.12;
        const auto near = [](double off, double wide) { return std::exp(-off * off / (wide * wide)); };
        const double up = w.upright();
        out.reward += 0.5 + 1.2 * near(along - 18 * forward, 7) + 0.5 * near(across, 5) + 0.8 * near(turning - 1.6 * turn, 0.8) + 0.8 * near(1 - up, 0.12) - 0.4 * w.effort();
        if (forward == 0 && turn == 0 && !w.jumping()) // Rest is rest: no treading on the spot
        {
            double busy = 0;
            for (int part = 1; part < 9; ++part)
                busy += std::min(8.0, w.speedOf(part)) / 8;
            out.reward -= 0.1 * busy;
        }
        const Vec3 spin = w.spin();
        out.reward -= 0.02 * std::min(10.0, std::abs(spin.x) + std::abs(spin.z));
        // Without this it learns to sprawl, which is hard to tip over, and never to leave the ground
        double wide = 0;
        for (int leg = 1; leg < 9; leg += 2)
        {
            const Vec3 hip = w.pose(leg).at, foot = w.pose(leg + 1).at;
            wide += std::hypot(foot.x - hip.x, foot.z - hip.z) / 4;
        }
        if (w.jumping())
            out.reward += 0.12 * std::clamp(w.height() - 10, 0.0, 12.0);
        else
            out.reward += 1.0 * near(w.height() - 9.7, 1.7) - 0.25 * std::max(0.0, wide - 1.6);
    }
    return out;
}

int main(int count, char **args)
{
    return evolve(count, args, LegNetwork::SIZE, "LEARNED", "train_walker.cpp", 0.12,
                  [](const std::vector<double> &w) { LegNetwork n; std::copy(w.begin(), w.end(), n.weights.begin()); return n; },
                  [](const LegNetwork &n, uint32_t seed, double hard, bool reflexes) { return live(n, seed, hard, reflexes); });
}
