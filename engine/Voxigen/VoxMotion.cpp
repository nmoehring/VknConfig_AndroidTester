#include "include/VoxMotion.hpp"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>
#include <map>
#include <stdexcept>

#include "include/VoxPerson.hpp"
#include "include/VoxTurns.hpp"

namespace voxigen
{
    using namespace turns;
    namespace
    {
        // Which way something faces, from where its bones are: the turn from facing along x with y up
        Quat facing(const std::vector<std::string> &names, const std::vector<Vec3> &at, Vec3 up, Vec3 otherwise)
        {
            Vec3 side;
            for (size_t i = 0; i < names.size(); ++i)
                if (ends(names[i], ".r"))
                    for (size_t j = 0; j < names.size(); ++j)
                        if (names[j] == plain(names[i]) + ".l")
                            side = side + at[i] - at[j];
            Vec3 ahead = cross(up, side);
            if (length(ahead) < 1e-6)
            {
                const auto head = std::find(names.begin(), names.end(), "head"), hips = std::find(names.begin(), names.end(), "hips");
                if (head != names.end() && hips != names.end())
                {
                    const Vec3 d = at[static_cast<size_t>(head - names.begin())] - at[static_cast<size_t>(hips - names.begin())], flat = d - up * dot(d, up);
                    if (length(flat) > std::abs(dot(d, up)))
                        ahead = flat;
                }
            }
            if (length(ahead) < 1e-6)
                ahead = otherwise;
            ahead = unit(ahead - up * dot(ahead, up));
            return fromAxes(ahead, up, cross(ahead, up));
        }
        Vec3 upOf(const std::vector<std::string> &names, const std::vector<Vec3> &at)
        {
            Vec3 way;
            const auto find = [&](const char *n) { return std::find(names.begin(), names.end(), n) - names.begin(); };
            const auto n = static_cast<std::ptrdiff_t>(names.size());
            for (const char *foot : {"foot.l", "foot.r", "shin.l", "shin.r"})
                for (const char *top : {"thigh.l", "thigh.r", "hips"})
                    if (find(foot) < n && find(top) < n)
                        way = way + unit(at[static_cast<size_t>(find(top))] - at[static_cast<size_t>(find(foot))]);
            if (length(way) < 0.1)
                return {0, 1, 0};
            const double x = std::abs(way.x), y = std::abs(way.y), z = std::abs(way.z);
            return y >= x && y >= z ? Vec3{0, way.y > 0 ? 1.0 : -1.0, 0} : z >= x ? Vec3{0, 0, way.z > 0 ? 1.0 : -1.0} : Vec3{way.x > 0 ? 1.0 : -1.0, 0, 0};
        }
    }

    // --- names

    std::vector<std::string> boneNames(const std::vector<Take::Bone> &bones)
    {
        const size_t n = bones.size();
        std::vector<std::string> out(n);
        std::vector<int> deep(n);
        std::vector<char> side(n, 0);
        std::vector<std::vector<std::string>> words(n);
        std::vector<char> group(n, 0); // a arm, l leg, s spine, t tail
        for (size_t i = 0; i < n; ++i)
        {
            if (bones[i].above >= 0 && bones[i].above < static_cast<int>(i))
                deep[i] = deep[static_cast<size_t>(bones[i].above)] + 1;
            std::string name = bones[i].name;
            if (const size_t colon = name.rfind(':'); colon != std::string::npos)
                name = name.substr(colon + 1);
            const auto kind = [](char c) { return c >= 'A' && c <= 'Z' ? 'A' : c >= 'a' && c <= 'z' ? 'a' : c >= '0' && c <= '9' ? '0' : ' '; };
            std::string word;
            for (size_t k = 0; k < name.size(); ++k)
            {
                const char now = kind(name[k]), was = k ? kind(name[k - 1]) : ' ', next = k + 1 < name.size() ? kind(name[k + 1]) : ' ';
                if (!word.empty() && (now == ' ' || (now == '0') != (was == '0') || (now == 'A' && was == 'a') || (now == 'A' && was == 'A' && next == 'a')))
                    words[i].push_back(word), word.clear();
                if (now != ' ')
                    word += now == 'A' ? static_cast<char>(name[k] + 32) : name[k];
            }
            if (!word.empty())
                words[i].push_back(word);
            // Those that say it all in small letters
            std::vector<std::string> more;
            for (std::string w : words[i])
            {
                for (const char *s : {"left", "right", "upper", "lower", "fore", "front", "hind", "back", "rear", "up"})
                    if (const std::string t = s; w.size() > t.size() && w.compare(0, t.size(), t) == 0)
                    {
                        more.push_back(t), w = w.substr(t.size());
                        break;
                    }
                more.push_back(w);
            }
            words[i] = more;
        }
        const auto taken = [&](const std::string &name) { return std::find(out.begin(), out.end(), name) != out.end(); };
        const auto give = [&](size_t i, std::string name)
        {
            if (side[i])
                name += side[i] == 'l' ? ".l" : ".r";
            if (!taken(name))
                out[i] = name;
        };
        for (size_t i = 0; i < n; ++i)
        {
            const auto has = [&](std::initializer_list<const char *> any) { return std::any_of(any.begin(), any.end(), [&](const char *w) { return std::find(words[i].begin(), words[i].end(), w) != words[i].end(); }); };
            side[i] = has({"left", "l"}) ? 'l' : has({"right", "r"}) ? 'r' : 0;
            if (has({"end", "site", "top", "ik", "pole", "target", "eye", "jaw", "twist", "roll"}))
                continue;
            if (side[i]) // One letter for each finger, and they are told apart by their order
            {
                const char which = has({"thumb"}) ? '1' : has({"index", "pointer"}) ? '2' : has({"middle", "mid"}) ? '3' : has({"ring"}) ? '4' : has({"pinky", "little", "pinkie"}) ? '5' : 0;
                if (which) { group[i] = which; continue; }
            }
            const bool up = has({"up", "upper"}), low = has({"lower", "low"}), fore = has({"front"});
            if (has({"tail"})) group[i] = 't';
            else if (has({"toe", "toes", "toebase", "ball"})) { if (side[i]) give(i, "toes"); }
            else if (has({"leg", "legs"}) && (fore || has({"fore"}))) group[i] = 'a';
            else if (has({"thigh"}) || (has({"leg"}) && up)) { if (side[i]) give(i, "thigh"); }
            else if (has({"calf", "shin", "knee"}) || (has({"leg"}) && low)) { if (side[i]) give(i, "shin"); }
            else if (has({"foot", "ankle", "feet"})) { if (side[i]) give(i, "foot"); }
            else if (has({"clavicle", "shoulder", "collar", "scapula"})) { if (side[i]) give(i, "collar"); }
            else if (has({"arm"}) && up) { if (side[i]) give(i, "upperarm"); }
            else if (has({"elbow", "forearm"}) || (has({"arm"}) && (low || has({"fore"})))) { if (side[i]) give(i, "forearm"); }
            else if (has({"hand", "wrist", "palm"})) { if (side[i]) give(i, "hand"); }
            else if (has({"arm", "arms"})) group[i] = 'a';
            else if (has({"leg", "legs"}) || (has({"hip"}) && side[i])) group[i] = 'l';
            else if (has({"hips", "hip", "pelvis"})) { if (!side[i]) give(i, "hips"); }
            else if (has({"neck"})) { if (!side[i]) give(i, taken("neck") ? "nape" : "neck"); }
            else if (has({"head"})) { if (!side[i]) give(i, "head"); }
            else if (has({"spine", "chest", "torso", "abdomen", "belly", "waist", "body", "back"})) group[i] = 's';
        }
        // Those that are only told apart by their order take what is left, from the body outwards
        const auto fill = [&](char kind, char at, std::vector<std::string> roles)
        {
            std::vector<size_t> all;
            for (size_t i = 0; i < n; ++i)
                if (group[i] == kind && side[i] == at && out[i].empty())
                    all.push_back(i);
            std::stable_sort(all.begin(), all.end(), [&](size_t a, size_t b) { return deep[a] < deep[b]; });
            const std::string end = at ? (at == 'l' ? ".l" : ".r") : "";
            std::erase_if(roles, [&](const std::string &r) { return taken(r + end); });
            for (size_t k = 0; k < all.size() && k < roles.size(); ++k)
                give(all[k], roles[k]);
        };
        // Some have another joint between the hips and the thigh, or the chest and the arm. Whatever a thigh hangs on is no leg.
        for (size_t i = 0; i < n; ++i)
            if (out[i] == "thigh.l" || out[i] == "thigh.r" || out[i] == "upperarm.l" || out[i] == "upperarm.r")
                for (int a = bones[i].above; a >= 0; a = bones[static_cast<size_t>(a)].above)
                    if (group[static_cast<size_t>(a)] == 'l' || group[static_cast<size_t>(a)] == 'a') group[static_cast<size_t>(a)] = 0;
        for (char s : {'l', 'r'})
        {
            fill('l', s, {"thigh", "shin", "foot", "toes"});
            fill('a', s, {"upperarm", "forearm", "hand"});
            static const std::array<std::string, 5> FINGERS{"thumb", "index", "middle", "ring", "pinky"};
            for (size_t f = 0; f < FINGERS.size(); ++f)
                fill(static_cast<char>('1' + f), s, {FINGERS[f] + "1", FINGERS[f] + "2", FINGERS[f] + "3", FINGERS[f] + "4"});
            const std::string end = s == 'l' ? ".l" : ".r";
            if (!taken("upperarm" + end) && taken("collar" + end)) // Some call it a shoulder
                *std::find(out.begin(), out.end(), "collar" + end) = "upperarm" + end;
        }
        std::vector<size_t> spine;
        for (size_t i = 0; i < n; ++i)
            if (group[i] == 's' && !side[i])
                spine.push_back(i);
        std::stable_sort(spine.begin(), spine.end(), [&](size_t a, size_t b) { return deep[a] < deep[b]; });
        if (!spine.empty() && !taken("hips") && spine.size() > 1)
            give(spine[0], "hips"), spine.erase(spine.begin());
        if (!spine.empty())
            give(spine.back(), "chest"), spine.pop_back();
        if (!spine.empty())
            give(spine[0], "belly"), spine.erase(spine.begin());
        if (!spine.empty())
            give(spine[0], "spine");
        if (!taken("hips")) // Whatever everything hangs on
            for (size_t i = 0; i < n; ++i)
                if (out[i].empty() && bones[i].above < 0)
                {
                    out[i] = "hips";
                    break;
                }
        fill('t', 0, {"tail1", "tail2", "tail3", "tail4", "tail5", "tail6", "tail7", "tail8"});
        for (size_t i = 0; i < n; ++i)
            if (out[i].empty())
            {
                std::string own;
                for (const std::string &w : words[i])
                    if (w != "left" && w != "right" && w != "l" && w != "r")
                        own += w;
                own = own.substr(0, 20);
                if (own.empty() || (own[0] >= '0' && own[0] <= '9'))
                    own = "bone" + own;
                const std::string end = side[i] ? side[i] == 'l' ? ".l" : ".r" : "";
                std::string name = own + end;
                for (int k = 2; taken(name); ++k)
                    name = own + "_" + std::to_string(k) + end;
                out[i] = name;
            }
        return out;
    }

    // --- .bvh

    Take Take::fromBvh(const std::string &text)
    {
        std::vector<std::string_view> words;
        for (size_t i = 0; i < text.size();)
        {
            while (i < text.size() && static_cast<unsigned char>(text[i]) <= 32) ++i;
            const size_t from = i;
            while (i < text.size() && static_cast<unsigned char>(text[i]) > 32) ++i;
            if (i > from) words.push_back(std::string_view(text).substr(from, i - from));
        }
        size_t at = 0;
        const auto fail = [](const char *why) { throw std::runtime_error(why); };
        const auto next = [&]() -> std::string_view { if (at >= words.size()) fail("This .bvh file ends too soon."); return words[at++]; };
        const auto number = [&]
        {
            const std::string w{next()};
            char *end = nullptr;
            const double v = std::strtod(w.c_str(), &end);
            if (end == w.c_str() || !std::isfinite(v)) fail("There is a word in this .bvh file where a number should be.");
            return v;
        };
        Take take;
        std::vector<std::string> channels; // Of all bones, one after the other
        std::vector<int> of;
        std::vector<Vec3> offset;
        std::vector<int> open;
        if (next() != "HIERARCHY") fail("This is not a .bvh file.");
        for (;;)
        {
            const std::string_view w = next();
            if (w == "MOTION") break;
            if (w == "ROOT" || w == "JOINT")
            {
                Bone bone;
                while (at < words.size() && words[at] != "{") bone.name += (bone.name.empty() ? "" : " ") + std::string(words[at++]);
                next();
                bone.above = open.empty() ? -1 : open.back();
                if (take.bones.size() >= 400) fail("This skeleton has more than 400 bones.");
                open.push_back(static_cast<int>(take.bones.size()));
                take.bones.push_back(bone), offset.push_back({});
            }
            else if (w == "End") { next(), next(); while (next() != "}") {} }
            else if (w == "OFFSET") { if (open.empty()) fail("This .bvh file is damaged."); auto &o = offset[static_cast<size_t>(open.back())]; o.x = number(), o.y = number(), o.z = number(); }
            else if (w == "CHANNELS")
            {
                if (open.empty()) fail("This .bvh file is damaged.");
                for (int k = static_cast<int>(number()); k > 0; --k) channels.emplace_back(next()), of.push_back(open.back());
            }
            else if (w == "}") { if (open.empty()) fail("This .bvh file is damaged."); open.pop_back(); }
            else fail("This .bvh file is damaged.");
        }
        if (take.bones.empty() || channels.empty()) fail("There are no bones in this file.");
        if (next() != "Frames:") fail("This .bvh file has no frames.");
        const int frames = static_cast<int>(number());
        next(), next();
        const double each = number();
        take.rate = each > 1e-5 ? 1 / each : 30;
        for (size_t i = 0; i < take.bones.size(); ++i)
        {
            const int up = take.bones[i].above;
            take.bones[i].rest.at = up < 0 ? offset[i] : take.bones[static_cast<size_t>(up)].rest.at + offset[i];
        }
        const int skip = std::max(1, static_cast<int>(take.rate / 30 + 0.01)); // No more than is of use
        take.rate /= skip;
        for (int f = 0; f < frames && at + channels.size() <= words.size(); ++f)
        {
            if (f % skip || take.frames.size() >= 3600)
            {
                at += channels.size();
                continue;
            }
            std::vector<Rig::Pose> pose(take.bones.size());
            for (size_t i = 0; i < pose.size(); ++i) pose[i].at = offset[i];
            for (size_t c = 0; c < channels.size(); ++c)
            {
                const double v = number();
                Rig::Pose &p = pose[static_cast<size_t>(of[c])];
                const std::string &k = channels[c];
                const char axis = k.empty() ? 'X' : static_cast<char>(k[0] & ~32);
                if (ends(k, "position")) (axis == 'X' ? p.at.x : axis == 'Y' ? p.at.y : p.at.z) = v;
                else p.turn = p.turn * about(axis == 'X' ? Vec3{1, 0, 0} : axis == 'Y' ? Vec3{0, 1, 0} : Vec3{0, 0, 1}, v * DEGREE);
            }
            for (size_t i = 0; i < pose.size(); ++i)
                if (const int up = take.bones[i].above; up >= 0)
                {
                    const Rig::Pose &a = pose[static_cast<size_t>(up)];
                    pose[i] = {a.at + turned(a.turn, pose[i].at), straight(a.turn * pose[i].turn)};
                }
            take.frames.push_back(std::move(pose));
        }
        if (take.frames.empty()) fail("Nothing moves in this file.");
        return take;
    }

    // --- motions as text

    double Motion::at(const Wave &w, double t) const
    {
        double v = w.middle, u = seconds > 0 ? t / seconds : 0;
        if (loops)
            for (size_t k = 0; k < w.parts.size(); ++k)
                v += w.parts[k][0] * std::sin(2 * PI * static_cast<double>(k + 1) * u + w.parts[k][1] * DEGREE);
        else
        {
            u = std::clamp(u, 0.0, 1.0);
            for (size_t k = 0; k < w.parts.size(); ++k)
                v += w.parts[k][0] * std::cos(PI * static_cast<double>(k + 1) * u);
        }
        return v;
    }
    int Motion::find(const std::string &bone) const
    {
        const auto i = std::find(m_names.begin(), m_names.end(), bone);
        return i == m_names.end() ? -1 : static_cast<int>(i - m_names.begin());
    }
    // Which two moments t is between, and how far
    static std::pair<size_t, double> between(const std::vector<float> &times, double frame)
    {
        const auto next = std::upper_bound(times.begin(), times.end(), static_cast<float>(frame));
        if (next == times.begin()) return {0, 0};
        const auto i = static_cast<size_t>(next - times.begin()) - 1;
        if (next == times.end()) return {i, 0};
        return {i, (frame - times[i]) / (*next - times[i])};
    }
    static Quat partly(Quat a, Quat b, double t) // Turning evenly from one to the other
    {
        const Quat d = straight(back(a) * b);
        const Vec3 v = asVector(d);
        const double angle = length(v);
        return angle < 1e-9 ? a : straight(a * about(v * (1 / angle), angle * t));
    }
    size_t Motion::moments() const
    {
        size_t n = m_path.times.size();
        for (const Keys &k : m_keys) n += k.times.size();
        return n;
    }
    static double wound(double t, double seconds, bool loops) { return loops ? t - std::floor(t / seconds) * seconds : std::clamp(t, 0.0, seconds); }
    Quat Motion::turn(int bone, double t) const
    {
        if (!m_keys.empty())
        {
            const Keys &k = m_keys[static_cast<size_t>(bone)];
            if (k.times.empty()) return {};
            const auto [i, part] = between(k.times, wound(t, seconds, loops) * m_rate);
            return part > 0 ? partly(k.turns[i], k.turns[i + 1], part) : k.turns[i];
        }
        const auto &w = m_turns[static_cast<size_t>(bone)];
        return fromVector(Vec3{at(w[0], t), at(w[1], t), at(w[2], t)} * DEGREE);
    }
    Vec3 Motion::move(double t) const
    {
        if (!m_path.times.empty())
        {
            const auto [i, part] = between(m_path.times, wound(t, seconds, loops) * m_rate);
            return (part > 0 ? m_path.places[i] + (m_path.places[i + 1] - m_path.places[i]) * part : m_path.places[i]) * 0.01;
        }
        return Vec3{at(m_moves[0], t), at(m_moves[1], t), at(m_moves[2], t)} * 0.01;
    }

    // Numbers as signs, for recordings: so many signs of 89 kinds for each
    static constexpr int SIGNS = 89;
    static void sign(std::string &out, double value, double most, int signs)
    {
        double all = 1;
        for (int i = 0; i < signs; ++i) all *= SIGNS;
        auto n = static_cast<long long>(std::llround((std::clamp(value / most, -1.0, 1.0) + 1) / 2 * (all - 1)));
        std::string own(static_cast<size_t>(signs), ' ');
        for (int i = signs; i-- > 0;) own[static_cast<size_t>(i)] = static_cast<char>('%' + n % SIGNS), n /= SIGNS;
        out += own;
    }
    static double unsign(const std::string &in, size_t &at, double most, int signs)
    {
        double all = 1, n = 0;
        for (int i = 0; i < signs; ++i) all *= SIGNS, n = n * SIGNS + (in[at++] - '%');
        return (n / (all - 1) * 2 - 1) * most;
    }
    static constexpr double FAR_AWAY = 20000; // Percent of the height of the hips: how far a recording can go

    static const std::array<std::string, 3> TURNS{"lean", "turn", "swing"}, MOVES{"ahead", "up", "side"};

    const std::vector<std::string> &Motion::grounds()
    {
        static const std::vector<std::string> all{"flat", "hills", "steps", "rubble", "slope"}; // In the order of Practice::Ground
        return all;
    }

    Motion Motion::read(const std::string &text)
    {
        Motion m;
        const bool recording = text.find("\nkeys ") != std::string::npos;
        if (text.size() > (recording ? 600000 : 60000))
            throw Wrong{0, recording ? "This is longer than 600,000 characters." : "This is longer than 60,000 characters."};
        int line = 0;
        bool named = false;
        for (size_t from = 0; from <= text.size();)
        {
            ++line;
            size_t end = std::min(text.find('\n', from), text.size());
            std::string all = text.substr(from, end - from);
            from = end + 1;
            std::string whole = all.substr(0, all.find('#'));
            std::vector<std::string> w;
            for (size_t i = 0; i < whole.size();)
            {
                while (i < whole.size() && static_cast<unsigned char>(whole[i]) <= 32) ++i;
                const size_t a = i;
                while (i < whole.size() && static_cast<unsigned char>(whole[i]) > 32) ++i;
                if (i > a) w.push_back(whole.substr(a, i - a));
            }
            if (w.empty())
                continue;
            for (char &c : w[0])
                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
            const auto fail = [&](const std::string &why) { throw Wrong{line, why}; };
            const auto number = [&](size_t i) -> double
            {
                if (i >= w.size()) fail("A number is missing here.");
                char *stop = nullptr;
                const double v = std::strtod(w[i].c_str(), &stop);
                if (*stop || !std::isfinite(v) || std::abs(v) > 100000) fail(w[i] + " is not a number.");
                return v;
            };
            const auto wave = [&](size_t i)
            {
                Wave out;
                out.middle = number(i++);
                for (; i < w.size(); i += m.loops ? 2 : 1)
                {
                    if (m.loops && i + 1 >= w.size()) fail("After the first number they come in pairs: how much, and from where in the wave, in degrees.");
                    if (out.parts.size() >= 200) fail("That is more than 200 waves.");
                    out.parts.push_back({number(i), m.loops ? number(i + 1) : 0.0});
                }
                return out;
            };
            if (w[0] == "motion")
            {
                size_t a = whole.find_first_not_of(" \t"), b = whole.find_last_not_of(" \t\r");
                a = whole.find_first_not_of(" \t", a + 6);
                if (a == std::string::npos) fail("It needs a name, like motion Walk.");
                m.name = whole.substr(a, b - a + 1), named = true;
                if (m.name.size() > 200) fail("That name is too long.");
            }
            else if (w[0] == "seconds") { m.seconds = number(1); if (m.seconds < 0.05 || m.seconds > 600) fail("It can take from 0.05 to 600 seconds."); }
            else if (w[0] == "once" || w[0] == "loop") { if (!m.m_names.empty()) fail("Say " + w[0] + " before the bones."); m.loops = w[0] == "loop"; }
            else if (w[0] == "go") m.go = std::clamp(number(1), -2000.0, 2000.0);
            else if (w[0] == "side") m.side = std::clamp(number(1), -2000.0, 2000.0);
            else if (w[0] == "turn") m.turns = std::clamp(number(1), -720.0, 720.0);
            else if (w[0] == "skill") // skill sidestep 6 links 0 3 11 and its letters
            {
                std::string all;
                for (size_t k = 1; k < w.size(); ++k) all += (k > 1 ? " " : "") + w[k];
                if (w.size() < 4 || all.size() > 4000 || m.skills.size() >= 6) fail("A skill is a name, how many neurons it has, links, and its letters.");
                m.skills.push_back(all);
            }
            else if (w[0] == "flies") m.flies = true;
            else if (w[0] == "free") m.free = true;
            else if (w[0] == "practice") // practice hills 40 gravity 60 shoves 100
            {
                const auto &all = grounds();
                Practice &p = m.practice;
                for (size_t k = 1; k < w.size(); ++k)
                {
                    const auto kind = std::find(all.begin(), all.end(), w[k]);
                    if (kind != all.end()) // Several kinds may stand in a row
                    {
                        const auto which = static_cast<uint32_t>(kind - all.begin());
                        if (k == 1) p.ground = static_cast<Practice::Ground>(which);
                        else p.also |= 1u << which;
                        if (k + 1 < w.size() && std::isdigit(static_cast<unsigned char>(w[k + 1][0]))) p.much = static_cast<int>(std::lround(number(++k)));
                        continue;
                    }
                    int *to = w[k] == "gravity" ? &p.gravity : w[k] == "to" ? &p.most : w[k] == "shoves" ? &p.shoves : w[k] == "yield" ? &p.yield : w[k] == "urge" ? &p.urge : w[k] == "match" ? &p.match : w[k] == "grip" ? &p.grip : w[k] == "sway" ? &p.sway : w[k] == "dizzy" ? &p.dizzy : w[k] == "wind" ? &p.wind : w[k] == "carry" ? &p.carry : w[k] == "pack" ? &p.pack : w[k] == "energy" ? &p.energy : w[k] == "pain" ? &p.pain : w[k] == "pace" ? &p.pace : w[k] == "fidget" ? &p.fidget : w[k] == "hold" ? &p.hold : w[k] == "limp" ? &p.limp : nullptr;
                    if (!to) fail("Practice is on flat, hills, steps, rubble or slope, or several, and then how much, like practice hills rubble 40 gravity 60 to 150 shoves 100 yield 30 urge 20.");
                    if (++k >= w.size()) fail("Say how much " + w[k - 1] + ", in percent.");
                    *to = static_cast<int>(std::lround(number(k)));
                }
                p.also &= ~(1u << p.ground);
                p.much = std::clamp(p.much, 0, 100), p.gravity = std::clamp(p.gravity, 5, 300), p.shoves = std::clamp(p.shoves, 0, 300), p.yield = std::clamp(p.yield, 0, 100), p.urge = std::clamp(p.urge, 0, 100), p.match = std::clamp(p.match, 0, 100), p.grip = std::clamp(p.grip, 5, 200), p.sway = std::clamp(p.sway, 0, 100), p.dizzy = std::clamp(p.dizzy, 0, 100), p.wind = std::clamp(p.wind, 0, 100), p.carry = std::clamp(p.carry, 0, 60), p.pack = std::clamp(p.pack, 0, 80), p.energy = std::clamp(p.energy, 100, 400), p.pain = std::clamp(p.pain, 5, 100), p.pace = std::clamp(p.pace, 3, 100), p.fidget = std::clamp(p.fidget, 0, 100), p.hold = std::clamp(p.hold, -1, 100), p.limp = std::clamp(p.limp, 0, 100);
                p.most = p.most > p.gravity ? std::min(p.most, 300) : 0;
            }
            else if (w[0] == "learned") { if (w.size() != 2 || w[1].size() < 100 || w[1].size() > 4000) fail("What was learned is one long word, and some of it is missing."); m.learned = w[1]; }
            else if (w[0] == "bend")
            {
                std::string one, wrong;
                for (const std::string &part : w) one += (one.empty() ? "" : " ") + part;
                Joints::read(one, &wrong);
                if (!wrong.empty()) fail(wrong.substr(wrong.find(": ") + 2) + ".");
                if (m.bends.size() > 6000) fail("That is more bends than anybody has.");
                m.bends += one + '\n';
            }
            else if (w[0] == "bones")
            {
                std::string one;
                for (const std::string &part : w) one += (one.empty() ? "" : " ") + part;
                m.has = Bones::read(one, {}).write();
            }
            else if (w[0] == "in") { if (w.size() != 2 || w[1].size() > 40) fail("in needs the name of one world."); m.place = w[1]; }
            else if (w[0] == "like") fail("The recording that this was learned from is not on this device.");
            else if (w[0] == "keys") // keys thigh.l and its signs, or keys path
            {
                const size_t each = w.size() > 1 && w[1] == "path" ? 11 : 8;
                if (w.size() != 3 || w[2].size() % each || w[2].size() < each || w[2].size() / each > 7900) fail("A recording is keys, a bone, and one long word. Some of it is missing.");
                for (char c : w[2]) if (c < '%' || c >= '%' + SIGNS) fail("There is a sign in this recording that doesn't belong there.");
                std::vector<float> times;
                std::vector<Quat> turns;
                for (size_t at = 0; at < w[2].size();)
                {
                    const double when = std::round((unsign(w[2], at, 1, 2) + 1) / 2 * (SIGNS * SIGNS - 1));
                    if (!times.empty() && when <= times.back()) fail("The moments of this recording are not in order.");
                    times.push_back(static_cast<float>(when));
                    Vec3 v;
                    const bool path = each == 11;
                    v.x = unsign(w[2], at, path ? FAR_AWAY : PI, path ? 3 : 2), v.y = unsign(w[2], at, path ? FAR_AWAY : PI, path ? 3 : 2), v.z = unsign(w[2], at, path ? FAR_AWAY : PI, path ? 3 : 2);
                    if (path) m.m_path.places.push_back(v);
                    else turns.push_back(fromVector(v));
                }
                if (each == 11) m.m_path.times = std::move(times);
                else if (m.m_names.size() >= 100 || m.find(w[1]) >= 0) fail("There is another recording of this bone, or there are more than 100.");
                else m.m_names.push_back(w[1]), m.m_keys.push_back({std::move(times), std::move(turns)}), m.m_turns.emplace_back();
            }
            else if (w[0] == "move")
            {
                const auto which = std::find(MOVES.begin(), MOVES.end(), w.size() > 1 ? w[1] : "");
                if (which == MOVES.end()) fail("move needs ahead, up or side, like move up 0 3 90.");
                m.m_moves[static_cast<size_t>(which - MOVES.begin())] = wave(2);
            }
            else if (w[0] == "bone")
            {
                const auto which = std::find(TURNS.begin(), TURNS.end(), w.size() > 2 ? w[2] : "");
                if (which == TURNS.end()) fail("Say which bone and how, like bone thigh.l swing 0 25 90. How is swing, turn or lean.");
                int i = m.find(w[1]);
                if (i < 0)
                {
                    if (m.m_names.size() >= 100) fail("That is more than 100 bones.");
                    i = static_cast<int>(m.m_names.size()), m.m_names.push_back(w[1]), m.m_turns.emplace_back();
                }
                m.m_turns[static_cast<size_t>(i)][static_cast<size_t>(which - TURNS.begin())] = wave(3);
            }
            else
                fail("I don't know " + w[0] + ". There are motion, seconds, loop, once, go, flies, move and bone.");
        }
        if (!named)
            throw Wrong{1, "Start with motion and its name, like motion Walk."};
        if (!m.m_keys.empty()) // The last moment is where it ends, however long it takes
        {
            if (m.m_keys.size() != m.m_names.size()) throw Wrong{0, "A motion is a recording or made of waves, and not both."};
            float last = m.m_path.times.empty() ? 1 : m.m_path.times.back();
            for (const Keys &k : m.m_keys) last = std::max(last, k.times.back());
            m.m_rate = last / m.seconds;
        }
        if (!m.free && m.m_names.empty())
            throw Wrong{0, "Nothing moves in it yet. Try: bone thigh.l swing 0 25 90"};
        return m;
    }

    std::string Motion::write() const
    {
        const auto shown = [](double v, int digits)
        {
            char out[32];
            std::snprintf(out, sizeof out, "%.*f", digits, v);
            std::string s = out;
            if (s.find('.') != std::string::npos)
            {
                while (s.back() == '0') s.pop_back();
                if (s.back() == '.') s.pop_back();
            }
            return s == "-0" ? "0" : s;
        };
        std::string out = "motion " + name + "\nseconds " + shown(seconds, m_keys.empty() ? 2 : 4) + (loops ? "\nloop\n" : "\nonce\n");
        out += bends;
        if (!has.empty()) out += has + '\n';
        if (std::abs(go) >= 0.5) out += "go " + shown(go, 0) + "\n";
        if (std::abs(side) >= 0.5) out += "side " + shown(side, 0) + "\n";
        if (std::abs(turns) >= 0.5) out += "turn " + shown(turns, 0) + "\n";
        if (flies) out += "flies\n";
        if (free) out += "free\n";
        if (practice != Practice{})
        {
            out += "practice " + grounds()[practice.ground];
            for (size_t k = 0; k < grounds().size(); ++k) if (practice.also >> k & 1) out += " " + grounds()[k];
            out += " " + std::to_string(practice.much) + " gravity " + std::to_string(practice.gravity) + (practice.most ? " to " + std::to_string(practice.most) : "") + " shoves " + std::to_string(practice.shoves);
            if (practice.yield) out += " yield " + std::to_string(practice.yield);
            if (practice.urge) out += " urge " + std::to_string(practice.urge);
            if (practice.match != 50) out += " match " + std::to_string(practice.match);
            if (practice.grip != 100) out += " grip " + std::to_string(practice.grip);
            if (practice.sway) out += " sway " + std::to_string(practice.sway);
            if (practice.wind) out += " wind " + std::to_string(practice.wind);
            if (practice.carry) out += " carry " + std::to_string(practice.carry);
            if (practice.pack) out += " pack " + std::to_string(practice.pack);
            if (practice.energy != 140) out += " energy " + std::to_string(practice.energy);
            if (practice.pain != 50) out += " pain " + std::to_string(practice.pain);
            if (practice.pace != 12) out += " pace " + std::to_string(practice.pace);
            if (practice.fidget != 40) out += " fidget " + std::to_string(practice.fidget);
            if (practice.hold >= 0) out += " hold " + std::to_string(practice.hold);
            if (practice.limp) out += " limp " + std::to_string(practice.limp);
            if (practice.dizzy) out += " dizzy " + std::to_string(practice.dizzy);
            out += "\n";
        }
        if (!place.empty()) out += "in " + place + "\n";
        if (!learned.empty()) out += "learned " + learned + "\n";
        for (const std::string &one : skills) out += "skill " + one + "\n";
        const auto wave = [&](const std::string &what, const Wave &w)
        {
            std::string line;
            size_t many = w.parts.size();
            while (many && std::abs(w.parts[many - 1][0]) < 0.5) --many;
            if (!many && std::abs(w.middle) < 0.5) return;
            line = what + " " + shown(w.middle, 0);
            for (size_t k = 0; k < many; ++k)
            {
                line += " " + shown(w.parts[k][0], 0);
                if (loops) line += " " + shown(std::abs(w.parts[k][0]) < 0.5 ? 0 : w.parts[k][1], 0);
            }
            out += line + "\n";
        };
        if (!m_keys.empty())
        {
            const auto when = [](std::string &to, double frame) { sign(to, frame / (SIGNS * SIGNS - 1) * 2 - 1, 1, 2); };
            if (!m_path.times.empty())
            {
                out += "keys path ";
                for (size_t i = 0; i < m_path.times.size(); ++i)
                {
                    when(out, m_path.times[i]);
                    for (double v : {m_path.places[i].x, m_path.places[i].y, m_path.places[i].z}) sign(out, v, FAR_AWAY, 3);
                }
                out += "\n";
            }
            for (size_t b = 0; b < m_keys.size(); ++b)
            {
                out += "keys " + m_names[b] + " ";
                for (size_t i = 0; i < m_keys[b].times.size(); ++i)
                {
                    when(out, m_keys[b].times[i]);
                    const Vec3 v = asVector(m_keys[b].turns[i]);
                    for (double a : {v.x, v.y, v.z}) sign(out, a, PI, 2);
                }
                out += "\n";
            }
            return out;
        }
        for (size_t a = 0; a < 3; ++a) wave("move " + MOVES[a], m_moves[a]);
        for (size_t i = 0; i < m_names.size(); ++i)
        {
            const size_t was = out.size();
            for (size_t a : {2, 1, 0}) wave("bone " + m_names[i] + " " + TURNS[a], m_turns[i][a]);
            if (out.size() == was) out += "bone " + m_names[i] + " swing 0\n"; // It is held still, which is not the same as nothing
        }
        return out;
    }

    // --- finding the waves

    Motion::Wave Motion::fitted(std::vector<double> v, double close, double trend, bool loops)
    {
        const int n = static_cast<int>(v.size());
        for (int k = 0; k < n; ++k) v[static_cast<size_t>(k)] -= trend * (static_cast<double>(k) / n - 0.5);
        Wave w;
        for (double x : v) w.middle += x / n;
        w.middle = std::round(w.middle);
        std::vector<double> now(v.size(), w.middle);
        const int most = loops ? std::min(30, (n - 1) / 2) : std::min(180, n - 1);
        for (int k = 1; k <= most; ++k)
        {
            double worst = 0;
            for (size_t i = 0; i < v.size(); ++i) worst = std::max(worst, std::abs(v[i] - now[i]));
            if (worst < close) break;
            double much, phase = 0;
            if (loops)
            {
                double s = 0, c = 0;
                for (int i = 0; i < n; ++i) s += v[static_cast<size_t>(i)] * std::sin(2 * PI * k * i / n), c += v[static_cast<size_t>(i)] * std::cos(2 * PI * k * i / n);
                much = std::round(2 * std::sqrt(s * s + c * c) / n), phase = std::round(std::atan2(c, s) / DEGREE);
                for (int i = 0; i < n; ++i) now[static_cast<size_t>(i)] += much * std::sin(2 * PI * k * i / n + phase * DEGREE);
            }
            else
            {
                double c = 0;
                for (int i = 0; i < n; ++i) c += v[static_cast<size_t>(i)] * std::cos(PI * k * i / std::max(1, n - 1)) * (i == 0 || i == n - 1 ? 0.5 : 1);
                much = std::round(2 * c / std::max(1, n - 1));
                for (int i = 0; i < n; ++i) now[static_cast<size_t>(i)] += much * std::cos(PI * k * i / std::max(1, n - 1));
            }
            w.parts.push_back({much, phase});
        }
        return w;
    }

    // Keeps as few moments as it can so that all of the others are that close to the way between them
    template <class Off>
    static std::vector<size_t> chosen(size_t many, const Off &off)
    {
        std::vector<size_t> out{0};
        for (size_t at = 0; at + 1 < many;)
        {
            size_t good = at + 1;
            for (size_t to = at + 2; to < many && to - at < 240; ++to)
            {
                bool fits = true;
                for (size_t k = at + 1; fits && k < to; ++k) fits = off(at, to, k);
                if (!fits) { if (to - good > 3) break; continue; }
                good = to;
            }
            out.push_back(at = good);
        }
        return out;
    }
    Motion::Keys Motion::keyed(const std::vector<Quat> &turns, double close, bool)
    {
        Keys out;
        for (size_t i : chosen(turns.size(), [&](size_t a, size_t b, size_t k) { return apart(partly(turns[a], turns[b], static_cast<double>(k - a) / static_cast<double>(b - a)), turns[k]) < close; }))
            out.times.push_back(static_cast<float>(i)), out.turns.push_back(straight(turns[i]));
        return out;
    }
    Motion::Path Motion::pathed(const std::vector<Vec3> &places, double close)
    {
        Path out;
        for (size_t i : chosen(places.size(), [&](size_t a, size_t b, size_t k) { return length(places[a] + (places[b] - places[a]) * (static_cast<double>(k - a) / static_cast<double>(b - a)) - places[k]) < close; }))
            out.times.push_back(static_cast<float>(i)), out.places.push_back(places[i]);
        return out;
    }
    static double yawIn(Quat q) { return -2 * std::atan2(q.y, q.w); }
    void Motion::ahead()
    {
        const int hips = this->find("hips");
        if (hips < 0 || !recorded()) return;
        double x = 0, z = 0;
        for (int k = 0; k <= (loops ? 40 : 0); ++k)
            if (const double yaw = yawIn(this->turn(hips, seconds * k / 40.0 * (1 - 1e-6))); true) x += std::cos(yaw), z += std::sin(yaw);
        const Quat back_ = about({0, 1, 0}, std::atan2(z, x));
        for (Keys &k : m_keys) for (Quat &q : k.turns) q = straight(back_ * q);
        for (Vec3 &p : m_path.places) p = turned(back_, p);
        const Vec3 on = turned(back_, {go, 0, side});
        go = on.x, side = on.z;
    }
    std::vector<double> Motion::meets(double at, int many) const
    {
        std::vector<int> main;
        for (size_t b = 0; b < m_names.size(); ++b)
            if (limb(m_names[b]) || m_names[b] == "chest" || m_names.size() < 12) main.push_back(static_cast<int>(b));
        const int hips = this->find("hips");
        const double soon = 1.0 / 15;
        const auto pose = [&](double t)
        {
            t = loops ? t - std::floor(t / seconds) * seconds : std::clamp(t, 0.0, seconds);
            const Quat back_ = hips < 0 ? Quat{} : about({0, 1, 0}, yawIn(this->turn(hips, t)));
            std::vector<Quat> now;
            for (int b : main) now.push_back(back_ * this->turn(b, t));
            return now;
        };
        const auto off = [&](const std::vector<Quat> &a, const std::vector<Quat> &b) { double sum = 0; for (size_t i = 0; i < a.size(); ++i) sum += std::pow(apart(a[i], b[i]), 2); return std::sqrt(sum / static_cast<double>(std::max<size_t>(1, a.size()))); };
        const auto before = pose(at * seconds - soon), now = pose(at * seconds), after = pose(at * seconds + soon);
        std::vector<double> out;
        for (int i = 0; i < many; ++i)
        {
            const double t = seconds * i / std::max(1, many - 1);
            out.push_back((off(pose(t), now) + 0.5 * off(pose(t - soon), before) + 0.5 * off(pose(t + soon), after)) / 2 * 180 / 3.14159265358979);
        }
        return out;
    }
    std::pair<double, double> Motion::round() const
    {
        const double each = 1.0 / 15;
        const int many = std::min(1200, static_cast<int>(seconds / each));
        std::vector<int> main;
        for (size_t b = 0; b < m_names.size(); ++b)
            if (limb(m_names[b]) || m_names[b] == "chest" || m_names.size() < 12) main.push_back(static_cast<int>(b));
        const int hips = this->find("hips");
        if (many < 10 || main.empty()) return {0, 1};
        std::vector<std::vector<Quat>> all;
        for (int f = 0; f < many; ++f)
        {
            const Quat back_ = hips < 0 ? Quat{} : about({0, 1, 0}, yawIn(this->turn(hips, f * each)));
            std::vector<Quat> now;
            for (int b : main) now.push_back(back_ * this->turn(b, f * each));
            all.push_back(std::move(now));
        }
        const auto off = [&](int a, int b) { double sum = 0; for (size_t i = 0; i < main.size(); ++i) sum += std::pow(apart(all[static_cast<size_t>(a)][i], all[static_cast<size_t>(b)][i]), 2); return std::sqrt(sum / static_cast<double>(main.size())); };
        std::vector<double> goes{0}; // How much it has moved until then
        for (int f = 1; f < many; ++f) goes.push_back(goes.back() + off(f - 1, f));
        const auto gone = [&](int a, int b) { const Vec3 p = this->move(a * each), q = this->move(b * each); return std::hypot(q.x - p.x, q.z - p.z) / ((b - a) * each); };
        std::vector<double> paces; // How fast it usually gets ahead: what goes round should, too
        for (int f = 0; f + 15 < many; f += 5) paces.push_back(gone(f, f + 15));
        std::sort(paces.begin(), paces.end());
        const double pace = paces.empty() ? 0 : paces[paces.size() * 6 / 10];
        double best = 1e9;
        std::pair<double, double> out{0, 1};
        for (int a = 1; a + 8 < many; ++a)
            for (int b = a + 8; b < std::min(many - 1, a + 60); ++b)
            {
                const double moves = goes[static_cast<size_t>(b)] - goes[static_cast<size_t>(a)], odd = off(a, b) + 0.5 * off(a - 1, b - 1) + 0.5 * off(a + 1, b + 1);
                if (const double how = (odd + 0.03) / std::min(1.6, moves + 0.05) + 0.0015 * (b - a) + 0.25 * std::max(0.0, 1 - gone(a, b) / (pace + 1e-3)); how < best) best = how, out = {a * each / seconds, b * each / seconds}; // Standing still goes round, too, but that isn't meant
            }
        return out;
    }
    Motion Motion::part(double from, double to, bool loop) const
    {
        Motion out = *this;
        from = std::clamp(from, 0.0, 1.0), to = std::clamp(to, from, 1.0);
        const double rate = recorded() ? m_rate : 30, long_ = std::max((to - from) * seconds, 2 / rate);
        const int frames = std::max(2, static_cast<int>(std::lround(long_ * rate)));
        const auto when = [&](int f) { return std::min(from * seconds + f / rate, seconds * (loops ? 1 - 1e-6 : 1)); };
        out.loops = loop, out.seconds = frames / rate, out.m_rate = rate;
        out.m_keys.clear(), out.m_turns.assign(m_names.size(), {}), out.m_moves = {}, out.learned.clear(), out.skills.clear();
        for (size_t b = 0; b < m_names.size(); ++b)
        {
            std::vector<Quat> q;
            for (int f = 0; f <= frames; ++f) q.push_back(this->turn(static_cast<int>(b), when(f)));
            if (loop)
            {
                const Vec3 gap = asVector(straight(back(q.back()) * q[0]));
                if (const double angle = length(gap); angle > 1e-9)
                    for (int f = 1; f <= frames; ++f) q[static_cast<size_t>(f)] = straight(q[static_cast<size_t>(f)] * about(gap * (1 / angle), angle * f / frames));
            }
            out.m_keys.push_back(keyed(q, 0.5 * DEGREE, loop));
        }
        std::vector<Vec3> places;
        const Vec3 start = this->move(when(0));
        for (int f = 0; f <= frames; ++f)
        {
            const Vec3 p = this->move(when(f));
            places.push_back(Vec3{(p.x - start.x) * 100, p.y * 100, (p.z - start.z) * 100});
        }
        if (loop) // What it gets on by in one round is how fast it goes
        {
            const Vec3 far{places.back().x, places.back().y - places[0].y, places.back().z};
            for (int f = 0; f <= frames; ++f) places[static_cast<size_t>(f)] = places[static_cast<size_t>(f)] - far * (static_cast<double>(f) / frames);
            out.go = go + far.x / out.seconds, out.side = side + far.z / out.seconds;
        }
        else if (loops) // It went on by itself, and now that is a part of where it goes
        {
            for (int f = 0; f <= frames; ++f) places[static_cast<size_t>(f)] = places[static_cast<size_t>(f)] + Vec3{go, 0, side} * (f / rate);
            out.go = out.side = 0;
        }
        out.m_path = pathed(places, 0.4);
        out.ahead();
        return out;
    }
    std::array<Motion::Wave, 3> Motion::fitted(const std::vector<Quat> &turns, int frames, double close, bool loops)
    {
        std::vector<Vec3> v;
        for (const Quat &q : turns)
        {
            Vec3 now = asVector(q);
            if (!v.empty() && length(now) > 1e-6) // The way round that is closest to where it was
            {
                const Vec3 other = now * (1 - 2 * PI / length(now));
                if (length(other - v.back()) < length(now - v.back())) now = other;
            }
            v.push_back(now);
        }
        const Vec3 d = v.back() - v.front();
        std::array<Wave, 3> waves;
        for (size_t a = 0; a < 3; ++a)
        {
            const auto part = [&](Vec3 p) { return (a == 0 ? p.x : a == 1 ? p.y : p.z) / DEGREE; };
            std::vector<double> one;
            for (int f = 0; f < frames; ++f) one.push_back(part(v[static_cast<size_t>(f)]));
            waves[a] = fitted(one, close * 0.6, loops ? part(d) : 0, loops);
        }
        return waves;
    }

    bool Motion::showsPose(const Take &take)
    {
        if (take.frames.size() < 5) return false;
        const auto jump = [&](size_t a, size_t b)
        {
            double sum = 0;
            for (size_t i = 0; i < take.bones.size(); ++i) sum += apart(take.frames[a][i].turn, take.frames[b][i].turn);
            return sum / static_cast<double>(take.bones.size()) / DEGREE;
        };
        const double first = jump(0, 1), others = std::max(jump(1, 2), jump(2, 3));
        return first > 6 && first > 6 * others;
    }
    Motion Motion::from(const Take &take, Fit how, double *off)
    {
        const size_t bones = take.bones.size();
        if (!bones || take.frames.empty())
            throw std::runtime_error("Nothing moves in it.");
        const std::vector<std::string> names = boneNames(take.bones);
        std::vector<Vec3> rest(bones);
        // Many recordings start with someone who only stands there with their arms out, to say how the skeleton is meant. That
        // is no part of the motion, but it is the best there is to go by for what each bone is.
        std::vector<Rig::Pose> still(bones);
        const bool shows = showsPose(take);
        for (size_t i = 0; i < bones; ++i) still[i] = shows ? take.frames[0][i] : take.bones[i].rest, rest[i] = still[i].at;
        if (shows && how.from <= 0) how.from = 1;
        const auto find = [&](const std::string &n) { return static_cast<int>(std::find(names.begin(), names.end(), n) - names.begin()); };
        const Vec3 up = upOf(names, rest);
        const Quat faces = facing(names, rest, up, std::abs(up.y) > 0.5 ? Vec3{0, 0, 1} : Vec3{0, 1, 0});
        // From straight down to the way each limb pointed at rest
        std::vector<Quat> hang(bones);
        for (size_t i = 0; i < bones; ++i)
        {
            if (finger(names[i])) // It goes on from the hand
            {
                if (const int a = take.bones[i].above; a >= 0) hang[i] = hang[static_cast<size_t>(a)];
                continue;
            }
            if (!limb(names[i]))
                continue;
            const int next = find(after(names[i]) + names[i].substr(names[i].size() - 2));
            if (next < static_cast<int>(bones))
                hang[i] = between({0, -1, 0}, turned(back(faces), rest[static_cast<size_t>(next)] - rest[i]));
            else if (const int a = take.bones[i].above; a >= 0)
                hang[i] = hang[static_cast<size_t>(a)];
        }
        const int last = static_cast<int>(take.frames.size()) - 1;
        int from = std::clamp(how.from, 0, last), to = how.to < 0 ? last : std::clamp(how.to, from, last);
        const auto direction = [&](size_t i, int f)
        {
            const Quat &now = take.frames[static_cast<size_t>(f)][i].turn;
            return back(faces) * now * back(still[i].turn) * faces * hang[i];
        };
        std::vector<size_t> main; // Those that matter for whether two moments are alike
        for (size_t i = 0; i < bones; ++i)
            if (limb(names[i]) || names[i] == "chest" || names[i].substr(0, 4) == "tail" || (bones < 12))
                main.push_back(i);
        if (main.empty()) main.push_back(0);
        const auto alike = [&](int a, int b)
        {
            double sum = 0;
            for (size_t i : main) sum += std::pow(apart(direction(i, a), direction(i, b)), 2);
            return std::sqrt(sum / static_cast<double>(main.size())) / DEGREE;
        };
        Fit::Loop loop = how.loop;
        if (loop == Fit::Find)
        {
            const int least = std::max(4, static_cast<int>(take.rate * 0.4)), most = static_cast<int>(take.rate * 3), step = std::max(1, (to - from) / 300);
            double best = 1e9;
            int a = from, b = to;
            for (int i = from + 1; i + least < to; i += step)
                for (int j = i + least; j < std::min(to, i + most); j += step)
                {
                    const double d = alike(i, j) + alike(i + 1, j + 1) * 0.5 + 0.02 * (j - i) / take.rate;
                    if (d < best) best = d, a = i, b = j;
                }
            from = a, to = b, loop = Fit::Loops;
        }
        else if (loop == Fit::Guess)
            loop = to > from + 3 && alike(from, to) < 14 ? Fit::Loops : Fit::Once;

        Motion m;
        m.loops = loop == Fit::Loops && to > from;
        const int frames = m.loops ? to - from : to - from + 1; // The last one of a loop is the first one again
        m.seconds = std::max(0.05, (to - from) / take.rate), m.m_rate = take.rate;
        const size_t hips = static_cast<size_t>(std::min(find("hips"), static_cast<int>(bones) - 1));
        double worst = 0;
        std::vector<int> kept(bones, -1); // The bone whose turning says enough about this one's
        for (size_t i = 0; i < bones; ++i)
        {
            std::vector<Quat> q;
            double still = 0;
            const int above = take.bones[i].above >= 0 ? kept[static_cast<size_t>(take.bones[i].above)] : -1;
            for (int f = 0; f <= frames && from + f <= last; ++f)
            {
                q.push_back(direction(i, from + f));
                if (above >= 0) still = std::max(still, apart(q.back(), direction(static_cast<size_t>(above), from + f)));
            }
            if (above >= 0 && !limb(names[i]) && still < 2 * DEGREE) // It goes along with the one above
            {
                kept[i] = above;
                continue;
            }
            kept[i] = static_cast<int>(i);
            if (m.m_names.size() >= 100) continue;
            m.m_names.push_back(names[i]);
            if (how.exact)
            {
                if (m.loops) // Where it ends is brought to where it starts, a little at every moment
                {
                    const Vec3 gap = asVector(straight(back(q[static_cast<size_t>(frames)]) * q[0]));
                    const double angle = length(gap);
                    for (int f = 1; f <= frames && angle > 1e-9; ++f) q[static_cast<size_t>(f)] = straight(q[static_cast<size_t>(f)] * about(gap * (1 / angle), angle * f / frames));
                }
                m.m_turns.emplace_back(), m.m_keys.push_back(keyed(q, std::min(how.close, 1.0) * DEGREE, m.loops));
            }
            else m.m_turns.push_back(fitted(q, frames, how.close, m.loops));
            for (int f = 0; f < frames; ++f)
                worst = std::max(worst, apart(q[static_cast<size_t>(f)], m.turn(static_cast<int>(m.m_names.size()) - 1, f / m.m_rate)) / DEGREE);
        }
        // Where the hips go
        const auto height = [&](Vec3 p) { return dot(p, up); };
        double low = 1e300, floor = 1e300, high = -1e300;
        const auto under = [&](int f)
        {
            double lowest = 1e300;
            for (const Rig::Pose &p : take.frames[static_cast<size_t>(f)]) lowest = std::min(lowest, height(p.at));
            return lowest;
        };
        for (const Vec3 &p : rest) low = std::min(low, height(p));
        const double tall = std::max(1e-6, height(rest[hips]) - low);
        for (int f = from; f <= to; ++f)
        {
            const double lowest = under(f);
            floor = std::min(floor, lowest), high = std::max(high, lowest);
        }
        m.flies = high - floor > (how.exact ? 0.03 : 0.18) * tall;
        std::array<std::vector<double>, 3> moves;
        const Vec3 start = take.frames[static_cast<size_t>(from)][hips].at;
        const auto moved = [&](int f)
        {
            const Vec3 p = take.frames[static_cast<size_t>(f)][hips].at, d = turned(back(faces), p - start) * (100 / tall);
            return Vec3{d.x, m.flies ? (under(f) - floor) * (100 / tall) : 0, d.z};
        };
        for (int f = 0; f < frames; ++f) { const Vec3 d = moved(from + f); moves[0].push_back(d.x), moves[1].push_back(d.y), moves[2].push_back(d.z); }
        Vec3 far = m.loops ? moved(to) - moved(from) : Vec3{};
        far.y = 0;
        m.go = m.loops ? far.x / m.seconds : 0;
        const std::array<double, 3> trend{far.x, far.y, far.z};
        if (m.loops && std::abs(far.z / m.seconds) > 8) m.side = far.z / m.seconds;
        if (how.exact)
        {
            std::vector<Vec3> places;
            for (int f = 0; f < frames; ++f) places.push_back(Vec3{moves[0][static_cast<size_t>(f)], std::max(0.0, moves[1][static_cast<size_t>(f)] - 1.5), moves[2][static_cast<size_t>(f)]} - far * (static_cast<double>(f) / std::max(1, frames)));
            if (m.loops) places.push_back(places[0]);
            m.m_path = pathed(places, 0.4);
        }
        else for (size_t a = 0; a < 3; ++a)
        {
            m.m_moves[a] = fitted(moves[a], 1.5, trend[a], m.loops);
            if (a != 1 && m.loops) m.m_moves[a].middle = 0;
        }
        if (how.exact) m.ahead();
        if (off) *off = worst;
        return m;
    }

    // --- skeletons

    Puppet::Puppet(std::vector<VoxDag> pieces, std::vector<std::string> names, std::vector<Joint> joints) : m_pieces(std::move(pieces)), m_names(std::move(names)), m_joints(std::move(joints))
    {
        static size_t made{0};
        m_mark = ++made;
        m_names.resize(m_pieces.size());
        gather();
    }

    void Puppet::gather()
    {
        const size_t many = m_pieces.size();
        m_above.assign(many, -1), m_order.clear(), m_straight.assign(many, {}), m_centers.clear(), m_corners.clear(), m_grids.clear(), m_boxes.clear();
        m_pivots.assign(many, {});
        std::vector<size_t> weight(many);
        m_low = 1e9;
        for (size_t p = 0; p < many; ++p)
        {
            const int n = static_cast<int>(m_pieces[p].size());
            Vec3 sum;
            std::array<double, 26> most;
            most.fill(-1e9);
            std::array<Vec3, 26> corner{};
            std::array<int, 6> box{n, 0, n, 0, n, 0};
            m_pieces[p].each([&](uint32_t x_, uint32_t y_, uint32_t z_, Material)
            {
                const int x = static_cast<int>(x_), y = static_cast<int>(y_), z = static_cast<int>(z_);
                sum = sum + Vec3{x + 0.5, y + 0.5, z + 0.5}, ++weight[p];
                box = {std::min(box[0], x), std::max(box[1], x + 1), std::min(box[2], y), std::max(box[3], y + 1), std::min(box[4], z), std::max(box[5], z + 1)};
            });
            // Only what it is made of is kept, without the empty space around it
            const int bx = std::max(0, box[1] - box[0]), by = std::max(0, box[3] - box[2]), bz = std::max(0, box[5] - box[4]);
            m_grids.emplace_back(static_cast<size_t>(bx) * by * bz);
            m_pieces[p].each([&](uint32_t x, uint32_t y, uint32_t z, Material m) { m_grids[p][(static_cast<size_t>(static_cast<int>(z) - box[4]) * by + (static_cast<int>(y) - box[2])) * bx + (static_cast<int>(x) - box[0])] = static_cast<uint8_t>(m); });
            const auto full = [&](int x, int y, int z) { return x >= 0 && y >= 0 && z >= 0 && x < bx && y < by && z < bz && m_grids[p][(static_cast<size_t>(z) * by + y) * bx + x]; };
            for (int z = 0; z < bz; ++z)
                for (int y = 0; y < by; ++y)
                    for (int x = 0; x < bx; ++x)
                    {
                        if (!full(x, y, z) || (full(x - 1, y, z) && full(x + 1, y, z))) continue; // Corners are never in the middle of a row
                        int which = 0;
                        for (int c = 0; c < 27; ++c)
                        {
                            const int dx = c % 3 - 1, dy = c / 3 % 3 - 1, dz = c / 9 - 1;
                            if (!dx && !dy && !dz) continue;
                            const double qx = x + box[0] + (dx > 0), qy = y + box[2] + (dy > 0), qz = z + box[4] + (dz > 0), far = qx * dx + qy * dy * 1.7 + qz * dz;
                            if (far > most[static_cast<size_t>(which)]) most[static_cast<size_t>(which)] = far, corner[static_cast<size_t>(which)] = {qx, qy, qz};
                            ++which;
                        }
                    }
            m_boxes.push_back(box);
            m_centers.push_back(weight[p] ? sum * (1.0 / static_cast<double>(weight[p])) : Vec3{n / 2.0, 0, n / 2.0});
            m_corners.emplace_back(weight[p] ? std::vector<Vec3>(corner.begin(), corner.end()) : std::vector<Vec3>{});
            if (weight[p]) m_low = std::min(m_low, static_cast<double>(box[2]));
        }
        if (!many)
            return;
        // Everything hangs on the hips, or else on whatever is heaviest
        const auto named = std::find(m_names.begin(), m_names.end(), "hips");
        std::vector<char> done(many);
        const auto grow = [&](size_t root)
        {
            done[root] = 1, m_order.push_back(static_cast<int>(root));
            for (size_t i = m_order.size() - 1; i < m_order.size(); ++i)
                for (const Joint &j : m_joints)
                {
                    const int me = m_order[i], other = j.a == me ? j.b : j.b == me ? j.a : -1;
                    if (other < 0 || other >= static_cast<int>(many) || done[static_cast<size_t>(other)]) continue;
                    done[static_cast<size_t>(other)] = 1, m_above[static_cast<size_t>(other)] = me, m_pivots[static_cast<size_t>(other)] = j.at, m_order.push_back(other);
                }
        };
        grow(named != m_names.end() ? static_cast<size_t>(named - m_names.begin()) : static_cast<size_t>(std::max_element(weight.begin(), weight.end()) - weight.begin()));
        for (size_t p = 0; p < many; ++p)
            if (!done[p]) // Something loose goes along with the hips
                done[p] = 1, m_above[p] = m_order[0], m_pivots[p] = m_centers[p], m_order.push_back(static_cast<int>(p));
        const size_t root = static_cast<size_t>(m_order[0]);
        Vec3 sum;
        int thighs = 0;
        for (size_t p = 0; p < many; ++p)
            if (plain(m_names[p]) == "thigh" && m_above[p] >= 0) sum = sum + m_pivots[p], ++thighs;
        m_pivots[root] = thighs ? sum * (1.0 / thighs) : m_centers[root];
        m_height = std::max(1.0, m_pivots[root].y - m_low);
        std::vector<Vec3> at = m_pivots;
        for (size_t p = 0; p < many; ++p)
            if (!m_names[p].empty() && m_names[p] == "head") at[p] = m_centers[p];
        m_facing = voxigen::facing(m_names, at, {0, 1, 0}, {1, 0, 0});
        for (size_t p = 0; p < many; ++p)
        {
            if (!limb(m_names[p])) continue;
            const auto next = std::find(m_names.begin(), m_names.end(), after(m_names[p]) + m_names[p].substr(m_names[p].size() - 2));
            const Vec3 end = next != m_names.end() && m_above[static_cast<size_t>(next - m_names.begin())] == static_cast<int>(p) ? m_pivots[static_cast<size_t>(next - m_names.begin())] : m_centers[p];
            if (plain(m_names[p]) != "hand" || m_above[p] < 0)
                m_straight[p] = between(turned(back(m_facing), end - m_pivots[p]), {0, -1, 0});
        }
        for (int p : m_order)
            if ((plain(m_names[static_cast<size_t>(p)]) == "hand" || finger(m_names[static_cast<size_t>(p)])) && m_above[static_cast<size_t>(p)] >= 0)
                m_straight[static_cast<size_t>(p)] = m_straight[static_cast<size_t>(m_above[static_cast<size_t>(p)])];
    }

    std::vector<Quat> Puppet::turns(const Motion &motion, double t) const
    {
        std::vector<Quat> out(m_pieces.size());
        for (int i : m_order)
        {
            const auto p = static_cast<size_t>(i);
            int bone = motion.find(m_names[p]);
            if (m_newer) // Recordings have a back of three as well, under other names, and toes that are all one
            {
                const auto as = [&](const char *other) { if (const int b = motion.find(other); b >= 0) bone = b; };
                if (m_names[p] == "nape") as("neck1");
                const bool three = std::find(m_names.begin(), m_names.end(), "spine") != m_names.end();
                if (three && m_names[p] == "spine" && motion.find("lowerback") >= 0) as("belly");
                if (three && m_names[p] == "belly") as("lowerback");
                if (plain(m_names[p]) == "bigtoe") as(m_names[p].ends_with(".l") ? "toes.l" : "toes.r");
                if (finger(m_names[p])) bone = -1; // Thumbs and fingers were hardly ever recorded well. They rest, and hands know by themselves how to hold
                if (plain(m_names[p]) == "collar") // Nor were shoulders. Of an arm that is raised above its side, they do about a third
                {
                    const int a = motion.find((m_names[p].ends_with(".l") ? "upperarm.l" : "upperarm.r"));
                    const auto chest = static_cast<size_t>(m_above[p]), arm = static_cast<size_t>(std::find(m_names.begin(), m_names.end(), m_names[p].ends_with(".l") ? "upperarm.l" : "upperarm.r") - m_names.begin());
                    out[p] = out[chest];
                    if (a >= 0 && arm < m_names.size())
                    {
                        const Quat is = straight(m_facing * motion.turn(a, t) * m_straight[arm] * back(m_facing));
                        const Vec3 rests = unit(m_centers[arm] - m_pivots[arm]), points = turned(back(out[chest]), turned(is, rests));
                        const double side = m_names[p].ends_with(".l") ? -1 : 1, up = std::acos(std::clamp(-points.y, -1.0, 1.0));
                        const Vec3 ahead = turned(m_facing, {1, 0, 0}), out_ = turned(m_facing, {0, 0, side});
                        const double lifts = std::clamp(0.3 * (up - 0.5), 0.0, 0.62), reach = std::clamp(0.35 * dot(points, ahead), -0.3, 0.35);
                        (void)out_;
                        out[p] = straight(out[chest] * about({0, 1, 0}, side * reach) * about(ahead, -side * lifts));
                    }
                    continue;
                }
            }
            if (bone >= 0)
                out[p] = straight(m_facing * motion.turn(bone, t) * m_straight[p] * back(m_facing));
            else if (m_above[p] >= 0)
                out[p] = out[static_cast<size_t>(m_above[p])];
        }
        return out;
    }

    std::vector<Rig::Pose> Puppet::placed(const std::vector<Quat> &turns, Vec3 moves, bool flies, std::vector<Vec3> *joints) const
    {
        const size_t many = m_pieces.size();
        std::vector<Rig::Pose> out(many);
        std::vector<Vec3> joint(many); // Where its joint is now
        double low = 1e9;
        for (int i : m_order)
        {
            const auto p = static_cast<size_t>(i);
            out[p].turn = turns[p];
            if (m_above[p] < 0)
                joint[p] = m_pivots[p] + turned(m_facing, {moves.x, 0, moves.z});
            else
            {
                const auto a = static_cast<size_t>(m_above[p]);
                joint[p] = joint[a] + turned(turns[a], m_pivots[p] - m_pivots[a]);
            }
            out[p].at = joint[p] + turned(turns[p], m_centers[p] - m_pivots[p]);
            for (const Vec3 &c : m_corners[p])
                low = std::min(low, joint[p].y + turned(turns[p], c - m_pivots[p]).y);
        }
        if (low < 1e8) // Its lowest part is on the ground, or as far off it as the motion says
        {
            const double up = m_low - low + (flies ? std::max(0.0, moves.y) : 0);
            for (Rig::Pose &p : out) p.at.y += up;
            for (Vec3 &j : joint) j.y += up;
        }
        if (joints) *joints = std::move(joint);
        return out;
    }

    std::vector<Rig::Pose> Puppet::pose(const Motion &motion, double t) const { return this->placed(this->turns(motion, t), motion.move(t) * m_height, motion.flies); }

    std::vector<Vec3> Puppet::jointsAt(const Motion &motion, double t) const
    {
        std::vector<Vec3> out;
        this->placed(this->turns(motion, t), motion.move(t) * m_height, motion.flies, &out);
        return out;
    }

    VoxDag Puppet::drawn(const std::vector<Rig::Pose> &poses, uint32_t levels, double small, const Floor &floor, const std::vector<Rig::Pose> &ghost) const
    {
        VoxDag out{levels};
        if (m_pieces.empty())
            return out;
        const int n = static_cast<int>(out.size()), own = static_cast<int>(m_pieces[0].size());
        // small is how many of its voxels are as long as one of these
        const double shift = (n - own / small) / 2.0;
        std::vector<uint8_t> grid(static_cast<size_t>(n) * n * n);
        const int lift = floor ? n / 8 : 0;
        if (floor)
            for (int z = 0; z < n; ++z)
                for (int x = 0; x < n; ++x)
                {
                    const double dx = x + 0.5 - n / 2.0, dz = z + 0.5 - n / 2.0;
                    if (std::hypot(dx, dz) > n * 0.36) continue;
                    const auto [high, what] = floor(dx * small, dz * small);
                    const int top = std::clamp(lift + static_cast<int>(std::lround(high / small)), 1, n);
                    for (int y = std::max(0, top - 3); y < top; ++y) grid[(static_cast<size_t>(z) * n + y) * n + x] = what;
                }
        for (const bool pale : {false, true})
        for (int i : m_order)
        {
            const auto p = static_cast<size_t>(i);
            const auto &poses_ = pale ? ghost : poses;
            if (m_corners[p].empty() || p >= poses_.size()) continue;
            const auto &b = m_boxes[p];
            const Vec3 at = poses_[p].at * (1 / small) + Vec3{shift, static_cast<double>(lift), shift};
            double from[3]{1e9, 1e9, 1e9}, to[3]{-1e9, -1e9, -1e9};
            for (int c = 0; c < 8; ++c)
            {
                const Vec3 q = at + turned(poses_[p].turn, Vec3{static_cast<double>(b[c & 1]), static_cast<double>(b[2 + (c >> 1 & 1)]), static_cast<double>(b[4 + (c >> 2)])} - m_centers[p]) * (1 / small);
                const double v[3]{q.x, q.y, q.z};
                for (int a = 0; a < 3; ++a) from[a] = std::min(from[a], v[a]), to[a] = std::max(to[a], v[a]);
            }
            int lo[3], hi[3];
            for (int a = 0; a < 3; ++a) lo[a] = std::max(0, static_cast<int>(std::floor(from[a]))), hi[a] = std::min(n, static_cast<int>(std::ceil(to[a])));
            const Quat undo = back(poses_[p].turn);
            const Vec3 dx = turned(undo, {small, 0, 0});
            for (int z = lo[2]; z < hi[2]; ++z)
                for (int y = lo[1]; y < hi[1]; ++y)
                {
                    if (pale && y & 1) continue;
                    Vec3 q = turned(undo, (Vec3{lo[0] + 0.5, y + 0.5, z + 0.5} - at) * small) + m_centers[p];
                    for (int x = lo[0]; x < hi[0]; ++x, q = q + dx)
                    {
                        if (q.x < b[0] || q.y < b[2] || q.z < b[4] || q.x >= b[1] || q.y >= b[3] || q.z >= b[5]) continue;
                        if (const uint8_t m = m_grids[p][(static_cast<size_t>(static_cast<int>(q.z) - b[4]) * static_cast<size_t>(b[3] - b[2]) + static_cast<size_t>(static_cast<int>(q.y) - b[2])) * static_cast<size_t>(b[1] - b[0]) + static_cast<size_t>(static_cast<int>(q.x) - b[0])])
                        {
                            uint8_t &to_ = grid[(static_cast<size_t>(z) * n + y) * n + x];
                            if (!pale) to_ = m; else if (!to_) to_ = Glass;
                        }
                    }
                }
        }
        out.build([&](uint32_t x, uint32_t y, uint32_t z) { return static_cast<Material>(grid[(static_cast<size_t>(z) * n + y) * n + x]); });
        return out;
    }

    Puppet Puppet::from(const VoxDag &tree, const VoxDag &tags, const std::vector<Take::Bone> &bones)
    {
        const size_t many = bones.size();
        std::vector<int> into(many); // Which bone its voxels go to
        std::vector<double> count(many); // In voxels of the usual size, so that finer ones don't make more bones out of nothing
        double all = 0;
        const double each = 1 / std::pow(std::max(1.0, tree.size() / 128.0), 3);
        tree.each([&](uint32_t x, uint32_t y, uint32_t z, Material) { ++all; if (const Material t = tags.get(x, y, z); t && t <= many) count[t - 1] += each; });
        all *= each;
        for (size_t i = 0; i < many; ++i) into[i] = static_cast<int>(i);
        const auto end = [&](int i) { while (into[static_cast<size_t>(i)] != i) i = into[static_cast<size_t>(i)]; return i; };
        const std::vector<std::string> names = boneNames(bones);
        const auto known = [&](size_t i) { return limb(names[i]) || names[i] == "head" || names[i] == "hips" || names[i] == "chest" || plain(names[i]) == "foot"; };
        // Bones with next to nothing on them go along with the one above
        const auto merge = [&](double least, double leastKnown)
        {
            for (size_t i = many; i-- > 0;)
                if (into[i] == static_cast<int>(i) && bones[i].above >= 0 && count[i] < (known(i) ? leastKnown : least))
                    into[i] = bones[i].above, count[static_cast<size_t>(end(static_cast<int>(i)))] += count[i], count[i] = 0;
        };
        merge(8, 4); // Fewer voxels than that are not worth turning. More detail, and so more voxels, keeps more bones.
        for (double least = 9;; least = least * 1.25 + 1)
        {
            size_t left = 0;
            for (size_t i = 0; i < many; ++i) left += into[i] == static_cast<int>(i) && count[i] > 0;
            if (left <= MOST || least > all) break;
            merge(least, std::max(4.0, least / 4));
        }
        std::vector<int> piece(many, -1);
        std::vector<size_t> kept;
        for (size_t i = 0; i < many; ++i)
            if (into[i] == static_cast<int>(i) && count[i] > 0) piece[i] = static_cast<int>(kept.size()), kept.push_back(i);
        if (kept.empty())
            throw std::runtime_error("No part of this model is on its bones.");
        std::vector<VoxDag> pieces;
        std::vector<std::string> called;
        std::vector<Joint> joints;
        std::vector<int> pieceOf(many);
        for (size_t i = 0; i < many; ++i) pieceOf[i] = std::max(0, piece[static_cast<size_t>(end(static_cast<int>(i)))]);
        for (size_t k = 0; k < kept.size(); ++k)
        {
            VoxDag one = tree.where(tags, [&](Material t) { return (t && t <= many ? pieceOf[t - 1] : 0) == static_cast<int>(k); });
            pieces.push_back(std::move(one));
            called.push_back(names[kept[k]]);
            int above = bones[kept[k]].above;
            while (above >= 0 && piece[static_cast<size_t>(above)] < 0) above = bones[static_cast<size_t>(above)].above;
            if (above >= 0) joints.push_back({piece[static_cast<size_t>(above)], static_cast<int>(k), bones[kept[k]].rest.at});
            else if (k) joints.push_back({0, static_cast<int>(k), bones[kept[k]].rest.at});
        }
        if (std::find(called.begin(), called.end(), "hips") == called.end())
            called[0] = "hips";
        return {std::move(pieces), std::move(called), std::move(joints)};
    }

    int Puppet::twin(int joint) const
    {
        const std::string &name = m_names[static_cast<size_t>(child(joint))];
        if (!ends(name, ".l") && !ends(name, ".r")) return -1;
        const std::string other = plain(name) + (ends(name, ".l") ? ".r" : ".l");
        for (size_t j = 0; j < m_joints.size(); ++j)
            if (m_names[static_cast<size_t>(child(static_cast<int>(j)))] == other) return static_cast<int>(j);
        return -1;
    }
    int Puppet::child(int joint) const
    {
        const Joint &j = m_joints[static_cast<size_t>(joint)];
        return m_above[static_cast<size_t>(j.b)] == j.a ? j.b : j.a;
    }

    std::optional<Vec3> Puppet::middle(int joint, Vec3 from, Vec3 way) const
    {
        const Joint &j = m_joints[static_cast<size_t>(joint)];
        way = unit(way);
        const int n = static_cast<int>(m_pieces[0].size());
        const double near = dot(j.at - from, way);
        const auto full = [&](Vec3 p)
        {
            const int x = static_cast<int>(std::floor(p.x)), y = static_cast<int>(std::floor(p.y)), z = static_cast<int>(std::floor(p.z));
            if (x < 0 || y < 0 || z < 0 || x >= n || y >= n || z >= n) return false;
            for (int i : {j.a, j.b})
            {
                const auto &b = m_boxes[static_cast<size_t>(i)];
                if (x >= b[0] && x < b[1] && y >= b[2] && y < b[3] && z >= b[4] && z < b[5] && m_grids[static_cast<size_t>(i)][(static_cast<size_t>(z - b[4]) * static_cast<size_t>(b[3] - b[2]) + static_cast<size_t>(y - b[2])) * static_cast<size_t>(b[1] - b[0]) + static_cast<size_t>(x - b[0])]) return true;
            }
            return false;
        };
        std::optional<Vec3> best;
        double least = 1e9, began = -1;
        for (double t = std::max(0.0, near - 2 * n); t <= near + 2 * n; t += 0.5) // Of all that is under the finger, what is as deep as the joint was
        {
            const bool in = full(from + way * t);
            if (in && began < 0) began = t;
            if (!in && began >= 0)
            {
                const double m = (began + t - 0.5) / 2, off = std::max({0.0, began - near, near - t});
                if (off + std::abs(m - near) * 0.01 < least) least = off + std::abs(m - near) * 0.01, best = from + way * m;
                began = -1;
            }
        }
        return best;
    }

    Puppet Puppet::moved(int joint, Vec3 to, bool cut) const
    {
        std::vector<VoxDag> pieces = m_pieces;
        std::vector<Joint> joints = m_joints;
        Joint &j = joints[static_cast<size_t>(joint)];
        const Vec3 was = j.at;
        j.at = to;
        if (cut)
        {
            const int n = static_cast<int>(m_pieces[0].size()), low = child(joint), high = low == j.b ? j.a : j.b;
            const auto in = [&](int piece, int x, int y, int z) -> Material
            {
                const auto &b = m_boxes[static_cast<size_t>(piece)];
                return x >= b[0] && x < b[1] && y >= b[2] && y < b[3] && z >= b[4] && z < b[5] ? m_grids[static_cast<size_t>(piece)][(static_cast<size_t>(z - b[4]) * static_cast<size_t>(b[3] - b[2]) + static_cast<size_t>(y - b[2])) * static_cast<size_t>(b[1] - b[0]) + static_cast<size_t>(x - b[0])] : 0u;
            };
            // How far around the joint they touch: the limb is about that thick
            double thick = 2;
            m_pieces[static_cast<size_t>(low)].each([&](uint32_t x_, uint32_t y_, uint32_t z_, Material)
            {
                const int x = static_cast<int>(x_), y = static_cast<int>(y_), z = static_cast<int>(z_);
                if (in(high, x - 1, y, z) || in(high, x + 1, y, z) || in(high, x, y - 1, z) || in(high, x, y + 1, z) || in(high, x, y, z - 1) || in(high, x, y, z + 1))
                    thick = std::max(thick, length(Vec3{x + 0.5, y + 0.5, z + 0.5} - was));
            });
            thick = std::min(thick + 1.5, n / 4.0);
            // The new cut goes across the limb, between where the one comes from and where the other goes
            const bool jointed = m_above[static_cast<size_t>(high)] >= 0 && limb(m_names[static_cast<size_t>(high)]);
            const Vec3 before = jointed ? m_pivots[static_cast<size_t>(high)] : m_centers[static_cast<size_t>(high)];
            Vec3 after_ = m_centers[static_cast<size_t>(low)];
            for (size_t p = 0; p < m_pieces.size(); ++p)
                if (m_above[p] == low && limb(m_names[static_cast<size_t>(low)])) after_ = m_pivots[p];
            Vec3 across = unit(unit(after_ - to) - unit(before - to));
            if (length(across) < 0.5) across = unit(after_ - before);
            const Vec3 path = to - was;
            const double far = dot(path, path);
            const auto below = [&](int piece, int x, int y, int z)
            {
                const Vec3 p{x + 0.5, y + 0.5, z + 0.5};
                const double t = far > 1e-9 ? std::clamp(dot(p - was, path) / far, 0.0, 1.0) : 0;
                if (length(p - was - path * t) > thick) return piece == low; // Out of reach
                return dot(p - to, across) > 0;
            };
            const auto &a = m_boxes[static_cast<size_t>(low)], &b = m_boxes[static_cast<size_t>(high)];
            const VoxDag::Corner from{std::min(a[0], b[0]), std::min(a[2], b[2]), std::min(a[4], b[4])}, end{std::max(a[1], b[1]), std::max(a[3], b[3]), std::max(a[5], b[5])};
            VoxDag lower{m_pieces[0].levels()}, upper{m_pieces[0].levels()};
            const auto part = [&](bool wants)
            {
                return [&, wants](uint32_t x_, uint32_t y_, uint32_t z_) -> Material
                {
                    const int x = static_cast<int>(x_), y = static_cast<int>(y_), z = static_cast<int>(z_);
                    if (const Material m = in(low, x, y, z)) return below(low, x, y, z) == wants ? m : 0;
                    if (const Material m = in(high, x, y, z)) return below(high, x, y, z) == wants ? m : 0;
                    return 0;
                };
            };
            lower.buildIn(from, end, part(true)), upper.buildIn(from, end, part(false));
            if (lower.root() != EMPTY && upper.root() != EMPTY) // Neither may be gone
                pieces[static_cast<size_t>(low)] = std::move(lower), pieces[static_cast<size_t>(high)] = std::move(upper);
        }
        return {std::move(pieces), m_names, std::move(joints)};
    }
    Vec3 Puppet::mirrored(int joint, Vec3 to) const
    {
        const int other = twin(joint);
        if (other < 0) return to;
        const Vec3 side = turned(m_facing, {0, 0, 1}), middle = (m_joints[static_cast<size_t>(joint)].at + m_joints[static_cast<size_t>(other)].at) * 0.5;
        return to - side * (2 * dot(to - middle, side));
    }

    Puppet Puppet::planned(const VoxDag &tree, const Plan &plan)
    {
        // Found at the usual size, however fine it is, and then cut as finely as that
        const uint32_t fine = tree.levels() > 7 ? tree.levels() - 7 : 0;
        const int n = static_cast<int>(tree.size() >> fine);
        const auto grid = tree.grid(1u << fine);
        // Seen from the front: a is ahead, s to the right
        const auto seen = [&](int x, int z) -> std::array<int, 2>
        {
            switch (plan.facing & 3)
            {
            case 1: return {z, n - 1 - x};
            case 2: return {n - 1 - x, n - 1 - z};
            case 3: return {n - 1 - z, x};
            default: return {x, z};
            }
        };
        const auto place = [&](double a, double y, double s) -> Vec3
        {
            switch (plan.facing & 3)
            {
            case 1: return {n - s, y, a};
            case 2: return {n - a, y, n - s};
            case 3: return {s, y, n - a};
            default: return {a, y, s};
            }
        };
        std::array<int, 3> from{n, n, n}, to{0, 0, 0};
        const auto each = [&](auto f)
        {
            size_t i = 0;
            for (int z = 0; z < n; ++z)
                for (int y = 0; y < n; ++y)
                    for (int x = 0; x < n; ++x, ++i)
                        if (grid[i]) { const auto [a, s] = seen(x, z); f(i, a, y, s); }
        };
        each([&](size_t, int a, int y, int s) { from = {std::min(from[0], a), std::min(from[1], y), std::min(from[2], s)}, to = {std::max(to[0], a + 1), std::max(to[1], y + 1), std::max(to[2], s + 1)}; });
        if (from[0] >= to[0])
            throw std::runtime_error("There is nothing to put bones in.");
        const double low = from[1], tall = to[1] - from[1], start = from[0], far = to[0] - from[0], left = from[2], wide = to[2] - from[2], middle = left + wide / 2, center = start + far / 2;
        std::vector<Take::Bone> bones;
        const auto bone = [&](const std::string &name, int above, Vec3 at) { Take::Bone b; b.name = name, b.above = above, b.rest.at = at; bones.push_back(b); return static_cast<int>(bones.size()); };
        std::vector<uint8_t> tag(grid.size());
        if (plan.kind == Snake)
        {
            const int count = std::clamp(plan.count, 2, 24);
            for (int i = 0; i < count; ++i) // From the head to the tail
                bone(i == 0 ? "head" : "bone" + std::to_string(i), i - 1, place(start + far * (count - i) / count, low + tall / 2, middle));
            // It hangs on the fifth from the head, however long it is, so that a wave made for one fits all
            const int hips = std::min(4, count - 1);
            each([&](size_t i, int a, int, int) { tag[i] = static_cast<uint8_t>(std::clamp(count - 1 - static_cast<int>((a + 0.5 - start) * count / far), 0, count - 1) + 1); });
            std::vector<Take::Bone> again;
            std::vector<int> now(static_cast<size_t>(count));
            const auto add = [&](int i, int above, Vec3 at) { Take::Bone b = bones[static_cast<size_t>(i)]; b.name = i == hips ? "hips" : b.name, b.above = above, b.rest.at = at, now[static_cast<size_t>(i)] = static_cast<int>(again.size()), again.push_back(b); };
            add(hips, -1, bones[static_cast<size_t>(hips)].rest.at);
            for (int i = hips - 1; i >= 0; --i) add(i, now[static_cast<size_t>(i + 1)], bones[static_cast<size_t>(i + 1)].rest.at);
            for (int i = hips + 1; i < count; ++i) add(i, now[static_cast<size_t>(i - 1)], bones[static_cast<size_t>(i)].rest.at);
            for (uint8_t &t : tag) if (t) t = static_cast<uint8_t>(now[static_cast<size_t>(t - 1)] + 1);
            bones = std::move(again);
        }
        else if (plan.kind == FourLegs)
        {
            const double leg = low + tall * plan.legs / 100, knee = low + (leg - low) * (1 - plan.knees / 100), front = start + far * plan.front / 100, rear = start + far * plan.back / 100, mid = (front + rear) / 2, side = wide / 4;
            // The legs are where the voxels are, at their height
            bone("hips", -1, place(rear, leg, middle)), bone("chest", 1 - 1, place(mid, leg + (to[1] - leg) * 0.4, middle)), bone("head", 1, place(std::min(to[0] - 1.0, front + far * 0.06), leg + (to[1] - leg) * 0.5, middle));
            int which[4][2];
            for (int l = 0; l < 4; ++l)
            {
                const bool fore = l < 2;
                const double s = middle + (l & 1 ? side : -side), a = fore ? front : rear;
                const std::string end = l & 1 ? ".r" : ".l";
                which[l][0] = bone((fore ? "upperarm" : "thigh") + end, fore ? 1 : 0, place(a, leg, s));
                which[l][1] = bone((fore ? "forearm" : "shin") + end, which[l][0] - 1, place(a, knee, s));
            }
            const double neck = front + (to[0] - front) * 0.35;
            each([&](size_t i, int a, int y, int s)
            {
                const double x = a + 0.5, h = y + 0.5;
                if (x > neck && (h > leg * 0.6 + low * 0.4)) tag[i] = 3;
                else if (h < leg) tag[i] = static_cast<uint8_t>(which[(x > mid ? 0 : 2) + (s + 0.5 > middle)][h < knee]);
                else tag[i] = x > mid ? 2 : 1;
            });
        }
        else
        {
            const double hips = low + tall * plan.hips / 100, neck = low + tall * plan.neck / 100, waist = hips + (neck - hips) * 0.22, knee = low + (hips - low) * (1 - plan.knees / 100);
            double half = std::max(1.0, wide * plan.wide / 200);
            if (plan.wide < 1) // As wide as the narrowest row above the hips, up to where there is nothing
            {
                std::vector<std::vector<char>> rows(static_cast<size_t>(n), std::vector<char>(static_cast<size_t>(n)));
                each([&](size_t, int, int y, int s) { rows[static_cast<size_t>(y)][static_cast<size_t>(std::min<double>(n - 1, std::abs(s + 0.5 - middle)))] = 1; });
                half = wide * 0.4;
                for (int y = static_cast<int>(hips) + 1; y < neck - (neck - hips) * 0.4; ++y)
                {
                    double o = 0;
                    while (o < wide / 2 && rows[static_cast<size_t>(y)][static_cast<size_t>(o)]) ++o;
                    if (o > 1) half = std::min(half, o);
                }
            }
            const double shoulder = neck - (neck - hips) * 0.12;
            // Arms are whatever is out to the sides: beyond the first gap in a row, or above all gaps, beyond the body
            std::array<std::vector<double>, 2> body;
            {
                std::array<std::vector<char>, 2> rows{std::vector<char>(static_cast<size_t>(n) * n), std::vector<char>(static_cast<size_t>(n) * n)};
                each([&](size_t, int, int y, int s) { rows[s + 0.5 > middle][static_cast<size_t>(y * n + std::min<double>(n - 1, std::abs(s + 0.5 - middle)))] = 1; });
                for (size_t r = 0; r < 2; ++r)
                {
                    body[r].assign(static_cast<size_t>(n), 1e9);
                    int highest = -1;
                    for (int y = 0; y < n; ++y)
                    {
                        const auto full = [&](int o) { return o < n && rows[r][static_cast<size_t>(y * n + o)]; };
                        int o = 0;
                        while (o < n && !full(o)) ++o;
                        while (full(o)) ++o;
                        const int end = o;
                        while (o < n && !full(o)) ++o;
                        if (o < n && y > knee && y < neck) body[r][static_cast<size_t>(y)] = end, highest = y;
                    }
                    for (int y = std::max(highest + 1, static_cast<int>(hips)); y < neck; ++y) body[r][static_cast<size_t>(y)] = half;
                }
            }
            const auto isArm = [&](int y, int s) { return std::abs(s + 0.5 - middle) > body[s + 0.5 > middle][static_cast<size_t>(y)]; };
            // An elbow is so far along one, however it is held
            double reach = 1;
            const auto along = [&](double y, double o) { return std::hypot(o - half, shoulder - y); };
            each([&](size_t, int, int y, int s) { const double o = std::abs(s + 0.5 - middle); if (isArm(y, s)) reach = std::max(reach, along(y + 0.5, o)); });
            const double elbow = reach * plan.elbows / 100;
            // The middle of an arm or a leg at some height, or else where it would be
            const auto across = [&](auto within, int r, Vec3 otherwise) // Ahead, up and aside
            {
                Vec3 sum;
                int many = 0;
                each([&](size_t, int a, int y, int s)
                {
                    const double o = std::abs(s + 0.5 - middle);
                    if ((s + 0.5 > middle) == (r != 0) && within(y + 0.5, o, isArm(y, s))) sum = sum + Vec3{a + 0.5, y + 0.5, s + 0.5}, ++many;
                });
                return many ? sum * (1.0 / many) : otherwise;
            };
            const auto put = [&](Vec3 p) { return place(p.x, p.y, p.z); };
            bone("hips", -1, place(center, hips, middle)), bone("chest", 0, place(center, waist, middle)), bone("head", 1, place(center, neck, middle));
            int which[2][4];
            for (int r = 0; r < 2; ++r)
            {
                const double way = r ? 1 : -1;
                const std::string end = r ? ".r" : ".l";
                const auto arm = [&](double from_, double to_) { return [=, &along](double y, double o, bool is) { return is && along(y, o) >= from_ && along(y, o) < to_; }; };
                const auto level = [&](double y) { return [=](double h, double, bool is) { return !is && std::abs(h - y) < 2; }; };
                Vec3 top = across(level(hips - 2), r, {center, hips, middle + way * half / 2}), mid = across(level(knee), r, {top.x, knee, top.z});
                top.y = hips, mid.y = knee;
                const Vec3 high = across(arm(0, 4), r, {center, shoulder, middle + way * half}), bend = across(arm(elbow - 1.5, elbow + 1.5), r, high + Vec3{0, -elbow, 0});
                which[r][0] = bone("upperarm" + end, 1, put(high));
                which[r][1] = bone("forearm" + end, which[r][0] - 1, put(bend));
                which[r][2] = bone("thigh" + end, 0, put(top));
                which[r][3] = bone("shin" + end, which[r][2] - 1, put(mid));
            }
            each([&](size_t i, int, int y, int s)
            {
                const double h = y + 0.5, o = std::abs(s + 0.5 - middle);
                const int r = s + 0.5 > middle;
                if (h > neck) tag[i] = 3;
                else if (isArm(y, s)) tag[i] = static_cast<uint8_t>(which[r][along(h, o) > elbow]);
                else if (h > waist) tag[i] = 2;
                else if (h > hips) tag[i] = 1;
                else tag[i] = static_cast<uint8_t>(which[r][2 + (h < knee)]);
            });
        }
        VoxDag tags{tree.levels() - fine};
        tags.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material { return tag[(static_cast<size_t>(z) * n + y) * n + x]; });
        for (auto &b : bones) b.rest.at = b.rest.at * (1u << fine);
        return Puppet::from(tree, fine ? tags.finer(fine) : tags, bones);
    }

    Puppet Puppet::person(int look)
    {
        static const std::array<const char *, voxigen::Person::PARTS> NAMES{"hips", "chest", "head", "thigh.l", "shin.l", "foot.l", "toes.l", "thigh.r", "shin.r", "foot.r", "toes.r", "upperarm.l", "forearm.l", "upperarm.r", "forearm.r"};
        const auto who = static_cast<voxigen::Person::Look>(std::clamp(look, 0, static_cast<int>(voxigen::Person::Looks) - 1));
        std::vector<std::vector<Material>> grids;
        std::array<int, 3> from{999, 999, 999}, to{-999, -999, -999};
        for (int i = 0; i < voxigen::Person::PARTS; ++i)
        {
            grids.push_back(voxigen::Person::growPart(i, who).grid());
            const auto c = voxigen::Person::place(i, who).corner;
            size_t at = 0;
            for (int z = 0; z < 64; ++z)
                for (int y = 0; y < 64; ++y)
                    for (int x = 0; x < 64; ++x)
                        if (grids.back()[at++])
                        {
                            const std::array<int, 3> p{x + c[0], y + c[1], z + c[2]};
                            for (size_t a = 0; a < 3; ++a) from[a] = std::min(from[a], p[a]), to[a] = std::max(to[a], p[a] + 1);
                        }
        }
        const std::array<int, 3> shift{64 - (from[0] + to[0]) / 2, -from[1], 64 - (from[2] + to[2]) / 2};
        std::vector<VoxDag> pieces;
        std::vector<std::string> names;
        std::vector<Joint> joints;
        for (int i = 0; i < voxigen::Person::PARTS; ++i)
        {
            const auto p = voxigen::Person::place(i, who);
            VoxDag tree{7};
            tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
            {
                const int u = static_cast<int>(x) - shift[0] - p.corner[0], v = static_cast<int>(y) - shift[1] - p.corner[1], w = static_cast<int>(z) - shift[2] - p.corner[2];
                return u >= 0 && v >= 0 && w >= 0 && u < 64 && v < 64 && w < 64 ? grids[static_cast<size_t>(i)][(static_cast<size_t>(w) * 64 + v) * 64 + u] : 0;
            });
            pieces.push_back(std::move(tree)), names.emplace_back(NAMES[static_cast<size_t>(i)]);
            if (p.above >= 0)
                joints.push_back({p.above, i, p.joint + Vec3{static_cast<double>(shift[0]), static_cast<double>(shift[1]), static_cast<double>(shift[2])}});
        }
        return {std::move(pieces), std::move(names), std::move(joints)};
    }
    Puppet Puppet::whole(int look, const Bones &bones)
    {
        if (bones == Bones::before()) return whole(look);
        const Puppet from = person(look);
        std::vector<VoxDag> pieces;
        std::vector<std::string> names;
        std::vector<Joint> joints;
        const double middle = from.m_pivots[0].z, neck = from.m_pivots[2].y;
        const auto n = static_cast<size_t>(from.m_pieces[0].size());
        const auto add = [&](const std::string &name, int above, Vec3 at, const std::function<Material(int, int, int)> &grow)
        {
            VoxDag tree{from.m_pieces[0].levels()};
            tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material { return grow(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)); });
            pieces.push_back(std::move(tree)), names.push_back(name);
            const int now = static_cast<int>(pieces.size()) - 1;
            if (above >= 0) joints.push_back({above, now, at});
            return now;
        };
        std::vector<int> last(from.m_pieces.size()), collars(2, -1);
        for (const int o : from.m_order)
        {
            const auto p = static_cast<size_t>(o);
            const std::string &own = from.m_names[p], side = own.ends_with(".l") ? ".l" : own.ends_with(".r") ? ".r" : "", kind = plain(own);
            const size_t which = side == ".r" ? 1 : 0;
            const Vec3 at = from.m_pivots[p];
            const auto grid = from.m_pieces[p].grid();
            const auto is = [&](int x, int y, int z) -> Material { return x < 0 || y < 0 || z < 0 || static_cast<size_t>(std::max({x, y, z})) >= n ? Material{} : grid[(static_cast<size_t>(z) * n + static_cast<size_t>(y)) * n + static_cast<size_t>(x)]; };
            int above = from.m_above[p] < 0 ? -1 : last[static_cast<size_t>(from.m_above[p])];
            if (kind == "upperarm" && collars[which] >= 0) above = collars[which];
            if (own == "chest" || own == "head")
            {
                std::vector<std::pair<const char *, double>> into;
                if (own == "chest") into = bones.spine == 3 ? decltype(into){{"belly", 0}, {"spine", 0.3}, {"chest", 0.6}} : bones.spine == 2 ? decltype(into){{"belly", 0}, {"chest", 0.42}} : decltype(into){{"chest", 0}};
                else into = bones.neck == 2 ? decltype(into){{"neck", 0}, {"nape", 0.08}, {"head", 0.16}} : bones.neck == 1 ? decltype(into){{"neck", 0}, {"head", 0.12}} : decltype(into){{"head", 0}};
                double end = at.y;
                if (own == "chest") end = neck; else for (const Vec3 &c : from.m_corners[p]) end = std::max(end, c.y);
                // What is at the top of the chest and further out than the neck belongs to the shoulders
                const Vec3 arm = from.m_pivots[11];
                const double wide = std::abs(arm.z - middle);
                const auto shoulder = [&](int y, int z) { const double out = std::abs(z + 0.5 - middle); return own == "chest" && bones.shoulders && y + 0.5 > arm.y - 1.5 && out > wide * 0.5 && y + 0.5 - arm.y > (wide * 0.78 - out) * 1.2; };
                for (size_t k = 0; k < into.size(); ++k)
                {
                    const double low = k ? into[k].second : -1e9, high = k + 1 < into.size() ? into[k + 1].second : 1e9;
                    above = add(into[k].first, above, at + Vec3{0, into[k].second * (end - at.y), 0}, [&](int x, int y, int z) -> Material
                    {
                        double along = (y + 0.5 - at.y) / (end - at.y);
                        if (own == "head" && x + 0.5 > at.x + 3.5) along = 1; // A chin isn't cut
                        return along >= low && along < high && !shoulder(y, z) ? is(x, y, z) : Material{};
                    });
                }
                last[p] = above;
                if (own == "chest" && bones.shoulders)
                    for (size_t s = 0; s < 2; ++s)
                    {
                        const double out = s ? 1 : -1; // They hang on the breastbone, a little beside the middle
                        collars[s] = add(s ? "collar.r" : "collar.l", last[p], {at.x + 1.5, arm.y + 1.2, middle + out * 1.6}, [&](int x, int y, int z) -> Material { return shoulder(y, z) && (z + 0.5 - middle) * out > 0 ? is(x, y, z) : Material{}; });
                    }
                continue;
            }
            if (kind == "toes" && bones.toes > 1)
            {
                // The big one is the two fifths of them that are towards the other foot
                const double in = at.z < middle ? 1 : -1;
                double lo = 1e9, hi = -1e9;
                for (const Vec3 &c : from.m_corners[p]) lo = std::min(lo, c.z), hi = std::max(hi, c.z);
                const double cut = in > 0 ? hi - 0.42 * (hi - lo) : lo + 0.42 * (hi - lo);
                const auto big = [&](int z) { return (z + 0.5 - cut) * in > 0; };
                last[p] = add("toes" + side, above, at - Vec3{0, 0, in * 0.2 * (hi - lo)}, [&](int x, int y, int z) -> Material { return big(z) ? Material{} : is(x, y, z); });
                add("bigtoe" + side, above, at + Vec3{0, 0, in * 0.3 * (hi - lo)}, [&](int x, int y, int z) -> Material { return big(z) ? is(x, y, z) : Material{}; });
                continue;
            }
            if (kind == "forearm")
            {
                double end = at.y;
                for (const Vec3 &c : from.m_corners[p]) end = std::min(end, c.y);
                const double wrist = at.y + 0.6 * (end - at.y);
                last[p] = add(own, above, at, [&](int x, int y, int z) -> Material { return y + 0.5 > wrist ? is(x, y, z) : Material{}; });
                const Vec3 joint{at.x, wrist, at.z};
                if (bones.hands < 2) { add("hand" + side, last[p], joint, [&](int x, int y, int z) -> Material { return y + 0.5 > wrist ? Material{} : is(x, y, z); }); continue; }
                // Hands as they were drawn have no fingers that could be cut off, so these are made, of the same skin. The palm is to the back, and thumbs are towards the body
                std::array<int, 256> often{};
                for (size_t i = 0; i < grid.size(); ++i) if (grid[i] && static_cast<double>((i / n) % n) + 0.5 < wrist - 2) ++often[static_cast<size_t>(grid[i]) & 255];
                const auto skin = static_cast<Material>(std::max_element(often.begin(), often.end()) - often.begin());
                const double in = at.z < middle ? 1 : -1;
                const auto box = [&](double x0, double x1, double y0, double y1, double z0, double z1) // Down from the wrist, and towards the body
                {
                    return [=](int x, int y, int z) -> Material
                    {
                        const double a = x + 0.5 - joint.x, b = wrist - y - 0.5, c = (z + 0.5 - joint.z) * in;
                        return a >= x0 && a < x1 && b >= y0 && b < y1 && c >= z0 && c < z1 ? skin : Material{};
                    };
                };
                const auto on = [&](double x, double y, double z) { return Vec3{joint.x + x, wrist - y, joint.z + z * in}; };
                const int palm = add("hand" + side, last[p], joint, box(-1, 1, 0, 4, -2.5, 2.5)); // With a gap between thumb, pointer and the others, or nobody would see them
                const auto foot = box(-1, 1, 1, 3, 2.5, 3.5), rest = box(-1, 1, 2, 4, 3.5, 4.5), long_ = box(-1, 1, 2, 6, 3.5, 4.5);
                const int thumb = add("thumb1" + side, palm, on(0, 1.5, 2.5), [&, two = bones.hands == 2](int x, int y, int z) -> Material { const Material m = foot(x, y, z); return m ? m : two ? long_(x, y, z) : rest(x, y, z); });
                if (bones.hands == 2) { add("middle1" + side, palm, on(0, 4, 0), box(-1, 1, 4, 9, -2.5, 2.5)); continue; }
                const int pointer = add("index1" + side, palm, on(0, 4, 2), box(-1, 1, 4, 7, 1.5, 2.5)), others = add("middle1" + side, palm, on(0, 4, -1), box(-1, 1, 4, 7, -2.5, 0.5));
                add("thumb2" + side, thumb, on(0, 4, 4), box(-1, 1, 4, 6, 3.5, 4.5));
                add("index2" + side, pointer, on(0, 7, 2), box(-1, 1, 7, 9, 1.5, 2.5)), add("middle2" + side, others, on(0, 7, -1), box(-1, 1, 7, 9, -2.5, 0.5));
                continue;
            }
            last[p] = add(own, above, at, is);
        }
        Puppet out{std::move(pieces), std::move(names), std::move(joints)};
        out.m_newer = true;
        return out;
    }
    Puppet Puppet::whole(int look)
    {
        const Puppet from = person(look);
        std::vector<VoxDag> pieces;
        std::vector<std::string> names;
        std::vector<Joint> joints;
        // What a piece is cut into, from where it hangs outwards: names, and how far along each begins. In parts of how long it is.
        struct Cut { std::vector<std::pair<const char *, double>> into; };
        const auto cuts = [](const std::string &name) -> Cut
        {
            if (name == "chest") return {{{"belly", 0}, {"spine", 0.3}, {"chest", 0.6}}};
            if (name == "head") return {{{"neck", 0}, {"nape", 0.08}, {"head", 0.16}}};
            if (name.starts_with("forearm")) return {{{"forearm", 0}, {"hand", 0.6}}};
            return {{{"", 0}}};
        };
        std::vector<int> last(from.m_pieces.size());
        const Vec3 neck = from.m_pivots[2];
        for (const int o : from.m_order)
        {
            const auto p = static_cast<size_t>(o);
            const std::string &own = from.m_names[p], side = own.ends_with(".l") ? ".l" : own.ends_with(".r") ? ".r" : "";
            const Cut cut = cuts(own);
            const Vec3 at = from.m_pivots[p];
            double end = at.y;
            if (own == "chest") end = neck.y;
            else for (const Vec3 &c : from.m_corners[p]) end = own == "head" ? std::max(end, c.y) : std::min(end, c.y);
            const auto grid = from.m_pieces[p].grid();
            const auto n = static_cast<size_t>(from.m_pieces[p].size());
            for (size_t k = 0; k < cut.into.size(); ++k)
            {
                const double low = k ? cut.into[k].second : -1e9, high = k + 1 < cut.into.size() ? cut.into[k + 1].second : 1e9;
                if (cut.into.size() == 1) pieces.push_back(from.m_pieces[p]);
                else
                {
                    VoxDag tree{from.m_pieces[p].levels()};
                    tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
                    {
                        double along = (y + 0.5 - at.y) / (end - at.y);
                        if (own == "head" && x + 0.5 > at.x + 3.5) along = 1; // A chin isn't cut
                        return along >= low && along < high ? grid[(static_cast<size_t>(z) * n + y) * n + x] : 0;
                    });
                    pieces.push_back(std::move(tree));
                }
                const std::string name = cut.into.size() == 1 ? own : cut.into[k].first + side;
                names.push_back(name);
                const int now = static_cast<int>(pieces.size()) - 1;
                if (k) joints.push_back({now - 1, now, at + Vec3{0, cut.into[k].second * (end - at.y), 0}});
                else if (from.m_above[p] >= 0) joints.push_back({last[static_cast<size_t>(from.m_above[p])], now, at});
                last[p] = now;
            }
        }
        return {std::move(pieces), std::move(names), std::move(joints)};
    }
}
