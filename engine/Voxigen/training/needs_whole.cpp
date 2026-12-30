// What a motion asks of a body: how hard the ground has to push, which foot has to do it, and how strong every joint has to be for that.
// Feet, knees, hands and whatever else is on the ground can share the work in many ways, so work is moved between them until it is easiest.
//   ./needs_whole <list> [every: print each twentieth of a second]
#include "lessons.hpp"
#include "VoxTurns.hpp"
#include <cstdio>
#include <map>
using namespace voxigen::turns;
int main(int count, char **args)
{
    const Puppet who = Puppet::whole(3);
    for (const Lesson &l : lessonsOf(args[1]))
    {
        const Whole w{who, l.motion};
        const Rig &r = w.rig();
        constexpr double DT = 1.0 / 60, G = Follower::GRAVITY;
        const std::vector<Whole::Shown> film = w.shown(DT);
        const size_t P = r.parts.size(), N = film.size();
        if (N < 12) continue;
        const auto times = [](const std::array<double, 6> &m, Vec3 v) { return Vec3{m[0] * v.x + m[3] * v.y + m[5] * v.z, m[3] * v.x + m[1] * v.y + m[4] * v.z, m[5] * v.x + m[4] * v.y + m[2] * v.z}; };
        // Speeds over a tenth of a second or so: recordings tremble
        constexpr size_t H = 3;
        const auto speed = [&](size_t i, size_t p) { return (film[i + H].at[p] - film[i - H].at[p]) * (1 / (2 * H * DT)); };
        const auto spin = [&](size_t i, size_t p) { return asVector(straight(film[i + H].turn[p] * back(film[i - H].turn[p]))) * (1 / (2 * H * DT)); };
        const auto swing = [&](size_t i, size_t p) { return turned(film[i].turn[p], times(r.parts[p].inertia, turned(back(film[i].turn[p]), spin(i, p)))); };
        std::vector<std::vector<size_t>> below(P); // Everything that hangs on a part, with itself
        for (size_t p = 0; p < P; ++p) for (size_t q = p;; q = static_cast<size_t>(r.joints[q].above)) { below[q].push_back(p); if (!q) break; }
        size_t feet[2]{}, toes[2]{};
        for (size_t p = 0; p < P; ++p) { if (w.name(p) == "foot.l") feet[0] = p; if (w.name(p) == "foot.r") feet[1] = p; if (w.name(p) == "toes.l") toes[0] = p; if (w.name(p) == "toes.r") toes[1] = p; }
        double mass = 0;
        for (const Rig::Part &p : r.parts) mass += 1 / p.lighter;
        struct Most { double much{0}, at{0}, share{0}; };
        std::map<std::string, Most> most;
        double pushes[2]{}, along[2]{}, others = 0, onArms = 0, energy = 0, hardest = 0, hardestAt = 0;
        for (size_t i = 2 * H; i + 2 * H < N; ++i)
        {
            const Whole::Shown &now = film[i];
            std::vector<Vec3> force(P), twist(P);
            Vec3 all;
            for (size_t p = 0; p < P; ++p)
            {
                force[p] = ((speed(i + H, p) - speed(i - H, p)) * (1 / (2 * H * DT)) + Vec3{0, G, 0}) * (1 / r.parts[p].lighter);
                twist[p] = (swing(i + H, p) - swing(i - H, p)) * (1 / (2 * H * DT));
                all = all + force[p];
            }
            // What carries them: whatever is on the ground and doesn't slide away. Feet first, then knees, hands, elbows, back and head
            struct Holds { size_t part; Vec3 at; bool leg; int side; };
            std::vector<Holds> holds;
            const auto touches = [&](const std::vector<size_t> &of, const std::vector<Rig::Corner> &corners, bool leg, int side)
            {
                double low = 1e9, weight = 0;
                Vec3 mid;
                for (const Rig::Corner &c : corners)
                {
                    const auto p = static_cast<size_t>(c.part);
                    if (std::find(of.begin(), of.end(), p) == of.end()) continue;
                    const Vec3 at = now.at[p] + turned(now.turn[p], c.at - r.parts[p].center);
                    const double high = at.y - c.ball, k = std::exp(-6 * std::max(0.0, high));
                    low = std::min(low, high), mid = mid + at * k, weight += k;
                }
                if (low > (leg ? 0.5 : 0.3) || weight <= 0 || (!leg && length(speed(i, of[0])) > 12)) return;
                mid = mid * (1 / weight), mid.y = 0, holds.push_back({of[0], mid, leg, side});
            };
            for (int f = 0; f < 2; ++f) touches({feet[f], toes[f]}, r.feet, true, f);
            for (size_t p = 0; p < P; ++p) if (p != feet[0] && p != feet[1] && p != toes[0] && p != toes[1]) touches({p}, r.rest, false, w.name(p).ends_with(".r") ? 1 : 0);
            const bool down[2]{std::any_of(holds.begin(), holds.end(), [](const Holds &h) { return h.leg && !h.side; }), std::any_of(holds.begin(), holds.end(), [](const Holds &h) { return h.leg && h.side; })};
            const double t = static_cast<double>(i) * DT, times_ = all.y / (mass * G);
            if (holds.empty()) { if (count > 2 && i % 3 == 0) std::printf("  %.2f in the air\n", t); continue; }
            const size_t K = holds.size();
            // Where on the ground all of that has to push, for nobody to tip
            Vec3 tip;
            for (size_t p = 0; p < P; ++p) tip = tip + cross(now.at[p], force[p]) + twist[p];
            const double press = std::max(1e-6, all.y);
            const Vec3 under{tip.z / press, 0, -tip.x / press};
            const auto needs = [&](const std::vector<double> &share, std::vector<double> *each)
            {
                double worst = 0;
                Vec3 mid;
                for (size_t k = 0; k < K; ++k) mid = mid + holds[k].at * share[k];
                for (size_t j = 1; j < P; ++j)
                {
                    const Rig::Joint &joint = r.joints[j];
                    if (w.name(j).starts_with("toes")) continue; // They steady more than they push
                    const Vec3 hinge = now.at[j] + turned(now.turn[j], joint.self - r.parts[j].center);
                    Vec3 sum;
                    for (size_t p : below[j]) sum = sum + cross(now.at[p] - hinge, force[p]) + twist[p];
                    for (size_t k = 0; k < K; ++k) if (share[k] > 0 && std::find(below[j].begin(), below[j].end(), holds[k].part) != below[j].end()) sum = sum - cross(holds[k].at - hinge, all * share[k]);
                    const double much = length(sum) / joint.strong;
                    if (each) (*each)[j] = much;
                    worst = std::max(worst, much);
                }
                const double off = std::hypot(mid.x - under.x, mid.z - under.z);
                return worst + 0.3 * std::max(0.0, off - 2); // A foot can push anywhere under itself
            };
            // Work goes from one to another for as long as that makes it easier
            std::vector<double> share(K, 1.0 / static_cast<double>(K));
            const double alike = needs(share, nullptr);
            double least = alike;
            for (double step = 0.4; step > 0.02; step *= 0.6)
                for (bool better = true; better;)
                {
                    better = false;
                    for (size_t a = 0; a < K; ++a) for (size_t b = 0; b < K; ++b)
                    {
                        if (a == b || share[a] < 1e-9) continue;
                        std::vector<double> other = share;
                        const double some = std::min(step, share[a]);
                        other[a] -= some, other[b] += some;
                        if (const double n = needs(other, nullptr); n < least - 1e-4) least = n, share = other, better = true;
                    }
                }
            double best = 0, legs = 0, arms = 0;
            for (size_t k = 0; k < K; ++k) if (holds[k].leg) legs += share[k], best += holds[k].side ? 0 : share[k]; else if (w.name(holds[k].part).starts_with("hand") || w.name(holds[k].part).starts_with("forearm")) arms += share[k];
            std::vector<double> each(P, 0);
            needs(share, &each);
            for (size_t j = 1; j < P; ++j) if (each[j] > most[w.name(j)].much) most[w.name(j)] = {each[j], t, best};
            // Along the way they go around then: forward it speeds them up, backward it slows them down
            const size_t far = std::min(N - 1, i + 20), near = i > 20 ? i - 20 : 0;
            Vec3 way = film[far].at[0] - film[near].at[0];
            way.y = 0, way = unit(way);
            const double flat_ = dot(all, way);
            pushes[0] += best * all.y * DT, pushes[1] += (legs - best) * all.y * DT, along[0] += best * std::max(0.0, flat_) * DT, along[1] += (legs - best) * std::max(0.0, flat_) * DT;
            others += (1 - legs - arms) * all.y * DT, onArms += arms * all.y * DT;
            if (times_ > hardest) hardest = times_, hardestAt = t;
            for (size_t j = 1; j < P; ++j) energy += each[j] * r.joints[j].strong * length(spin(i, j) - spin(i, static_cast<size_t>(r.joints[j].above))) * DT;
            if (count > 2 && i % 3 == 0) std::printf("  %.2f %s%s pushes %.1f of their weight up, %+.1f forward, left leg does %.0f%%, needs %.1f of a leg's strength (both alike %.1f)\n", t, down[0] ? "L" : "-", down[1] ? "R" : "-", times_, flat_ / (mass * G), 100 * best, least, alike);
        }
        const double whole_ = std::max(1e-9, pushes[0] + pushes[1] + others + onArms);
        std::printf("NEEDS %s: hardest %.1f times their weight at %.2f s, legs do %.0f%% and %.0f%% of it, arms %.0f%%, back and knees %.0f%%.", l.name.c_str(), hardest, hardestAt, 100 * pushes[0] / whole_, 100 * pushes[1] / whole_, 100 * onArms / whole_, 100 * others / whole_);
        std::vector<std::pair<double, std::string>> row;
        for (const auto &[n, m] : most) row.push_back({m.much, n});
        std::sort(row.rbegin(), row.rend());
        for (size_t k = 0; k < 6; ++k) std::printf(" %s %.1f (%.2f s)%s", row[k].second.c_str(), row[k].first, most[row[k].second].at, k < 5 ? "," : "\n");
    }
}
