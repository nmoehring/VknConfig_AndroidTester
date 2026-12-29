// What both ways of teaching the whole body share: threads, a network that can be changed, and how it is written down
#pragma once
#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
#include <numeric>
#include <random>
#include <sstream>
#include <thread>
using namespace voxigen;

struct Crew // The same threads for all of it
{
    std::vector<std::thread> all;
    std::mutex lock;
    std::condition_variable starts, ends;
    std::function<void(int)> what;
    std::atomic<int> next{0};
    int many{0}, busy{0}, round{0};
    bool over{false};
    explicit Crew(int n) { for (int i = 0; i < n; ++i) all.emplace_back([this] { for (int seen = 0;;) { { std::unique_lock l{lock}; starts.wait(l, [&] { return over || round != seen; }); if (over) return; seen = round; } for (int k; (k = next++) < many;) what(k); { const std::lock_guard l{lock}; if (!--busy) ends.notify_one(); } } }); }
    ~Crew() { { const std::lock_guard l{lock}; over = true; } starts.notify_all(); for (auto &t : all) t.join(); }
    void each(int n, std::function<void(int)> f)
    {
        std::unique_lock l{lock};
        what = std::move(f), many = n, next = 0, busy = static_cast<int>(all.size()), ++round;
        starts.notify_all();
        ends.wait(l, [&] { return !busy; });
    }
};

// C (m by p) = or += A (m by n) times B (n by p), a few rows and 16 columns at a time, so that sums stay where the processor is quickest
inline void multiplied(const float *__restrict A, int m, int n, const float *__restrict B, int p, float *__restrict C)
{
    typedef float F __attribute__((vector_size(32), aligned(4)));
    constexpr int ROWS = 5, DEEP = 128;
    for (int from = 0; from < n; from += DEEP)
    {
        const int to = std::min(n, from + DEEP);
        for (int c = 0; c < p; c += 16)
        {
            float block[DEEP * 16] __attribute__((aligned(32))); // These columns, next to each other
            const int wide = std::min(16, p - c);
            for (int i = from; i < to; ++i) for (int k = 0; k < 16; ++k) block[(i - from) * 16 + k] = k < wide ? B[i * p + c + k] : 0;
            for (int r = 0; r < m; r += ROWS)
            {
                const int rows = std::min(ROWS, m - r);
                F x[ROWS], y[ROWS];
                for (int q = 0; q < ROWS; ++q) x[q] = y[q] = F{};
                const float *a[ROWS];
                for (int q = 0; q < ROWS; ++q) a[q] = A + (r + std::min(q, rows - 1)) * n;
                for (int i = from; i < to; ++i)
                {
                    const F u = *reinterpret_cast<const F *>(block + (i - from) * 16), v = *reinterpret_cast<const F *>(block + (i - from) * 16 + 8);
#pragma GCC unroll 5
                    for (int q = 0; q < ROWS; ++q) { const float k = a[q][i]; x[q] += u * k, y[q] += v * k; }
                }
                for (int q = 0; q < rows; ++q)
                    for (int k = 0; k < wide; ++k) C[(r + q) * p + c + k] += k < 8 ? x[q][k] : y[q][k - 8];
            }
        }
    }
}

// Many at once, and how each number has a part in what went wrong
struct Net : Brain
{
    std::vector<float> m, v;
    long steps{0};
    void begin(std::vector<int> s, std::mt19937 &r, float last)
    {
        sizes = std::move(s), weights.clear();
        std::normal_distribution<float> n;
        for (size_t l = 1; l < sizes.size(); ++l)
        {
            const float k = (l + 1 == sizes.size() ? last : 1.2f) / std::sqrt(static_cast<float>(sizes[l - 1]));
            for (int i = 0; i < sizes[l] * sizes[l - 1]; ++i) weights.push_back(n(r) * k);
            weights.insert(weights.end(), static_cast<size_t>(sizes[l]), 0.0f);
        }
    }
    using Layers = std::vector<std::vector<float>>;
    // x: rows of senses, already as they usually are
    void forward(const float *x, int rows, Layers &a) const
    {
        a.resize(sizes.size());
        a[0].assign(x, x + static_cast<size_t>(rows) * static_cast<size_t>(sizes[0]));
        const float *w = weights.data();
        for (size_t l = 1; l < sizes.size(); ++l)
        {
            const int from = sizes[l - 1], to = sizes[l];
            const float *own = w + from * to;
            a[l].resize(static_cast<size_t>(rows) * static_cast<size_t>(to));
            if (rows > 1)
            {
                std::vector<float> turned_(static_cast<size_t>(from * to)); // The same numbers, by what they come from
                for (int o = 0; o < to; ++o) for (int i = 0; i < from; ++i) turned_[static_cast<size_t>(i * to + o)] = w[o * from + i];
                for (int r = 0; r < rows; ++r) std::copy(own, own + to, &a[l][static_cast<size_t>(r * to)]);
                multiplied(a[l - 1].data(), rows, from, turned_.data(), to, a[l].data());
                if (l + 1 < sizes.size()) for (float &v : a[l]) v = bends(v);
                w = own + to;
                continue;
            }
            for (int r = 0; r < rows; ++r)
            {
                const float *__restrict in = &a[l - 1][static_cast<size_t>(r) * static_cast<size_t>(from)];
                float *__restrict out = &a[l][static_cast<size_t>(r) * static_cast<size_t>(to)];
                for (int o = 0; o < to; ++o)
                {
                    const float *__restrict row = w + o * from;
                    float sum = own[o];
                    for (int i = 0; i < from; ++i) sum += row[i] * in[i];
                    out[o] = l + 1 < sizes.size() ? bends(sum) : sum;
                }
            }
            w = own + to;
        }
    }
    // d: how the end should have been different, for each row. Adds to g.
    void backward(const Layers &a, std::vector<float> d, int rows, std::vector<float> &g) const
    {
        size_t at = weights.size();
        for (size_t l = sizes.size() - 1; l >= 1; --l)
        {
            const int from = sizes[l - 1], to = sizes[l];
            at -= static_cast<size_t>(to) * static_cast<size_t>(from + 1);
            const float *w = weights.data() + at;
            float *gw = g.data() + at, *go = gw + from * to;
            std::vector<float> before(static_cast<size_t>(rows) * static_cast<size_t>(from), 0.0f);
            if (l + 1 < sizes.size()) for (size_t i = 0; i < d.size(); ++i) { const float y = a[l][i]; d[i] *= y > 0 ? 1 : y + 1; }
            std::vector<float> across(static_cast<size_t>(rows * to));
            for (int r = 0; r < rows; ++r) for (int o = 0; o < to; ++o) across[static_cast<size_t>(o * rows + r)] = d[static_cast<size_t>(r * to + o)], go[o] += d[static_cast<size_t>(r * to + o)];
            multiplied(across.data(), to, rows, a[l - 1].data(), from, gw);
            if (l > 1) multiplied(d.data(), rows, to, w, from, before.data());
            d.swap(before);
            if (l == 1) break;
        }
    }
    void change(const std::vector<float> &g, float rate)
    {
        if (m.size() != weights.size()) m.assign(weights.size(), 0), v.assign(weights.size(), 0);
        ++steps;
        double all = 0;
        for (float x : g) all += static_cast<double>(x) * x;
        const float clip = std::min(1.0f, 1.0f / static_cast<float>(std::sqrt(all) + 1e-6)), a = 1 - std::pow(0.9f, static_cast<float>(steps)), b = 1 - std::pow(0.999f, static_cast<float>(steps));
        for (size_t i = 0; i < weights.size(); ++i)
        {
            const float x = g[i] * clip;
            m[i] = 0.9f * m[i] + 0.1f * x, v[i] = 0.999f * v[i] + 0.001f * x * x;
            weights[i] -= rate * (m[i] / a) / (std::sqrt(v[i] / b) + 1e-6f);
        }
    }
};

// Whole numbers, for each layer as fine as it needs. Senses keep all of theirs.
inline void write(const Brain &b, const std::string &file)
{
    std::ofstream out{file, std::ios::binary};
    const auto n = static_cast<int32_t>(b.sizes.size());
    out.write("VOXS", 4), out.write(reinterpret_cast<const char *>(&n), 4), out.write(reinterpret_cast<const char *>(b.sizes.data()), 4 * n);
    for (const auto *v : {&b.mean, &b.wide}) out.write(reinterpret_cast<const char *>(v->data()), static_cast<std::streamsize>(4 * v->size()));
    size_t at = 0;
    for (size_t l = 1; l < b.sizes.size(); ++l)
    {
        const size_t many = static_cast<size_t>(b.sizes[l]) * static_cast<size_t>(b.sizes[l - 1] + 1);
        float most = 1e-9f;
        for (size_t i = 0; i < many; ++i) most = std::max(most, std::abs(b.weights[at + i]));
        const float step = most / 32767;
        out.write(reinterpret_cast<const char *>(&step), 4);
        for (size_t i = 0; i < many; ++i) { const auto w = static_cast<int16_t>(std::lround(b.weights[at + i] / step)); out.write(reinterpret_cast<const char *>(&w), 2); }
        at += many;
    }
}
inline bool read(Brain &b, const std::string &file)
{
    std::ifstream in{file, std::ios::binary};
    char head[4];
    int32_t n = 0;
    if (!in.read(head, 4) || std::memcmp(head, "VOXS", 4) || !in.read(reinterpret_cast<char *>(&n), 4) || n < 2 || n > 9) return false;
    b.sizes.resize(static_cast<size_t>(n));
    in.read(reinterpret_cast<char *>(b.sizes.data()), 4 * n);
    b.mean.resize(static_cast<size_t>(b.sizes[0])), b.wide = b.mean, b.weights.clear();
    for (auto *v : {&b.mean, &b.wide}) in.read(reinterpret_cast<char *>(v->data()), static_cast<std::streamsize>(4 * v->size()));
    for (size_t l = 1; l < b.sizes.size(); ++l)
    {
        float step = 0;
        in.read(reinterpret_cast<char *>(&step), 4);
        for (size_t i = 0; i < static_cast<size_t>(b.sizes[l]) * static_cast<size_t>(b.sizes[l - 1] + 1); ++i) { int16_t w = 0; in.read(reinterpret_cast<char *>(&w), 2); b.weights.push_back(w * step); }
    }
    return static_cast<bool>(in);
}


