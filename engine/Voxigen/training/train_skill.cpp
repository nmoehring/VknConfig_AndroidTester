// Puts a new network on top of what someone knows, as in the app, and tells how well that goes (see VoxFollow.hpp).
//   ./skill <motion.txt> <which person> <rounds> <name> <neurons> <most> <loose, 0 to 1> [file with what is known already]
// MORE is added to the motion's words, like MORE="practice flat hills rubble 60 gravity 60 to 150 shoves 100 yield 50".
// IN is the file of a world to practise in.
// NONE=1 trains the first network by itself instead. OUT is a file to write all of it to.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <thread>

#include "VoxFollow.hpp"
#include "VoxRecipe.hpp"
using namespace voxigen;
static std::string all(const char *file) { std::ifstream in{file}; return {std::istreambuf_iterator<char>(in), {}}; }
int main(int many, char **args)
{
    const std::string text = all(args[1]) + "\n" + (std::getenv("MORE") ? std::getenv("MORE") : "");
    Motion motion = Motion::read(text);
    const Puppet who = Puppet::person(std::stoi(args[2]));
    std::vector<Follower> bodies(2, Follower{who, motion});
    if (const char *world = std::getenv("IN"))
    {
        Recipe place{all(world), 1};
        place.grow(place.steps());
        const auto field = std::make_shared<Field>(Field::of(place, 0.375 / (Follower::TALL / who.hips())));
        std::printf("%d wide, %zu starts\n", field->wide, field->starts.size());
        for (auto &b : bodies) b.in(field, 1, field->starts[0][0], field->starts[0][1]);
    }
    Knowledge below{FollowNetwork::learned()};
    if (many > 8) below = Knowledge::read(Motion::read(all(args[8]))).value();
    std::vector<int> ranked;
    const bool none = std::getenv("NONE");
    Knowledge knows = none ? below : Teacher::onTop(below, args[4], std::stoi(args[5]), bodies[0], &ranked);
    if (!none) { std::printf("linked to"); for (int l : knows.skills.back().links) std::printf(" %d", l); std::puts(""); }
    Teacher teacher{knows, std::stod(args[7]), std::stoi(args[6]), std::getenv("LEVEL") ? std::atof(std::getenv("LEVEL")) : 0.5};
    teacher.ranked(ranked);
    const auto began = std::chrono::steady_clock::now();
    const auto exam = [&](const Knowledge &k, double level)
    {
        double score = 0, stood = 0;
        std::vector<double> s(24), l(24);
        std::vector<std::thread> threads;
        for (size_t t = 0; t < 2; ++t) threads.emplace_back([&, t] { for (size_t i = t; i < s.size(); i += 2) s[i] = Teacher::live(bodies[t], k, 900000 + static_cast<uint32_t>(i), level, &l[i]); });
        for (auto &t : threads) t.join();
        for (size_t i = 0; i < s.size(); ++i) score += s[i] / 24, stood += l[i] / 24;
        std::printf("   at %.1f: %.3f, up %.0f%%", level, score, stood * 100);
    };
    std::printf("before"), exam(below, 1.2), exam(below, 1.6), std::puts("");
    for (int r = 1; r <= std::stoi(args[3]); ++r)
    {
        std::vector<float> scores(2 * Teacher::PAIRS);
        std::vector<double> lasted(scores.size());
        std::vector<std::thread> threads;
        for (size_t t = 0; t < 2; ++t)
            threads.emplace_back([&, t] { Knowledge k = teacher.knows(); for (size_t i = t; i < scores.size(); i += 2) k.numbers(teacher.attempt(static_cast<int>(i))), scores[i] = static_cast<float>(Teacher::live(bodies[t], k, teacher.meets(static_cast<int>(i)), teacher.level(), &lasted[i])); });
        for (auto &t : threads) t.join();
        double stood = 0;
        for (double l : lasted) stood += l / static_cast<double>(lasted.size());
        teacher.learn(scores, stood);
        if (r % 50 == 0)
        {
            std::printf("%4.0f s, round %d, level %.2f, %d neurons:", std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(), r, teacher.level(), none ? 0 : teacher.knows().skills.back().neurons);
            exam(teacher.now(), 1.2), exam(teacher.now(), 1.6), std::puts(""), std::fflush(stdout);
        }
    }
    if (const char *out = std::getenv("OUT")) { teacher.now().write(motion); std::ofstream{out} << motion.write(); }
}
