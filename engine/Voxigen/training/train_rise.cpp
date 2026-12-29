// Finds how to get up from the ground, and writes it to VoxRisePlan.hpp.
//
//   g++ -std=c++20 -Ofast -march=native -I../include train_rise.cpp ../VoxPerson.cpp ../VoxRig.cpp ../VoxShell.cpp ../VoxDag.cpp -pthread -o rise
//   ./rise <minutes> <file to write> [the file to go on from, and how much they weigh to begin with, front and back]
//
// In a life someone is thrown to the ground, some way or other, and has to get up and stay up.
// Many plans that differ a little are tried, and the next ones are like the best of them. At first
// everything weighs little. It weighs more each time that most of them get up, and only then.
#include "VoxPerson.hpp"
#include "places.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <numeric>
#include <random>
#include <string>
#include <thread>

using namespace voxigen;

struct Life { double reward{0}; bool up{false}; };
Person fallen(int how, uint32_t seed) // how: 0 on their front, 1 just landed
{
    std::mt19937 random{seed};
    const auto between = [&](double a, double b) { return a + (b - a) * (random() % 100001) / 100000.0; };
    const auto ground = std::make_shared<Place>();
    static const bool TIGHT = std::getenv("TIGHT"); // Only those who couldn't get up the usual way learn, there where they couldn't
    if (random() % 3 == 0 || (TIGHT && random() % 2)) ground->edge(between, 1); // Half on an edge, or below one
    Person p{[ground](double x, double z) { return ground->height(x, z); }, static_cast<Person::Look>(random() % Person::Looks)};
    if (TIGHT || random() % 5 < 3) // Beside something, more often than not
    {
        auto place = std::make_shared<Place>();
        for (int i = 0, many = 1 + static_cast<int>(random() % 3); i < many; ++i)
        {
            const double a = between(0, 6.283), far = between(7, 16);
            const double s = between(2, 14), d = between(2, 14), x = std::cos(a), z = std::sin(a);
            place->boxes.push_back({x * far + (x > 0 ? s : -s) * (std::abs(x) > std::abs(z)), z * far + (z > 0 ? d : -d) * (std::abs(x) <= std::abs(z)), s, d, between(8, 40)});
        }
        std::erase_if(place->boxes, [](const Place::Box &b) { return std::abs(b.x) < b.wide + 5 && std::abs(b.z) < b.deep + 5; });
        p.rig().solid = [place](Vec3 at) { return place->solid(at); }, p.rig().grain = 0.5, p.rig().walled = !place->boxes.empty();
    }
    for (int thrown = 0;; ++thrown) // Until they land the right way
    {
        if (TIGHT && thrown > 12) return fallen(how, seed + 7919); // Everyone gets up here
        p.place(0, 0, between(-3, 3));
        const double a = p.way() + between(-3.14, 3.14), fast = between(35, 70);
        p.push({fast * std::cos(a), 0, fast * std::sin(a)}, between(0, 6));
        for (int i = 0; i < 120 && !p.down(); ++i) p.step();
        while (p.down() && p.downFor() < Person::LANDS + 0.02) p.step();
        if (TIGHT)
        {
            while (p.down() && p.downFor() < 14 && !(p.failed() == 1 && p.lying() == 1)) p.step();
            if (p.down() && p.failed() == 1 && p.lying() == 1) return p;
            continue;
        }
        if (how && p.down() && p.lying() == 0) return p;
        while (p.down() && p.downFor() < 5 && p.lying() == 0) p.step();
        if (p.down() && p.lying() == 1 && !how) return p;
    }
}
constexpr int POOL = 400;
Life live(const RisePlan &plan, int how, uint32_t seed, double weighs)
{
    static const std::array<std::vector<Person>, 2> LYING = []
    {
        std::array<std::vector<Person>, 2> out;
        for (int h = 0; h < 2; ++h)
            for (int i = 0; i < POOL; ++i)
                out[h].push_back(fallen(h, 1000u * h + i));
        return out;
    }();
    Person p = LYING[how][seed % POOL];
    p.riser = p.squeezes = &plan;
    Life out;
    if (how) // Only over onto the front, and soon
    {
        for (int i = 0; i < 300; ++i)
        {
            p.step();
            if (p.lying() == 1) { out.up = i < 120; return out; }
            out.reward -= 1 + 0.3 * std::max(0.0, turned(p.pose(Person::Pelvis).turn, {1, 0, 0}).y);
        }
        return out;
    }
    double stood = 0;
    constexpr int FRAMES = 270;
    for (int i = 0; i < FRAMES; ++i)
    {
        p.lighten((1 - weighs) * Person::GRAVITY * Person::FRAME);
        p.step();
        const Vec3 m = p.rig().center(), l = p.pose(Person::LeftFoot).at, r = p.pose(Person::RightFoot).at;
        const double off = std::hypot(m.x - (l.x + r.x) / 2, m.z - (l.z + r.z) / 2), under = std::exp(-off * off / 36);
        const double head = std::clamp(p.pose(Person::Head).at.y / 22, 0.0, 1.0); // Nobody gains by standing on it
        const double low = std::exp(-0.3 * std::max(0.0, std::max(l.y, r.y) - 1.5)); // Feet belong on the ground
        out.reward += head * (0.5 + under * low) + under * low * 0.7 + head * head * under * low * 2;
        if (!p.down()) { stood += Person::FRAME; out.reward += 3; }
        else { if (stood > 0) out.reward -= 60; stood = 0; }
        if (stood > 1.5) { out.reward += 7 * (FRAMES - i - 1); break; }
    }
    out.up = stood > 1.2;
    return out;
}

#ifndef LOOK
int main(int count, char **args)
{
    const double minutes = count > 1 ? std::stod(args[1]) : 1;
    const std::string file = count > 2 ? args[2] : "plan.hpp";
    constexpr int N = RisePlan::SIZE, MANY = 64, BEST = 14, LIVES = 6;
    std::mt19937 random{std::getenv("SEED") ? static_cast<uint32_t>(std::atoi(std::getenv("SEED"))) : 11u};
    std::normal_distribution<double> normal;
    RisePlan mean;
    if (count > 3)
    {
        std::ifstream in{args[3]};
        std::string all{std::istreambuf_iterator<char>(in), {}};
        const char *p = all.c_str() + all.find('{', all.find("LEARNED_")) + 1;
        for (float &m : mean.numbers) { char *e; m = std::strtof(p, &e); p = *e == 'f' ? e + 2 : e + 1; }
    }
    std::array<std::array<double, N>, 2> wide;
    for (auto &w : wide) w.fill(count > 3 && count < 6 ? 0.25 : 0.6);
    std::array<double, 2> weighs{count > 4 ? std::stod(args[4]) : 0.35, 0.35};
    const auto began = std::chrono::steady_clock::now();
    const auto passed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() / 60; };
    for (int step = 1; passed() < minutes; ++step)
        {
            const int how = count > 5 ? 1 : 0, from = how ? RisePlan::ROLL : 0, to = how ? N : RisePlan::ROLL; // With a word more, only the rolling

            std::vector<RisePlan> plans(MANY, mean);
            for (int i = 1; i < MANY; ++i)
                for (int k = from; k < to; ++k)
                    plans[i].numbers[k] += static_cast<float>(wide[how][k] * normal(random));
            std::vector<double> score(MANY), ups(MANY);
            const uint32_t seed = random();
            std::vector<std::thread> threads;
            const int many = std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
            for (int t = 0; t < many; ++t)
                threads.emplace_back([&, t] { for (int i = t; i < MANY; i += many) for (int l = 0; l < LIVES; ++l) { const Life life = live(plans[i], how, seed + l, weighs[how]); score[i] += life.reward, ups[i] += life.up; } });
            for (auto &t : threads) t.join();
            std::vector<int> order(MANY);
            std::iota(order.begin(), order.end(), 0);
            std::sort(order.begin(), order.end(), [&](int a, int b) { return score[a] > score[b]; });
            for (int k = from; k < to; ++k)
            {
                double m = 0, v = 0;
                for (int b = 0; b < BEST; ++b) m += plans[order[b]].numbers[k];
                m /= BEST;
                const double old = mean.numbers[k];
                for (int b = 0; b < BEST; ++b) v += std::pow(plans[order[b]].numbers[k] - old, 2);
                mean.numbers[k] = static_cast<float>(old + 0.6 * (m - old));
                wide[how][k] = std::clamp(0.8 * wide[how][k] + 0.2 * std::sqrt(v / BEST), 0.05, 0.8);
            }
            const double up = std::accumulate(ups.begin(), ups.end(), 0.0) / (MANY * LIVES);
            if (up > 0.48 && weighs[how] < 1)
                weighs[how] = std::min(1.0, weighs[how] + 0.03);
            if (step % 10 == 0)
            {
                std::printf("%5.1f min, step %d: weighs %.2f, up %.0f%%, best %.0f\n", passed(), step, weighs[how], up * 100, score[order[0]] / LIVES);
                std::fflush(stdout);
                std::ofstream out{file};
                out << "// Written by training/train_rise.cpp\n#pragma once\n#include <array>\nnamespace voxigen\n{\n    constexpr std::array<float, " << RisePlan::SIZE << "> LEARNED_" << (std::getenv("TIGHT") ? "TIGHT{" : "RISE{");
                for (int k = 0; k < RisePlan::SIZE; ++k) { char text[32]; std::snprintf(text, sizeof text, "%.4ff%s", mean.numbers[k], k + 1 < RisePlan::SIZE ? "," : ""); out << (k % 12 ? " " : "\n        ") << text; }
                out << "};\n}\n";
            }
        }
}
#endif
