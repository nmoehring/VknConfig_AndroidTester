// What he feels of his muscles: how hard each pulls, and whether that is what he should get for what he just asked. Both next to how it usually is in that moment
#pragma once
#include "known.hpp"
#include "VoxStores.hpp"
struct Range // A low and a high for everything that is felt, in every moment
{
    std::vector<std::vector<double>> sum, square;
    std::vector<double> many;
    double least; // Nobody notices less than that
    double heard{1}; // As loud as it only gets once a minute while all is well
    void learns(size_t m, const std::vector<double> &x)
    {
        if (m >= many.size()) sum.resize(m + 1), square.resize(m + 1), many.resize(m + 1, 0);
        if (sum[m].empty()) sum[m].assign(x.size(), 0), square[m].assign(x.size(), 0);
        for (size_t i = 0; i < x.size(); ++i) sum[m][i] += x[i], square[m][i] += x[i] * x[i];
        ++many[m];
    }
    double surprise(int at, const std::vector<double> &x, std::vector<double> *which = nullptr) const
    {
        double best = 1e30;
        const int T = static_cast<int>(many.size());
        for (int o = -1; o < 2; ++o)
        {
            const auto m = static_cast<size_t>((at + o + T) % T);
            if (many[m] < 2) continue;
            double s = 0;
            std::vector<double> z(x.size());
            for (size_t i = 0; i < x.size(); ++i) { const double a = sum[m][i] / many[m]; z[i] = (x[i] - a) / (std::sqrt(std::max(0.0, square[m][i] / many[m] - a * a)) + least), s += std::min(z[i] * z[i], 400.0); }
            if (s < best) { best = s; if (which) *which = z; }
        }
        return std::sqrt(best / static_cast<double>(x.size()));
    }
};

struct Muscles
{
    Range pulls{{}, {}, {}, 0.02}, asked{{}, {}, {}, 0.02};
    std::vector<double> A; // What he gets from what he asks: a straight line, found by feels_whole
    size_t ins = 0;
    Stores can;
    double unit{0};
    void knows(Whole &b) { can = {}; for (size_t p = 1; p < b.rig().parts.size(); ++p) can.add(b.name(p)); unit = 60 / (b.rig().mass() * 13.7 * 13.7); }
    std::vector<double> feels(Whole &b) const
    {
        std::vector<double> f;
        for (size_t p = 1; p < b.rig().parts.size(); ++p) { const Vec3 v = turned(back(b.rig().parts[p].turn), b.rig().joints[p].did) * (unit / can[p - 1].most); for (double w : {v.x, v.y, v.z}) f.push_back(w); }
        return f;
    }
    // What he asked, to be held next to the following moment
    static std::vector<double> asks(const Known &k, const std::vector<double> &x, const std::vector<double> &pulls, const std::vector<float> &does, int at)
    {
        std::vector<double> q = x;
        q.insert(q.end(), pulls.begin(), pulls.end()), q.insert(q.end(), does.begin(), does.begin() + k.M);
        for (float v : k.print[static_cast<size_t>(at)]) q.push_back(v);
        q.push_back(1);
        return q;
    }
    std::vector<double> gets(std::vector<double> f, const std::vector<double> &before) const
    {
        if (!A.empty() && before.size() == ins) for (size_t j = 0; j < f.size(); ++j) for (size_t i = 0; i < ins; ++i) f[j] -= A[j * ins + i] * before[i];
        return f;
    }
    void all(auto &&does)
    {
        size_t T = pulls.many.size(), n = T ? pulls.sum[0].size() : 0;
        does(ins), does(T), does(n), A.resize(ins * n);
        for (double &v : A) does(v);
        for (Range *r : {&pulls, &asked}) { r->sum.resize(T), r->square.resize(T), r->many.resize(T); for (size_t m = 0; m < T; ++m) { does(r->many[m]), r->sum[m].resize(n), r->square[m].resize(n); for (double &v : r->sum[m]) does(v); for (double &v : r->square[m]) does(v); } }
    }
    void writes(const char *to) { std::ofstream f{to, std::ios::binary}; all([&](auto &v) { f.write(reinterpret_cast<const char *>(&v), sizeof v); }); }
    bool reads(const char *from) { std::ifstream f{from, std::ios::binary}; if (!f) return false; all([&](auto &v) { f.read(reinterpret_cast<char *>(&v), sizeof v); }); return f.good(); }
};
