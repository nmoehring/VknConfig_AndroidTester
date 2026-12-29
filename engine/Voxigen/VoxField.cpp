#include "include/VoxFollow.hpp"
#include "include/VoxRecipe.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace voxigen
{
    Field Field::of(const Recipe &place, double k)
    {
        constexpr int FLOORS = 3;
        const auto all = place.floors(FLOORS);
        const int wide = static_cast<int>(place.size()), fine = place.fine(), n = wide / fine;
        const auto floor = [&](double x, double z, double from) // The highest that can be stepped up to from there
        {
            const auto cell = [&](double v) { return std::clamp(static_cast<int>(std::floor(v * fine)), 0, wide - 1); };
            const int16_t *here = &all[static_cast<size_t>(cell(z) * wide + cell(x)) * FLOORS];
            double best = here[0] < 0 ? -1 : static_cast<double>(here[0]) / fine;
            for (int i = 1; i < FLOORS; ++i)
                if (here[i] > 0 && static_cast<double>(here[i]) / fine <= from + 3.6) best = static_cast<double>(here[i]) / fine;
            return best;
        };
        const auto real = [&](int v) { return static_cast<double>(v) / fine; };
        const double sx = real(place.view()[0]), sz = real(place.view()[2]), from = floor(sx, sz, -1);
        const auto high = [&](double x, double z) { return floor(x, z, from + 22); }; // Whatever is over its head is a roof
        const auto free = [&](double x, double z)
        {
            const double here = high(x, z);
            if (x < 8 || z < 8 || x > n - 8 || z > n - 8 || std::abs(here - from) > 12) return false;
            for (int i = 0; i < 12; ++i)
                if (std::abs(high(x + 5 * std::cos(i * 0.5236), z + 5 * std::sin(i * 0.5236)) - here) > 1.3) return false;
            return true;
        };
        Field out;
        out.wide = n, out.cell = 1 / k, out.tempo = std::sqrt(place.gravity() / 100.0), out.wind = place.wind() / 100.0, out.sway = place.sway() / 100.0;
        const auto start = [&](double x, double z) { out.starts.push_back({static_cast<float>(x / k), static_cast<float>(z / k)}); };
        for (const auto &s : place.starts()) start(real(s[0]), real(s[1]));
        std::mt19937 random{5};
        if (out.starts.empty())
            for (int i = 0; i < 4000 && out.starts.size() < 64; ++i)
                if (const double x = random() % static_cast<uint32_t>(n), z = random() % static_cast<uint32_t>(n); free(x, z)) start(x, z);
        if (out.starts.empty()) start(sx, sz);
        for (int z = 0; z < n; ++z)
            for (int x = 0; x < n; ++x)
            {
                const double y = high(x + 0.5, z + 0.5);
                const int under = static_cast<int>(std::lround(y * fine)) - 1;
                const Material what = under < 0 ? static_cast<Material>(0) : place.get(static_cast<uint32_t>(x * fine), static_cast<uint32_t>(under), static_cast<uint32_t>(z * fine));
                out.high.push_back(static_cast<float>(y / k)), out.made.push_back(static_cast<uint8_t>(what ? what : Paper)), out.grip.push_back(static_cast<float>(place.grip(static_cast<int>(what)) / 100.0));
            }
        return out;
    }
} // namespace voxigen
