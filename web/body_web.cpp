// The whole body that learns (VoxSchool.hpp), for the page. It is a file of its own, body.js, as it needs a newer browser than all the rest: whoever can't have it has everything else.
#include <emscripten.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>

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
    EMSCRIPTEN_KEEPALIVE const float *body_picture() { g_rows = g_school->picture(); return g_rows.data(); }
}
