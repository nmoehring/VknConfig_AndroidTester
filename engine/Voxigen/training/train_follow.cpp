// Tries how well and how fast someone learns to follow a motion, as they do in the app (see VoxFollow.hpp).
//   ./follow <motion.txt> <which person> <rounds> [file to write the letters to]
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <thread>

#include "VoxFollow.hpp"
using namespace voxigen;
int main(int, char **args)
{
    std::ifstream in{args[1]};
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    Motion motion = Motion::read(text);
    if (const char *more = std::getenv("MORE")) motion = Motion::read(text + "\n" + more);
    const Puppet who = Puppet::person(std::stoi(args[2]));
    const double level_ = std::getenv("FROM_NOTHING") ? 0 : 0.5;
    std::vector<Follower> bodies(2, Follower{who, motion});
    std::printf("legs: %d\n", bodies[0].stands());
    Teacher teacher{std::getenv("FROM_NOTHING") ? std::vector<float>{} : FollowNetwork::learned().numbers()};
    if (!std::getenv("FROM_NOTHING")) teacher.become(teacher.numbers(), 0, 0.5); // As in the app
    const auto began = std::chrono::steady_clock::now();
    const auto exam = [&](const std::vector<float> &w, double level)
    {
        double score = 0, stood = 0, l;
        for (uint32_t i = 0; i < 20; ++i) score += Teacher::live(bodies[0], w, 900000 + i, level, &l), stood += l;
        std::printf("  at %.1f: %.3f, up %.0f%% of the time\n", level, score / 20, stood * 5);
    };
    exam(teacher.numbers(), 0.6), exam(teacher.numbers(), 1);
    const auto time = std::chrono::steady_clock::now();
    { double l; for (int i = 0; i < 10; ++i) Teacher::live(bodies[0], teacher.numbers(), i, 0, &l); }
    std::printf("one life of 3.5 s: %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - time).count() / 20);
    for (int r = 1; r <= std::stoi(args[3]); ++r)
    {
        std::vector<float> scores(2 * Teacher::PAIRS);
        std::vector<double> lasted(scores.size());
        std::vector<std::thread> threads;
        for (int t = 0; t < 2; ++t)
            threads.emplace_back([&, t] { for (size_t i = t; i < scores.size(); i += 2) scores[i] = static_cast<float>(Teacher::live(bodies[t], teacher.attempt(static_cast<int>(i)), teacher.round(), teacher.level(), &lasted[i])); });
        for (auto &t : threads) t.join();
        double stood = 0, mean = 0;
        for (size_t i = 0; i < scores.size(); ++i) stood += lasted[i] / scores.size(), mean += scores[i] / scores.size();
        teacher.learn(scores, stood);
        if (r % 25 == 0)
        {
            std::printf("%5.1f s, round %d, level %.2f: %.3f, up %.0f%%\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(), r, teacher.level(), mean, stood * 100);
            if (r % 50 == 0) exam(teacher.numbers(), 1);
            std::fflush(stdout);
        }
    }
    if (std::getenv("SHOW"))
        for (int k = 0; k < 4; ++k)
        {
            Follower &b = bodies[0];
            b.help = 0, b.place(0, 0, 0, k / 4.0);
            const auto n = FollowNetwork::from(teacher.numbers());
            for (int f = 0; f < 300 && !b.fallen(); ++f)
            {
                b.step(n);
                if (f % 20 == 19) std::printf("%d:%4.1f x%5.1f z%5.1f way%5.2f off%4.0f v%5.1f well%4.2f |", f, b.at().y, b.at().x, b.at().z, b.way(), b.off(), b.rig().speed().x, b.well());
            }
            std::printf("\n");
        }
    const std::string letters = FollowNetwork::from(teacher.numbers()).write();
    exam(FollowNetwork::read(letters)->numbers(), 1), exam(FollowNetwork::read(letters)->numbers(), 2);
}
