/**
 * @file VoxFlock.hpp
 * @brief Eight bodies side by side, over level ground, each on its own. They have the same parts and joints, and the processor does
 * the same sum for all of them at once. What comes out is what Rig::step gives, but for the last digits, several times as fast.
 */
#pragma once

#include "VoxRig.hpp"
#include "VoxShell.hpp"

#include <cmath>
#include <cstring>

// Handing over eight of everything costs more than most of these sums do
#define VOX_AT_ONCE inline __attribute__((always_inline))

namespace voxigen
{
    struct Flock
    {
        static constexpr int N = 8;
        typedef float F __attribute__((vector_size(32)));
        typedef int I __attribute__((vector_size(32)));
        VOX_AT_ONCE static F f(float v) { return F{v, v, v, v, v, v, v, v}; }
        VOX_AT_ONCE static F pick(I m, F a, F b) { return (F)((m & (I)a) | (~m & (I)b)); }
        VOX_AT_ONCE static F min(F a, F b) { return pick(a < b, a, b); }
        VOX_AT_ONCE static F max(F a, F b) { return pick(a > b, a, b); }
        VOX_AT_ONCE static F abs(F a) { return (F)((I)a & 0x7fffffff); }
#ifdef __AVX__
        VOX_AT_ONCE static F root(F a) { return __builtin_ia32_sqrtps256(a); }
#else
        VOX_AT_ONCE static F root(F a) { F r; for (int i = 0; i < N; ++i) r[i] = std::sqrt(a[i]); return r; }
#endif
        VOX_AT_ONCE static bool any(I m) { long long v[4]; std::memcpy(v, &m, 32); return (v[0] | v[1] | v[2] | v[3]) != 0; }
        VOX_AT_ONCE static F clamp(F v, F a, F b) { return min(max(v, a), b); }
        struct V { F x, y, z; };
        struct Q { F w, x, y, z; };
        struct M { F a, b, c, d, e, g; }; // xx, yy, zz, xy, yz, zx
        VOX_AT_ONCE friend V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
        VOX_AT_ONCE friend V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
        VOX_AT_ONCE friend V operator*(V a, F k) { return {a.x * k, a.y * k, a.z * k}; }
        VOX_AT_ONCE friend Q operator*(Q a, Q b)
        {
            return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
        }
        VOX_AT_ONCE static F dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
        VOX_AT_ONCE static V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
        VOX_AT_ONCE static F length(V a) { return root(dot(a, a)); }
        VOX_AT_ONCE static Q back(Q q) { return {q.w, -q.x, -q.y, -q.z}; }
        VOX_AT_ONCE static V turned(Q q, V v) { const V u{q.x, q.y, q.z}, t = cross(u, v) * f(2); return v + t * q.w + cross(u, t); }
        VOX_AT_ONCE static V only(I m, V v) { return {pick(m, v.x, f(0)), pick(m, v.y, f(0)), pick(m, v.z, f(0))}; }
        VOX_AT_ONCE static F only(I m, F v) { return (F)(m & (I)v); }
        VOX_AT_ONCE static V pick(I m, V a, V b) { return {pick(m, a.x, b.x), pick(m, a.y, b.y), pick(m, a.z, b.z)}; }
        VOX_AT_ONCE static Q pick(I m, Q a, Q b) { return {pick(m, a.w, b.w), pick(m, a.x, b.x), pick(m, a.y, b.y), pick(m, a.z, b.z)}; }
        VOX_AT_ONCE static F angle(F s, F w) // atan2 for neither below 0
        {
            const F most = max(s, w), t = min(s, w) / max(most, f(1e-20f)), u = t * t;
            const F a = t * (1 + u * (-0.3333314528f + u * (0.1999355085f + u * (-0.1420889944f + u * (0.1065626393f + u * (-0.0752896400f + u * (0.0429096138f + u * (-0.0161657367f + u * 0.0028662257f))))))));
            return pick(s > w, 1.5707963268f - a, a);
        }
        VOX_AT_ONCE static Q about(V axis, F angle_) // For angles up to a whole turn
        {
            const F h = angle_ * 0.5f, u = h * h;
            const F s = h * (1 + u * (-1.f / 6 + u * (1.f / 120 + u * (-1.f / 5040 + u * (1.f / 362880 + u * (-1.f / 39916800))))));
            const F c = 1 + u * (-0.5f + u * (1.f / 24 + u * (-1.f / 720 + u * (1.f / 40320 + u * (-1.f / 3628800 + u * (1.f / 479001600))))));
            return {c, axis.x * s, axis.y * s, axis.z * s};
        }
        VOX_AT_ONCE static V way(Q q) // The axis, as long as the angle
        {
            const I below = q.w < 0;
            q = pick(below, Q{-q.w, -q.x, -q.y, -q.z}, q);
            const F s = root(q.x * q.x + q.y * q.y + q.z * q.z), k = pick(s < 1e-7f, f(2), 2 * angle(s, q.w) / max(s, f(1e-20f)));
            return {q.x * k, q.y * k, q.z * k};
        }
        VOX_AT_ONCE static void spinBy(Q &q, V a)
        {
            const Q d = Q{f(0), a.x, a.y, a.z} * q;
            q = {q.w + d.w * 0.5f, q.x + d.x * 0.5f, q.y + d.y * 0.5f, q.z + d.z * 0.5f};
            const F k = 1 / root(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
            q = {q.w * k, q.x * k, q.y * k, q.z * k};
        }
        VOX_AT_ONCE static V times(const M &m, V v) { return {m.a * v.x + m.d * v.y + m.g * v.z, m.d * v.x + m.b * v.y + m.e * v.z, m.g * v.x + m.e * v.y + m.c * v.z}; }

        struct Part { V at, speed, spin, center, oldAt; Q turn, oldTurn; F lighter; M inertia, ease, eased; };
        struct Joint { int above; bool stops, firm_, tone_; V on, self, rest; F strong, stiff, damp, drag, slow, tone, firm, strained, pulled; Q aim, home; F most[6], soft[6], can[6]; };
        struct Corner { int part; V at, hold; F press, pressed, rubbed, skin, ball, rolls, give; I holds, slides, under; V out; F left; };
        struct Pair { int a, b; F slack; };
        struct Contact { int i, j; V at; F slack; I in; F slow; int from; }; ///< Before that moment it can't touch, as each only comes closer so fast: slow is how many moments it takes for a length of 1
        struct Met { int i, j; V at, on, way; F held; };
        std::vector<Part> parts;
        std::vector<Joint> joints;
        std::vector<Corner> feet, rest;
        std::vector<Pair> self;
        std::vector<Contact> contacts;
        std::vector<Met> met;
        std::vector<const Shell *> shells;
        std::array<Rig *, N> rigs{};
        F gravity, grip, rubs, lets, spent;
        bool odd{false};

        template <class G> static F each(G &&g) { F r; for (int i = 0; i < N; ++i) r[i] = static_cast<float>(g(i)); return r; }
        template <class G> static V eachV(G &&g) { V r; for (int i = 0; i < N; ++i) { const Vec3 v = g(i); r.x[i] = static_cast<float>(v.x), r.y[i] = static_cast<float>(v.y), r.z[i] = static_cast<float>(v.z); } return r; }
        template <class G> static Q eachQ(G &&g) { Q r; for (int i = 0; i < N; ++i) { const Quat v = g(i); r.w[i] = static_cast<float>(v.w), r.x[i] = static_cast<float>(v.x), r.y[i] = static_cast<float>(v.y), r.z[i] = static_cast<float>(v.z); } return r; }
        template <class G> static M eachM(G &&g) { M r; for (int i = 0; i < N; ++i) { const std::array<double, 6> &v = g(i); r.a[i] = static_cast<float>(v[0]), r.b[i] = static_cast<float>(v[1]), r.c[i] = static_cast<float>(v[2]), r.d[i] = static_cast<float>(v[3]), r.e[i] = static_cast<float>(v[4]), r.g[i] = static_cast<float>(v[5]); } return r; }
        static Vec3 one(const V &v, int i) { return {v.x[i], v.y[i], v.z[i]}; }
        static Quat one(const Q &v, int i) { return {v.w[i], v.x[i], v.y[i], v.z[i]}; }

        /// The same as Rig::step for each of them, with everything on them felt for
        /// What may touch is looked for in the first of so many frames, for all of them. again: this is one of those that follow.
        void step(const std::array<Rig *, N> &who, double frame, int substeps, int frames = 1, int again = 0);

    private:
        void take();
        void give(int substeps);
        void move(F dt, F over);
        void join(F dt);
        void find(float frame, int substeps);
        void meet(int now, F dt);
        void meet(const Contact &c, F dt);
        static int soon(const Contact &c, F missing);
        void pushApart(Corner &c, F dt);
        void settle(F dt);
        VOX_AT_ONCE static F feel(const Shell &s, V at, V *out);
        VOX_AT_ONCE static bool nothing(const Shell &s, V at, F more, I in); ///< Whether at least that much is missing for any of them to be inside
        VOX_AT_ONCE F shove(Part &a, V r, V way, F much, F most, I in);
        VOX_AT_ONCE F shove(Part &a, V r, Part &b, V s, V way, F much, F most, I in);
        VOX_AT_ONCE static void twist(Part &a, Part &b, V axis, F k) { spinBy(b.turn, times(b.eased, axis * k)), spinBy(a.turn, times(a.eased, axis * -k)); }
        VOX_AT_ONCE static F stiffness(const Part &a, const Part &b, V axis) { return dot(axis, times(a.eased, axis)) + dot(axis, times(b.eased, axis)); }
    };
}
