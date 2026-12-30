// What a motion asks of a body: how hard the ground has to push, which foot has to do it, and how strong every joint has to be for that.
// Whoever stands on both feet can share the work between them in many ways, so a whole range of shares is tried, and the easiest is kept.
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
        double pushes[2]{}, along[2]{}, energy = 0, hardest = 0, hardestAt = 0;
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
            // Which feet are down, and where on them: heel, ball or toes, whatever is lowest
            bool down[2]{};
            Vec3 where[2];
            for (int f = 0; f < 2; ++f)
            {
                double low = 1e9;
                Vec3 mid;
                double weight = 0;
                for (const Rig::Corner &c : r.feet)
                {
                    const auto p = static_cast<size_t>(c.part);
                    if (p != feet[f] && p != toes[f]) continue;
                    const Vec3 at = now.at[p] + turned(now.turn[p], c.at - r.parts[p].center);
                    const double high = at.y - c.ball, k = std::exp(-6 * std::max(0.0, high));
                    low = std::min(low, high), mid = mid + at * k, weight += k;
                }
                down[f] = low < 0.5 && weight > 0, where[f] = weight > 0 ? mid * (1 / weight) : Vec3{};
                where[f].y = 0;
            }
            const double t = static_cast<double>(i) * DT, times_ = all.y / (mass * G);
            if (!down[0] && !down[1]) { if (count > 2 && i % 3 == 0) std::printf("  %.2f in the air\n", t); continue; }
            // How strong each joint has to be, next to what it has, for a share
            const auto needs = [&](double left, std::vector<double> *each)
            {
                double worst = 0;
                for (size_t j = 1; j < P; ++j)
                {
                    const Rig::Joint &joint = r.joints[j];
                    const Vec3 hinge = now.at[j] + turned(now.turn[j], joint.self - r.parts[j].center);
                    Vec3 sum;
                    for (size_t p : below[j]) sum = sum + cross(now.at[p] - hinge, force[p]) + twist[p];
                    for (int f = 0; f < 2; ++f)
                        if (down[f] && std::find(below[j].begin(), below[j].end(), feet[f]) != below[j].end()) sum = sum - cross(where[f] - hinge, all * (f ? 1 - left : left));
                    if (w.name(j).starts_with("toes")) continue; // They steady more than they push
                    const double much = length(sum) / joint.strong;
                    if (each) (*each)[j] = much;
                    if (w.name(j).starts_with("thigh") || w.name(j).starts_with("shin") || w.name(j).starts_with("foot")) worst = std::max(worst, much);
                }
                return worst;
            };
            double best = down[0] ? down[1] ? 0.5 : 1 : 0, least = needs(best, nullptr);
            if (down[0] && down[1]) for (int k = 0; k <= 20; ++k) if (const double n = needs(k / 20.0, nullptr); n < least) least = n, best = k / 20.0;
            std::vector<double> each(P, 0);
            needs(best, &each);
            for (size_t j = 1; j < P; ++j) if (each[j] > most[w.name(j)].much) most[w.name(j)] = {each[j], t, best};
            // Along the way they go around then: forward it speeds them up, backward it slows them down
            const size_t far = std::min(N - 1, i + 20), near = i > 20 ? i - 20 : 0;
            Vec3 way = film[far].at[0] - film[near].at[0];
            way.y = 0, way = unit(way);
            const double flat_ = dot(all, way);
            pushes[0] += best * all.y * DT, pushes[1] += (1 - best) * all.y * DT, along[0] += best * std::max(0.0, flat_) * DT, along[1] += (1 - best) * std::max(0.0, flat_) * DT;
            if (times_ > hardest) hardest = times_, hardestAt = t;
            for (size_t j = 1; j < P; ++j) energy += each[j] * r.joints[j].strong * length(spin(i, j) - spin(i, static_cast<size_t>(r.joints[j].above))) * DT;
            if (count > 2 && i % 3 == 0) std::printf("  %.2f %s%s pushes %.1f of their weight up, %+.1f forward, left leg does %.0f%%, needs %.1f of a leg's strength (both alike %.1f)\n", t, down[0] ? "L" : "-", down[1] ? "R" : "-", times_, flat_ / (mass * G), 100 * best, least, down[0] && down[1] ? needs(0.5, nullptr) : least);
        }
        std::printf("NEEDS %s: hardest %.1f times their weight at %.2f s, of all pushing the left leg does %.0f%% up and %.0f%% forward.", l.name.c_str(), hardest, hardestAt, 100 * pushes[0] / (pushes[0] + pushes[1]), 100 * along[0] / (along[0] + along[1]));
        std::vector<std::pair<double, std::string>> row;
        for (const auto &[n, m] : most) row.push_back({m.much, n});
        std::sort(row.rbegin(), row.rend());
        for (size_t k = 0; k < 6; ++k) std::printf(" %s %.1f (%.2f s)%s", row[k].second.c_str(), row[k].first, most[row[k].second].at, k < 5 ? "," : "\n");
    }
}
