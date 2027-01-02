// The whole body that learns (VoxSchool.hpp), for the page. It is a file of its own, body.js, as it needs a newer browser than all the rest: whoever can't have it has everything else.
#include <emscripten.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

#include "Voxigen/include/VoxSchool.hpp"

using voxigen::School;

static std::unique_ptr<School> g_school;
static std::vector<uint8_t> g_room, g_mind;
static std::vector<float> g_rows;
static std::string g_said;
static int says(std::string text, int answer) { g_said = std::move(text); return answer; }

extern "C"
{
    /// Room for something from the page: words, rows or a mind
    EMSCRIPTEN_KEEPALIVE uint8_t *body_room(int bytes) { g_room.resize(static_cast<size_t>(std::max(0, bytes)) + 8); return g_room.data(); }
    EMSCRIPTEN_KEEPALIVE const char *body_said() { return g_said.data(); }
    EMSCRIPTEN_KEEPALIVE int body_said_length() { return static_cast<int>(g_said.size()); }
    /// A body with the motion whose words are in the room. 0 if it can't do anything with them
    EMSCRIPTEN_KEEPALIVE int body_begin(int bytes)
    {
        try
        {
            const voxigen::Motion m = voxigen::Motion::read(std::string(reinterpret_cast<const char *>(g_room.data()), static_cast<size_t>(bytes)));
            g_school.reset(), g_school = std::make_unique<School>(m);
            return says("", 1);
        }
        catch (const std::exception &e) { return says(e.what(), 0); }
    }
    // --- bones and joints, to be looked at and set without a motion. The room has lines of bones and bend
    static voxigen::Puppet g_who;
    static voxigen::Bones g_bones;
    EMSCRIPTEN_KEEPALIVE void body_bones(int bytes)
    {
        using namespace voxigen;
        const std::string text(reinterpret_cast<const char *>(g_room.data()), static_cast<size_t>(bytes));
        g_bones = Bones::read(text, {}), g_who = Puppet::whole(3, g_bones);
        const Joints people = Joints::with(g_bones), own = Joints::read(text, nullptr, people);
        std::string out = "{\"bones\":\"" + g_bones.write() + "\",\"parts\":[", more;
        for (size_t p = 0; p < g_who.pieces().size(); ++p) out += std::exchange(more, ",") + "{\"name\":\"" + g_who.names()[p] + "\",\"above\":" + std::to_string(g_who.above(p)) + "}";
        out += "],\"joints\":{", more.clear();
        for (const Reach &r : own.all)
        {
            const Reach *usual = people.of(r.name);
            out += std::exchange(more, ",") + "\"" + r.name + "\":[";
            for (size_t w = 0; w < 3; ++w)
            {
                const auto row = [&](const Reach &q) { std::string s = "["; for (double v : {q.rest[w], q.easy[2 * w], q.easy[2 * w + 1], q.can[2 * w], q.can[2 * w + 1], q.most[2 * w], q.most[2 * w + 1]}) s += (s.size() > 1 ? "," : "") + std::to_string(static_cast<int>(std::lround(v))); return s + "]"; };
                const auto [middle, wide] = Joints::floats(r.name, w, g_bones);
                out += std::string(w ? "," : "") + "{\"now\":" + row(r) + ",\"people\":" + row(usual ? *usual : r) + ",\"nasa\":[" + std::to_string(static_cast<int>(std::lround(middle))) + "," + std::to_string(static_cast<int>(std::lround(wide))) + "]}";
            }
            out += "]";
        }
        g_said = out + "}}";
    }
    /// Where each part hangs and where it ends, in voxels from under its feet: 6 numbers each. Three angles for each part are in the room: swing, lean and twist, in degrees
    EMSCRIPTEN_KEEPALIVE const float *body_skeleton()
    {
        using namespace voxigen;
        const float *angles = reinterpret_cast<const float *>(g_room.data());
        const size_t n = g_who.pieces().size();
        static std::vector<float> out;
        std::vector<Quat> turns(n);
        std::vector<Vec3> at(n);
        out.assign(6 * n, 0);
        const double k = 3.14159265358979 / 180;
        for (size_t p = 0; p < n; ++p)
        {
            const int a = g_who.above(p);
            const double side = g_who.names()[p].ends_with(".l") ? -1 : 1;
            const Vec3 bends = Vec3{-side * angles[3 * p + 1], side * angles[3 * p + 2], angles[3 * p]} * k;
            const double l = length(bends);
            const Quat own = l > 1e-9 ? about(bends * (1 / l), l) : Quat{};
            turns[p] = a < 0 ? own : turns[static_cast<size_t>(a)] * own;
            at[p] = a < 0 ? g_who.pivot(p) : at[static_cast<size_t>(a)] + turned(turns[static_cast<size_t>(a)], g_who.pivot(p) - g_who.pivot(static_cast<size_t>(a)));
            const Vec3 end = at[p] + turned(turns[p], (g_who.center(static_cast<int>(p)) - g_who.pivot(p)) * 2.0);
            const double half = static_cast<double>(g_who.pieces()[0].size()) / 2;
            const float v[6]{static_cast<float>(at[p].x - half), static_cast<float>(at[p].y - g_who.low()), static_cast<float>(at[p].z - half), static_cast<float>(end.x - half), static_cast<float>(end.y - g_who.low()), static_cast<float>(end.z - half)};
            std::copy(v, v + 6, &out[6 * p]);
        }
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE void body_set(int bytes) { g_school->set(School::Settings::read(std::string(reinterpret_cast<const char *>(g_room.data()), static_cast<size_t>(bytes)))); }
    /// How much the mind takes, and where it is
    EMSCRIPTEN_KEEPALIVE int body_mind_bytes() { g_mind = g_school->mind.write(); return static_cast<int>(g_mind.size()); }
    EMSCRIPTEN_KEEPALIVE const uint8_t *body_mind() { return g_mind.data(); }
    /// Takes on the mind in the room. 0 if it isn't one, or is for another motion and holds on to its moments
    EMSCRIPTEN_KEEPALIVE int body_become(int bytes)
    {
        voxigen::Mind m = voxigen::Mind::read(g_room.data(), static_cast<size_t>(bytes));
        for (const voxigen::Nerves *n : {&m.first, &m.top, &m.pupil}) if (!n->empty() && (n->sizes[0] > g_school->inputs() || n->sizes.back() != g_school->muscles())) return 0;
        g_school->mind = std::move(m);
        return 1;
    }
    EMSCRIPTEN_KEEPALIVE int body_row(int kind) { return g_school->row(static_cast<School::Kind>(kind)); }
    EMSCRIPTEN_KEEPALIVE const float *body_lives(int kind, int seed) { g_rows = g_school->lives(static_cast<School::Kind>(kind), static_cast<uint32_t>(seed)); return g_rows.data(); }
    EMSCRIPTEN_KEEPALIVE int body_rows() { return static_cast<int>(g_rows.size()); }
    EMSCRIPTEN_KEEPALIVE void body_begins(int kind, int seed) { g_school->begins(static_cast<School::Kind>(kind), static_cast<uint32_t>(seed)); }
    EMSCRIPTEN_KEEPALIVE void body_hears(int kind, int floats) { g_school->hears(static_cast<School::Kind>(kind), reinterpret_cast<const float *>(g_room.data()), static_cast<size_t>(floats)); }
    EMSCRIPTEN_KEEPALIVE void body_learns(int kind) { g_said = g_school->learns(static_cast<School::Kind>(kind)); }
    EMSCRIPTEN_KEEPALIVE void body_graduates() { g_school->graduates(); }
    /// 1: what is on top, 2: the training wheels, 4: how it usually feels, 8: whoever was learning to say all of it
    EMSCRIPTEN_KEEPALIVE void body_forgets(int what)
    {
        voxigen::Mind &m = g_school->mind;
        if (what & 1) m.top = {};
        if (what & 2) m.answers.clear();
        if (what & 4) m.usual.clear(), m.pulls.clear();
        if (what & 8) m.pupil = {};
    }
    /// About the mind, as JSON
    EMSCRIPTEN_KEEPALIVE void body_about()
    {
        const voxigen::Mind &m = g_school->mind;
        const auto n = [](size_t v) { return std::to_string(v); };
        const auto sizes = [&](const voxigen::Nerves &w) { std::string s = "["; for (size_t i = 0; i < w.sizes.size(); ++i) s += (i ? "," : "") + n(static_cast<size_t>(w.sizes[i])); return s + "]"; };
        g_said = "{\"senses\":" + n(static_cast<size_t>(g_school->inputs())) + ",\"muscles\":" + n(static_cast<size_t>(g_school->muscles())) + ",\"moments\":" + n(static_cast<size_t>(g_school->moments())) + ",\"wheels\":" + (m.answers.empty() ? "0" : "1") + ",\"feels\":" + (m.usual.empty() ? "0" : "1")
            + ",\"first\":" + sizes(m.first) + ",\"top\":" + sizes(m.top) + ",\"pupil\":" + sizes(m.pupil) + ",\"connections\":" + n(m.first.connections() + m.top.connections()) + "}";
    }
    EMSCRIPTEN_KEEPALIVE void body_shows(int thoughts) { g_school->shows(thoughts); }
    EMSCRIPTEN_KEEPALIVE const double *body_seen() { static double out[4]; const auto &s = g_school->seen; out[0] = s.lasted, out[1] = s.falls, out[2] = s.surprise, out[3] = s.far; return out; }
    EMSCRIPTEN_KEEPALIVE const float *body_picture(float ghost) { g_rows = g_school->picture(ghost); return g_rows.data(); }
}
