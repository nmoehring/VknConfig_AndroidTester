/**
 * @file VoxTurns.hpp
 * @brief Turning bones about, and what their names say. Only for VoxMotion.cpp and VoxPosing.cpp.
 */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "VoxRig.hpp"

namespace voxigen
{
    namespace turns
    {
        inline constexpr double PI = 3.14159265358979323846, DEGREE = PI / 180;

        inline Vec3 unit(Vec3 v)
        {
            const double l = length(v);
            return l > 1e-12 ? v * (1 / l) : Vec3{};
        }
        inline Quat straight(Quat q)
        {
            const double l = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
            return l > 1e-12 ? Quat{q.w / l, q.x / l, q.y / l, q.z / l} : Quat{};
        }
        inline Quat between(Vec3 a, Vec3 b) // The shortest way from one direction to another
        {
            a = unit(a), b = unit(b);
            if (length(a) < 0.5 || length(b) < 0.5)
                return {};
            const double d = dot(a, b);
            if (d < -0.9999)
                return about(std::abs(a.x) < 0.9 ? unit(cross(a, {1, 0, 0})) : unit(cross(a, {0, 0, 1})), PI);
            const Vec3 c = cross(a, b);
            return straight({1 + d, c.x, c.y, c.z});
        }
        inline Vec3 asVector(Quat q) // Its axis, as long as its angle
        {
            q = straight(q);
            if (q.w < 0)
                q = {-q.w, -q.x, -q.y, -q.z};
            const Vec3 v{q.x, q.y, q.z};
            const double s = length(v);
            return s < 1e-9 ? v * 2 : v * (2 * std::atan2(s, q.w) / s);
        }
        inline Quat fromVector(Vec3 v)
        {
            const double a = length(v);
            return a < 1e-9 ? Quat{} : about(v * (1 / a), a);
        }
        inline double apart(Quat a, Quat b) { return length(asVector(back(a) * b)); }
        inline Quat fromAxes(Vec3 x, Vec3 y, Vec3 z) // Turns x, y and z into these
        {
            const double t = x.x + y.y + z.z;
            if (t > 0)
                return straight({t + 1, y.z - z.y, z.x - x.z, x.y - y.x});
            if (x.x > y.y && x.x > z.z)
                return straight({y.z - z.y, 1 + x.x - y.y - z.z, y.x + x.y, z.x + x.z});
            if (y.y > z.z)
                return straight({z.x - x.z, y.x + x.y, 1 + y.y - x.x - z.z, z.y + y.z});
            return straight({x.y - y.x, z.x + x.z, z.y + y.z, 1 + z.z - x.x - y.y});
        }

        inline bool ends(const std::string &s, const std::string &with) { return s.size() >= with.size() && s.compare(s.size() - with.size(), with.size(), with) == 0; }
        inline std::string plain(const std::string &name) { return ends(name, ".l") || ends(name, ".r") ? name.substr(0, name.size() - 2) : name; }
        inline bool limb(const std::string &name) // What hangs straight down when it is at rest
        {
            const std::string p = plain(name);
            return p.size() != name.size() && (p == "upperarm" || p == "forearm" || p == "hand" || p == "thigh" || p == "shin");
        }
        inline bool finger(const std::string &name)
        {
            static const std::array<std::string, 5> FINGERS{"thumb", "index", "middle", "ring", "pinky"};
            const std::string p = plain(name);
            return p.size() != name.size() && std::any_of(FINGERS.begin(), FINGERS.end(), [&](const std::string &f) { return p.size() == f.size() + 1 && p.compare(0, f.size(), f) == 0 && p.back() >= '1' && p.back() <= '4'; });
        }
        inline const char *after(const std::string &name) // The next bone of the same limb
        {
            const std::string p = plain(name);
            return p == "upperarm" ? "forearm" : p == "forearm" ? "hand" : p == "thigh" ? "shin" : p == "shin" ? "foot" : "";
        }
    }
}
