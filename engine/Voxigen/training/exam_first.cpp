// How far somebody gets with recordings they have never tried: the first map of what is within reach.
//   ./exam_first <file with paths of .bvh> : for each, how long it is, how much of it they stay with it, and how it looks: low, fast, turned over
#include "VoxFollow.hpp"
#include <atomic>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <mutex>
#include <thread>
using namespace voxigen;
int main(int, char **args)
{
    const auto read = [](const std::string &f) { std::ifstream in{f}; return std::string{std::istreambuf_iterator<char>(in), {}}; };
    std::vector<std::string> paths;
    { std::ifstream in{args[1]}; for (std::string l; std::getline(in, l);) paths.push_back(l); }
    const Knowledge knows{FollowNetwork::learned()};
    std::atomic<size_t> next{0};
    std::mutex says;
    std::vector<std::thread> all;
    for (unsigned c = 0; c < std::max(1u, std::thread::hardware_concurrency()); ++c)
        all.emplace_back([&] {
            const Puppet who = Puppet::person(3);
            for (size_t i; (i = next++) < paths.size();)
                try
                {
                    Take take = Take::fromBvh(read(paths[i]));
                    double off = 0;
                    Motion::Fit how{};
                    how.loop = Motion::Fit::Once, how.from = 0, how.to = std::min<int>(static_cast<int>(take.frames.size()) - 1, static_cast<int>(20 * take.rate)), how.close = 0.5, how.exact = true;
                    const Motion m = Motion::from(take, how, &off);
                    Follower f{who, m};
                    // From several moments, as nobody has to know how it begins. Each time for three seconds, or to the end.
                    double kept = 0, well = 0, tries = 0, low = 0, high = 0;
                    for (double at = 0; at < std::max(0.5, m.seconds - 1); at += std::max(1.0, m.seconds / 6))
                    {
                        f.place(0, 0, 0, at);
                        const int most = static_cast<int>(std::min(3.0, m.seconds - at) * 60);
                        int t = 0;
                        for (; t < most && !f.fallen() && f.off() < 45; ++t) f.steer(f.base()), f.step(knows), well += f.well() / most;
                        kept += static_cast<double>(t) / std::max(1, most), tries += 1, low += f.look()[2], high += f.look()[1];
                    }
                    const std::lock_guard lock{says};
                    std::printf("%s %.1f kept %.3f well %.3f low %.2f hips %.1f\n", paths[i].substr(paths[i].rfind('/') + 1).c_str(), m.seconds, kept / tries, well / tries, low / tries, high / tries), std::fflush(stdout);
                }
                catch (const std::exception &e) { const std::lock_guard lock{says}; std::printf("%s failed %s\n", paths[i].c_str(), e.what()); }
        });
    for (auto &t : all) t.join();
}
