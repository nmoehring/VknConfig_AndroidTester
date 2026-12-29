// How a body lies and sits when no muscle does anything but breathe. Nobody taught it that.
//   g++ -std=c++20 -O2 -Iinclude training/exam_rest.cpp VoxPerson.cpp VoxRig.cpp VoxJoints.cpp VoxShell.cpp VoxDag.cpp -pthread -o rest
#include "VoxPerson.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
using namespace voxigen;
int main()
{
    const double D = 3.14159265 / 180, tone = std::getenv("TONE") ? std::atof(std::getenv("TONE")) : 0.03;
    const Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
    const char *names[] = {"side", "back", "front", "chair", "wall"};
    for (const bool stirs : {false, true})
        for (int how = 0; how < 5; ++how)
        {
            // A chair is 6 high, with a back. Whoever leans on the wall sits on the ground.
            const auto ground = [how](double x, double) { return how < 0 ? x : 0.0; }; // All of the chair is solid
            Person p{ground, static_cast<Person::Look>(1)};
            Rig &r = p.rig();
            const double weight = r.mass() * Person::GRAVITY;
            if (how > 2) r.solid = [how](Vec3 at) { return at.y < 60 && at.y > 0 && (at.x < (how == 3 ? -4.5 : -4) || (how == 3 && at.x < 3 && at.y < 6.2)); }, r.grain = 0.5, r.walled = true;
            const Vec3 hips = r.parts[0].at;
            const auto bent = [&](int i, double a) { r.joints[static_cast<size_t>(i)].aim = about(Z, a * D); };
            const int leg = Person::LeftThigh, arm = Person::LeftArm;
            if (how < 3) // Laid down, straight as a plank
            {
                const Quat turn = how == 0 ? about(X, 90 * D) : how == 1 ? about(Z, 90 * D) : about(Z, -90 * D);
                for (auto &q : r.parts) q.at = Vec3{0, 5, 0} + turned(turn, q.at - hips), q.turn = turn * q.turn;
            }
            else // Somebody sits them down: the legs are bent by hand while they hang, and then they are let go
            {
                for (int l = 0; l < 2; ++l) bent(leg + Person::LEG * l, 88), bent(leg + 1 + Person::LEG * l, how == 3 ? -88 : -70);
                const double to = how == 3 ? 9.6 : 3.4;
                for (int i = 0; i < 90; ++i)
                {
                    Rig::step({&r}, {1}, {}, Person::FRAME, 14);
                    const Vec3 off = Vec3{how == 3 ? -1.6 : -1.2, to, 0} - r.parts[0].at;
                    for (auto &q : r.parts) q.at = q.at + off, q.speed = q.speed * 0.5, q.spin = q.spin * 0.5;
                }
            }
            for (size_t i = 1; i < r.joints.size(); ++i) { auto &j = r.joints[i]; j.tone = tone * j.strong, j.strong = j.stiff = 1e-6; }
            if (how > 2) // Whoever is limp slides off a chair. A tenth of what the back can do is enough to sit.
                for (int i : {Person::Chest, Person::Head}) { auto &j = r.joints[static_cast<size_t>(i)]; j.strong = 0.1 * j.tone / tone, j.stiff = 6 * j.strong, j.aim = about(Z, (i == Person::Chest ? 4 : -8) * D); }
            if (const char *hold = std::getenv("HIPS"); how > 2 && hold) // And the seat of the trousers: what holds the trunk up over the hips
                for (int l = 0; l < 2; ++l) { auto &j = r.joints[static_cast<size_t>(leg + Person::LEG * l)]; j.strong = std::atof(hold) * j.tone / tone, j.stiff = 6 * j.strong, j.aim = about(Z, (how == 3 ? 92 : 98) * D); }
            for (auto &q : r.parts) q.speed = {}, q.spin = {};
            std::mt19937 random{5};
            const auto any = [&](double a) { return a * (static_cast<double>(random() % 2001) / 1000 - 1); };
            for (int i = 0; i < 60 * 60; ++i) // A minute. Every breath lifts the chest a little, and now and then something stirs.
            {
                if (stirs)
                {
                    r.parts[Person::Chest].speed.y += 0.012 * Person::GRAVITY * Person::FRAME * std::sin(i / 60.0 * 1.6) * 3;
                    if (random() % 50 == 0) { auto &q = r.parts[1 + random() % (r.parts.size() - 1)]; q.speed.y += 3 + any(3), q.spin = q.spin + Vec3{any(1.5), any(1.5), any(1.5)}; }
                }
                Rig::step({&r}, {1}, {}, Person::FRAME, 14);
            }
            const auto fwd = [&](int a, int b) { const Vec3 u = turned(back(r.parts[static_cast<size_t>(b)].turn) * r.parts[static_cast<size_t>(a)].turn, Y); return std::atan2(-u.x, u.y) / D; };
            const Vec3 up = turned(r.parts[Person::Chest].turn, Y);
            std::printf("%s %s hip %.0f/%.0f knee %.0f/%.0f arm %.0f/%.0f elbow %.0f/%.0f chest leans %.0f hips at %.1f|", names[how], stirs ? "stirs" : "still", fwd(leg, 0), fwd(leg + Person::LEG, 0), -fwd(leg + 1, leg), -fwd(leg + 1 + Person::LEG, leg + Person::LEG),
                        fwd(arm, 1), fwd(arm + 2, 1), fwd(arm + 1, arm), fwd(arm + 3, arm + 2), std::acos(std::clamp(up.y, -1.0, 1.0)) / D, r.parts[0].at.y);
            for (size_t i = 0; i < r.parts.size(); ++i)
            {
                const auto &q = r.parts[i];
                const Vec3 u = turned(q.turn, Vec3{0, 0, 2}), a = i ? q.at + turned(q.turn, r.joints[i].self - q.center) : q.at - u, b = i ? q.at * 2.0 - a : q.at + u;
                std::printf("%.2f,%.2f,%.2f,%.2f,%.2f,%.2f;", a.x, a.y, a.z, b.x, b.y, b.z);
            }
            std::puts("");
        }
}
