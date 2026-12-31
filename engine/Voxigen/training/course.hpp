#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

/// Ground that goes on for ever and is never the same twice: level, steps down and up, downhill, uphill and bumps, one after another as chance has it
class Course
{
public:
    explicit Course(uint32_t seed) : m_seed{seed} {}
    double high(double d)
    {
        if (d <= 0) return 0;
        while (m_ends < d) this->goes_on();
        const auto at = std::upper_bound(m_blocks.begin(), m_blocks.end(), d, [](double v, const Block &b) { return v < b.from; }) - 1;
        const double u = d - at->from;
        switch (at->kind)
        {
        case 1: return at->low - (u > 2 ? at->much * 0.95 : 0);
        case 2: return at->low + (u > 2 ? at->much * 0.5 : 0);
        case 3: return at->low - u * 0.12 * at->much;
        case 4: return at->low + u * 0.12 * at->much;
        case 5: return at->low + 0.35 * at->much * std::sin(u * at->wave) * std::sin(u * 3.14159265358979 / at->long_);
        default: return at->low;
        }
    }

private:
    struct Block { double from, long_, low, much, wave; int kind; };
    std::vector<Block> m_blocks;
    double m_ends{0}, m_low{0};
    uint32_t m_seed;
    double chance() { m_seed = m_seed * 1664525U + 1013904223U; uint32_t x = m_seed; x ^= x >> 15, x *= 0x2c1b3c6dU, x ^= x >> 12; return x / 4294967296.0; }
    void goes_on()
    {
        Block b{m_ends, 5 + 13 * chance(), m_low, 0.4 + 0.6 * chance(), 0.5 + 0.8 * chance(), static_cast<int>(chance() * 6)};
        if (m_blocks.empty()) b.kind = 0, b.long_ = 8;
        // Neither down to the middle of the earth nor up to the clouds
        if (m_low < -6 && (b.kind == 1 || b.kind == 3)) ++b.kind;
        if (m_low > 6 && (b.kind == 2 || b.kind == 4)) --b.kind;
        m_blocks.push_back(b), m_ends += b.long_;
        if (b.kind == 1) m_low -= b.much * 0.95;
        if (b.kind == 2) m_low += b.much * 0.5;
        if (b.kind == 3) m_low -= b.long_ * 0.12 * b.much;
        if (b.kind == 4) m_low += b.long_ * 0.12 * b.much;
    }
};
