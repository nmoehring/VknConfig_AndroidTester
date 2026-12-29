// For whoever writes places, programs and motions without the app: grows a text, says what is wrong with it, and draws it.
//   look <text file> [picture.ppm] [--seed 1] [--from 35 25] [--cut y 40] [--press f1 3] [--set name 5]
// --from: from which way it is seen, round and up, in degrees. --cut x|y|z n: without what is beyond that, to see inside.
// --press: a key, that often. --set: a slider. What it finds is written as JSON on one line. It ends with 1 if something is wrong.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "../include/VoxMaterial.hpp"
#include "../include/VoxMotion.hpp"
#include "../include/VoxRecipe.hpp"
using namespace voxigen;

// As VoxRecipe.cpp has them
static const char *NAMES[]{"air", "amber", "butter", "berry", "rose", "teal", "mint", "cream", "icing", "red", "plate", "ink", "matcha", "chocolate", "stone", "paper", "crystal1", "crystal2", "crystal3", "crystal4", "crystal5", "crystal6", "crystal7", "skin", "hair", "denim", "steel", "wood", "glass", "umber", "bronze", "leather", "canvas", "timber", "plank", "shingle", "brick", "brass", "iron", "white"};

static std::string quoted(const std::string &s)
{
    std::string out = "\"";
    for (char c : s) if (c == '"' || c == '\\') out += '\\', out += c; else if (c == '\n') out += "\\n"; else if (static_cast<unsigned char>(c) >= 32) out += c;
    return out + '"';
}
static int wrong(int line, const std::string &why) { std::printf("{\"good\":false,\"line\":%d,\"why\":%s}\n", line, quoted(why).c_str()); return 1; }

int main(int count, char **args)
{
    std::vector<std::string> a(args + 1, args + count), files;
    uint32_t seed = 1;
    double round = 35, up = 25;
    char cutWay = 0;
    int cut = 1 << 20;
    std::vector<std::pair<std::string, int>> presses;
    Recipe::State state;
    for (size_t i = 0; i < a.size(); ++i)
    {
        const auto next = [&] { return i + 1 < a.size() ? a[++i] : std::string{"0"}; };
        if (a[i] == "--seed") seed = static_cast<uint32_t>(std::atoi(next().c_str()));
        else if (a[i] == "--from") round = std::atof(next().c_str()), up = std::clamp(std::atof(next().c_str()), -85.0, 85.0);
        else if (a[i] == "--cut") cutWay = next()[0], cut = std::atoi(next().c_str());
        else if (a[i] == "--press") { const std::string k = next(); presses.push_back({k, std::max(1, std::atoi(next().c_str()))}); }
        else if (a[i] == "--set") { const std::string k = next(); state[k] = std::atoi(next().c_str()); }
        else files.push_back(a[i]);
    }
    std::ifstream in{files.empty() ? "" : files[0]};
    if (!in) return wrong(0, "Give a text file: look place.txt picture.ppm");
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    bool motion = false; // Whichever word comes first
    for (size_t at = 0; at < text.size();)
    {
        size_t end = std::min(text.find('\n', at), text.size());
        const size_t first = text.find_first_not_of(" \t\r", at);
        if (first < end && text[first] != '#') { motion = text.compare(first, 6, "motion") == 0; break; }
        at = end + 1;
    }
    if (motion)
        try
        {
            const Motion m = Motion::read(text);
            std::printf("{\"good\":true,\"kind\":\"motion\",\"name\":%s,\"seconds\":%.3f,\"loops\":%s}\n", quoted(m.name).c_str(), m.seconds, m.loops ? "true" : "false");
            return 0;
        }
        catch (const Motion::Wrong &w) { return wrong(w.line, w.why); }

    Recipe r{text, seed, state};
    if (!r.good()) return wrong(r.line(), r.error());
    r.grow(r.steps());
    if (!r.good()) return wrong(r.line(), r.error());
    std::string said;
    for (const auto &[key, times] : presses)
        for (int i = 0; i < times; ++i)
        {
            const auto h = r.press(key);
            if (!h.wrong.empty()) return wrong(r.line(), h.wrong);
            if (!h.said.empty()) said = h.said;
            if (h.again) { Recipe n{text, seed, r.state()}; n.follow(r); n.grow(n.steps()); r = std::move(n); }
        }
    const int n = static_cast<int>(r.size()), tall = static_cast<int>(r.tall());
    const auto get = [&](int x, int y, int z) -> Material
    {
        if (x < 0 || y < 0 || z < 0 || x >= n || y >= tall || z >= n || (cutWay == 'x' ? x : cutWay == 'y' ? y : cutWay == 'z' ? z : -1) >= cut) return 0;
        return r.get(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z));
    };
    std::map<int, long> made;
    std::array<int, 3> lo{n, tall, n}, hi{0, 0, 0};
    for (int z = 0; z < n; ++z) for (int y = 0; y < tall; ++y) for (int x = 0; x < n; ++x)
        if (const Material m = get(x, y, z)) { ++made[static_cast<int>(m)]; const std::array<int, 3> p{x, y, z}; for (size_t k = 0; k < 3; ++k) lo[k] = std::min(lo[k], p[k]), hi[k] = std::max(hi[k], p[k] + 1); }
    std::printf("{\"good\":true,\"kind\":\"place\",\"name\":%s,\"wide\":%d,\"tall\":%d,\"from\":[%d,%d,%d],\"to\":[%d,%d,%d],\"said\":%s,\"people\":%zu,\"spots\":%zu,\"keys\":[", quoted(r.name()).c_str(), n, tall, lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], quoted(said).c_str(), r.people().size(), r.spots().size());
    const char *more = "";
    for (const auto &k : r.keys()) std::printf("%s[%s,%s]", more, quoted(k.name).c_str(), quoted(k.label).c_str()), more = ",";
    std::printf("],\"numbers\":{"), more = "";
    for (const auto &[k, v] : r.state()) std::printf("%s%s:%d", more, quoted(k).c_str(), v), more = ",";
    std::printf("},\"voxels\":{"), more = "";
    for (const auto &[m, many] : made) std::printf("%s\"%s\":%ld", more, m < static_cast<int>(std::size(NAMES)) ? NAMES[m] : "?", many), more = ",";
    std::printf("}}\n");
    if (files.size() < 2 || made.empty()) return 0;

    // Every point of the picture looks along a line until it meets something
    constexpr int W = 720, H = 720;
    const double g = round * 3.14159265358979 / 180, e = up * 3.14159265358979 / 180;
    const std::array<double, 3> way{std::cos(g) * std::cos(e), -std::sin(e), std::sin(g) * std::cos(e)}, side{-std::sin(g), 0, std::cos(g)}, high{std::cos(g) * std::sin(e), std::cos(e), std::sin(g) * std::sin(e)};
    std::array<double, 3> mid{};
    for (size_t k = 0; k < 3; ++k) mid[k] = (lo[k] + hi[k]) / 2.0;
    double reach = 0, across = 0;
    for (int c = 0; c < 8; ++c)
    {
        const std::array<double, 3> d{(c & 1 ? hi[0] : lo[0]) - mid[0], (c & 2 ? hi[1] : lo[1]) - mid[1], (c & 4 ? hi[2] : lo[2]) - mid[2]};
        const auto dot = [&](const std::array<double, 3> &v) { return std::abs(d[0] * v[0] + d[1] * v[1] + d[2] * v[2]); };
        reach = std::max(reach, dot(way) + 2), across = std::max({across, dot(side), dot(high)});
    }
    const double each = across * 2.1 / W;
    std::ofstream out{files[1], std::ios::binary};
    out << "P6\n" << W << ' ' << H << "\n255\n";
    for (int py = 0; py < H; ++py)
        for (int px = 0; px < W; ++px)
        {
            std::array<double, 3> at;
            const double s = (px + 0.5 - W / 2.0) * each, h = (H / 2.0 - py - 0.5) * each;
            for (size_t k = 0; k < 3; ++k) at[k] = mid[k] + side[k] * s + high[k] * h - way[k] * reach;
            std::array<int, 3> v;
            std::array<double, 3> next, step;
            for (size_t k = 0; k < 3; ++k)
            {
                v[k] = static_cast<int>(std::floor(at[k])), step[k] = std::abs(way[k]) < 1e-9 ? 1e18 : 1 / std::abs(way[k]);
                next[k] = std::abs(way[k]) < 1e-9 ? 1e18 : (way[k] > 0 ? v[k] + 1 - at[k] : at[k] - v[k]) * step[k];
            }
            std::array<uint8_t, 3> c{214, 228, 242};
            size_t last = 1;
            for (double t = 0; t < 2 * reach;)
            {
                if (const Material m = get(v[0], v[1], v[2]))
                {
                    const uint32_t rgb = m < MaterialCount ? MATERIAL_COLORS[m] : 0xff00ff;
                    const double light = last == 1 ? (way[1] < 0 ? 1.0 : 0.55) : last == 0 ? 0.82 : 0.68;
                    c = {static_cast<uint8_t>((rgb >> 16 & 255) * light), static_cast<uint8_t>((rgb >> 8 & 255) * light), static_cast<uint8_t>((rgb & 255) * light)};
                    break;
                }
                last = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
                t = next[last], next[last] += step[last], v[last] += way[last] > 0 ? 1 : -1;
            }
            out.write(reinterpret_cast<const char *>(c.data()), 3);
        }
    return 0;
}
