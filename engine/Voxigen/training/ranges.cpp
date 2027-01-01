#include "VoxWhole.hpp"
#include "lessons.hpp"
#include <map>
#include <cmath>
using namespace voxigen;
// How differently people do the same: each list has one walk of somebody. For each joint, the spread over people of how it is bent on average in a stride's time. ./ranges <lists...>
int main(int c, char **a)
{
    const Puppet who = Puppet::whole(3);
    std::vector<std::vector<double>> mean;
    std::vector<std::string> names;
    for (int i = 1; i < c; ++i)
    {
        const Lesson l = lessonsOf(a[i])[0];
        Whole b{who, l.motion};
        if (names.empty()) for (size_t p = 1; p < b.rig().parts.size(); ++p) names.push_back(b.name(p));
        std::vector<double> m;
        int n = 0;
        for (double t = l.motion.seconds * 0.3; t < l.motion.seconds * 0.7; t += 1 / 30.0, ++n) { const auto s = b.shape(t); m.resize(s.size(), 0); for (size_t q = 0; q < s.size(); ++q) m[q] += s[q]; }
        for (double &v : m) v /= n;
        mean.push_back(m);
    }
    std::printf("%zu walks, %zu numbers each, %zu joints\n", mean.size(), mean[0].size(), names.size());
    for (size_t p = 0; p < names.size() && 3 * p + 2 < mean[0].size(); ++p)
    {
        double sum = 0;
        for (size_t d = 0; d < 3; ++d) { double s = 0, q = 0; for (const auto &m : mean) s += m[3 * p + d], q += m[3 * p + d] * m[3 * p + d]; s /= mean.size(); sum += q / mean.size() - s * s; }
        std::printf("%s %.1f\n", names[p].c_str(), std::sqrt(sum / 3) * 57.3);
    }
}
