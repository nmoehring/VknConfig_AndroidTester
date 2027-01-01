// From walking to standing. "Stop" is a pull on a string: he feels it, and what he does then goes over from the walk into standing, while nerves find the last steps by themselves
#pragma once
#include "known.hpp"
struct Standing // One pose, and the balance that was worked out for it (still_whole.cpp)
{
    std::unique_ptr<Whole> body; // Built for that pose, so its joints know where to be
    Whole::Kept start;
    std::vector<float> should, calm;
    std::vector<double> K;
    int M{0}, P{0}, S{0};
    double high{0}, faces{0}; // How high its hips are, and which way it looks
    static double looks(const Rig &r, Vec3 ahead) { const Vec3 v = turned(r.parts[0].turn, ahead); return std::atan2(-v.z, v.x); }
    Standing(const Puppet &who, const Lesson &l, const char *answers) : body{std::make_unique<Whole>(who, l.motion)}
    {
        body->place(0, 0, 0, 0), body->waits(true), body->loosens(false);
        M = body->muscles() - Whole::LIMBS, P = static_cast<int>(body->rig().parts.size()), S = 12 + 9 * (P - 1);
        calm.assign(static_cast<size_t>(M + 2 * Whole::LIMBS), 0);
        body->within(true), body->guide({}, 0.1);
        for (int t = 0; t < 150; ++t) body->act(calm.data());
        body->guide({}, 0), start = body->keep(), should = body->state(), high = start.rig.parts[0].at.y;
        K.resize(static_cast<size_t>(M * (S + 1)));
        std::ifstream in{answers, std::ios::binary};
        if (!in.read(reinterpret_cast<char *>(K.data()), static_cast<std::streamsize>(8 * K.size()))) std::printf("NO ANSWERS in %s\n", answers);
    }
    std::vector<double> feels(Whole &b, double floor) const
    {
        std::vector<double> x = b.differs(should);
        x.erase(x.begin()), x.erase(x.begin() + 1), x.insert(x.begin(), {0.0, 0.0});
        const Whole::Kept k = b.keep();
        for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const Vec3 v = turns::asVector(turns::straight(back(start.pulls[p]) * k.pulls[p])); x.push_back(v.x), x.push_back(v.y), x.push_back(v.z); }
        Vec3 mid, was;
        for (size_t p = 0; p < static_cast<size_t>(P); ++p) if (b.name(p).starts_with("foot")) mid = mid + b.rig().parts[p].at * 0.5, was = was + start.rig.parts[p].at * 0.5;
        const Vec3 d = (b.rig().parts[0].at - mid) - (start.rig.parts[0].at - was);
        x[0] = d.x * 0.3, x[1] = d.z * 0.3, x[2] -= 0.3 * floor;
        return x;
    }
    void answer(const std::vector<double> &x, std::vector<float> &out) const
    {
        const double hopes = std::clamp(2 - std::hypot(std::hypot(x[3], x[5]), std::hypot(x[0], x[1])) / 1.2, 0.0, 1.0);
        const double *k = K.data();
        for (int m = 0; m < M; ++m, k += S + 1) { double s = k[S]; for (int i = 0; i < S; ++i) s += k[i] * x[static_cast<size_t>(i)]; out[static_cast<size_t>(m)] = static_cast<float>(std::clamp(s * hopes, -1.5, 1.5)); }
    }
};
// Everything of a body, turned about its hips: for bodies whose motions look another way
inline void turns_round(Rig &r, double by)
{
    const Quat q = about(Vec3{0, 1, 0}, by);
    const Vec3 o = r.parts[0].at;
    const auto round = [&](Vec3 v) { const Vec3 w = turned(q, Vec3{v.x - o.x, 0, v.z - o.z}); return Vec3{w.x + o.x, v.y, w.z + o.z}; };
    for (Rig::Part &p : r.parts) p.at = round(p.at), p.oldAt = round(p.oldAt), p.turn = turns::straight(q * p.turn), p.oldTurn = turns::straight(q * p.oldTurn), p.speed = turned(q, p.speed), p.spin = turned(q, p.spin);
    for (Rig::Corner &c : r.feet) c.out = round(c.out), c.hold = round(c.hold);
    for (Rig::Corner &c : r.rest) c.out = round(c.out), c.hold = round(c.hold);
}
// What to ask of muscles whose joints aim at `there`, so that they aim between that and what the walk asks
inline void between(const std::vector<double> &walk, const float *asks, const std::vector<double> &there, float *out, int joints, double share)
{
    const auto much = [](double v) { return 1.2 * std::tanh(v * 0.5); };
    const auto less = [](double v) { return static_cast<float>(2 * std::atanh(std::clamp(v / 1.2, -0.93, 0.93))); };
    for (int p = 0; p < joints; ++p)
    {
        const size_t i = static_cast<size_t>(3 * p);
        const Quat a = turns::straight(turns::fromVector({walk[i], walk[i + 1], walk[i + 2]}) * turns::fromVector({much(asks[i]), much(asks[i + 1]), much(asks[i + 2])}));
        const Quat pose = turns::fromVector({there[i], there[i + 1], there[i + 2]}), b = turns::straight(pose * turns::fromVector({much(out[i]), much(out[i + 1]), much(out[i + 2])}));
        const Quat is = turns::straight(a * turns::fromVector(turns::asVector(turns::straight(back(a) * b)) * share));
        const Vec3 v = turns::asVector(turns::straight(back(pose) * is));
        out[i] = less(v.x), out[i + 1] = less(v.y), out[i + 2] = less(v.z);
    }
}
// What a few joints are asked at a few times after a step begins: a last step, or a first
struct Step
{
    int phase{0}, knots{0};
    std::vector<int> joints;
    std::vector<double> v;
    bool read(const char *from) { std::ifstream f{from}; int many = 0; if (!(f >> phase >> knots >> many)) return false; joints.resize(static_cast<size_t>(many)), v.resize(static_cast<size_t>(many * knots)); for (int &j : joints) f >> j; for (double &d : v) f >> d; return static_cast<bool>(f); }
    void adds(int n, bool fades, std::vector<float> &to) const
    {
        const double t = std::min(n / 8.0, knots - 1.001), loud = fades ? std::clamp((60 - n) / 14.0, 0.0, 1.0) : 1.0;
        const auto q = static_cast<size_t>(t), K = static_cast<size_t>(knots);
        for (size_t j = 0; j < joints.size(); ++j) to[static_cast<size_t>(joints[j])] += static_cast<float>((v[j * K + q] * (1 - t + static_cast<double>(q)) + v[j * K + q + 1] * (t - static_cast<double>(q))) * loud);
    }
};
// The same body goes on with another motion: everything as it is, turned by so much
inline void goes_over(Whole &from, Whole &to, const Whole::Kept &as, double by)
{
    Whole::Kept t = as;
    const Whole::Kept f = from.keep();
    t.rig.parts = f.rig.parts, t.rig.feet = f.rig.feet, t.rig.rest = f.rig.rest, t.rig.ground = to.rig().ground, t.pulls = f.pulls, t.pulled = f.pulled;
    turns_round(t.rig, by), to.returns(t);
}
// How far standing is turned from walking
inline double turned_from(const Known &k, const Standing &s)
{
    const Vec3 on = k.start[static_cast<size_t>(k.T - 1)].rig.parts[0].at - k.start[0].rig.parts[0].at;
    Vec3 l, r;
    for (size_t p = 0; p < s.start.rig.parts.size(); ++p) { if (s.body->name(p) == "thigh.l") l = s.start.rig.parts[p].at; if (s.body->name(p) == "thigh.r") r = s.start.rig.parts[p].at; }
    const Vec3 d = r - l;
    return std::atan2(d.x, d.z) - std::atan2(-on.z, on.x);
}
