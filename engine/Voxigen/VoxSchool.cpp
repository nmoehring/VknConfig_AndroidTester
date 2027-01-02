#include "include/VoxSchool.hpp"
#include "include/VoxStores.hpp"
#include "include/VoxTurns.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>

namespace voxigen
{
    using turns::asVector, turns::straight;
    namespace
    {
        constexpr int FELT = static_cast<int>(Inner::MANY);
        // c (m by p) += a (m by n) times b (n by p), sixteen columns at a time
        void multiplied(const float *__restrict a, int m, int n, const float *__restrict b, int p, float *__restrict c)
        {
            typedef float F __attribute__((vector_size(16), aligned(4)));
            constexpr int DEEP = 128;
            for (int from = 0; from < n; from += DEEP)
            {
                const int to = std::min(n, from + DEEP);
                for (int col = 0; col < p; col += 8)
                {
                    float block[DEEP * 8] __attribute__((aligned(16)));
                    const int wide = std::min(8, p - col);
                    for (int i = from; i < to; ++i) for (int k = 0; k < 8; ++k) block[(i - from) * 8 + k] = k < wide ? b[i * p + col + k] : 0;
                    for (int r = 0; r < m; r += 4)
                    {
                        const int rows = std::min(4, m - r);
                        F x[4] = {}, y[4] = {};
                        const float *q[4];
                        for (int k = 0; k < 4; ++k) q[k] = a + (r + std::min(k, rows - 1)) * n;
                        for (int i = from; i < to; ++i)
                        {
                            const F u = *reinterpret_cast<const F *>(block + (i - from) * 8), v = *reinterpret_cast<const F *>(block + (i - from) * 8 + 4);
                            for (int k = 0; k < 4; ++k) { const float f = q[k][i]; x[k] += u * f, y[k] += v * f; }
                        }
                        for (int k = 0; k < rows; ++k) for (int j = 0; j < wide; ++j) c[(r + k) * p + col + j] += j < 4 ? x[k][j] : y[k][j - 4];
                    }
                }
            }
        }
        float bends(float v) { return v / std::sqrt(1 + v * v); }
        using Layers = std::vector<std::vector<float>>;
        void forwardParts(const Nerves &n, const float *x, int rows, Layers &a);
        void forward(const Nerves &n, const float *x, int rows, Layers &a)
        {
            if (!n.parts.empty()) return forwardParts(n, x, rows, a);
            a.resize(n.sizes.size());
            a[0].assign(x, x + static_cast<size_t>(rows) * static_cast<size_t>(n.sizes[0]));
            const float *w = n.weights.data();
            std::vector<float> over;
            for (size_t l = 1; l < n.sizes.size(); ++l)
            {
                const int from = n.sizes[l - 1], to = n.sizes[l];
                const float *own = w + from * to;
                a[l].resize(static_cast<size_t>(rows) * static_cast<size_t>(to));
                over.resize(static_cast<size_t>(from * to));
                for (int o = 0; o < to; ++o) for (int i = 0; i < from; ++i) over[static_cast<size_t>(i * to + o)] = w[o * from + i];
                for (int r = 0; r < rows; ++r) std::copy(own, own + to, &a[l][static_cast<size_t>(r * to)]);
                multiplied(a[l - 1].data(), rows, from, over.data(), to, a[l].data());
                if (l + 1 < n.sizes.size()) for (float &v : a[l]) v = bends(v);
                w = own + to;
            }
        }
        // One step from a layer to the next, and back again. w: for each neuron how much it takes of every one before, and then their own numbers
        void across(const float *w, const std::vector<float> &x, int rows, int from, int to, std::vector<float> &y, bool bent)
        {
            static thread_local std::vector<float> over;
            over.resize(static_cast<size_t>(from * to));
            for (int o = 0; o < to; ++o) for (int i = 0; i < from; ++i) over[static_cast<size_t>(i * to + o)] = w[o * from + i];
            y.resize(static_cast<size_t>(rows) * static_cast<size_t>(to));
            for (int r = 0; r < rows; ++r) std::copy(w + from * to, w + from * to + to, &y[static_cast<size_t>(r * to)]);
            multiplied(x.data(), rows, from, over.data(), to, y.data());
            if (bent) for (float &v : y) v = bends(v);
        }
        void back_(const float *w, const std::vector<float> &x, const std::vector<float> &y, std::vector<float> &d, int rows, int from, int to, float *g, bool bent, std::vector<float> &before)
        {
            if (bent) for (size_t i = 0; i < d.size(); ++i) { const float k = 1 - y[i] * y[i]; d[i] *= k * std::sqrt(std::max(0.0f, k)); }
            std::vector<float> tipped_(static_cast<size_t>(rows * to));
            for (int r = 0; r < rows; ++r) for (int o = 0; o < to; ++o) tipped_[static_cast<size_t>(o * rows + r)] = d[static_cast<size_t>(r * to + o)], g[from * to + o] += d[static_cast<size_t>(r * to + o)];
            multiplied(tipped_.data(), to, rows, x.data(), from, g);
            before.assign(static_cast<size_t>(rows) * static_cast<size_t>(from), 0.0f);
            multiplied(d.data(), rows, to, w, from, before.data());
        }
        // Parts: after the senses, for each of them what goes in, what its neurons make of it, and what it says
        void forwardParts(const Nerves &n, const float *x, int rows, Layers &a)
        {
            const int I = n.sizes[0];
            a.resize(1 + 3 * n.parts.size());
            a[0].assign(x, x + static_cast<size_t>(rows) * static_cast<size_t>(I));
            const float *w = n.weights.data();
            for (size_t p = 0; p < n.parts.size(); ++p)
            {
                const Nerves::Part &q = n.parts[p];
                const int in = n.hearsOf(q);
                std::vector<float> &heard = a[1 + 3 * p], &says = a[3 + 3 * p];
                if (!(n.awake >> q.region & 1)) { says.assign(static_cast<size_t>(rows * q.says), 0), w += q.neurons * (in + 1) + q.says * (q.neurons + 1); continue; }
                heard.resize(static_cast<size_t>(rows * in));
                for (int r = 0; r < rows; ++r)
                {
                    float *to = &heard[static_cast<size_t>(r * in)];
                    for (const auto &[from, many] : q.senses) to = std::copy_n(x + r * I + from, many, to);
                    for (int f : q.from) { const int many = n.parts[static_cast<size_t>(f)].says; to = std::copy_n(&a[3 + 3 * static_cast<size_t>(f)][static_cast<size_t>(r * many)], many, to); }
                }
                across(w, heard, rows, in, q.neurons, a[2 + 3 * p], true), w += q.neurons * (in + 1);
                across(w, a[2 + 3 * p], rows, q.neurons, q.says, says, p + 1 < n.parts.size()), w += q.says * (q.neurons + 1);
            }
        }
        void backwardParts(const Nerves &n, const Layers &a, std::vector<float> d, int rows, std::vector<float> &g)
        {
            g.assign(n.weights.size(), 0);
            size_t at = n.weights.size();
            std::vector<std::vector<float>> want(n.parts.size());
            want.back() = std::move(d);
            std::vector<float> before;
            for (size_t p = n.parts.size(); p-- > 0;)
            {
                const Nerves::Part &q = n.parts[p];
                const int in = n.hearsOf(q);
                const size_t last = static_cast<size_t>(q.says * (q.neurons + 1)), first = static_cast<size_t>(q.neurons * (in + 1));
                at -= last + first;
                if (!(n.awake >> q.region & 1) || want[p].empty()) continue;
                back_(&n.weights[at + first], a[2 + 3 * p], a[3 + 3 * p], want[p], rows, q.neurons, q.says, &g[at + first], p + 1 < n.parts.size(), before);
                std::vector<float> mid;
                mid.swap(before);
                back_(&n.weights[at], a[1 + 3 * p], a[2 + 3 * p], mid, rows, in, q.neurons, &g[at], true, before);
                int from = 0;
                for (const auto &[_, many] : q.senses) from += many;
                for (int f : q.from)
                {
                    const int many = n.parts[static_cast<size_t>(f)].says;
                    std::vector<float> &w = want[static_cast<size_t>(f)];
                    if (w.empty()) w.assign(static_cast<size_t>(rows * many), 0);
                    for (int r = 0; r < rows; ++r) for (int i = 0; i < many; ++i) w[static_cast<size_t>(r * many + i)] += before[static_cast<size_t>(r * in + from + i)];
                    from += many;
                }
            }
        }
        // d: how the end should have been different, for each row
        void backward(const Nerves &n, const Layers &a, std::vector<float> d, int rows, std::vector<float> &g)
        {
            if (!n.parts.empty()) return backwardParts(n, a, std::move(d), rows, g);
            size_t at = n.weights.size();
            g.assign(n.weights.size(), 0);
            for (size_t l = n.sizes.size() - 1; l >= 1; --l)
            {
                const int from = n.sizes[l - 1], to = n.sizes[l];
                at -= static_cast<size_t>(to) * static_cast<size_t>(from + 1);
                const float *w = n.weights.data() + at;
                float *gw = g.data() + at, *go = gw + from * to;
                if (l + 1 < n.sizes.size()) for (size_t i = 0; i < d.size(); ++i) { const float y = a[l][i], k = 1 - y * y; d[i] *= k * std::sqrt(k); }
                std::vector<float> across(static_cast<size_t>(rows * to));
                for (int r = 0; r < rows; ++r) for (int o = 0; o < to; ++o) across[static_cast<size_t>(o * rows + r)] = d[static_cast<size_t>(r * to + o)], go[o] += d[static_cast<size_t>(r * to + o)];
                multiplied(across.data(), to, rows, a[l - 1].data(), from, gw);
                if (l == 1) break;
                std::vector<float> before(static_cast<size_t>(rows) * static_cast<size_t>(from), 0.0f);
                multiplied(d.data(), rows, to, w, from, before.data());
                d.swap(before);
            }
        }
        struct Changes // Adam
        {
            std::vector<float> m, v;
            long steps{0};
            void operator()(std::vector<float> &w, const std::vector<float> &g, float rate, float most)
            {
                if (m.size() != w.size()) m.assign(w.size(), 0), v.assign(w.size(), 0), steps = 0;
                ++steps;
                double all = 0;
                for (float x : g) all += static_cast<double>(x) * x;
                const float clip = most > 0 ? std::min(1.0f, most / static_cast<float>(std::sqrt(all) + 1e-6)) : 1;
                const float a = 1 - std::pow(0.9f, static_cast<float>(steps)), b = 1 - std::pow(0.999f, static_cast<float>(steps));
                for (size_t i = 0; i < w.size(); ++i)
                {
                    const float x = g[i] * clip;
                    m[i] = 0.9f * m[i] + 0.1f * x, v[i] = 0.999f * v[i] + 0.001f * x * x;
                    w[i] -= rate * (m[i] / a) / (std::sqrt(v[i] / b) + 1e-8f);
                }
            }
        };
        struct Table
        {
            int rows{0}, cols{0};
            std::vector<double> v;
            Table() = default;
            Table(int r, int c) : rows(r), cols(c), v(static_cast<size_t>(r) * static_cast<size_t>(c), 0) {}
            double *operator[](int r) { return v.data() + static_cast<size_t>(r) * static_cast<size_t>(cols); }
            const double *operator[](int r) const { return v.data() + static_cast<size_t>(r) * static_cast<size_t>(cols); }
        };
        Table times(const Table &a, const Table &b)
        {
            Table o{a.rows, b.cols};
            for (int i = 0; i < a.rows; ++i) for (int k = 0; k < a.cols; ++k) { const double x = a[i][k]; if (x == 0) continue; const double *__restrict q = b[k]; double *__restrict p = o[i]; for (int j = 0; j < b.cols; ++j) p[j] += x * q[j]; }
            return o;
        }
        Table tipped(const Table &a) { Table o{a.cols, a.rows}; for (int i = 0; i < a.rows; ++i) for (int j = 0; j < a.cols; ++j) o[j][i] = a[i][j]; return o; }
        void adds(Table &a, const Table &b) { for (size_t i = 0; i < a.v.size(); ++i) a.v[i] += b.v[i]; }
        // x of a x = b (Cholesky). Row by row, so that what is next to each other is used together
        Table solved(Table a, Table b)
        {
            const int n = a.rows;
            for (int i = 0; i < n; ++i) for (int j = 0; j <= i; ++j) { double s = a[i][j]; const double *__restrict p = a[i], *__restrict q = a[j]; for (int k = 0; k < j; ++k) s -= p[k] * q[k]; a[i][j] = i == j ? std::sqrt(std::max(s, 1e-12)) : s / a[j][j]; }
            for (int i = 0; i < n; ++i) { double *__restrict p = b[i]; for (int k = 0; k < i; ++k) { const double f = a[i][k]; const double *__restrict q = b[k]; for (int c = 0; c < b.cols; ++c) p[c] -= f * q[c]; } for (int c = 0; c < b.cols; ++c) p[c] /= a[i][i]; }
            for (int i = n; i-- > 0;) { double *__restrict p = b[i]; for (int k = i + 1; k < n; ++k) { const double f = a[k][i]; const double *__restrict q = b[k]; for (int c = 0; c < b.cols; ++c) p[c] -= f * q[c]; } for (int c = 0; c < b.cols; ++c) p[c] /= a[i][i]; }
            return b;
        }
        uint32_t mixes(uint32_t x) { x ^= x >> 16, x *= 0x7feb352dU, x ^= x >> 15, x *= 0x846ca68bU, x ^= x >> 16; return x; }
        // Ground that goes on for ever, one thing after another as chance has it, of the kinds that are wanted
        class Path
        {
        public:
            Path() = default;
            Path(uint32_t seed, int kinds, double rough, double level) : m_seed{seed}, m_kinds{kinds}, m_rough{rough} { m_blocks.push_back({0, level, 0, 0, 1, 0}), m_ends = level; }
            double high(double d)
            {
                if (m_blocks.empty() || d <= 0) return 0;
                while (m_ends < d) this->goes_on();
                const auto at = std::upper_bound(m_blocks.begin(), m_blocks.end(), d, [](double v, const Block &b) { return v < b.from; }) - 1;
                const double u = d - at->from;
                switch (at->kind)
                {
                case 1: return at->low - (u > 2 ? at->much * 0.95 : 0);
                case 2: return at->low + (u > 2 ? at->much * 0.5 : 0);
                case 3: return at->low - u * 0.12 * at->much;
                case 4: return at->low + u * 0.12 * at->much;
                case 5: return at->low + 0.35 * at->much * std::sin(u * at->wave) * std::sin(u * 3.14159265358979 / at->wide);
                default: return at->low;
                }
            }
            bool level(double d) { for (double q = -6; q < 6; q += 0.5) if (std::abs(this->high(d + q) - this->high(d)) > 0.01) return false; return true; }

        private:
            struct Block { double from, wide, low, much, wave; int kind; };
            std::vector<Block> m_blocks;
            double m_ends{0}, m_low{0};
            uint32_t m_seed{1};
            int m_kinds{1};
            double m_rough{1};
            double chance() { m_seed = m_seed * 1664525U + 1013904223U; return mixes(m_seed) / 4294967296.0; }
            void goes_on()
            {
                Block b{m_ends, 5 + 13 * chance(), m_low, m_rough * (0.4 + 0.6 * chance()), 0.5 + 0.8 * chance(), 0};
                std::vector<int> may;
                for (int k = 0; k < 6; ++k) if (m_kinds & 64 || m_kinds >> k & 1) may.push_back(k);
                if (!may.empty()) b.kind = may[static_cast<size_t>(chance() * static_cast<double>(may.size()))];
                const auto other = [&](int k) { return m_kinds & 64 || m_kinds >> k & 1 ? k : 0; };
                if (m_low < -6 && (b.kind == 1 || b.kind == 3)) b.kind = other(b.kind + 1);
                if (m_low > 6 && (b.kind == 2 || b.kind == 4)) b.kind = other(b.kind - 1);
                m_blocks.push_back(b), m_ends += b.wide;
                if (b.kind == 1) m_low -= b.much * 0.95;
                if (b.kind == 2) m_low += b.much * 0.5;
                if (b.kind == 3) m_low -= b.wide * 0.12 * b.much;
                if (b.kind == 4) m_low += b.wide * 0.12 * b.much;
            }
        };
        struct Lies { double round{0}, x{0}, z{0}; Vec3 out(Vec3 v) const { const Vec3 w = turned(about(Vec3{0, 1, 0}, round), Vec3{v.x, 0, v.z}); return {w.x + x, v.y, w.z + z}; } };
    }

    // --- nerves -------------------------------------------------------------------------------------------------------------------------------
    void Nerves::begins(std::vector<int> sizes_, uint32_t seed, bool silent)
    {
        sizes = std::move(sizes_), weights.clear();
        std::mt19937 r{seed};
        for (size_t l = 1; l < sizes.size(); ++l)
        {
            const bool last = l + 1 == sizes.size();
            std::uniform_real_distribution<float> u{-1, 1};
            const float k = last && silent ? 0 : 1 / std::sqrt(static_cast<float>(sizes[l - 1]));
            for (int i = 0; i < sizes[l] * sizes[l - 1]; ++i) weights.push_back(u(r) * k);
            weights.insert(weights.end(), static_cast<size_t>(sizes[l]), 0.0f);
        }
        mean.assign(static_cast<size_t>(sizes[0]), 0), wide.assign(static_cast<size_t>(sizes[0]), 1);
    }
    int Nerves::hearsOf(const Part &p) const
    {
        int n = 0;
        for (const auto &[_, many] : p.senses) n += many;
        for (int f : p.from) n += parts[static_cast<size_t>(f)].says;
        return n;
    }
    size_t Nerves::should() const
    {
        size_t n = 0;
        if (parts.empty()) for (size_t l = 1; l < sizes.size(); ++l) n += static_cast<size_t>(sizes[l]) * static_cast<size_t>(sizes[l - 1] + 1);
        for (const Part &p : parts) n += static_cast<size_t>(p.neurons) * static_cast<size_t>(this->hearsOf(p) + 1) + static_cast<size_t>(p.says) * static_cast<size_t>(p.neurons + 1);
        return n;
    }
    void Nerves::begins(int inputs, std::vector<Part> parts_, int awake_, uint32_t seed, bool silent)
    {
        parts = std::move(parts_), awake = awake_, weights.clear();
        int all = 0;
        for (const Part &p : parts) all += p.neurons;
        sizes = {inputs, all, parts.back().says};
        std::mt19937 r{seed};
        std::uniform_real_distribution<float> u{-1, 1};
        for (size_t p = 0; p < parts.size(); ++p)
        {
            const Part &q = parts[p];
            const int in = this->hearsOf(q);
            const float k = 1 / std::sqrt(static_cast<float>(in)), e = p + 1 == parts.size() && silent ? 0 : 1 / std::sqrt(static_cast<float>(q.neurons));
            for (int o = 0; o < q.neurons; ++o)
            {
                for (const auto &[_, many] : q.senses) for (int i = 0; i < many; ++i) weights.push_back(u(r) * k);
                for (int f : q.from) for (int i = 0; i < parts[static_cast<size_t>(f)].says; ++i) { const float w = u(r) * k; weights.push_back(awake >> parts[static_cast<size_t>(f)].region & 1 ? w : 0); }
            }
            weights.insert(weights.end(), static_cast<size_t>(q.neurons), 0.0f);
            for (int i = 0; i < q.says * q.neurons; ++i) weights.push_back(u(r) * e);
            weights.insert(weights.end(), static_cast<size_t>(q.says), 0.0f);
        }
        mean.assign(static_cast<size_t>(inputs), 0), wide.assign(static_cast<size_t>(inputs), 1);
    }
    void Nerves::wakes(int which) { awake |= which; }
    void Nerves::hears(int inputs)
    {
        if (!parts.empty()) return; // Each has the senses that it has
        if (this->empty() || inputs <= sizes[0]) return;
        const int was = sizes[0], to = sizes[1];
        std::vector<float> w;
        w.reserve(weights.size() + static_cast<size_t>((inputs - was) * to));
        for (int o = 0; o < to; ++o) w.insert(w.end(), weights.begin() + o * was, weights.begin() + (o + 1) * was), w.insert(w.end(), static_cast<size_t>(inputs - was), 0.0f);
        w.insert(w.end(), weights.begin() + to * was, weights.end());
        weights = std::move(w), sizes[0] = inputs, mean.resize(static_cast<size_t>(inputs), 0), wide.resize(static_cast<size_t>(inputs), 1);
    }
    std::vector<float> Nerves::think(const std::vector<float> &x) const
    {
        std::vector<float> in(static_cast<size_t>(sizes[0])), out;
        for (size_t i = 0; i < in.size(); ++i) in[i] = (x[i] - mean[i]) / wide[i];
        if (!parts.empty()) { static thread_local Layers a; forwardParts(*this, in.data(), 1, a); return a.back(); }
        const float *w = weights.data();
        for (size_t l = 1; l < sizes.size(); ++l)
        {
            const int from = sizes[l - 1], to = sizes[l];
            const float *own = w + from * to;
            out.resize(static_cast<size_t>(to));
            for (int o = 0; o < to; ++o) { const float *__restrict row = w + o * from; const float *__restrict q = in.data(); float s = own[o]; for (int i = 0; i < from; ++i) s += row[i] * q[i]; out[static_cast<size_t>(o)] = l + 1 < sizes.size() ? bends(s) : s; }
            in.swap(out), w = own + to;
        }
        return in;
    }
    size_t Nerves::connections() const
    {
        size_t n = 0;
        for (const Part &p : parts) if (awake >> p.region & 1) n += static_cast<size_t>(p.neurons) * static_cast<size_t>(this->hearsOf(p) + p.says);
        if (parts.empty()) for (size_t l = 1; l < sizes.size(); ++l) n += static_cast<size_t>(sizes[l]) * static_cast<size_t>(sizes[l - 1]);
        return n;
    }

    // --- a mind, as bytes: MIND, and after that how many numbers, and the numbers, of each of its pieces -----------------------------------------
    std::vector<uint8_t> Mind::write() const
    {
        std::vector<uint8_t> out{'M', 'I', 'N', static_cast<uint8_t>(first.parts.empty() && top.parts.empty() && pupil.parts.empty() ? '2' : '3')};
        const auto puts = [&](const void *from, size_t n) { const auto *p = static_cast<const uint8_t *>(from); out.insert(out.end(), p, p + n); };
        const auto number = [&](int32_t n) { puts(&n, 4); };
        const auto all = [&](const auto &v) { number(static_cast<int32_t>(v.size())), puts(v.data(), 4 * v.size()); };
        number(moments), all(answers), all(usual), all(pulls);
        for (const Nerves *n : {&first, &top, &pupil})
        {
            all(n->sizes), all(n->weights), all(n->mean), all(n->wide);
            if (out[3] != '3') continue;
            std::vector<int> says{n->awake, static_cast<int>(n->parts.size())}; // And how its parts are connected
            for (const Nerves::Part &p : n->parts)
            {
                says.insert(says.end(), {p.region, p.neurons, p.says, static_cast<int>(p.senses.size()), static_cast<int>(p.from.size())});
                for (const auto &[a, b] : p.senses) says.push_back(a), says.push_back(b);
                says.insert(says.end(), p.from.begin(), p.from.end());
            }
            all(says);
        }
        return out;
    }
    Mind Mind::read(const uint8_t *from, size_t size)
    {
        Mind m;
        size_t at = 4;
        bool fine = size > 8 && (!std::memcmp(from, "MIN2", 4) || !std::memcmp(from, "MIN3", 4));
        const auto number = [&] { int32_t n = 0; if (fine && at + 4 <= size) std::memcpy(&n, from + at, 4), at += 4; else fine = false; return n; };
        const auto all = [&](auto &v) { const int32_t n = number(); if (!fine || n < 0 || static_cast<size_t>(n) > (size - at) / 4) { fine = false; return; } v.resize(static_cast<size_t>(n)), std::memcpy(v.data(), from + at, 4 * v.size()), at += 4 * v.size(); };
        m.moments = number(), all(m.answers), all(m.usual), all(m.pulls);
        for (Nerves *n : {&m.first, &m.top, &m.pupil})
        {
            all(n->sizes), all(n->weights), all(n->mean), all(n->wide);
            for (int s : n->sizes) if (s < 1 || s > 8192) fine = false;
            if (fine && from[3] == '3')
            {
                std::vector<int> says;
                all(says);
                size_t k = 0;
                const auto next = [&](int least, int most) { if (k >= says.size() || says[k] < least || says[k] > most) { fine = false; return 0; } return says[k++]; };
                n->awake = next(0, 15);
                for (int i = next(0, 12); fine && i-- > 0;)
                {
                    Nerves::Part p;
                    p.region = next(0, 3), p.neurons = next(1, 2048), p.says = next(1, 512);
                    int a = next(0, 16), b = next(0, 12);
                    for (; fine && a-- > 0;) { const int f = next(0, n->sizes.empty() ? 0 : n->sizes[0] - 1); p.senses.emplace_back(f, next(1, n->sizes.empty() ? 1 : n->sizes[0] - f)); }
                    for (; fine && b-- > 0;) p.from.push_back(next(0, static_cast<int>(n->parts.size()) - 1));
                    n->parts.push_back(std::move(p));
                }
                if (fine && !n->parts.empty() && (n->sizes.size() != 3 || n->parts.back().says != n->sizes[2])) fine = false;
            }
            const size_t should = fine ? n->should() : 0;
            if (fine && !n->empty() && (n->sizes.size() < 2 || n->weights.size() != should || n->mean.size() != static_cast<size_t>(n->sizes[0]) || n->wide.size() != n->mean.size())) fine = false;
        }
        for (const auto *v : {&m.answers, &m.usual, &m.pulls, &m.first.weights, &m.top.weights, &m.first.mean, &m.first.wide, &m.top.mean, &m.top.wide, &m.pupil.weights, &m.pupil.mean, &m.pupil.wide}) for (float x : *v) if (!std::isfinite(x)) fine = false;
        return fine ? m : Mind{};
    }

    // --- what can be chosen -------------------------------------------------------------------------------------------------------------------------
    School::Settings School::Settings::read(const std::string &words)
    {
        Settings s;
        std::istringstream in{words};
        std::string name;
        double v = 0;
        while (in >> name >> v)
        {
            if (name == "grounds") s.grounds = std::clamp(static_cast<int>(v), 1, 127);
            if (name == "rough") s.rough = std::clamp(v, 0.0, 4.0);
            if (name == "turns") s.turns = std::clamp(v, 0.0, 180.0);
            if (name == "sway") s.sway = std::clamp(v, 0.0, 10.0);
            if (name == "seconds") s.seconds = std::clamp(v, 1.0, 120.0);
            if (name == "tremble") s.tremble = std::clamp(v, 0.001, 0.3);
            if (name == "effort") s.effort = std::clamp(v, 0.0, 2.0);
            if (name == "ahead") s.ahead = std::clamp(v, 0.5, 0.999);
            if (name == "rate") s.rate = std::clamp(v, 1e-6, 1e-2);
            if (name == "hand") s.hand = std::clamp(v, 0.02, 1.0);
            if (name == "legs") s.room[0] = std::clamp(v, 0.0, 2.0);
            if (name == "trunk") s.room[1] = std::clamp(v, 0.0, 2.0);
            if (name == "arms") s.room[2] = std::clamp(v, 0.0, 2.0);
            if (name == "head") s.room[3] = std::clamp(v, 0.0, 2.0);
            if (name == "senses") s.senses = static_cast<int>(v) & 127;
            if (name == "wide") s.wide = std::clamp(static_cast<int>(v), 4, 1024);
            if (name == "deep") s.deep = std::clamp(static_cast<int>(v), 4, 1024);
            if (name == "parts") s.parts = std::clamp(static_cast<int>(v), 0, 15);
            if (name == "trunkline") s.trunkline = std::clamp(static_cast<int>(v), 1, 256);
            if (name == "wires") s.wires = std::clamp(static_cast<int>(v), 1, 128);
            if (name == "size") s.size = std::clamp(v, 0.1, 4.0);
            if (name == "lead") s.lead = std::clamp(v, 0.0, 1.0);
            if (name == "held") s.held = std::clamp(v, 0.0, 1.0);
            if (name == "pupil") s.pupil = v > 0;
            if (name == "keeps") s.keeps = v > 0;
        }
        return s;
    }

    // --- one body, one motion -----------------------------------------------------------------------------------------------------------------------
    struct School::Life
    {
        std::mt19937 r;
        int at{0}, n{0}, most{0};
        double floor{0}, turning{0}, want{0}, begins{0}, h0{0}, goes{0};
        int goesFor{0};
        Path path;
        Lies world;
        Vec3 o;
        Inner in;
        bool flat{true}, over{false}, fell{false}, held{false};
        std::vector<double> before, pulled;
        std::vector<float> asked, adds, right, does; // What they heard, what was added to what they know already, what they knew, and all of it
        std::vector<double> x;
        double good{0}, watts{0}, surprised{0};
    };
    struct School::Trainer
    {
        std::vector<float> rows;
        // Balance
        std::vector<Table> zz, zy;
        int rounds{0};
        // Practise
        Nerves values;
        Changes forActs, forValues;
        float rate{3e-4f};
        int round{0};
        bool young{false}, goesOn{false}; ///< goesOn: somebody who knows something already learns gently, or would forget it
        long steps{0};
        std::mt19937 r{1};
    };
    School::~School() = default;
    School::School(const Motion &motion)
    {
        Whole::Ways &w = Whole::ways();
        w.slow = 0.035, w.lets = 1, w.weighs = true, w.even = true;
        m_who = std::make_shared<Puppet>(Puppet::whole(3, Bones::read(motion.has, Bones::before())));
        m_body = std::make_unique<Whole>(*m_who, motion);
        m_body->place(0, 0, 0, 0), m_body->loosens(false);
        m_round = motion.loops;
        M = m_body->muscles() - Whole::LIMBS, P = static_cast<int>(m_body->told()), T = std::max(3, static_cast<int>(std::lround(motion.seconds / Whole::TICK))), S = 12 + 9 * (P - 1);
        Stores can;
        for (int p = 1; p < P; ++p) can.add(m_body->name(static_cast<size_t>(p))), m_most.push_back(can[static_cast<size_t>(p - 1)].most);
        m_unit = 1 / (m_body->rig().mass() * 13.7 * 13.7 * Follower::FRAME);
        this->set(m_set);
    }
    void School::set(const Settings &s)
    {
        const bool anew = m_start.empty() || s.hand != m_set.hand;
        m_set = s, Whole::ways().room = {}, m_life.reset();
        if (!anew) { Whole::ways().room = m_set.room; return; }
        // A hand that steadies them lets muscles find a way through the motion that is true to the physics. That is what they should be like
        Whole &b = *m_body;
        const std::vector<float> calm(static_cast<size_t>(M + 2 * Whole::LIMBS), 0);
        b.rig().ground = [](double, double) { return 0.0; };
        b.place(0, 0, 0, 0), b.within(true), b.guide({}, m_set.hand);
        if (m_round) for (int t = 0; t < T * 12; ++t) b.act(calm.data());
        else { b.waits(true); for (int t = 0; t < 3; ++t) b.act(calm.data()); b.waits(false); }
        m_start.clear(), m_should.clear(), m_print.clear(), m_high.clear();
        for (int t = 0; t < T; ++t) m_start.push_back(b.keep()), m_should.push_back(b.state()), b.act(calm.data());
        b.guide({}, 0);
        const auto film = b.shown(Whole::TICK);
        for (int t = 0; t < T; ++t) m_high.push_back(film[std::min(film.size() - 1, static_cast<size_t>(t))].at[0].y);
        for (int t = 0; t < T; ++t)
        {
            m_print.emplace_back();
            for (int later : {0, 3, 8}) for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const int k = m_round ? (t + later) % T : std::min(t + later, T - 1); const Vec3 v = asVector(straight(m_start[static_cast<size_t>(k)].pulls[p])); for (double q : {v.x, v.y, v.z}) m_print.back().push_back(static_cast<float>(q)); }
        }
        const Vec3 on = m_start[static_cast<size_t>(T - 1)].rig.parts[0].at - m_start[0].rig.parts[0].at;
        const double l = std::hypot(on.x, on.z);
        m_wayX = l > 1 ? on.x / l : 1, m_wayZ = l > 1 ? on.z / l : 0;
        Whole::ways().room = m_set.room;
    }
    // Who hears what, and from whom. The cord has everything that muscles, joints and soles feel, and every muscle hangs on it alone. The brain stem has
    // the ear and the neck. The cerebellum knows what was asked and what it should feel like. The midbrain rights them
    std::vector<Nerves::Part> School::plan() const
    {
        const int J = 6 * (P - 1), F = S + 9 * (P - 1), L = m_set.trunkline, W = m_set.wires;
        const auto many = [&](int n) { return std::max(4, static_cast<int>(n * m_set.size)); };
        const std::pair<int, int> hips{0, 12}, limbs{12, J + M}, asked{S, 9 * (P - 1)}, ear{F, FELT}, odd{F + FELT, FELT}, soles{F + 19, 2}, pulls{F + 2 * FELT, 2 * M};
        return {{0, {limbs, pulls, soles}, {}, many(96), L},               // 0 what the cord sends up
                {1, {hips, ear}, {0}, many(64), W},                        // 1 and the stem, further up
                {2, {asked, odd, pulls}, {0, 1}, many(128), W},            // 2 cerebellum
                {3, {hips, ear}, {1, 2}, many(48), W},                     // 3 midbrain
                {1, {hips, ear, odd}, {0, 1, 2, 3}, many(96), L},          // 4 what the stem sends down
                {0, {limbs, asked, pulls}, {4, 2}, many(192), M}};         // 5 and what the cord makes of it
    }
    int School::inputs() const { return S + 9 * (P - 1) + 2 * FELT + 2 * M; }
    std::vector<double> School::feels(Whole &b, int at, double floor) const
    {
        std::vector<double> x = b.differs(m_should[static_cast<size_t>(at)]);
        x.erase(x.begin()), x.erase(x.begin() + 1), x.insert(x.begin(), {0.0, 0.0});
        const Whole::Kept k = b.keep();
        const Whole::Kept &s = m_start[static_cast<size_t>(at)];
        for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const Vec3 v = asVector(straight(back(s.pulls[p]) * k.pulls[p])); x.push_back(v.x), x.push_back(v.y), x.push_back(v.z); }
        Vec3 mid, was;
        for (size_t p = 0; p < static_cast<size_t>(P); ++p) if (b.name(p).starts_with("foot")) mid = mid + b.rig().parts[p].at * 0.5, was = was + s.rig.parts[p].at * 0.5;
        const Vec3 d = (b.rig().parts[0].at - mid) - (s.rig.parts[0].at - was);
        x[0] = d.x * 0.3, x[1] = d.z * 0.3, x[2] -= 0.3 * floor;
        return x;
    }
    std::vector<double> School::pulls(const Whole &b) const
    {
        std::vector<double> f;
        for (size_t p = 1; p < static_cast<size_t>(P); ++p) { const Vec3 v = turned(back(b.rig().parts[p].turn), b.rig().joints[p].did) * (m_unit / m_most[p - 1]); for (double w : {v.x, v.y, v.z}) f.push_back(w); }
        return f;
    }
    std::vector<double> School::asks(const std::vector<double> &x, const std::vector<double> &pulled, const std::vector<float> &does, int at) const
    {
        std::vector<double> q = x;
        q.insert(q.end(), pulled.begin(), pulled.end()), q.insert(q.end(), does.begin(), does.begin() + M);
        q.insert(q.end(), m_print[static_cast<size_t>(at)].begin(), m_print[static_cast<size_t>(at)].end());
        q.push_back(1);
        return q;
    }
    void School::answer(const std::vector<double> &x, int at, std::vector<float> &out) const
    {
        const float *k = mind.answers.data() + static_cast<size_t>(at) * static_cast<size_t>(M * (S + 1));
        const double hopes = std::clamp(2 - std::hypot(std::hypot(x[3], x[5]), std::hypot(x[0], x[1])) / 0.5, 0.0, 1.0); // Who is too far off gives up
        for (int m = 0; m < M; ++m, k += S + 1) { double s = k[S]; for (int i = 0; i < S; ++i) s += k[i] * x[static_cast<size_t>(i)]; out[static_cast<size_t>(m)] = static_cast<float>(std::clamp(s * hopes, -1.5, 1.5)); }
    }
    // usual: for each moment the average of everything and then how much it differs: what is felt inside, pulls, and what they got next to what they asked
    std::array<double, 2> School::surprise(int at, int first, const std::vector<double> &felt, std::vector<float> &out) const
    {
        const size_t n = felt.size(), all = static_cast<size_t>(FELT + 2 * M);
        out.assign(n, 0);
        if (mind.usual.size() != 2 * all * static_cast<size_t>(T)) return {0, 0};
        const double least = first == 0 ? 0.08 : 0.02;
        double best = 1e30;
        std::vector<float> z(n);
        for (int o = -1; o < 2; ++o) // A little early or late is no surprise
        {
            const int k = m_round ? (at + o + T) % T : std::clamp(at + o, 0, T - 1);
            const float *mean = mind.usual.data() + 2 * all * static_cast<size_t>(k) + first, *wide = mean + all;
            double s = 0;
            for (size_t i = 0; i < n; ++i) { const double v = (felt[i] - mean[i]) / (wide[i] + least); z[i] = static_cast<float>(v), s += std::min(v * v, 400.0); }
            if (s < best) best = s, out = z;
        }
        return {std::sqrt(best / static_cast<double>(n)), 0};
    }
    std::vector<float> School::heard(const std::vector<double> &x, int at, const Inner &in, const std::vector<double> &pulled, const std::vector<double> &gets) const
    {
        std::vector<float> o;
        o.reserve(static_cast<size_t>(this->inputs()));
        const int has = m_set.senses;
        const int joints = 6 * (P - 1);
        for (int i = 0; i < S; ++i)
        {
            const bool speed = i >= 6 && i < 12 ? true : i >= 12 && i < 12 + joints && (i - 12) % 6 >= 3;
            o.push_back(has & (speed ? 2 : 1) ? static_cast<float>(std::clamp(x[static_cast<size_t>(i)], -3.0, 3.0)) : 0);
        }
        for (float v : m_print[static_cast<size_t>(at)]) o.push_back(has & 32 ? v : 0);
        const auto mine = [&](int i) { return has & (i == 19 || i == 20 ? 8 : 4); };
        for (int i = 0; i < FELT; ++i) o.push_back(mine(i) ? in.feels[static_cast<size_t>(i)] : 0);
        std::vector<float> z;
        this->surprise(at, 0, std::vector<double>(in.feels.begin(), in.feels.end()), z);
        for (int i = 0; i < FELT; ++i) o.push_back(has & 16 && mine(i) ? std::clamp(z[static_cast<size_t>(i)] / 5, -3.0f, 3.0f) : 0);
        for (int k = 0; k < 2; ++k)
        {
            if (has & 64 && !pulled.empty()) this->surprise(at, FELT + k * M, k ? gets : pulled, z); else z.assign(static_cast<size_t>(M), 0);
            for (float v : z) o.push_back(std::clamp(v / 5, -3.0f, 3.0f));
        }
        return o;
    }
    std::vector<float> School::knows(const std::vector<double> &x, int at, const std::vector<float> &in) const
    {
        std::vector<float> out(static_cast<size_t>(M + 2 * Whole::LIMBS), 0);
        if (!mind.first.empty()) { const auto a = mind.first.think(in); std::copy(a.begin(), a.end(), out.begin()); }
        else if (mind.answers.size() == static_cast<size_t>(T * M * (S + 1))) this->answer(x, at, out);
        return out;
    }
    void School::begins(Life &l, uint32_t seed, double seconds, bool easy) const
    {
        Whole &b = *m_body;
        l.r = std::mt19937{mixes(seed * 2U + 1U)};
        std::uniform_real_distribution<double> u{0, 1};
        l.at = m_round ? static_cast<int>(u(l.r) * T) % T : u(l.r) < 0.5 ? 0 : static_cast<int>(u(l.r) * (T - 2));
        l.most = static_cast<int>(seconds / Whole::TICK);
        b.rig().ground = [](double, double) { return 0.0; };
        b.returns(m_start[static_cast<size_t>(l.at)]), b.guide({}, m_set.held), b.within(m_set.held > 0);
        const double way = 6.28318530718 * u(l.r);
        for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{std::cos(way), 0, std::sin(way)} * (m_set.sway * (p.at.y / 13));
        l.o = b.rig().parts[0].at;
        l.flat = easy || (m_set.grounds & 126) == 0;
        if (!l.flat)
        {
            l.path = Path{mixes(seed + 77U), m_set.grounds, m_set.rough, 5 + 9 * u(l.r)};
            // In a turning world one comes to a curb from any side, so it may begin anywhere that is level
            if (m_set.turns > 0) { l.begins = 20 + 60 * u(l.r); for (int i = 0; i < 400 && !l.path.level(l.begins); ++i) l.begins += 1; l.world.round = 6.28318530718 * u(l.r); const Vec3 at = l.world.out(l.o); l.world.x = l.o.x - at.x, l.world.z = l.o.z - at.z; }
            l.h0 = l.path.high(l.begins);
            b.rig().ground = [this, &l](double x, double z) { const Vec3 v = l.world.out({x, 0, z}); return l.path.high((v.x - l.o.x) * m_wayX + (v.z - l.o.z) * m_wayZ + l.begins) - l.h0; };
        }
        b.feels(l.in);
        l.does.assign(static_cast<size_t>(M + 2 * Whole::LIMBS), 0);
    }
    // One thought: feels, says, does, and how good that was
    bool School::goes_on(Life &l, float tremble)
    {
        Whole &b = *m_body;
        std::uniform_real_distribution<double> u{0, 1};
        std::normal_distribution<float> g;
        double y = 1e9;
        for (const Rig::Corner &c : b.rig().feet) if (c.press > 0) { const Rig::Part &q = b.rig().parts[static_cast<size_t>(c.part)]; const Vec3 v = q.at + turned(q.turn, c.at - q.center); y = std::min(y, b.rig().ground(v.x, v.z)); }
        if (y < 1e8) l.floor += (y - l.floor) * 0.3;
        l.x = this->feels(b, l.at, l.floor);
        l.pulled = this->pulls(b);
        std::vector<double> gets = l.pulled;
        if (const size_t ins = l.before.size(); ins && mind.pulls.size() == ins * static_cast<size_t>(M))
            for (size_t j = 0; j < gets.size(); ++j) { const float *k = mind.pulls.data() + j * ins; double s = 0; for (size_t i = 0; i < ins; ++i) s += k[i] * l.before[i]; gets[j] -= s; }
        const std::vector<double> none;
        l.asked = this->heard(l.x, l.at, l.in, l.before.empty() ? none : l.pulled, gets);
        { std::vector<float> z; l.surprised = this->surprise(l.at, 0, std::vector<double>(l.in.feels.begin(), l.in.feels.end()), z)[0]; }
        l.right = this->knows(l.x, l.at, l.asked);
        l.adds.assign(static_cast<size_t>(M), 0);
        if (!mind.top.empty()) l.adds = mind.top.think(l.asked);
        if (tremble > 0) for (float &v : l.adds) v += tremble * g(l.r);
        l.does = l.right;
        if (l.held) // Led by who is learning, to see where that gets them. It is told what would have been right there
        {
            const std::vector<float> own = mind.pupil.think(l.asked);
            for (int m = 0; m < M; ++m) l.does[static_cast<size_t>(m)] = own[static_cast<size_t>(m)], l.adds[static_cast<size_t>(m)] = tremble * g(l.r);
        }
        double much = 0;
        for (int m = 0; m < M; ++m) { const float a = l.adds[static_cast<size_t>(m)]; l.does[static_cast<size_t>(m)] = std::clamp(l.does[static_cast<size_t>(m)] + a, -1.5F, 1.5F), much += a * a / M; }
        l.before = this->asks(l.x, l.pulled, l.does, l.at);
        std::array<double, 3> burnt{};
        for (const auto &j : b.rig().joints) burnt[0] -= j.worked, burnt[1] -= j.slowed, burnt[2] -= j.held;
        std::vector<Vec3> spins;
        for (const Rig::Part &p : b.rig().parts) spins.push_back(p.spin);
        b.act(l.does.data()), b.feels(l.in);
        for (const auto &j : b.rig().joints) burnt[0] += j.worked, burnt[1] += j.slowed, burnt[2] += j.held;
        const double each = 1 / (b.rig().mass() * 13.7 * 13.7 * Whole::TICK), costs = (burnt[0] / 0.25 + burnt[1] / 1.2 + 0.6 * burnt[2]) * each;
        l.watts += (burnt[0] + burnt[1]) * each;
        double off = 0, jolt = 0;
        for (int q = 0; q < 6; ++q) off += l.x[static_cast<size_t>(q)] * l.x[static_cast<size_t>(q)];
        for (size_t p = 0; p < static_cast<size_t>(P); ++p) { const Vec3 d = b.rig().parts[p].spin - spins[p]; jolt += dot(d, d) / P; }
        l.good = 1 - 0.6 * std::min(1.0, std::sqrt(off)) - 0.03 * std::min(9.0, jolt) - 0.05 * much - m_set.effort * std::min(2.0, costs / 20);
        const int next = this->after(l.at);
        const Vec3 h = b.rig().parts[0].at;
        l.fell = !(h.y >= m_high[static_cast<size_t>(next)] - 4 + std::min(b.rig().ground(h.x, h.z), l.floor + 0.5));
        if (m_set.turns > 0 && m_round)
        {
            if (l.n == l.goesFor) l.goesFor = l.n + 15 + static_cast<int>(135 * u(l.r)), l.want = u(l.r) < 0.25 ? 0 : (2 * u(l.r) - 1) * m_set.turns / 57.3;
            if (l.n > 10)
            {
                l.turning += (l.want - l.turning) * 0.15;
                const double by = l.turning * Whole::TICK;
                // All of physics is the same whichever way one looks, so nothing is pushed: his own speed now goes the wrong way for him
                const Vec3 was = l.world.out(h);
                const Quat q = about(Vec3{0, 1, 0}, -by);
                const auto round = [&](Vec3 v) { const Vec3 w = turned(q, Vec3{v.x - h.x, 0, v.z - h.z}); return Vec3{w.x + h.x, v.y, w.z + h.z}; };
                for (Rig::Part &p : b.rig().parts) p.at = round(p.at), p.oldAt = round(p.oldAt), p.turn = straight(q * p.turn), p.oldTurn = straight(q * p.oldTurn), p.speed = turned(q, p.speed), p.spin = turned(q, p.spin);
                for (auto *corners : {&b.rig().feet, &b.rig().rest}) for (Rig::Corner &c : *corners) c.out = round(c.out), c.hold = round(c.hold);
                for (Rig::Joint &j : b.rig().joints) j.did = turned(q, j.did);
                l.in.head = turned(q, l.in.head), l.in.trunk = turned(q, l.in.trunk);
                l.world.round += by;
                const Vec3 is = l.world.out(h);
                l.world.x += was.x - is.x, l.world.z += was.z - is.z;
            }
        }
        l.at = next, ++l.n;
        l.over = l.fell || l.n >= l.most || (!m_round && l.at >= T - 1);
        return !l.over;
    }
    int School::row(Kind kind) const
    {
        switch (kind)
        {
        case Balance: return 1 + S + M + S;
        case Expect: return 1 + FELT + M + S + 2 * M + 9 * (P - 1) + 1;
        case Copy: return this->inputs() + M;
        case Practise: return this->inputs() + M + 3;
        default: return 4;
        }
    }
    std::vector<float> School::lives(Kind kind, uint32_t seed)
    {
        std::vector<float> rows;
        const auto all = [&](const auto &v, size_t n) { for (size_t i = 0; i < n; ++i) rows.push_back(static_cast<float>(v[i])); };
        m_life.reset();
        Whole &b = *m_body;
        if (kind == Balance) // Small trials, from wherever in the motion: what comes of what?
        {
            Whole::ways().room = {};
            const auto was = m_set.grounds;
            std::mt19937 r{mixes(seed * 2U + 5U)};
            std::normal_distribution<double> n;
            const bool begun = mind.answers.size() == static_cast<size_t>(T * M * (S + 1)) && mind.first.empty();
            for (int bundle = 0; bundle < 8; ++bundle)
            {
                Life l;
                m_set.grounds = 1, this->begins(l, static_cast<uint32_t>(r()), 99, true), m_set.grounds = was;
                // Half of the time from where they really get to by themselves
                if (begun && m_round && bundle % 2) for (int j = static_cast<int>(r() % 90); j-- > 0;) { l.x = this->feels(b, l.at, 0), this->answer(l.x, l.at, l.does), b.act(l.does.data()), l.at = this->after(l.at); if (b.rig().parts[0].at.y < m_high[static_cast<size_t>(l.at)] - 3) break; }
                const double push = 0.5;
                for (Rig::Part &p : b.rig().parts) p.speed = p.speed + Vec3{n(r), n(r) * 0.3, n(r)} * (0.2 * push), p.spin = p.spin + Vec3{n(r), n(r), n(r)} * (0.4 * push);
                std::vector<double> e(static_cast<size_t>(M), 0);
                for (int j = 0; j < 12 && b.rig().parts[0].at.y >= m_high[static_cast<size_t>(l.at)] - 3.5 && (m_round || l.at < T - 1); ++j)
                {
                    const std::vector<double> x = this->feels(b, l.at, 0);
                    std::fill(l.does.begin(), l.does.end(), 0.0f);
                    if (begun) this->answer(x, l.at, l.does);
                    for (int m = 0; m < M; ++m) { double &q = e[static_cast<size_t>(m)]; q = 0.5 * q + 0.87 * n(r), l.does[static_cast<size_t>(m)] += static_cast<float>(0.1 * q); }
                    b.act(l.does.data());
                    const int next = this->after(l.at);
                    const std::vector<double> y = this->feels(b, next, 0);
                    double far = 0;
                    for (double q : y) far = std::max(far, std::abs(q));
                    if (!(far <= 1.5)) break;
                    rows.push_back(static_cast<float>(l.at)), all(x, x.size()), all(l.does, static_cast<size_t>(M));
                    for (size_t i = 0; i < y.size(); ++i) rows.push_back(static_cast<float>(y[i] - x[i]));
                    l.at = next;
                }
            }
            Whole::ways().room = m_set.room;
            return rows;
        }
        Life l;
        const bool easy = kind == Expect || (kind == Practise && seed % 8 == 0) || (kind == Copy && seed % 6 == 0);
        this->begins(l, seed, kind == Expect ? 10 : m_set.seconds, easy);
        if (kind == Copy) l.held = (mixes(seed) % 1000) / 1000.0 < m_set.lead && !mind.pupil.empty() && mind.pupil.mean.size(); // Some lives are led by who learns
        if (kind == Test) l.held = m_set.pupil && !mind.pupil.empty();
        const float much = kind == Practise ? static_cast<float>(m_set.tremble) : kind == Copy ? 0.03f : 0;
        const size_t I = static_cast<size_t>(this->inputs());
        for (bool on = true; on;)
        {
            const int at = l.at;
            const std::vector<double> before = l.before;
            on = this->goes_on(l, much);
            if (kind == Expect && l.n > 5 && !l.fell) { rows.push_back(static_cast<float>(at)); all(l.asked.data() + S + 9 * (P - 1), static_cast<size_t>(FELT)), all(l.pulled, static_cast<size_t>(M)), all(before, before.size()); }
            if (kind == Copy)
            {
                all(l.asked, I);
                std::vector<float> should = l.right; // Without the trembling
                if (!mind.top.empty()) { const auto a = mind.top.think(l.asked); for (size_t m = 0; m < a.size(); ++m) should[m] = std::clamp(should[m] + a[m], -1.5F, 1.5F); }
                all(should, static_cast<size_t>(M));
            }
            if (kind == Practise) all(l.asked, I), all(l.adds, static_cast<size_t>(M)), rows.push_back(static_cast<float>(l.good)), rows.push_back(l.fell ? 1 : 0), rows.push_back(on ? 0 : 1);
        }
        if (kind == Test) rows = {static_cast<float>(l.n * Whole::TICK), l.fell ? 1.0f : 0.0f, static_cast<float>(l.watts / l.n), static_cast<float>(l.most * Whole::TICK)};
        b.rig().ground = [](double, double) { return 0.0; }; // What it asked is gone
        return rows;
    }

    // --- learning -------------------------------------------------------------------------------------------------------------------------------
    void School::begins(Kind kind, uint32_t seed)
    {
        m_trainer = std::make_unique<Trainer>();
        Trainer &t = *m_trainer;
        t.goesOn = kind == Copy && (!mind.pupil.empty() || (m_set.parts && !mind.first.parts.empty()));
        t.r.seed(seed), t.rate = static_cast<float>(m_set.rate);
        const int I = this->inputs();
        if (kind == Practise)
        {
            if (mind.top.empty() && m_set.parts) mind.top.begins(I, this->plan(), m_set.parts, seed, true), t.young = true;
            if (mind.top.empty()) mind.top.begins({I, m_set.wide, m_set.deep, M}, seed, true), t.young = true;
            if (!mind.top.parts.empty()) mind.top.wakes(m_set.parts);
            mind.top.hears(I);
            t.values.begins({I, m_set.wide, m_set.deep, 1}, seed + 1, true);
        }
        if (kind == Copy && m_set.parts)
        {
            const std::vector<Nerves::Part> want = this->plan();
            // What was practised on top is taken in by the one who has it on top: they go on from what they are, and don't begin anew
            if (mind.pupil.empty() && !mind.first.parts.empty()) mind.pupil = mind.first;
            bool same = mind.pupil.parts.size() == want.size();
            for (size_t p = 0; same && p < want.size(); ++p) same = mind.pupil.parts[p].neurons == want[p].neurons && mind.pupil.parts[p].says == want[p].says && mind.pupil.parts[p].senses == want[p].senses;
            if (!same) mind.pupil.begins(I, want, m_set.parts, seed, false), t.young = true;
            mind.pupil.wakes(m_set.parts);
        }
        else if (kind == Copy && (!mind.pupil.parts.empty() || mind.pupil.empty() || mind.pupil.sizes != std::vector<int>{I, m_set.wide, m_set.deep, M})) mind.pupil = {}, mind.pupil.begins({I, m_set.wide, m_set.deep, M}, seed, false), t.young = true;
    }
    void School::graduates() { if (!mind.pupil.empty()) mind.first = std::move(mind.pupil), mind.pupil = {}, mind.top = {}, mind.answers.clear(); }
    void School::hears(Kind kind, const float *rows, size_t many)
    {
        (void)kind;
        if (!m_trainer) return;
        m_trainer->rows.insert(m_trainer->rows.end(), rows, rows + many);
    }
    namespace
    {
        void getsUsed(Nerves &n, const std::vector<float> &rows, size_t width, size_t count, double least) // To how what it hears usually is
        {
            const size_t I = static_cast<size_t>(n.sizes[0]);
            std::vector<double> sum(I, 0), square(I, 0);
            for (size_t r = 0; r < count; ++r) for (size_t i = 0; i < I; ++i) { const double v = rows[r * width + i]; sum[i] += v, square[i] += v * v; }
            n.mean.resize(I), n.wide.resize(I);
            for (size_t i = 0; i < I; ++i) { const double m = sum[i] / static_cast<double>(count); n.mean[i] = static_cast<float>(m), n.wide[i] = static_cast<float>(std::max(least, std::sqrt(std::max(0.0, square[i] / static_cast<double>(count) - m * m)))); }
        }
    }
    std::string School::learns(Kind kind)
    {
        if (!m_trainer) return "nothing begun";
        Trainer &t = *m_trainer;
        const size_t W = static_cast<size_t>(this->row(kind)), count = t.rows.size() / W;
        std::ostringstream said;
        if (kind == Test)
        {
            double lasts = 0, watts = 0;
            int falls = 0;
            for (size_t r = 0; r < count; ++r) lasts += t.rows[r * W], falls += t.rows[r * W + 1] > 0, watts += t.rows[r * W + 2] * t.rows[r * W];
            said << "lives " << count << " falls " << falls << " every " << lasts / std::max(1, falls) << " watts " << watts / std::max(1e-9, lasts);
            t.rows.clear();
            return said.str();
        }
        if (count < 40) return "too little to learn from";
        const size_t I = static_cast<size_t>(this->inputs()), O = static_cast<size_t>(M);
        if (kind == Balance)
        {
            const int Z = S + M + 1, N = S + 1;
            if (t.zz.empty()) t.zz.assign(static_cast<size_t>(T), Table{Z, Z}), t.zy.assign(static_cast<size_t>(T), Table{Z, S});
            for (auto *a : {&t.zz, &t.zy}) for (Table &q : *a) for (double &x : q.v) x *= 0.4; // What was seen before counts for less
            std::vector<double> z(static_cast<size_t>(Z));
            for (size_t r = 0; r < count; ++r)
            {
                const float *q = &t.rows[r * W];
                const int at = std::clamp(static_cast<int>(q[0]), 0, T - 1);
                for (int i = 0; i < S + M; ++i) z[static_cast<size_t>(i)] = q[1 + i];
                z.back() = 1;
                Table &A = t.zz[static_cast<size_t>(at)], &B = t.zy[static_cast<size_t>(at)];
                const float *d = q + 1 + S + M;
                for (int a = 0; a < Z; ++a) { const double w = z[static_cast<size_t>(a)]; if (w == 0) continue; double *__restrict p = A[a], *__restrict o = B[a]; for (int c = 0; c < Z; ++c) p[c] += w * z[static_cast<size_t>(c)]; for (int c = 0; c < S; ++c) o[c] += w * d[c]; }
            }
            t.rows.clear();
            std::vector<Table> line(static_cast<size_t>(T));
            for (int k = 0; k < T; ++k)
            {
                Table A = t.zz[static_cast<size_t>(k)], B = t.zy[static_cast<size_t>(k)]; // The moments beside it are much like it
                for (int o : {this->after(k), m_round ? (k + T - 1) % T : std::max(0, k - 1)}) { for (size_t i = 0; i < A.v.size(); ++i) A.v[i] += 0.3 * t.zz[static_cast<size_t>(o)].v[i]; for (size_t i = 0; i < B.v.size(); ++i) B.v[i] += 0.3 * t.zy[static_cast<size_t>(o)].v[i]; }
                for (int i = 0; i < Z; ++i) A[i][i] += 1e-5 * A[Z - 1][Z - 1] + 1e-9;
                Table f = tipped(solved(A, B));
                for (int i = 0; i < S; ++i) f[i][i] += 1;
                line[static_cast<size_t>(k)] = std::move(f);
            }
            // What matters: hips over feet, upright, how fast, and a little that joints are as they were. And calm: muscles, joints and the head don't jolt
            const int joints = 6 * (P - 1);
            const auto matters = [&](int i) { return i < 3 ? 10.0 : i < 6 ? 10.0 : i < 9 ? 4.0 : i < 12 ? 2.0 : i < 12 + joints ? ((i - 12) % 6 < 3 ? 0.3 : 0.03) : 0.02; };
            constexpr double COSTS = 0.05, CALM = 2, JOLTS = 2, HEAD = 1, STILL = 2;
            int headed = 0;
            for (int p = 0; p < P; ++p) if (m_body->name(static_cast<size_t>(p)) == "head") headed = p;
            const auto above = [&](int p) { return static_cast<int>(m_body->rig().joints[static_cast<size_t>(p)].above); };
            const auto dear = [&](int m) { const std::string &n = m_body->name(static_cast<size_t>(m / 3 + 1)); return n.starts_with("upperarm") || n.starts_with("forearm") || n.starts_with("hand") ? 1.0 : 1.0; };
            Table p{N, N};
            for (int i = 0; i < S; ++i) p[i][i] = matters(i) * (m_round || i >= 12 ? 1 : 10);
            std::vector<float> K(static_cast<size_t>(T * M * (S + 1)), 0);
            for (int k = m_round ? T * 4 : T - 1; k-- > 0;) // From far ahead back to now
            {
                const int at = m_round ? k % T : std::min(k, T - 2);
                const Table &f = line[static_cast<size_t>(at)];
                Table a{N, N}, b{N, M};
                for (int i = 0; i < S; ++i) std::copy_n(f[i], S, a[i]), std::copy_n(f[i] + S, M, b[i]), a[i][S] = f[i][Z - 1];
                a[S][S] = 0.98;
                const Table bt = tipped(b), pa = times(p, a), pb = times(p, b);
                Table g = times(bt, pb), h = times(bt, pa);
                for (int i = 0; i < M; ++i) g[i][i] += COSTS * dear(i);
                Table ja{2 * M + 6, N}, jb{2 * M + 6, M};
                const auto add = [&](int row, int of, double much, bool change) { for (int j = 0; j < N; ++j) ja[row][j] += much * (a[of][j] - (change && j == of ? 1 : 0)); for (int j = 0; j < M; ++j) jb[row][j] += much * b[of][j]; };
                for (int m = 0; m < M; ++m) add(m, 12 + joints + m, CALM, true), add(M + m, 12 + m / 3 * 6 + 3 + m % 3, JOLTS, true);
                const Rig &now = m_start[static_cast<size_t>(at)].rig, &next = m_start[static_cast<size_t>(this->after(at))].rig;
                for (int x = 0; x < 3; ++x)
                {
                    add(2 * M + x, 3 + x, HEAD, false), add(2 * M + 3 + x, 9 + x, HEAD * STILL, true);
                    for (int q = headed; q > 0; q = above(q)) for (int c = 0; c < 3; ++c)
                    {
                        const Vec3 way = turned(now.parts[static_cast<size_t>(above(q))].turn, {c == 0 ? 1.0 : 0, c == 1 ? 1.0 : 0, c == 2 ? 1.0 : 0});
                        const double much = x == 0 ? way.x : x == 1 ? way.y : way.z;
                        add(2 * M + x, 12 + 6 * (q - 1) + c, HEAD * much, false), add(2 * M + 3 + x, 12 + 6 * (q - 1) + 3 + c, HEAD * STILL * much, true);
                    }
                    const Vec3 did = next.parts[static_cast<size_t>(headed)].spin - now.parts[static_cast<size_t>(headed)].spin;
                    ja[2 * M + 3 + x][S] += HEAD * STILL * 0.1 * (x == 0 ? did.x : x == 1 ? did.y : did.z);
                }
                const Table jt = tipped(jb);
                adds(g, times(jt, jb)), adds(h, times(jt, ja));
                Table k_ = solved(g, h);
                for (double &x : k_.v) x = -x;
                Table n1 = times(tipped(a), pa);
                adds(n1, times(tipped(ja), ja));
                const Table n2 = times(tipped(h), k_);
                for (int i = 0; i < N; ++i) for (int j = 0; j <= i; ++j) p[i][j] = p[j][i] = (n1[i][j] + n1[j][i] + n2[i][j] + n2[j][i]) / 2 + (i == j && i < S ? matters(i) : 0);
                if (k < (m_round ? T : T - 1)) for (size_t i = 0; i < k_.v.size(); ++i) K[static_cast<size_t>(k) * k_.v.size() + i] = static_cast<float>(k_.v[i]);
            }
            for (float v : K) if (!std::isfinite(v)) return "it came to nothing";
            mind.answers = std::move(K), mind.moments = T, ++t.rounds;
            said << "moments " << count << " rounds " << t.rounds;
            return said.str();
        }
        if (kind == Expect)
        {
            const size_t all = static_cast<size_t>(FELT + 2 * M), ins = W - 1 - static_cast<size_t>(FELT + M);
            // What muscles give for what they are asked, as a straight line
            Table C{static_cast<int>(ins), static_cast<int>(ins)}, D{static_cast<int>(ins), M};
            for (size_t r = 0; r < count; ++r)
            {
                const float *y = &t.rows[r * W + 1 + FELT], *x = y + M;
                for (size_t i = 0; i < ins; ++i) { const double v = x[i]; if (v == 0) continue; double *__restrict p = C[static_cast<int>(i)], *__restrict q = D[static_cast<int>(i)]; for (size_t j = 0; j < ins; ++j) p[j] += v * x[j]; for (int o = 0; o < M; ++o) q[o] += v * y[o]; }
            }
            for (size_t i = 0; i < ins; ++i) C[static_cast<int>(i)][i] += 1e-4 * static_cast<double>(count);
            const Table A = solved(C, D);
            mind.pulls.assign(ins * O, 0);
            for (size_t o = 0; o < O; ++o) for (size_t i = 0; i < ins; ++i) mind.pulls[o * ins + i] = static_cast<float>(A[static_cast<int>(i)][o]);
            std::vector<double> sum(all * static_cast<size_t>(T), 0), square(sum.size(), 0), many(static_cast<size_t>(T), 0);
            for (size_t r = 0; r < count; ++r)
            {
                const float *q = &t.rows[r * W], *pulled = q + 1 + FELT, *x = pulled + M;
                const auto at = static_cast<size_t>(std::clamp(static_cast<int>(q[0]), 0, T - 1));
                ++many[at];
                const auto adds_ = [&](size_t i, double v) { sum[at * all + i] += v, square[at * all + i] += v * v; };
                for (int i = 0; i < FELT; ++i) adds_(static_cast<size_t>(i), q[1 + i]);
                for (size_t o = 0; o < O; ++o) { double s = pulled[o]; adds_(static_cast<size_t>(FELT) + o, s); const float *k = &mind.pulls[o * ins]; for (size_t i = 0; i < ins; ++i) s -= k[i] * x[i]; adds_(static_cast<size_t>(FELT + M) + o, s); }
            }
            mind.usual.assign(2 * all * static_cast<size_t>(T), 0);
            for (size_t k = 0; k < static_cast<size_t>(T); ++k)
            {
                size_t from = k; // A moment that nobody got to is as the last that somebody did
                while (many[from] < 2 && from > 0) --from;
                if (many[from] < 2) continue;
                for (size_t i = 0; i < all; ++i) { const double m = sum[from * all + i] / many[from]; mind.usual[2 * all * k + i] = static_cast<float>(m), mind.usual[2 * all * k + all + i] = static_cast<float>(std::sqrt(std::max(0.0, square[from * all + i] / many[from] - m * m))); }
            }
            t.rows.clear();
            said << "moments " << count;
            return said.str();
        }
        if (kind == Copy)
        {
            Nerves &n = mind.pupil;
            if (t.young) getsUsed(n, t.rows, W, count, 0.01), t.young = false; // What differs little can still mean a lot
            constexpr int SOME = 1024;
            std::vector<float> x(SOME * I), g;
            std::vector<float> d(SOME * O);
            Layers a;
            double off = 0, whole = 0;
            const int steps = 200;
            for (int s = 0; s < steps; ++s)
            {
                for (int r = 0; r < SOME; ++r) { const float *q = &t.rows[(t.r() % count) * W]; for (size_t i = 0; i < I; ++i) x[static_cast<size_t>(r) * I + i] = (q[i] - n.mean[i]) / n.wide[i]; for (size_t o = 0; o < O; ++o) d[static_cast<size_t>(r) * O + o] = q[I + o]; }
                forward(n, x.data(), SOME, a);
                std::vector<float> e(d.size());
                // Being off by a little when all is nearly well matters as much as being off by a lot when it isn't
                for (size_t k = 0; k < SOME; ++k)
                {
                    float much = 0;
                    for (size_t o = 0; o < O; ++o) much += d[k * O + o] * d[k * O + o] / static_cast<float>(O);
                    const float counts = 0.02f / (0.005f + much);
                    for (size_t i = k * O; i < (k + 1) * O; ++i) { const float v = a.back()[i] - d[i]; if (s >= steps - 40) off += counts * v * v, whole += counts * d[i] * d[i]; e[i] = 2 * counts * v / static_cast<float>(e.size()); }
                }
                backward(n, a, std::move(e), SOME, g);
                ++t.steps;
                t.forActs(n.weights, g, static_cast<float>((t.goesOn ? 5e-4 : 2e-3) / (1 + static_cast<double>(t.steps) / 2500)), 0);
            }
            said << "steps " << t.steps << " off " << std::sqrt(off / std::max(1e-12, whole)) << " moments " << count;
            return said.str();
        }
        // Practise: whatever went better than they thought is done more often (PPO)
        Nerves &n = mind.top, &v = t.values;
        if (t.young) getsUsed(n, t.rows, W, count, 0.05), t.young = false;
        v.mean = n.mean, v.wide = n.wide;
        std::vector<float> x(count * I), act(count * O), good(count), fell(count), last(count);
        for (size_t r = 0; r < count; ++r) { const float *q = &t.rows[r * W]; for (size_t i = 0; i < I; ++i) x[r * I + i] = (q[i] - n.mean[i]) / n.wide[i]; std::copy_n(q + I, O, &act[r * O]); good[r] = q[I + O], fell[r] = q[I + O + 1], last[r] = q[I + O + 2]; }
        t.rows.clear();
        std::vector<float> held = x;
        for (float &q : held) q = std::clamp(q, -6.0f, 6.0f);
        const float S2 = static_cast<float>(2 * m_set.tremble * m_set.tremble), G = static_cast<float>(m_set.ahead), LAM = 0.95f;
        constexpr int SOME = 1024, FEW = 256; // A phone sees less at once, so it learns from fewer at a time
        Layers a;
        std::vector<float> thought(count), was(count * O), chance(count), adv(count), back_(count);
        for (size_t f = 0; f < count; f += SOME)
        {
            const int rows = static_cast<int>(std::min<size_t>(SOME, count - f));
            forward(v, &held[f * I], rows, a);
            for (int r = 0; r < rows; ++r) thought[f + static_cast<size_t>(r)] = a.back()[static_cast<size_t>(r)] * 10;
            forward(n, &x[f * I], rows, a), std::copy(a.back().begin(), a.back().end(), &was[f * O]);
        }
        const auto likely = [&](const float *say, const float *did) { float s = 0; for (size_t o = 0; o < O; ++o) s -= (did[o] - say[o]) * (did[o] - say[o]); return s / S2; };
        for (size_t r = 0; r < count; ++r) chance[r] = likely(&was[r * O], &act[r * O]);
        float g_ = 0;
        for (size_t r = count; r-- > 0;)
        {
            const bool end = last[r] > 0 || r + 1 == count;
            const float next = fell[r] > 0 ? 0 : end ? thought[r] : thought[r + 1];
            if (end) g_ = 0;
            const float de = good[r] + G * next - thought[r];
            g_ = de + G * LAM * g_, adv[r] = g_, back_[r] = (g_ + thought[r]) / 10;
        }
        { double m = 0, s = 0; for (float q : adv) m += q; m /= static_cast<double>(count); for (float q : adv) s += (q - m) * (q - m); s = std::sqrt(s / static_cast<double>(count)) + 1e-6; for (float &q : adv) q = static_cast<float>((q - m) / s); }
        std::vector<size_t> order(count);
        for (size_t i = 0; i < count; ++i) order[i] = i;
        bool stop = false;
        double kl = 0;
        std::vector<float> some, g, d;
        for (int e = 0; e < (t.round == 0 ? 16 : 6); ++e)
        {
            std::shuffle(order.begin(), order.end(), t.r);
            for (size_t f = 0; f + 64 <= count; f += FEW)
            {
                const int rows = static_cast<int>(std::min<size_t>(FEW, count - f));
                some.resize(static_cast<size_t>(rows) * I);
                for (int r = 0; r < rows; ++r) std::copy_n(&held[order[f + static_cast<size_t>(r)] * I], I, &some[static_cast<size_t>(r) * I]);
                forward(v, some.data(), rows, a);
                d.resize(static_cast<size_t>(rows));
                for (int r = 0; r < rows; ++r) d[static_cast<size_t>(r)] = 2 * (a.back()[static_cast<size_t>(r)] - back_[order[f + static_cast<size_t>(r)]]) / static_cast<float>(rows);
                backward(v, a, d, rows, g), t.forValues(v.weights, g, 1e-3f, 0);
                if (t.round < 1 || stop) continue;
                for (int r = 0; r < rows; ++r) std::copy_n(&x[order[f + static_cast<size_t>(r)] * I], I, &some[static_cast<size_t>(r) * I]);
                forward(n, some.data(), rows, a);
                d.assign(static_cast<size_t>(rows) * O, 0);
                for (int r = 0; r < rows; ++r)
                {
                    const size_t k = order[f + static_cast<size_t>(r)];
                    const float *say = &a.back()[static_cast<size_t>(r) * O], *did = &act[k * O];
                    const float q = std::exp(std::clamp(likely(say, did) - chance[k], -5.0f, 5.0f));
                    if ((adv[k] > 0 && q > 1.2f) || (adv[k] < 0 && q < 0.8f)) continue;
                    for (size_t o = 0; o < O; ++o) d[static_cast<size_t>(r) * O + o] = -adv[k] * q * 2 * (did[o] - say[o]) / S2 / static_cast<float>(rows);
                }
                backward(n, a, d, rows, g), t.forActs(n.weights, g, t.rate, 1);
            }
            double sum = 0;
            for (size_t f = 0; f < count; f += SOME) { const int rows = static_cast<int>(std::min<size_t>(SOME, count - f)); forward(n, &x[f * I], rows, a); for (size_t i = 0; i < a.back().size(); ++i) { const double q = a.back()[i] - was[f * O + i]; sum += q * q; } }
            kl = sum / static_cast<double>(count) / S2;
            if (kl > 0.03) stop = true;
        }
        if (t.round > 2) t.rate = std::clamp(t.rate * (kl > 0.12 ? 0.9f : 1.05f), static_cast<float>(m_set.rate) / 30, static_cast<float>(m_set.rate));
        ++t.round;
        double lives = 0, falls = 0, mean = 0, says = 0;
        for (size_t r = 0; r < count; ++r) lives += last[r] > 0, falls += fell[r] > 0, mean += good[r];
        for (float q : was) says += q * q;
        said << "round " << t.round << " stays " << 100 * (1 - falls / std::max(1.0, lives)) << " every " << static_cast<double>(count) * Whole::TICK / std::max(1.0, falls) << " good " << mean / static_cast<double>(count) << " adds " << std::sqrt(says / static_cast<double>(was.size())) << " moments " << count;
        return said.str();
    }
    std::vector<float> School::picture(double ghost) const
    {
        const Puppet &who = *m_who;
        const double half = who.pieces().empty() ? 0 : static_cast<double>(who.pieces()[0].size()) / 2;
        std::vector<float> out;
        for (const Rig::Pose &p : m_body->drawn(half, who.low())) for (double v : {p.at.x, p.at.y, p.at.z, p.turn.w, p.turn.x, p.turn.y, p.turn.z}) out.push_back(static_cast<float>(v));
        if (ghost < 1000) for (const Rig::Pose &p : m_body->ghost(half, who.low(), ghost)) for (double v : {p.at.x, p.at.y, p.at.z, p.turn.w, p.turn.x, p.turn.y, p.turn.z}) out.push_back(static_cast<float>(v));
        const Rig &r = m_body->rig();
        const Vec3 h = r.parts[0].at;
        const double k = m_body->scale(), under = r.ground(h.x, h.z);
        for (int z = 0; z < GROUND; ++z) for (int x = 0; x < GROUND; ++x)
        {
            const double gx = h.x + ((x + 0.5) / GROUND - 0.5) * ACROSS * k, gz = h.z + ((z + 0.5) / GROUND - 0.5) * ACROSS * k;
            const Vec3 w = m_life ? m_life->world.out({gx, 0, gz}) : Vec3{gx, 0, gz};
            out.push_back(static_cast<float>((r.ground(gx, gz) - under) / k));
            out.push_back(static_cast<float>((static_cast<int>(std::floor(w.x / 6)) + static_cast<int>(std::floor(w.z / 6))) & 1));
        }
        return out;
    }
    void School::shows(int thoughts)
    {
        for (int i = 0; i < thoughts; ++i)
        {
            if (!m_life || m_life->over)
            {
                if (m_life && m_life->fell) ++seen.falls;
                m_life = std::make_unique<Life>();
                static uint32_t some = 99;
                this->begins(*m_life, ++some, 1e6, false), seen.lasted = seen.far = 0;
            }
            this->goes_on(*m_life, 0);
            seen.lasted += Whole::TICK, seen.surprise = m_life->surprised;
        }
    }
}
