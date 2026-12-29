// Evolution strategies: try the network with many small random changes, each on the same made-up
// lives, and move towards the changes that did well. There is no other teacher.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <numeric>
#include <random>
#include <string>
#include <thread>
#include <vector>

struct Result
{
    double reward{0};
    bool fell{false};
};

/// network(w) makes one from numbers, live(network, seed, hard, reflexes) is a life, name is the array's
template <class Make, class Live>
int evolve(int count, char **args, int N, const std::string &name, const std::string &by, double start, Make network, Live live)
{
    constexpr int PAIRS = 32, LIVES = 4;
    const int THREADS = std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
    const double minutes = count > 1 ? std::stod(args[1]) : 1;
    const std::string file = count > 2 ? args[2] : "network.hpp";
    std::mt19937 random{std::getenv("SEED") ? static_cast<uint32_t>(std::atoi(std::getenv("SEED"))) : 7u}; // Another seed learns another way
    std::normal_distribution<double> normal;
    std::vector<double> best(N), mean(N), first(N), second(N);
    for (double &m : mean)
        m = normal(random) * start;
    if (count > 3)
    {
        std::ifstream in{args[3]};
        std::string all{std::istreambuf_iterator<char>(in), {}};
        const char *p = all.c_str() + all.find(name + "{") + name.size() + 1;
        for (double &m : mean)
        {
            char *end;
            m = std::strtod(p, &end);
            p = *end == 'f' ? end + 2 : end + 1;
        }
    }
    const auto began = std::chrono::steady_clock::now();
    const auto passed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() / 60; };
    const auto exam = [&](const std::vector<double> &w, bool reflexes, double &standing)
    {
        const auto n = network(w);
        std::vector<double> reward(static_cast<size_t>(THREADS));
        std::vector<int> fell(static_cast<size_t>(THREADS));
        std::vector<std::thread> threads;
        for (int t = 0; t < THREADS; ++t)
            threads.emplace_back([&, t] { for (int i = t; i < 200; i += THREADS) { const Result r = live(n, 1000000u + i, 0.8, reflexes); reward[t] += r.reward; fell[t] += r.fell; } });
        for (auto &t : threads) t.join();
        standing = 1 - std::accumulate(fell.begin(), fell.end(), 0) / 200.0;
        return std::accumulate(reward.begin(), reward.end(), 0.0) / 200;
    };
    double standing, top = exam(mean, false, standing);
    std::printf("no reflexes: %.0f, still standing %.0f%%\n", top, standing * 100);
    top = -1e300;
    for (int step = 1; passed() < minutes; ++step)
    {
        const double done = passed() / minutes, again = count > 3 ? 0.4 : 1.0, // Going on from something good, in smaller steps
            sigma = (0.07 - 0.04 * done) * std::sqrt(again), rate = 0.03 * (1 - 0.8 * done) * again, hard = std::min(1.0, 0.15 + (count > 3 ? 0.6 : 2.0 * done));
        std::vector<std::vector<double>> noise(PAIRS, std::vector<double>(N));
        for (auto &n : noise)
            for (double &x : n)
                x = normal(random);
        const uint32_t seed = random();
        std::vector<double> score(2 * PAIRS);
        std::vector<std::thread> threads;
        for (int t = 0; t < THREADS; ++t)
            threads.emplace_back([&, t]
            {
                for (int i = t; i < 2 * PAIRS; i += THREADS)
                {
                    std::vector<double> w = mean;
                    for (int k = 0; k < N; ++k)
                        w[k] += (i % 2 ? -sigma : sigma) * noise[i / 2][k];
                    const auto n = network(w);
                    for (int l = 0; l < LIVES; ++l)
                        score[i] += live(n, seed + l, hard, true).reward;
                }
            });
        for (auto &t : threads) t.join();
        std::vector<int> order(2 * PAIRS);
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [&](int a, int b) { return score[a] < score[b]; });
        std::vector<double> rank(2 * PAIRS);
        for (int i = 0; i < 2 * PAIRS; ++i)
            rank[order[i]] = i / (2.0 * PAIRS - 1) - 0.5;
        const double b1 = 0.9, b2 = 0.99;
        for (int k = 0; k < N; ++k)
        {
            double g = 0;
            for (int i = 0; i < PAIRS; ++i)
                g += (rank[2 * i] - rank[2 * i + 1]) * noise[i][k];
            g = g / PAIRS - 0.003 * mean[k];
            first[k] = b1 * first[k] + (1 - b1) * g;
            second[k] = b2 * second[k] + (1 - b2) * g * g;
            mean[k] += rate * (first[k] / (1 - std::pow(b1, step))) / (std::sqrt(second[k] / (1 - std::pow(b2, step))) + 1e-8);
        }
        if (step % 20 == 0)
        {
            const double r = exam(mean, true, standing);
            std::printf("%5.1f min, step %d: %.0f, still standing %.0f%%\n", passed(), step, r, standing * 100);
            std::fflush(stdout);
            if (r > top)
            {
                top = r;
                std::ofstream out{file};
                out << "// Written by training/" << by << "\n#pragma once\n#include <array>\nnamespace voxigen\n{\n    constexpr std::array<float, " << N << "> " << name << "{";
                for (int k = 0; k < N; ++k)
                {
                    char text[32];
                    std::snprintf(text, sizeof text, "%.5ff%s", mean[k], k + 1 < N ? "," : "");
                    out << (k % 12 ? " " : "\n        ") << text;
                }
                out << "};\n}\n";
            }
        }
    }
    return 0;
}
