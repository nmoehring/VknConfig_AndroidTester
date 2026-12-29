// How well people do: whether they stay up, how they land, and whether they get up again. The last line is for comparing.
//   g++ -std=c++20 -O3 -I../include exam_person.cpp ../VoxPerson.cpp ../VoxRig.cpp ../VoxShell.cpp ../VoxDag.cpp -pthread -o exam && ./exam
#include "VoxPerson.hpp"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <functional>
#include <thread>
using namespace voxigen;
static double share(int many, const std::function<double(int)> &one) // The average, with every processor at it
{
    std::vector<double> all(static_cast<size_t>(many));
    std::atomic<int> next{0};
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); ++t)
        threads.emplace_back([&] { for (int i; (i = next++) < many;) all[static_cast<size_t>(i)] = one(i); });
    for (auto &t : threads) t.join();
    double sum = 0;
    int count = 0;
    for (double v : all) if (v >= 0) sum += v, ++count;
    return sum / std::max(1, count);
}
static Person someone(int i) { Person p{[](double, double) { return 0.0; }, static_cast<Person::Look>(i % Person::Looks)}; p.place(0, 0, i); return p; }
int main()
{
    const double shoved = share(384, [](int i)
    {
        Person p = someone(i);
        const double a = i * 0.77, fast = 8 + i % 3 * 4;
        for (int t = 0; t < 360; ++t)
        {
            p.order(t > 30 ? 0.7 : 0, 0);
            if (t == 150 + i % 40) p.push({fast * std::cos(a), 0, fast * std::sin(a)}, 1);
            p.step();
            if (p.fallen()) return 0.0;
        }
        return 1.0;
    });
    const double turns = share(384, [](int i)
    {
        Person p = someone(i);
        for (int t = 0; t < 900; ++t)
        {
            p.order(t > 30 ? i % 4 * 0.25 : 0, (i % 3 - 1) * (t / 200 % 2) * 0.5);
            p.step();
            if (p.fallen()) return 0.0;
        }
        return 1.0;
    });
    const double up = share(384, [](int i)
    {
        Person p = someone(i);
        const double a = i * 0.77;
        p.push({50 * std::cos(a), 0, 50 * std::sin(a)}, 4);
        for (int t = 0; t < 200 && !p.down(); ++t) p.step();
        if (!p.down()) return -1.0;
        double stood = 0;
        for (int t = 0; t < 900 && stood < 1; ++t) p.step(), stood = p.down() ? 0 : stood + Person::FRAME;
        return stood >= 1 ? 1.0 : 0.0;
    });
    const double far = share(48, [](int i) { Person p = someone(i); for (int t = 0; t < 600; ++t) p.order(t > 30 ? 0.7 : 0, 0), p.step(); const Vec3 at = p.pose(Person::Pelvis).at; return p.fallen() ? -1.0 : std::hypot(at.x, at.z) / 9.5; });
    for (double go : {0.0, 0.7}) // How much they shake: how much every part's turning jerks from frame to frame, and what they spend
    {
        double spends = 0;
        const double shakes = share(16, [&](int i) { Person p = someone(i); std::vector<Vec3> a(p.rig().parts.size()), b = a; double sum = 0; for (int t = 0; t < 300; ++t) { p.order(t > 30 ? go : 0, 0), p.step(); for (size_t k = 0; k < a.size(); ++k) { const Vec3 s = p.rig().parts[k].spin; if (t > 90) sum += length(s - a[k] * 2 + b[k]) / static_cast<double>(a.size()) / 209; b[k] = a[k], a[k] = s; } } return sum; });
        for (int i = 0; i < 8; ++i) { Person p = someone(i); for (int t = 0; t < 300; ++t) { p.order(t > 30 ? go : 0, 0), p.step(); if (t > 90) spends += p.rig().spent * 60 / (p.rig().mass() * p.rig().gravity * p.tall()) / 209 / 8; } }
        std::printf("RESULT at %.1f: shakes %.2f, spends %.2f\n", go, shakes, spends);
    }
    std::printf("RESULT soft %.2f shoved %.3f turns %.3f up %.3f pace %.2f all %.3f\n", Person::SOFT, shoved, turns, up, far, (shoved + turns + up) / 3);
}
