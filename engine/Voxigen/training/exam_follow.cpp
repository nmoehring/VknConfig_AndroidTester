// How well the first network follows what comes with the engine, by itself: how long it stays up, how well, how much it shakes, and what it spends of what it should.
//   ./exam_follow [file with its letters] -- in the folder of the recipes
#include "bodies.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
int main(int many, char **args)
{
    const auto read = [](const std::string &f) { std::ifstream in{f}; return std::string{std::istreambuf_iterator<char>(in), {}}; };
    const FollowNetwork network = many > 1 ? FollowNetwork::read(read(args[1])).value() : FollowNetwork::learned(std::getenv("LEGS") ? std::atoi(std::getenv("LEGS")) : 2);
    double all = 0;
    int count = 0;
    const int legs = std::getenv("LEGS") ? std::atoi(std::getenv("LEGS")) : 2;
    const std::vector<Body> everyone = bodies(legs);
    std::vector<std::pair<std::string, std::vector<const Body *>>> what;
    const size_t people = legs == 4 ? everyone.size() : 4;
    for (const char *name : legs == 4 ? std::vector<const char *>{"breathe", "trot"} : std::vector<const char *>{"breathe", "wave", "dance", "walk", "relaxed", "sidestep", "turn", "run", "jump"})
    {
        what.push_back({name, {}});
        for (size_t k = 0; k < people; ++k) what.back().second.push_back(&everyone[k]);
    }
    for (size_t k = 4; k < everyone.size() || legs == 4 && k < everyone.size() + 4; ++k) what.push_back({everyone[legs == 4 ? k - 4 : k].walks, {&everyone[legs == 4 ? k - 4 : k]}});
    for (const auto &[name, them] : what)
    {
        double up = 0, well = 0, shakes = 0, spends = 0, paces = 0, one;
        int frames = 0;
        const double many_ = 6.0 * static_cast<double>(them.size());
        for (const Body *body : them)
        {
            const Motion motion = Motion::read(read("motions/" + name + ".txt"));
            Follower f{body->who, motion};
            for (uint32_t s = 0; s < 6; ++s) well += Teacher::live(f, network.numbers(), 800000 + s, 1.2, &one) / many_, up += one / many_;
            const Knowledge knows{network};
            f.help = 0, f.gravity(1), f.wind({}), f.place(0, 0, 0, 0);
            std::vector<Vec3> a(f.rig().parts.size()), b = a;
            for (int t = 0; t < 300 && !f.fallen(); ++t)
            {
                f.steer(f.turns() * t * Follower::FRAME + f.base()), f.step(knows);
                for (size_t k = 0; k < a.size(); ++k) { const Vec3 s = f.rig().parts[k].spin; if (t > 20) shakes += length(s - a[k] * 2 + b[k]) / static_cast<double>(a.size()); b[k] = a[k], a[k] = s; }
                if (t > 20) spends += f.spends() / f.needs(), paces += f.pace(), ++frames;
            }
        }
        std::printf("RESULT %s %s: up %.2f, well %.3f, shakes %.2f, spends %.2f, pace %.2f\n", name.c_str(), them.size() > 1 ? "all" : them[0]->name.c_str(), up, well, shakes / std::max(1, frames), spends / std::max(1, frames), paces / std::max(1, frames));
        all += well, ++count;
    }
    std::printf("RESULT all %.3f\n", all / count);
}
