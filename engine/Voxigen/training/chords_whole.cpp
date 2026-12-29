// Which joints move together, in many recordings at once: chords_whole <list of motions> > ../include/VoxChords.hpp
// Every chord is a direction for all joints together, the one that says the most first.
#include "net.hpp"
int main(int, char **args)
{
    const Puppet who = Puppet::whole(3);
    std::vector<std::vector<double>> rows;
    for (const Lesson &l : lessonsOf(args[1]))
    {
        const Whole b{who, l.motion};
        std::vector<std::vector<double>> own;
        const double ends = std::min({b.seconds(), l.ends, 4.0});
        for (double t = 0; t < ends; t += 0.1) { own.push_back(b.shape(t)); }
        rows.insert(rows.end(), own.begin(), own.end());
    }
    const size_t n = rows[0].size();
    std::vector<double> mean(n, 0), c(n * n, 0), v(n * n, 0);
    for (const auto &r : rows) for (size_t i = 0; i < n; ++i) mean[i] += r[i] / static_cast<double>(rows.size());
    for (const auto &r : rows) for (size_t i = 0; i < n; ++i) for (size_t j = 0; j < n; ++j) c[i * n + j] += (r[i] - mean[i]) * (r[j] - mean[j]) / static_cast<double>(rows.size());
    for (size_t i = 0; i < n; ++i) v[i * n + i] = 1;
    for (int sweep = 0; sweep < 60; ++sweep) // Jacobi's way
        for (size_t p = 0; p < n; ++p) for (size_t q = p + 1; q < n; ++q)
        {
            const double a = c[p * n + q];
            if (std::abs(a) < 1e-12) continue;
            const double th = (c[q * n + q] - c[p * n + p]) / (2 * a), t = (th >= 0 ? 1 : -1) / (std::abs(th) + std::sqrt(th * th + 1)), k = 1 / std::sqrt(t * t + 1), s = t * k;
            for (size_t i = 0; i < n; ++i) { const double x = c[i * n + p], y = c[i * n + q]; c[i * n + p] = k * x - s * y, c[i * n + q] = s * x + k * y; }
            for (size_t i = 0; i < n; ++i) { const double x = c[p * n + i], y = c[q * n + i]; c[p * n + i] = k * x - s * y, c[q * n + i] = s * x + k * y; }
            for (size_t i = 0; i < n; ++i) { const double x = v[i * n + p], y = v[i * n + q]; v[i * n + p] = k * x - s * y, v[i * n + q] = s * x + k * y; }
        }
    std::vector<size_t> by(n);
    std::iota(by.begin(), by.end(), 0);
    std::sort(by.begin(), by.end(), [&](size_t a, size_t b) { return c[a * n + a] > c[b * n + b]; });
    double all = 0, sum = 0, some = 0;
    constexpr size_t MANY = 20;
    for (size_t i = 0; i < n; ++i) all += c[i * n + i];
    for (size_t k = 0; k < MANY; ++k) some += c[by[k] * n + by[k]] / MANY;
    std::printf("// Made by training/chords_whole.cpp from %zu moments of recordings. Do not edit.\n#pragma once\n#include <array>\nnamespace voxigen\n{\n    /// Joints that move together. The first few say the most. Each is a direction for all of them at once\n    inline constexpr std::array<std::array<float, %zu>, %zu> CHORDS{{\n", rows.size(), n, MANY);
    const Whole b{who, lessonsOf(args[1])[0].motion};
    for (size_t k = 0; k < MANY; ++k)
    {
        const double much = c[by[k] * n + by[k]], size = 1.6 * std::pow(much / some, 0.25);
        sum += much;
        std::printf("        {{");
        for (size_t i = 0; i < n; ++i) std::printf("%.3ff%s", v[i * n + by[k]] * size, i + 1 < n ? ", " : "");
        std::printf("}},\n");
        std::vector<size_t> top(n);
        std::iota(top.begin(), top.end(), 0);
        std::sort(top.begin(), top.end(), [&](size_t a, size_t d) { return std::abs(v[a * n + by[k]]) > std::abs(v[d * n + by[k]]); });
        std::fprintf(stderr, "%2zu %4.1f%%:", k + 1, 100 * sum / all);
        for (int i = 0; i < 6; ++i) std::fprintf(stderr, " %s.%c%+.2f", b.name(top[static_cast<size_t>(i)] / 3 + 1).c_str(), "xyz"[top[static_cast<size_t>(i)] % 3], v[top[static_cast<size_t>(i)] * n + by[k]]);
        std::fprintf(stderr, "\n");
    }
    std::printf("    }};\n}\n");
}
