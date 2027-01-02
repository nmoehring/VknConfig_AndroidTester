#include "VoxSchool.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <thread>
#include <atomic>
#include <mutex>
using namespace voxigen;
// What the app does, here: several bodies practise, one learns.    ./learns_whole <motion.txt> <mind to begin with or none> <mind to write> <step: kind rounds lives words...> ...
// A step is one argument, as "practise 20 60 turns 20 grounds 64"
int main(int count, char **args)
{
    std::ifstream in{args[1]};
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    const Motion motion = Motion::read(text);
    const int hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    std::vector<std::unique_ptr<School>> all;
    for (int i = 0; i < hands; ++i) all.push_back(std::make_unique<School>(motion));
    School &one = *all[0];
    if (std::string{args[2]} != "none") { std::ifstream f{args[2], std::ios::binary}; const std::vector<char> b{std::istreambuf_iterator<char>(f), {}}; if (b.size() > 8) one.mind = Mind::read(reinterpret_cast<const uint8_t *>(b.data()), b.size()); }
    for (const Nerves *n : {&one.mind.first, &one.mind.top, &one.mind.pupil}) if (!n->empty() && (n->sizes[0] > one.inputs() || n->sizes.back() != one.muscles())) { std::puts("that mind is for another body"); return 1; }
    uint32_t seed = static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto t0 = std::chrono::steady_clock::now();
    const auto now = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    for (int a = 4; a < count; ++a)
    {
        std::istringstream w{args[a]};
        std::string kind, rest;
        int rounds = 1, lives = 60;
        w >> kind >> rounds >> lives, std::getline(w, rest);
        const auto k = kind == "balance" ? School::Balance : kind == "expect" ? School::Expect : kind == "copy" ? School::Copy : kind == "practise" ? School::Practise : School::Test;
        for (auto &s : all) s->set(School::Settings::read(rest));
        std::printf("%s%s\n", kind.c_str(), rest.c_str());
        one.begins(k, 1);
        double best = 0;
        Mind kept;
        for (int r = 0; r < rounds; ++r)
        {
            for (auto &s : all) if (s.get() != &one) s->mind = one.mind;
            std::atomic<int> next{0};
            std::mutex own;
            std::vector<std::thread> crew;
            const double began = now();
            std::vector<std::vector<float>> got(static_cast<size_t>(lives));
            for (auto &s : all) crew.emplace_back([&, s = s.get()] { for (int i; (i = next++) < lives;) got[static_cast<size_t>(i)] = s->lives(k, seed + static_cast<uint32_t>(i)); });
            for (auto &c : crew) c.join();
            seed += static_cast<uint32_t>(lives);
            for (const auto &g : got) one.hears(k, g.data(), g.size());
            const double lived = now();
            const std::string said = one.learns(k);
            if (k == School::Balance) // How it does after each round, as the last isn't always the best
            {
                for (auto &s : all) if (s.get() != &one) s->mind = one.mind;
                std::atomic<int> n{0};
                std::vector<std::vector<float>> how(40);
                std::vector<std::thread> crew_;
                for (auto &s : all) crew_.emplace_back([&, s = s.get()] { s->set(School::Settings::read("seconds 30 " + rest)); for (int i; (i = n++) < 40;) how[static_cast<size_t>(i)] = s->lives(School::Test, 777000u + static_cast<uint32_t>(i)); s->set(School::Settings::read(rest)); });
                for (auto &c : crew_) c.join();
                double lasts = 0, falls = 0;
                for (const auto &h : how) lasts += h[0], falls += h[1];
                const double every = lasts / std::max(1.0, falls);
                { double h_ = 0; for (float v : one.mind.answers) h_ += v * v; std::printf("  after round %d a fall every %.1f s, %.0f falls, answers %.3f\n", r + 1, every, falls, h_); }
                if (every > best) best = every, kept = one.mind;
                if (r + 1 == rounds && !kept.answers.empty()) one.mind = kept;
            }
            if (k != School::Practise || r % 5 == 4 || r == 0) std::printf("  %4.0f s: %s (lived %.1f s, learned %.1f s)\n", now(), said.c_str(), lived - began, now() - lived), std::fflush(stdout);
        }
        if (k == School::Copy && !one.settings().keeps) one.graduates();
        const auto b = one.mind.write();
        std::ofstream f{args[3], std::ios::binary};
        f.write(reinterpret_cast<const char *>(b.data()), static_cast<std::streamsize>(b.size()));
    }
}
