// The alarm: what wakes when several senses feel what doesn't belong to what he is doing, and may then do anything at all. Silent while all is as expected
#pragma once
#include "known.hpp"
constexpr double WAKES = 2.1, WIDE_AWAKE = 3.4; // Surprise over all the senses. Told by `look`
// How much it hurts to land on each part: a trait. This is somebody heavy, whose knees matter
inline double pains(const std::string &name)
{
    const std::string n = name.substr(0, name.find('.'));
    static const double KNEES = std::getenv("KNEES") ? std::atof(std::getenv("KNEES")) : 1.2;
    return n == "head" || n == "nape" || n == "neck" ? 5 : n == "chest" ? 1.2 : n == "spine" || n == "belly" ? 0.8 : n == "shin" ? KNEES : n == "hand" || n == "forearm" ? 0.5 : n == "hips" ? 0.5 : n == "upperarm" ? 0.4 : n == "thigh" ? 0.2 : 0.05;
}
// What he is born with: arms reach for the ground as it comes nearer, a chin tucks when going backwards. Practice does the rest. A part's turning: about x leans, about z swings
struct Born
{
    std::vector<int> what;
    double loud{1};
    explicit Born(const Whole &b, double loud_) : loud{loud_}
    {
        for (size_t p = 0; p < b.rig().parts.size(); ++p) { const std::string &n = b.name(p); what.push_back(n == "upperarm.l" ? 1 : n == "upperarm.r" ? 2 : n.starts_with("forearm") ? 3 : n.starts_with("hand") ? 4 : n == "head" || n == "nape" || n == "neck" ? 5 : n == "chest" ? 6 : n.starts_with("thigh") ? 7 : n.starts_with("shin") ? 8 : 0); }
    }
    void adds(const Whole &b, Vec3 ahead, std::vector<float> &to) const
    {
        const auto &parts = b.rig().parts;
        size_t c = 0;
        for (size_t p = 0; p < parts.size(); ++p) if (what[p] == 6) c = p;
        const Vec3 up = turned(parts[c].turn, Vec3{0, 1, 0}), spin = parts[c].spin, soon = up + cross(spin, up) * 0.12; // Where the trunk will be in a moment
        const Vec3 right{-ahead.z, 0, ahead.x};
        const double lean = dot(soon, ahead), side = dot(soon, right), far = std::hypot(lean, side), much = loud * std::clamp((far - 0.30) / 0.35, 0.0, 1.0);
        if (much <= 0) return;
        const auto asks = [](double angle) { return static_cast<float>(2 * std::atanh(std::clamp(angle / 1.2, -0.95, 0.95))); };
        const double f = std::clamp(lean / far, -1.0, 1.0), s = side / far, tilt = std::min(1.5, std::atan2(far, std::max(0.05, soon.y)));
        for (size_t p = 1; p < parts.size(); ++p)
        {
            float *m = &to[3 * (p - 1)];
            const double fore = std::max(0.0, f), rear = std::max(0.0, -f);
            if (what[p] == 1 || what[p] == 2)
            {
                const double my = what[p] == 2 ? 1 : -1, near = std::max(0.0, s * my); // The arm on the side that he falls to
                m[2] += static_cast<float>(much) * asks((tilt + 0.25) * fore - 0.35 * rear), m[0] += static_cast<float>(much) * asks(-my * (0.15 + tilt * near));
            }
            if (what[p] == 3) m[2] += static_cast<float>(much * asks(0.15 * fore));
            if (what[p] == 4) m[2] += static_cast<float>(much * asks(-0.7 * fore));
            if (what[p] == 5) m[2] += static_cast<float>(much * asks(0.30 * fore - 0.30 * rear));
            if (what[p] == 7) m[2] += static_cast<float>(much * asks(0.20 * fore + 0.6 * rear));
            if (what[p] == 8) m[2] += static_cast<float>(much * asks(-0.35 * fore - 0.5 * rear));
        }
    }
};
// Wakes at once, and calms down slowly
struct Alarm
{
    double awake{0};
    double hears(double surprise) { awake = std::max(std::clamp((surprise - WAKES) / (WIDE_AWAKE - WAKES), 0.0, 1.0), awake * 0.92); return awake < 0.02 ? awake = 0 : awake; }
    // How much is left to walk with: whoever is down only has the alarm. high: the hips, next to how high they usually are
    static double keeps(double high) { return std::clamp((high - 0.45) / 0.35, 0.0, 1.0); }
};
// The beat lets go: goes on from the moment of the motion that is most like how he is now, if that is much more like it. Gives the moment
inline int lets_go(Whole &b, const Known &k, int at, double floor, double better)
{
    const auto far = [&](int m)
    {
        const std::vector<double> x = k.feels(b, m);
        double sum = 0;
        for (size_t i = 0; i < x.size(); ++i) { const double v = i == 2 ? x[i] - 0.3 * floor : x[i]; sum += std::min(v * v, 4.0) * (i < 12 ? 3 : 1); }
        return sum;
    };
    const double now = far(at);
    double least = now;
    int is = at;
    for (int m = 0; m < k.T; ++m) if (const double f = far(m); f < least) least = f, is = m;
    if (least > better * now) return at;
    Whole::Kept to = k.start[static_cast<size_t>(is)];
    const Whole::Kept was = b.keep();
    to.rig = was.rig, to.pulls = was.pulls, to.pulled = was.pulled;
    b.returns(to);
    return is;
}
// Goes on from that moment of the motion, with the body as it is
inline void goes_on_from(Whole &b, const Known &k, int is)
{
    Whole::Kept to = k.start[static_cast<size_t>(is)];
    const Whole::Kept was = b.keep();
    to.rig = was.rig, to.pulls = was.pulls, to.pulled = was.pulled;
    b.returns(to);
}
// What nerves are asked, if he went on from there
inline std::vector<float> asked_from(Whole &b, const Known &k, const Expectation &usual, const Inner &in, int m, double floor)
{
    std::vector<double> x = k.feels(b, m);
    x[2] -= 0.3 * floor;
    std::vector<float> asked = k.asked(x, m);
    const auto s = usual.surprises(static_cast<size_t>(m), in);
    for (float v : in.feels) asked.push_back(v);
    for (double q : s) asked.push_back(static_cast<float>(std::clamp(q / 5, -3.0, 3.0)));
    return asked;
}
// Which moment is likeliest to keep him up, by nerves that saw how it went. Only goes there if it is better by some
inline int chooses(Whole &b, const Known &k, const Expectation &usual, const Inner &in, const Nerves &hopes, int at, double floor, double some)
{
    const double stays = hopes.think(asked_from(b, k, usual, in, at, floor))[0];
    double best = stays + some;
    int is = at;
    for (int m = 0; m < k.T; ++m) if (m != at) if (const double h = hopes.think(asked_from(b, k, usual, in, m, floor))[0]; h > best) best = h, is = m;
    if (is != at) goes_on_from(b, k, is);
    return is;
}
