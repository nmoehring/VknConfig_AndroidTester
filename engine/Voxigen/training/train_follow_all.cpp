// The first lessons, for everyone: one network that can follow many motions a little, on many bodies. What is
// learned in the app goes on from here. Writes its letters to a file (see VoxFollowNetwork.hpp).
// LEGS=4 is for beasts instead of people.
//   ./all <minutes> <file> [file to go on from] -- in the folder of the recipes
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <thread>

#include "bodies.hpp"
int main(int count, char **args)
{
    const auto read = [](const std::string &f) { std::ifstream in{f}; return std::string{std::istreambuf_iterator<char>(in), {}}; };
    struct Lesson { std::string name; std::vector<Follower> bodies; double level{0}, share{1}; }; // One body for each thread
    const int THREADS = static_cast<int>(std::max(1u, std::thread::hardware_concurrency())); constexpr int PAIRS = 24, AT_ONCE = 4;
    std::vector<Lesson> lessons;
    const auto add = [&](const std::string &motion, const Puppet &who, const std::string &name, const std::string &more = "") { lessons.push_back({motion + " " + name, std::vector<Follower>(THREADS, Follower{who, Motion::read(read("motions/" + motion + ".txt") + more)})}); };
    const int legs = std::getenv("LEGS") ? std::atoi(std::getenv("LEGS")) : 2;
    int who = 0;
    for (const Body &b : bodies(legs))
    {
        add(b.walks, b.who, b.name);
        if (legs == 4) add("breathe", b.who, b.name);
        else if (who < 4)
        {
            add("breathe", b.who, b.name);
            if (who % 2) add("turn", b.who, b.name), add("run", b.who, b.name); else add("sidestep", b.who, b.name), add("dance", b.who, b.name), add("wave", b.who, b.name);
        }
        else if (who % 2) add("breathe", b.who, b.name);
        if (legs == 2) add("relaxed", b.who, b.name); // A real person's walk
        if (legs == 2 && who < 4) add("breathe", b.who, b.name + "-dizzy", "\npractice flat 50 gravity 100 shoves 100 dizzy 50 hold 30 limp 60\n"); // Beside a wall at first
        ++who;
    }
    std::vector<float> from;
    if (count > 3) from = args[3] == std::string{"-"} ? FollowNetwork::learned(std::getenv("LEGS") ? std::atoi(std::getenv("LEGS")) : 2).numbers() : FollowNetwork::read(read(args[3]))->numbers(); // - is what comes with the engine
    Teacher teacher{from, PAIRS};
    if (count > 4) teacher.become(from, static_cast<uint32_t>(std::stoi(args[4])), 0.6);
    if (!from.empty()) for (Lesson &l : lessons) l.level = l.name[0] == 'j' ? 0 : l.name[0] == 'r' || l.name.ends_with("dizzy") || l.name[0] == 't' && legs == 4 ? 0.2 : l.name[0] == 'w' && l.name.find("person") == std::string::npos ? 0.4 : 0.8;
    const auto began = std::chrono::steady_clock::now();
    const auto passed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() / 60; };
    std::mt19937 random{std::getenv("SEED") ? static_cast<uint32_t>(std::atoi(std::getenv("SEED"))) : 3u};
    for (int r = 1; passed() < std::stod(args[1]); ++r)
    {
        std::vector<size_t> now;
        while (now.size() < AT_ONCE) // Half of them are about walking
        {
            const size_t k = random() % lessons.size();
            if ((now.size() >= 2 || (lessons[k].name.starts_with(legs == 4 ? "trot" : "walk") || lessons[k].name.starts_with("relaxed"))) && std::find(now.begin(), now.end(), k) == now.end()) now.push_back(k);
        }
        std::vector<float> scores(2 * PAIRS);
        std::vector<std::vector<double>> stood(AT_ONCE, std::vector<double>(scores.size()));
        std::atomic<size_t> next{0};
        std::vector<std::thread> threads;
        for (int t = 0; t < THREADS; ++t)
            threads.emplace_back([&, t] { for (size_t i; (i = next++) < scores.size();) { const auto w = teacher.attempt(static_cast<int>(i)); for (size_t k = 0; k < AT_ONCE; ++k) scores[i] += static_cast<float>(Teacher::live(lessons[now[k]].bodies[static_cast<size_t>(t)], w, teacher.round() * 5 + static_cast<uint32_t>(k), lessons[now[k]].level, &stood[k][i])); } });
        for (auto &t : threads) t.join();
        for (size_t k = 0; k < AT_ONCE; ++k)
        {
            double all = 0;
            for (double s : stood[k]) all += s / static_cast<double>(scores.size());
            double &level = lessons[now[k]].level;
            level = std::clamp(level + (all > 0.85 ? 0.04 : all > 0.7 ? 0.015 : all < 0.45 ? -0.02 : 0), 0.0, 1.6);
        }
        teacher.learn(scores, 0.5);
        if (r % 40 == 0)
        {
            std::printf("%5.1f min, round %d:", passed(), r);
            for (Lesson &l : lessons)
            {
                double sum = 0, one;
                for (uint32_t s = 0; s < 4; ++s) Teacher::live(l.bodies[0], teacher.numbers(), 700000 + s, 1, &one), sum += one / 4;
                std::printf(" %s %.0f%% (%.2f)", l.name.c_str(), sum * 100, l.level);
            }
            std::puts(""), std::fflush(stdout);
            std::ofstream{args[2]} << FollowNetwork::from(teacher.numbers()).write();
        }
    }
    std::ofstream{args[2]} << FollowNetwork::from(teacher.numbers()).write();
}
