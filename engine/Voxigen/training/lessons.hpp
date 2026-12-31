// The recordings on a list: lines of "path [from to]" in seconds
#pragma once
#include "VoxWhole.hpp"
#include "VoxTurns.hpp"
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
    double tempts() const { return school ? !open ? 0 : corner ? 1 : 1 + 3 * std::clamp(rises() / 0.04, 0.0, 1.0) : 0.25 + 4 * goes * (1 - goes) + 12 * std::max(0.0, goes - usual); }
    // At school: only what is open is practised. One round of what has turned its corner, up to four of what climbs fastest
    bool school{false}, open{true}, corner{false}, tasting{false};
    int since{0};
    double early{0}, late{0}; // How the first and the second half of a taste went
    double rises() const { return since < 600 ? 0.04 : std::max(0.0, goes - usual); }
    void opens() { open = true, corner = tasting = false, since = 0; }
    void tastes() { open = tasting = true, corner = false, since = 0, early = late = 0; }
    /// How curious a taste has made them: it goes partly, and it went better at the end than at the beginning
    double curious() const { return 4 * late * (1 - late) + 6 * std::max(0.0, late - early); }
    static constexpr int TASTE = 600, LEAST = 4000;
    void went(double how)
    {
        if (!school) { goes += 0.02 * (how - goes), usual += 0.002 * (goes - usual), ++tries; return; }
        if (since < 200) goes = usual = (goes * since + how) / (since + 1);
        else goes += 0.005 * (how - goes), usual += 0.0004 * (goes - usual); // What it was some 2,500 tries ago
        if (tasting) (since < TASTE / 2 ? early : late) += how / (TASTE / 2);
        ++tries, ++since;
        if (tasting && since >= TASTE) open = false; // Enough to know
        if (!tasting && !corner && since > LEAST && goes - usual < 0.012) corner = true;
    }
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
            Take take = Take::fromBvh(text(path));
            // Whoever flies a little higher or later than the recording is in the air for longer. "hangs <second> <seconds more>" on the line gives them that time, around there
            if (std::string word; w.clear(), w >> word && word == "hangs")
            {
                double at = 0, more = 0;
                w >> at >> more;
                constexpr double WIDE = 0.12;
                const auto a = static_cast<size_t>((at - WIDE) * take.rate), b = static_cast<size_t>((at + WIDE) * take.rate), n = b - a + static_cast<size_t>(std::lround(more * take.rate));
                std::vector<std::vector<Rig::Pose>> frames(take.frames.begin(), take.frames.begin() + static_cast<std::ptrdiff_t>(a));
                for (size_t k = 0; k < n; ++k)
                {
                    const double x = static_cast<double>(a) + static_cast<double>(k) * static_cast<double>(b - a) / static_cast<double>(n);
                    const size_t i = static_cast<size_t>(x);
                    const double u = x - static_cast<double>(i);
                    std::vector<Rig::Pose> f = take.frames[i];
                    for (size_t q = 0; q < f.size(); ++q) { const Rig::Pose &z = take.frames[i + 1][q]; f[q].at = f[q].at + (z.at - f[q].at) * u, f[q].turn = turns::straight(turns::fromVector(turns::asVector(turns::straight(z.turn * back(f[q].turn))) * u) * f[q].turn); }
                    frames.push_back(std::move(f));
                }
                frames.insert(frames.end(), take.frames.begin() + static_cast<std::ptrdiff_t>(b), take.frames.end());
                take.frames = std::move(frames), to += more;
            }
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
