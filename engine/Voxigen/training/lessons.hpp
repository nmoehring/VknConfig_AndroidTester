// The recordings on a list: lines of "path [from to]" in seconds
#pragma once
#include "VoxWhole.hpp"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>
using namespace voxigen;

struct Lesson { std::string name; Motion motion; double goes{0.5}, usual{0.5}; int tries{0};
    /// What goes partly is worth trying, and most of all what begins to go that didn't. What seems hopeless is still seen now and then:
    /// it is what makes sense of the rest, once it goes.
    double tempts() const { return 0.25 + 4 * goes * (1 - goes) + 12 * std::max(0.0, goes - usual); }
    std::shared_ptr<const Whole::Plan> plan; double ends{1e9}; };

inline std::vector<Lesson> lessonsOf(const std::string &list)
{
    const auto text = [](const std::string &f) { std::ifstream in{f}; return std::string{std::istreambuf_iterator<char>(in), {}}; };
    std::vector<Lesson> lessons;
    {
        std::ifstream in{list};
        for (std::string l; std::getline(in, l);)
        {
            std::istringstream w{l};
            std::string path;
            double from = 0, to = 1e9;
            if (!(w >> path)) continue;
            w >> from >> to;
            const std::string name = path.substr(path.rfind('/') + 1);
            if (path.ends_with(".txt")) { lessons.push_back({name, Motion::read(text(path))}); continue; }
            const Take take = Take::fromBvh(text(path));
            Motion::Fit how{};
            const int last = static_cast<int>(take.frames.size()) - 1;
            how.loop = Motion::Fit::Once, how.from = std::clamp(static_cast<int>(from * take.rate), Motion::showsPose(take) ? 1 : 0, last - 2), how.to = std::clamp(static_cast<int>(std::min(1e6, to) * take.rate), how.from + 2, last), how.close = 0.5, how.exact = true;
            double off = 0;
            lessons.push_back({name, Motion::from(take, how, &off)});
        }
    }
    if (const char *at = std::getenv("PLANS")) // What was found for them, as far as it goes
        for (Lesson &l : lessons)
        {
            std::ifstream in{std::string{at} + "/" + l.name + ".plan", std::ios::binary};
            int32_t head[4];
            if (!in.read(reinterpret_cast<char *>(head), 16)) continue;
            auto plan = std::make_shared<Whole::Plan>();
            plan->window = head[1];
            const auto rows = [&](std::vector<std::vector<float>> &to, int many, int wide) { to.assign(static_cast<size_t>(many), std::vector<float>(static_cast<size_t>(wide))); for (auto &r : to) in.read(reinterpret_cast<char *>(r.data()), 4 * wide); };
            rows(plan->states, head[0] + 1, head[3]), rows(plan->does, head[0], head[2]);
            l.ends = head[0] * head[1] * Whole::TICK, l.plan = plan;
        }
    return lessons;
}
