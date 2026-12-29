// Something like a bit of a town to practise in: things to bump into, and here and there a step up.
#pragma once
#include "../include/VoxRig.hpp"
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

struct Place
{
    struct Box { double x, z, wide, deep, high; };
    std::vector<Box> boxes;
    double slope{0};
    static constexpr double STEP = 4;
    double height(double x, double z) const // As in a world: whatever is more than a step is a wall, and no ground
    {
        double y = slope * x;
        for (const Box &b : boxes) if (b.high <= STEP && std::abs(x - b.x) < b.wide && std::abs(z - b.z) < b.deep) y = std::max(y, b.high);
        return y;
    }
    bool solid(voxigen::Vec3 p) const
    {
        if (p.y < STEP + 0.6) return false;
        for (const Box &b : boxes) if (b.high > STEP && p.y < b.high && std::abs(p.x - b.x) < b.wide && std::abs(p.z - b.z) < b.deep) return true;
        return false;
    }
    bool near(double x, double z, double far = 13) const
    {
        for (const Box &b : boxes) if (b.high > STEP && std::abs(x - b.x) < b.wide + far && std::abs(z - b.z) < b.deep + far) return true;
        return false;
    }
    /// A long edge close by, as that of a boardwalk, up or down, sometimes with a second one after it
    void edge(const std::function<double(double, double)> &u, double much)
    {
        const double far = u(-3, 14), high = std::max(0.5, std::round(2 * u(0.5, 3.6) * much) / 2);
        const int side = static_cast<int>(u(0, 3.99));
        const auto put = [&](double from, double h) { const double c = from + 200; boxes.push_back(side == 0 ? Box{c, 0, 200, 400, h} : side == 1 ? Box{-c, 0, 200, 400, h} : side == 2 ? Box{0, c, 400, 200, h} : Box{0, -c, 400, 200, h}); };
        put(far, high);
        if (high < 2 && u(0, 1) < 0.4) put(far + u(3, 8), 2 * high);
    }
    /// u(a, b) is any number between them. Around 0, 0 there is room.
    static std::shared_ptr<Place> any(const std::function<double(double, double)> &u, double much, int most)
    {
        auto p = std::make_shared<Place>();
        if (most > 0 && u(0, 1) < 0.65) p->edge(u, much);
        const int many = static_cast<int>(u(0, most + 0.99));
        for (int i = 0; i < many; ++i)
        {
            const double a = u(0, 6.283), far = u(9, 45), s = u(1.5, 12), d = u(1.5, 12);
            Box b{far * std::cos(a), far * std::sin(a), s, d, u(0, 1) < 0.5 ? std::max(0.5, std::round(2 * u(0.5, 3.6) * much) / 2) : u(8, 40)};
            if (b.high > STEP && std::abs(b.x) < b.wide + 4.5 && std::abs(b.z) < b.deep + 4.5) continue;
            p->boxes.push_back(b);
        }
        return p;
    }
};
