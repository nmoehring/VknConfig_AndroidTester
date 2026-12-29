#include "include/VoxJoints.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace voxigen
{
    // Can: what people reach by themselves, from the usual tables of physiotherapists. Rest: how bodies hang where nothing weighs.
    const Joints &Joints::people()
    {
        static const Joints PEOPLE{{
            {"belly", {-6, 0, 0}, {-28, 8, -14, 14, -16, 16}, {-45, 14, -25, 25, -28, 28}, {-50, 20, -30, 30, -35, 35}},
            {"chest", {-6, 0, 0}, {-28, 8, -14, 14, -22, 22}, {-45, 14, -25, 25, -34, 34}, {-50, 20, -30, 30, -40, 40}},
            {"spine", {-6, 0, 0}, {-28, 8, -14, 14, -20, 20}, {-45, 14, -25, 25, -30, 30}, {-50, 20, -30, 30, -36, 36}},
            {"neck", {-6, 0, 0}, {-20, 15, -14, 14, -25, 25}, {-28, 25, -22, 22, -35, 35}, {-34, 30, -25, 25, -40, 40}},
            {"nape", {-4, 0, 0}, {-15, 12, -10, 10, -20, 20}, {-20, 20, -15, 15, -28, 28}, {-25, 24, -18, 18, -32, 32}},
            {"head", {-12, 0, 0}, {-35, 30, -25, 25, -55, 55}, {-45, 45, -38, 38, -70, 70}, {-55, 50, -42, 42, -80, 80}},
            {"thigh", {45, 6, 0}, {-22, 95, -14, 30, -25, 30}, {-30, 120, -25, 42, -40, 45}, {-35, 130, -30, 50, -45, 50}},
            {"shin", {-55, 0, 0}, {-110, 2, -6, 6, -12, 12}, {-138, 3, -8, 8, -20, 20}, {-150, 6, -12, 12, -25, 25}},
            {"foot", {-15, 0, 0}, {-35, 18, -16, 16, -15, 15}, {-50, 25, -26, 26, -26, 26}, {-55, 35, -30, 30, -30, 30}},
            {"toes", {5, 0, 0}, {-20, 50, -10, 10, -10, 10}, {-32, 68, -16, 16, -16, 16}, {-38, 78, -20, 20, -20, 20}},
            {"upperarm", {30, 12, 0}, {-42, 130, -20, 110, -55, 55}, {-60, 178, -40, 175, -80, 80}, {-65, 185, -45, 182, -95, 95}},
            {"forearm", {60, 0, 0}, {-2, 125, -22, 22, -75, 75}, {-5, 147, -30, 30, -90, 90}, {-10, 155, -35, 35, -100, 100}},
            {"hand", {10, 0, 0}, {-45, 50, -14, 22, -20, 20}, {-65, 75, -20, 32, -30, 30}, {-75, 85, -26, 38, -36, 36}},
        }};
        return PEOPLE;
    }
    // They rest as they stand: a back that is held well is the comfortable one, not a slumped one.
    // A back bends 90 ahead, 30 back, 35 to a side and turns 40. It is the low of it that bends, and the high of it that turns.
    const Joints &Joints::finely()
    {
        static const Joints FINELY = []
        {
            Joints out = people();
            for (const Reach &r : {
                Reach{"belly", {0, 0, 0}, {-22, 6, -8, 8, -4, 4}, {-40, 12, -14, 14, -6, 6}, {-46, 16, -18, 18, -9, 9}},
                Reach{"spine", {0, 0, 0}, {-16, 5, -7, 7, -8, 8}, {-28, 10, -12, 12, -14, 14}, {-33, 14, -15, 15, -18, 18}},
                Reach{"chest", {0, 0, 0}, {-12, 4, -5, 5, -12, 12}, {-22, 8, -9, 9, -20, 20}, {-26, 11, -12, 12, -25, 25}},
                Reach{"neck", {0, 0, 0}, {-11, 10, -8, 8, -9, 9}, {-18, 18, -14, 14, -15, 15}, {-22, 22, -17, 17, -18, 18}},
                Reach{"nape", {0, 0, 0}, {-8, 8, -7, 7, -13, 13}, {-14, 14, -12, 12, -20, 20}, {-17, 17, -14, 14, -24, 24}},
                Reach{"head", {0, 0, 0}, {-12, 14, -8, 8, -28, 28}, {-18, 22, -14, 14, -40, 40}, {-22, 26, -17, 17, -46, 46}}})
                *std::find_if(out.all.begin(), out.all.end(), [&](const Reach &o) { return o.name == r.name; }) = r;
            return out;
        }();
        return FINELY;
    }
    const Reach *Joints::of(const std::string &name) const
    {
        const std::string plain = name.substr(0, name.find('.'));
        const auto at = std::find_if(all.begin(), all.end(), [&](const Reach &r) { return r.name == plain; });
        return at == all.end() ? nullptr : &*at;
    }
    Joints Joints::read(const std::string &text, std::string *wrong, const Joints &from)
    {
        Joints out = from;
        std::istringstream lines{text};
        int row = 0;
        const auto bad = [&](const std::string &why) { if (wrong && wrong->empty()) *wrong = "line " + std::to_string(row) + ": " + why; };
        for (std::string line; std::getline(lines, line);)
        {
            ++row;
            std::istringstream in{line.substr(0, line.find('#'))};
            std::string word, bone, way;
            if (!(in >> word) || word != "bend") continue;
            if (!(in >> bone >> way)) { bad("a bend needs a bone and a way: swing, lean or twist"); continue; }
            const auto w = static_cast<size_t>(std::find(Reach::WAYS.begin(), Reach::WAYS.end(), way) - Reach::WAYS.begin());
            if (w > 2) { bad("'" + way + "' is no way to bend. There are swing, lean and twist"); continue; }
            const std::string plain = bone.substr(0, bone.find('.'));
            auto at = std::find_if(out.all.begin(), out.all.end(), [&](const Reach &r) { return r.name == plain; });
            Reach now = at == out.all.end() ? Reach{plain, {}, {-30, 30, -10, 10, -10, 10}, {-45, 45, -15, 15, -15, 15}, {-60, 60, -20, 20, -20, 20}} : *at;
            bool fine = true;
            for (std::string what; fine && in >> what;)
            {
                double a = 0, b = 0;
                if (what == "rest") fine = static_cast<bool>(in >> a), now.rest[w] = a;
                else if (what == "easy" || what == "can" || what == "most")
                {
                    fine = static_cast<bool>(in >> a >> b);
                    auto &to = what == "easy" ? now.easy : what == "can" ? now.can : now.most;
                    to[2 * w] = std::min(a, b), to[2 * w + 1] = std::max(a, b);
                }
                else fine = false;
            }
            if (!fine) { bad("a bend goes on with rest, easy, can or most, and their angles"); continue; }
            // Each zone lies around the one within, whatever was written
            for (size_t e = 2 * w; e < 2 * w + 2; ++e)
            {
                const double s = e & 1 ? 1 : -1;
                now.most[e] = std::clamp(now.most[e], -200.0, 200.0);
                now.can[e] = s * std::min(s * now.can[e], s * now.most[e]), now.easy[e] = s * std::min(s * now.easy[e], s * now.can[e]);
            }
            if (now.easy[2 * w] > now.easy[2 * w + 1]) { bad("the least is more than the most"); continue; }
            now.rest[w] = std::clamp(now.rest[w], now.easy[2 * w], now.easy[2 * w + 1]);
            if (at == out.all.end()) out.all.push_back(now); else *at = now;
        }
        return out;
    }
    std::string Joints::write() const
    {
        std::ostringstream out;
        for (const Reach &r : all)
            for (size_t w = 0; w < 3; ++w)
                out << "bend " << r.name << ' ' << Reach::WAYS[w] << " rest " << r.rest[w] << " easy " << r.easy[2 * w] << ' ' << r.easy[2 * w + 1] << " can " << r.can[2 * w] << ' ' << r.can[2 * w + 1]
                    << " most " << r.most[2 * w] << ' ' << r.most[2 * w + 1] << '\n';
        return out.str();
    }
}
