#include "include/VoxInner.hpp"
#include <algorithm>
#include <cmath>

namespace voxigen
{
    void Expectation::learns(size_t moment, const Inner &i)
    {
        if (moment >= many.size()) sum.resize(moment + 1), square.resize(moment + 1), many.resize(moment + 1, 0);
        for (size_t s = 0; s < Inner::MANY; ++s) sum[moment][s] += i.feels[s], square[moment][s] += static_cast<double>(i.feels[s]) * i.feels[s];
        ++many[moment];
    }
    std::array<double, Inner::MANY> Expectation::surprises(size_t moment, const Inner &i) const
    {
        std::array<double, Inner::MANY> out{};
        if (many.empty()) return out;
        // A little early or late is no surprise: the nearest of three moments counts, all of it at once
        double least = 1e30;
        for (size_t o = 0; o < 3; ++o)
        {
            const size_t k = std::min(many.size() - 1, moment + o > 0 ? moment + o - 1 : 0);
            if (many[k] < 2) continue;
            std::array<double, Inner::MANY> is{};
            for (size_t s = 0; s < Inner::MANY; ++s)
            {
                const double mean = sum[k][s] / many[k], wide = std::sqrt(std::max(0.0, square[k][s] / many[k] - mean * mean));
                is[s] = (i.feels[s] - mean) / (wide + 0.08); // Nobody notices less than that
            }
            if (const double a = all(is); a < least) least = a, out = is;
        }
        return out;
    }
    double Expectation::all(const std::array<double, Inner::MANY> &s)
    {
        double sum = 0;
        for (double v : s) sum += std::min(v * v, 400.0);
        return std::sqrt(sum / Inner::MANY);
    }
}
