// Ways that are only played: the recording moves the body, and how it lies in every tenth of a second is written down as somewhere to begin.
// For what the search can't do yet, such as jumps to the end.   ./play_whole <list> <folder for .plan files>
#include "lessons.hpp"
#include <cstdio>
int main(int, char **args)
{
    const Puppet who = Puppet::whole(3);
    for (const Lesson &l : lessonsOf(args[1]))
    {
        Whole w{who, l.motion};
        w.place(0, 0, 0, 0), w.guide({0.5, 0.5, 0.5, 0.5, 0.5}, 0.5);
        constexpr int WINDOW = 3;
        const int many = static_cast<int>(w.seconds() / Whole::TICK / WINDOW);
        std::vector<std::vector<float>> states{w.state()};
        const std::vector<float> nothing(static_cast<size_t>(w.muscles() + Whole::LIMBS), 0);
        double off = 0;
        for (int i = 0; i < many; ++i) { for (int k = 0; k < WINDOW; ++k) w.act(nothing.data()), off = std::max(off, w.off()); states.push_back(w.state()); }
        const int32_t head[4]{many, WINDOW, w.muscles(), static_cast<int32_t>(states[0].size())};
        std::ofstream out{std::string{args[2]} + "/" + l.name + ".plan", std::ios::binary};
        out.write(reinterpret_cast<const char *>(head), 16);
        for (const auto &s : states) out.write(reinterpret_cast<const char *>(s.data()), static_cast<std::streamsize>(4 * s.size()));
        for (int i = 0; i < many; ++i) out.write(reinterpret_cast<const char *>(nothing.data()), 4 * w.muscles());
        std::printf("PLAYED %s: %.1f s, %.2f off at most\n", l.name.c_str(), many * WINDOW * Whole::TICK, off);
    }
}
