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
    Joints Joints::with(const Bones &bones)
    {
        Joints out = finely();
        if (bones == Bones::before()) return out;
        const auto find = [&](const char *name) { return std::find_if(out.all.begin(), out.all.end(), [&](const Reach &r) { return r.name == name; }); };
        const auto goesTo = [&](const char *from, const char *to)
        {
            const auto a = find(from), b = find(to);
            for (size_t i = 0; i < 6; ++i) b->easy[i] += a->easy[i], b->can[i] += a->can[i], b->most[i] += a->most[i];
            for (size_t i = 0; i < 3; ++i) b->rest[i] += a->rest[i];
            out.all.erase(a);
        };
        if (bones.spine < 3) goesTo("spine", "chest");
        if (bones.spine < 2) goesTo("belly", "chest");
        if (bones.neck < 2) goesTo("nape", "neck");
        if (bones.neck < 1) goesTo("neck", "head");
        for (Reach &r : out.all) for (size_t w = 0; w < 3; ++w) if (const auto [middle, wide] = floats(r.name, w, bones); wide > 0) r.rest[w] = std::clamp(middle, r.easy[2 * w], r.easy[2 * w + 1]);
        // A shoulder goes up 40 degrees and down 10, ahead 25 and back 20. Of an arm that is raised, a third is its doing
        if (bones.shoulders)
        {
            out.all.push_back({"collar", {0, 0, 0}, {-8, 15, -3, 25, -12, 12}, {-14, 26, -7, 38, -21, 21}, {-18, 32, -10, 44, -26, 26}});
            const auto arm = find("upperarm");
            arm->can[3] = 145, arm->most[3] = 155, arm->can[1] = 155, arm->most[1] = 165, arm->easy[3] = 95;
        }
        if (bones.toes > 1) out.all.push_back({"bigtoe", {5, 0, 0}, {-20, 50, -8, 8, -6, 6}, {-36, 72, -14, 14, -10, 10}, {-42, 84, -18, 18, -14, 14}});
        // A hand that hangs shows its palm to the back, so fingers curl backwards
        if (bones.hands > 1)
        {
            out.all.push_back({"thumb1", {-18, 8, 0}, {-32, 10, -5, 25, -15, 15}, {-48, 18, -12, 42, -25, 25}, {-55, 24, -16, 50, -30, 30}});
            out.all.push_back({"middle1", {-28, 0, 0}, {-62, 2, -5, 5, -4, 4}, {-90, 18, -14, 14, -6, 6}, {-98, 34, -18, 18, -10, 10}});
        }
        if (bones.hands > 2)
        {
            out.all.push_back({"index1", {-22, 0, 0}, {-60, 2, -5, 5, -4, 4}, {-90, 18, -14, 14, -6, 6}, {-98, 34, -18, 18, -10, 10}});
            out.all.push_back({"thumb2", {-20, 0, 0}, {-50, 4, -3, 3, -3, 3}, {-78, 14, -5, 5, -5, 5}, {-88, 24, -8, 8, -8, 8}});
            out.all.push_back({"index2", {-30, 0, 0}, {-80, 0, -2, 2, -2, 2}, {-112, 3, -4, 4, -4, 4}, {-120, 8, -6, 6, -6, 6}});
            out.all.push_back({"middle2", {-35, 0, 0}, {-85, 0, -2, 2, -2, 2}, {-112, 3, -4, 4, -4, 4}, {-120, 8, -6, 6, -6, 6}});
        }
        return out;
    }
    std::array<double, 2> Joints::floats(const std::string &name, size_t way, const Bones &bones)
    {
        const std::string plain = name.substr(0, name.find('.'));
        struct Said { const char *name; size_t way; double middle, wide; };
        // A hip of 128 degrees is bent by 52, a knee of 133 by 47, an elbow of 122 by 58, and an ankle of 111 is stretched by 21
        static const std::array<Said, 7> SAID{{{"thigh", 0, 52, 7}, {"thigh", 1, 12, 6}, {"shin", 0, -47, 8}, {"foot", 0, -21, 6}, {"upperarm", 0, 36, 19}, {"upperarm", 1, 39, 11}, {"forearm", 0, 58, 24}}};
        for (const Said &s : SAID) if (plain == s.name && way == s.way) return {s.middle, s.wide};
        if (way == 0 && (plain == "head" || plain == "neck" || plain == "nape")) return {-24.0 / (bones.neck + 1), 5.0 / (bones.neck + 1)}; // All of a neck together
        return {0, 0};
    }
    Bones Bones::read(const std::string &text, const Bones &otherwise)
    {
        std::istringstream lines{text};
        for (std::string line; std::getline(lines, line);)
        {
            std::istringstream in{line};
            std::string word;
            if (!(in >> word) || word != "bones") continue;
            Bones b = otherwise;
            for (int v = 0; in >> word >> v;)
            {
                if (word == "spine") b.spine = std::clamp(v, 1, 3);
                if (word == "neck") b.neck = std::clamp(v, 0, 2);
                if (word == "shoulders") b.shoulders = std::clamp(v, 0, 1);
                if (word == "toes") b.toes = std::clamp(v, 1, 2);
                if (word == "hands") b.hands = std::clamp(v, 1, 3);
            }
            return b;
        }
        return otherwise;
    }
    std::string Bones::write() const
    {
        return "bones spine " + std::to_string(spine) + " neck " + std::to_string(neck) + " shoulders " + std::to_string(shoulders) + " toes " + std::to_string(toes) + " hands " + std::to_string(hands);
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
