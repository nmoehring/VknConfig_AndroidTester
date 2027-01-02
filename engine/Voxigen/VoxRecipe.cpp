#include "include/VoxRecipe.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <stdexcept>

#include "include/VoxMaterial.hpp"

namespace voxigen
{
    namespace
    {
        constexpr int LEAST_MAP = 128; // Automata live on a square this wide or as wide as the world, and wrap round

        enum Code_ : uint8_t
        {
            Number, X, Y, Z,
            Add, Subtract, Times, Divide, Rest, Less, More, LessSame, MoreSame, Same, Differs, And, Or, Not, Minus,
            On, Pick, Least, Most, Size, Edge, Any, Here, Near, Side, At, Moment, Sine, Cosine, Far, Bearing, Voxel
        };

        // Whole numbers that wrap instead of overflowing, so that every device agrees
        int32_t wrap(int64_t v) { return static_cast<int32_t>(static_cast<uint32_t>(v)); }
        int32_t down(int32_t a, int32_t b) // Division that always rounds down. Nothing goes in by none: 0.
        {
            if (b == 0)
                return 0;
            const int64_t q = static_cast<int64_t>(a) / b;
            return wrap(q - ((a % static_cast<int64_t>(b) != 0) && ((a < 0) != (b < 0))));
        }
        int32_t rest(int32_t a, int32_t b) { return b == 0 ? 0 : wrap(a - static_cast<int64_t>(down(a, b)) * b); }

        // Noise that follows the majority around it until it settles into blots
        std::vector<uint8_t> blots(int MAP, uint32_t seed, int percent, int steps)
        {
            std::vector<uint8_t> now(MAP * MAP), next(MAP * MAP);
            for (int i = 0; i < MAP * MAP; ++i)
            {
                seed = seed * 1664525 + 1013904223;
                now[i] = static_cast<int>((seed >> 16) % 100) < percent;
            }
            for (int step = 0; step < steps; ++step)
            {
                for (int y = 0; y < MAP; ++y)
                    for (int x = 0; x < MAP; ++x)
                    {
                        int sum = 0;
                        for (int j = -1; j <= 1; ++j)
                            for (int i = -1; i <= 1; ++i)
                                sum += now[((y + j) & (MAP - 1)) * MAP + ((x + i) & (MAP - 1))];
                        next[y * MAP + x] = sum >= 5;
                    }
                now.swap(next);
            }
            return now;
        }
        // One of the 256 elementary rules, each row growing from the one before
        // A row at a time, after so many that aren't kept. A ring of cells, that is repeated across the map
        std::vector<uint8_t> stripes(int MAP, int rule, std::vector<uint8_t> row, int first, int after)
        {
            std::vector<uint8_t> out(static_cast<size_t>(MAP) * MAP), next(row.size());
            const int wide = static_cast<int>(row.size());
            for (int y = -after; y < MAP; ++y)
            {
                if (y >= 0)
                    for (int x = 0; x < MAP; ++x)
                        out[static_cast<size_t>(y) * MAP + x] = row[static_cast<size_t>((x + first) % wide)];
                for (int x = 0; x < wide; ++x)
                    next[static_cast<size_t>(x)] = rule >> (row[static_cast<size_t>((x + wide - 1) % wide)] * 4 + row[static_cast<size_t>(x)] * 2 + row[static_cast<size_t>((x + 1) % wide)]) & 1;
                std::swap(row, next);
            }
            return out;
        }
        std::vector<uint8_t> stripes(int MAP, int rule)
        {
            std::vector<uint8_t> out(MAP * MAP);
            out[MAP / 2] = 1;
            for (int y = 1; y < MAP; ++y)
                for (int x = 0; x < MAP; ++x)
                {
                    const auto above = [&](int i) { return static_cast<int>(out[(y - 1) * MAP + ((x + i) & (MAP - 1))]); };
                    out[y * MAP + x] = rule >> (above(-1) * 4 + above(0) * 2 + above(1)) & 1;
                }
            return out;
        }

        uint32_t mix(uint32_t h, uint32_t v)
        {
            h = (h ^ v) * 0x9E3779B1u;
            return (h ^ (h >> 15)) * 0x85EBCA77u;
        }
        // Rooms spread from seeds, one side at a time, until they are wide enough or meet something
        std::vector<uint8_t> rooms(int MAP, uint32_t seed, std::vector<uint8_t> free, std::array<int, 4> in, int count, int widest)
        {
            struct Room { int x0, x1, z0, z1; };
            std::vector<uint8_t> out(MAP * MAP);
            std::vector<Room> all;
            const auto next = [&] { seed = seed * 1664525 + 1013904223; return static_cast<int>(seed >> 14); };
            const auto open = [&](int x0, int x1, int z0, int z1)
            {
                if (x0 < in[0] || z0 < in[2] || x1 > in[1] || z1 > in[3])
                    return false;
                for (int z = z0; z < z1; ++z)
                    for (int x = x0; x < x1; ++x)
                        if (!free[z * MAP + x] || out[z * MAP + x])
                            return false;
                return true;
            };
            const auto take = [&](int x0, int x1, int z0, int z1, int who)
            {
                for (int z = z0; z < z1; ++z)
                    for (int x = x0; x < x1; ++x)
                        out[z * MAP + x] = static_cast<uint8_t>(who);
            };
            for (int tries = 0; tries < 40 * count && static_cast<int>(all.size()) < count; ++tries)
            {
                const int x = in[0] + next() % std::max(1, in[1] - in[0]), z = in[2] + next() % std::max(1, in[3] - in[2]);
                if (open(x, x + 1, z, z + 1))
                    all.push_back({x, x + 1, z, z + 1}), take(x, x + 1, z, z + 1, static_cast<int>(all.size()));
            }
            for (bool grew = true; grew;)
            {
                grew = false;
                for (size_t i = 0; i < all.size(); ++i)
                    for (int k = 0, first = next() % 4; k < 4; ++k)
                    {
                        Room &r = all[i], w = r;
                        const int way = (first + k) % 4;
                        if ((way < 2 ? r.x1 - r.x0 : r.z1 - r.z0) >= widest)
                            continue;
                        if (way == 0) w = {r.x0 - 1, r.x0, r.z0, r.z1};
                        if (way == 1) w = {r.x1, r.x1 + 1, r.z0, r.z1};
                        if (way == 2) w = {r.x0, r.x1, r.z0 - 1, r.z0};
                        if (way == 3) w = {r.x0, r.x1, r.z1, r.z1 + 1};
                        if (!open(w.x0, w.x1, w.z0, w.z1))
                            continue;
                        take(w.x0, w.x1, w.z0, w.z1, static_cast<int>(i) + 1);
                        r = {std::min(r.x0, w.x0), std::max(r.x1, w.x1), std::min(r.z0, w.z0), std::max(r.z1, w.z1)};
                        grew = true;
                        break;
                    }
            }
            return out;
        }

        // Words that came later (lamp, wire, power) are not in here, as texts that are older may have given them another meaning
        const std::vector<std::string> VERBS{"kind", "map", "sprout", "live", "become", "rooms", "here", "step", "world", "turn", "let", "grow", "rule", "origin", "box", "ball", "tube", "carve", "repeat", "make", "put", "write", "end", "person", "stand", "walk", "grill", "spot", "slider", "gravity", "hour", "day", "model", "wind", "sway", "grip", "start", "look"};
    }

    const std::vector<std::string> &Recipe::STYLES()
    {
        static const std::vector<std::string> all{"voxels", "pixels", "bits8", "bits16", "mosaic", "cells", "cartoon"};
        return all;
    }
    const std::vector<std::pair<std::string, std::vector<std::string>>> &Recipe::LOOKS()
    {
        static const std::vector<std::pair<std::string, std::vector<std::string>>> all{
            {"shape", {"cubes", "octahedra", "dodecahedra", "spheres", "none"}}, {"see", {"solid", "through"}}, {"fog", {"far", "near", "mist", "clear"}}, {"light", {"day", "dusk", "purple", "blue", "plain"}},
            {"motion", {"glide", "held", "smooth"}}, {"detail", {"natural", "blocky"}}, {"pixels", {"off", "on"}},
            {"style", STYLES()}, {"people", {"same", "own"}},
            {"manager", STYLES()}, {"trucker", STYLES()}, {"student", STYLES()}, {"cowboy", STYLES()}, {"model", STYLES()}};
        return all;
    }
    const std::vector<std::string> &Recipe::materials()
    {
        static const std::vector<std::string> names{
            "air", "amber", "butter", "berry", "rose", "teal", "mint", "cream", "icing", "red", "plate", "ink", "matcha", "chocolate", "stone", "paper",
            "crystal1", "crystal2", "crystal3", "crystal4", "crystal5", "crystal6", "crystal7", "skin", "hair", "denim", "steel", "wood", "glass",
            "umber", "bronze", "leather", "canvas", "timber", "plank", "shingle", "brick", "brass", "iron", "white"};
        return names;
    }
    std::map<std::string, Recipe::Model> &Recipe::models()
    {
        static std::map<std::string, Model> all;
        return all;
    }
    const std::vector<std::string> &Recipe::looks()
    {
        static const std::vector<std::string> names{"manager", "trucker", "student", "cowboy"};
        return names;
    }

    namespace
    {
        // Circles in whole numbers, so that they are the same everywhere: 65536 times the sine of 0 to 90 degrees
        constexpr std::array<int32_t, 91> SINE{0, 1144, 2287, 3430, 4572, 5712, 6850, 7987, 9121, 10252, 11380, 12505, 13626, 14742, 15855, 16962, 18064, 19161, 20252, 21336, 22415, 23486, 24550, 25607, 26656, 27697, 28729, 29753, 30767, 31772, 32768, 33754, 34729, 35693, 36647, 37590, 38521, 39441, 40348, 41243, 42126, 42995, 43852, 44695, 45525, 46341, 47143, 47930, 48703, 49461, 50203, 50931, 51643, 52339, 53020, 53684, 54332, 54963, 55578, 56175, 56756, 57319, 57865, 58393, 58903, 59396, 59870, 60326, 60764, 61183, 61584, 61966, 62328, 62672, 62997, 63303, 63589, 63856, 64104, 64332, 64540, 64729, 64898, 65048, 65177, 65287, 65376, 65446, 65496, 65526, 65536};
        int64_t sine(int64_t degrees)
        {
            degrees = (degrees % 360 + 360) % 360;
            const int64_t half = degrees % 180, v = SINE[static_cast<size_t>(half > 90 ? 180 - half : half)];
            return degrees < 180 ? v : -v;
        }
        int32_t part(int64_t of, int64_t much) // of/65536 of it, to the nearest whole one
        {
            const int64_t v = of * much;
            return static_cast<int32_t>(std::clamp<int64_t>(v >= 0 ? (v + 32768) / 65536 : -((-v + 32768) / 65536), INT32_MIN, INT32_MAX));
        }
        int32_t root(int64_t v) // Rounded down
        {
            int64_t a = 0;
            for (int64_t bit = int64_t{1} << 31; bit; bit >>= 1)
                if ((a + bit) * (a + bit) <= v)
                    a += bit;
            return static_cast<int32_t>(std::min<int64_t>(a, INT32_MAX));
        }
        int32_t bearing(int64_t x, int64_t z) // 0 along x, 90 along z, up to 359
        {
            if (!x && !z)
                return 0;
            x = std::clamp<int64_t>(x, -1000000, 1000000), z = std::clamp<int64_t>(z, -1000000, 1000000);
            const int64_t a = x < 0 ? -x : x, b = z < 0 ? -z : z;
            int low = 0, high = 90; // The last degree that is not past it
            while (low < high)
            {
                const int middle = (low + high + 1) / 2;
                if (a * SINE[static_cast<size_t>(middle)] <= b * SINE[static_cast<size_t>(90 - middle)])
                    low = middle;
                else
                    high = middle - 1;
            }
            return static_cast<int32_t>(x >= 0 ? z >= 0 ? low : (360 - low) % 360 : z >= 0 ? 180 - low : 180 + low);
        }
    }

    int32_t Recipe::run(const Code &code, const Where &w) const
    {
        const int MAP = std::max(LEAST_MAP, static_cast<int>(m_size));
        std::array<int32_t, 64> stack; // The reader has checked that this is enough
        int top = 0;
        const auto beside = [&](int i, int j, int k) { const auto p = w.origin.voxel(w.x + i, w.y + j, w.z + k); return voxel(p[0], p[1], p[2]); };
        for (const Op &op : code)
        {
            const auto two = [&](auto f) { --top; stack[top - 1] = f(stack[top - 1], stack[top]); };
            switch (op.code)
            {
            case Number: stack[top++] = op.value; break;
            case X: stack[top++] = w.x; break;
            case Y: stack[top++] = w.y; break;
            case Z: stack[top++] = w.z; break;
            case Add: two([](int64_t a, int64_t b) { return wrap(a + b); }); break;
            case Subtract: two([](int64_t a, int64_t b) { return wrap(a - b); }); break;
            case Times: two([](int64_t a, int64_t b) { return wrap(a * b); }); break;
            case Divide: two(down); break;
            case Rest: two(rest); break;
            case Less: two([](int a, int b) { return a < b; }); break;
            case More: two([](int a, int b) { return a > b; }); break;
            case LessSame: two([](int a, int b) { return a <= b; }); break;
            case MoreSame: two([](int a, int b) { return a >= b; }); break;
            case Same: two([](int a, int b) { return a == b; }); break;
            case Differs: two([](int a, int b) { return a != b; }); break;
            case And: two([](int a, int b) { return a && b; }); break;
            case Or: two([](int a, int b) { return a || b; }); break;
            case Sine: two([](int a, int b) { return part(sine(a), b); }); break;
            case Cosine: two([](int a, int b) { return part(sine(static_cast<int64_t>(a) + 90), b); }); break;
            case Far: two([](int64_t a, int64_t b) { a = std::clamp<int64_t>(a, -1000000000, 1000000000), b = std::clamp<int64_t>(b, -1000000000, 1000000000); return root(a * a + b * b); }); break;
            case Bearing: two([](int a, int b) { return bearing(a, b); }); break;
            case Least: two([](int a, int b) { return std::min(a, b); }); break;
            case Most: two([](int a, int b) { return std::max(a, b); }); break;
            case Not: stack[top - 1] = !stack[top - 1]; break;
            case Minus: stack[top - 1] = wrap(-static_cast<int64_t>(stack[top - 1])); break;
            case Size: stack[top - 1] = stack[top - 1] < 0 ? wrap(-static_cast<int64_t>(stack[top - 1])) : stack[top - 1]; break;
            case On: two([&](int a, int b) { return static_cast<int>(m_maps[op.value][(b & (MAP - 1)) * MAP + (a & (MAP - 1))]); }); break;
            case Edge: // How many of its four sides are another's
                two([&](int a, int b)
                {
                    const std::vector<uint8_t> &m = m_maps[op.value];
                    const auto of = [&](int i, int j) { return m[((b + j) & (MAP - 1)) * MAP + ((a + i) & (MAP - 1))]; };
                    const int own = of(0, 0);
                    return own ? (of(1, 0) != own) + (of(-1, 0) != own) + (of(0, 1) != own) + (of(0, -1) != own) : 0;
                });
                break;
            case Any: // The same things always give the same chance
            {
                top -= op.value - 1;
                uint32_t h = m_seed;
                for (int i = 0; i < op.value - 1; ++i)
                    h = mix(h, static_cast<uint32_t>(stack[top + i]));
                stack[top - 1] = stack[top - 1] > 0 ? static_cast<int32_t>((h >> 7) % static_cast<uint32_t>(stack[top - 1])) : 0;
                break;
            }
            case Here: stack[top++] = beside(0, 0, 0); break;
            case Moment: stack[top++] = w.moment; break;
            case Voxel:
            {
                top -= 2;
                const auto p = w.origin.voxel(std::clamp(stack[top - 1], -100000, 100000), std::clamp(stack[top], -100000, 100000), std::clamp(stack[top + 1], -100000, 100000));
                stack[top - 1] = voxel(p[0], p[1], p[2]);
                break;
            }
            case At:
                top -= 2;
                stack[top - 1] = beside(std::clamp(stack[top - 1], -1, 1), std::clamp(stack[top], -1, 1), std::clamp(stack[top + 1], -1, 1));
                break;
            case Near: // How many of the 26 around it, or of the 6 at its sides, are this
            case Side:
            {
                int sum = 0;
                for (int k = -1; k <= 1; ++k)
                    for (int j = -1; j <= 1; ++j)
                        for (int i = -1; i <= 1; ++i)
                            if (const int off = i * i + j * j + k * k; off && (op.code == Near || off == 1))
                                sum += beside(i, j, k) == stack[top - 1];
                stack[top - 1] = sum;
                break;
            }
            case Pick: // Which one, and then what there is to pick from
            {
                top -= op.value;
                stack[top - 1] = stack[top + rest(stack[top - 1], op.value)];
                break;
            }
            }
        }
        return stack[0];
    }

    // Names that something that happens can use. Outside of that they are 0.
    static const Recipe::State COMES_WITH_IT{{"typed", -1}, {"tapx", 0}, {"tapy", 0}, {"tapz", 0}, {"besidex", 0}, {"besidey", 0}, {"besidez", 0}, {"youx", 0}, {"youz", 0}};
    struct RecipeShape
    {
        size_t from, to;
        std::vector<std::string> names;
    };
    struct Recipe::Memory
    {
        struct Changeable
        {
            bool slider;
            int least, most;
        };
        struct Event
        {
            enum Kind { Key, Tap, Start, Every, Near, True, Lit } kind;
            std::string key;
            size_t line, at, from, to; // Its own line and the word after what kind it is, and the lines in it
            bool held{false};          // So that it happens once, when it becomes so
            int waited{0};
        };
        std::vector<std::vector<Token>> lines;
        std::vector<size_t> ends;
        std::map<std::string, int32_t> maps;
        std::map<std::string, RecipeShape> shapes;
        std::map<std::string, Genes> kinds;
        std::map<std::string, Changeable> changeable;
        std::vector<Event> events;
        Scope scope;
        int map{LEAST_MAP};
    };

    // Reads the text line by line, and writes every repeat and shape out as plain boxes
    class RecipeReader
    {
    public:
        // To go on where another stopped
        RecipeReader(Recipe &recipe, Recipe::Memory &&m) : r(recipe), m_seed(recipe.m_seed), m_lines(std::move(m.lines)), m_ends(std::move(m.ends)), m_maps(std::move(m.maps)), m_shapes(std::move(m.shapes)),
            m_kinds(std::move(m.kinds)), m_changeable(std::move(m.changeable)), m_events(std::move(m.events)), m_last(std::move(m.scope)), m_map(m.map) {}
        void remember(Recipe::Memory &m)
        {
            m.lines = std::move(m_lines), m.ends = std::move(m_ends), m.maps = std::move(m_maps), m.shapes = std::move(m_shapes), m.kinds = std::move(m_kinds);
            m.changeable = std::move(m_changeable), m.events = std::move(m_events), m.scope = std::move(m_last), m.map = m_map;
        }
        std::vector<Recipe::Memory::Event> &events() { return m_events; }
        /// Does what an event says. given are the names that come with it.
        void happen(const Recipe::Memory::Event &e, const Recipe::State &given, Recipe::Happened &out)
        {
            m_out = &out;
            m_work = Recipe::MOST_WORK - 60000000; // Much less than for growing it, as it happens while someone waits
            Scope scope = m_last;
            for (const Recipe::State *names : std::initializer_list<const Recipe::State *>{&r.m_state, &given})
                for (const auto &[name, v] : *names)
                    scope.names[name] = v;
            block(e.from, e.to, scope, 1);
            closeGrove();
            m_out = nullptr;
            out.any = true;
        }
        /// The numbers after when, on its own line
        std::vector<int> asks(const Recipe::Memory::Event &e, const Recipe::State &given)
        {
            Scope scope = m_last;
            for (const Recipe::State *names : std::initializer_list<const Recipe::State *>{&r.m_state, &given})
                for (const auto &[name, v] : *names)
                    scope.names[name] = v;
            r.m_line = static_cast<int>(e.line) + 1;
            m_line = &m_lines[e.line], m_scope = &scope, m_at = e.at, m_spaced = e.kind != Recipe::Memory::Event::True && e.kind != Recipe::Memory::Event::Lit, m_work = 0;
            std::vector<int> out;
            while ((*m_line)[m_at].kind != 'e' && out.size() < 4)
                out.push_back(number());
            done();
            m_scope = nullptr;
            return out;
        }

        RecipeReader(Recipe &recipe, std::string_view text, uint32_t seed) : r(recipe), m_seed(seed)
        {
            if (text.size() > Recipe::LONGEST)
                fail("This is too long. A recipe can have " + std::to_string(Recipe::LONGEST) + " characters.");
            size_t at = 0;
            while (at <= text.size())
            {
                const size_t end = std::min(text.find('\n', at), text.size());
                r.m_line = static_cast<int>(m_lines.size()) + 1;
                m_lines.push_back(split(text.substr(at, end - at)));
                at = end + 1;
            }
            // Which end belongs to which repeat or make
            m_ends.assign(m_lines.size(), 0);
            std::vector<size_t> open;
            for (size_t i = 0; i < m_lines.size(); ++i)
            {
                r.m_line = static_cast<int>(i) + 1;
                const std::string &verb = m_lines[i][0].text;
                if (verb == "repeat" || verb == "make" || verb == "if" || verb == "live" || verb == "key" || verb == "when")
                    open.push_back(i);
                if (verb == "end")
                {
                    if (open.empty())
                        fail("This end has nothing to end.");
                    m_ends[open.back()] = i;
                    open.pop_back();
                }
            }
            if (!open.empty())
            {
                r.m_line = static_cast<int>(open.back()) + 1;
                fail("This " + m_lines[open.back()][0].text + " needs an end.");
            }
            Recipe::Scope scope;
            scope.names["seed"] = static_cast<int32_t>(seed);
            const auto &materials = Recipe::materials();
            for (size_t i = 0; i < materials.size(); ++i)
                scope.names[materials[i]] = static_cast<int32_t>(i);
            block(0, m_lines.size(), scope, 0);
            closeGrove();
            m_last = scope;
            if (r.m_view[0] < 0) // Nobody said where: in the middle of the near side
                r.m_view = {static_cast<int>(r.m_size) / 16 + 2 * r.m_fine, scope.origin.at[1], static_cast<int>(r.m_size) / 2, 0, 1};
        }

    private:
        using Token = Recipe::Token;
        using Code = Recipe::Code;
        using Scope = Recipe::Scope;

        [[noreturn]] void fail(const std::string &why) { throw std::runtime_error(why); }

        std::vector<Token> split(std::string_view line)
        {
            std::vector<Token> out;
            for (size_t i = 0; i < line.size();)
            {
                const char c = line[i];
                if (c == '#')
                    break;
                if (c == ' ' || c == '\t' || c == '\r')
                {
                    ++i;
                    continue;
                }
                const size_t from = i;
                const auto letter = [](char k) { return (k >= 'a' && k <= 'z') || (k >= 'A' && k <= 'Z') || k == '_'; };
                const auto digit = [](char k) { return k >= '0' && k <= '9'; };
                if (digit(c))
                {
                    while (i < line.size() && digit(line[i]))
                        ++i;
                    if (i - from > 9)
                        fail("That number is too big.");
                    out.push_back({std::string(line.substr(from, i - from)), 'n'});
                }
                else if (letter(c))
                {
                    while (i < line.size() && (letter(line[i]) || digit(line[i])))
                        ++i;
                    std::string word(line.substr(from, i - from));
                    for (char &k : word)
                        k = k >= 'A' && k <= 'Z' ? static_cast<char>(k + 32) : k;
                    if (out.empty() && word == "say") // The rest of the line, as it is
                    {
                        std::string rest(line.substr(std::min(i + 1, line.size())));
                        while (!rest.empty() && (rest.back() == ' ' || rest.back() == '\r'))
                            rest.pop_back();
                        if (rest.size() > 300)
                            fail("That is too much to say at once.");
                        return {{word, 'w', false}, {rest, 's', false}, {"", 'e', false}};
                    }
                    if (out.size() == 1 && out[0].text == "key") // And so is what is written on it
                    {
                        std::string rest(line.substr(std::min(i + 1, line.size())));
                        rest = rest.substr(0, rest.find('#'));
                        while (!rest.empty() && (rest.back() == ' ' || rest.back() == '\r'))
                            rest.pop_back();
                        if (rest.size() > 80)
                            fail("That is too long for a key.");
                        out.push_back({word, 'w', false}), out.push_back({rest, 's', false}), out.push_back({"", 'e', false});
                        return out;
                    }
                    if (out.empty() && word == "name") // The rest of the line, as it is
                    {
                        std::string rest(line.substr(std::min(i + 1, line.size())));
                        while (!rest.empty() && (rest.back() == ' ' || rest.back() == '\r'))
                            rest.pop_back();
                        size_t cut = std::min<size_t>(60, rest.size());
                        while (cut < rest.size() && (rest[cut] & 0xC0) == 0x80) // Never through a letter
                            --cut;
                        r.m_name = rest.substr(0, cut);
                        return {{"", 'e', false}};
                    }
                    out.push_back({word, 'w'});
                }
                else if (i + 1 < line.size() && line[i + 1] == '=' && (c == '<' || c == '>' || c == '=' || c == '!'))
                {
                    out.push_back({std::string(line.substr(i, 2)), 'o'});
                    i += 2;
                }
                else if (std::string_view("+-*/%<>()&|!,:=").find(c) != std::string_view::npos)
                {
                    const auto gap = [&](size_t k) { return line[k] == ' ' || line[k] == '\t'; };
                    out.push_back({std::string(1, c), 'o', c == '-' && i > 0 && gap(i - 1) && i + 1 < line.size() && !gap(i + 1)});
                    ++i;
                }
                else
                    fail(static_cast<unsigned char>(c) < 128 ? std::string("I don't know this sign: ") + c : std::string("Only plain letters, digits and signs, except in the name and after a #."));
            }
            out.push_back({"", 'e'});
            return out;
        }

        // --- expressions, into code for a little stack machine
        bool is(const char *text) const { return (*m_line)[m_at].text == text && (*m_line)[m_at].kind != 'e'; }
        bool eat(const char *text) { return is(text) && ++m_at; }
        void need(const char *text, const std::string &why) { if (!eat(text)) fail(why); }
        void put(Code &code, uint8_t op, int32_t value, int grows)
        {
            code.push_back({op, value});
            m_deep += grows;
            m_most = std::max(m_most, m_deep);
            if (m_most > 60 || code.size() > 600)
                fail("That is too much for one line.");
        }

        void either(Code &c)
        {
            struct Deeper
            {
                int &n;
                explicit Deeper(int &d) : n(d) { ++n; }
                ~Deeper() { --n; }
            } deeper{m_nested};
            if (m_nested > 40)
                fail("Too many brackets inside each other.");
            both(c);
            while (eat("|"))
                both(c), put(c, Or, 0, -1);
        }
        void both(Code &c)
        {
            compared(c);
            while (eat("&"))
                compared(c), put(c, And, 0, -1);
        }
        void compared(Code &c)
        {
            sum(c);
            static const std::vector<std::pair<const char *, uint8_t>> ops{{"<", Less}, {">", More}, {"<=", LessSame}, {">=", MoreSame}, {"==", Same}, {"!=", Differs}};
            for (const auto &[text, op] : ops)
                if (eat(text))
                {
                    sum(c);
                    put(c, op, 0, -1);
                    return;
                }
        }
        void sum(Code &c)
        {
            product(c);
            for (;;)
                if (eat("+"))
                    product(c), put(c, Add, 0, -1);
                else if (is("-") && !(m_spaced && (*m_line)[m_at].starts))
                    ++m_at, product(c), put(c, Subtract, 0, -1);
                else
                    return;
        }
        void product(Code &c)
        {
            one(c);
            for (;;)
                if (eat("*"))
                    one(c), put(c, Times, 0, -1);
                else if (eat("/"))
                    one(c), put(c, Divide, 0, -1);
                else if (eat("%"))
                    one(c), put(c, Rest, 0, -1);
                else
                    return;
        }
        void one(Code &c)
        {
            const Token &t = (*m_line)[m_at];
            if (t.kind == 'n')
            {
                ++m_at;
                return put(c, Number, std::stoi(t.text), 1);
            }
            if (eat("-"))
                return one(c), put(c, Minus, 0, 0);
            if (eat("!"))
                return one(c), put(c, Not, 0, 0);
            if (eat("("))
            {
                const bool spaced = m_spaced; // Inside brackets, a minus is always a minus
                m_spaced = false;
                either(c);
                m_spaced = spaced;
                return need(")", "A bracket is still open here.");
            }
            if (t.kind != 'w')
                fail(t.kind == 'e' ? "Something is missing at the end of this line." : "I didn't expect " + t.text + " here.");
            ++m_at;
            const std::string word = t.text;
            if (is("(")) // on(map, a, b), pick(which, a, b, ...), min, max, abs
            {
                ++m_at;
                int32_t map = 0;
                if (word == "on" || word == "edge")
                {
                    const auto known = m_maps.find((*m_line)[m_at].text);
                    if (known == m_maps.end())
                        fail("Nothing called " + (*m_line)[m_at].text + " has been grown.");
                    map = known->second;
                    ++m_at;
                    need(",", word + " needs a map and two numbers, like " + word + "(worn, x, z).");
                }
                int count = 0;
                const bool spaced = m_spaced;
                m_spaced = false;
                do
                    either(c), ++count;
                while (eat(","));
                m_spaced = spaced;
                need(")", "A bracket is still open here.");
                if ((word == "on" || word == "edge") && count == 2)
                    return put(c, word == "on" ? On : Edge, map, -1);
                if (word == "any")
                    return put(c, Any, count, 1 - count);
                if ((word == "near" || word == "side") && count == 1)
                    return put(c, word == "near" ? Near : Side, 0, 0);
                if (word == "voxel" && count == 3)
                    return put(c, Voxel, 0, -2);
                if (word == "at" && count == 3)
                    return put(c, At, 0, -2);
                if ((word == "min" || word == "max") && count == 2)
                    return put(c, word == "min" ? Least : Most, 0, -1);
                if ((word == "sin" || word == "cos" || word == "far" || word == "bearing") && count == 2)
                    return put(c, word == "sin" ? Sine : word == "cos" ? Cosine : word == "far" ? Far : Bearing, 0, -1);
                if (word == "abs" && count == 1)
                    return put(c, Size, 0, 0);
                if (word == "pick" && count > 1)
                    return put(c, Pick, count - 1, 1 - count);
                fail(word == "on" || word == "edge" || word == "near" || word == "side" || word == "at" || word == "min" || word == "max" || word == "abs" || word == "pick" || word == "sin" || word == "cos" || word == "far" || word == "bearing" ? word + " has the wrong number of things in it." : "I don't know how to work out " + word + "().");
            }
            if (m_voxel && (word == "x" || word == "y" || word == "z"))
                return put(c, static_cast<uint8_t>(word == "x" ? X : word == "y" ? Y : Z), 0, 1);
            if (m_voxel && word == "here")
                return put(c, Here, 0, 1);
            if (m_voxel && word == "step")
                return put(c, Moment, 0, 1);
            const auto known = m_scope->names.find(word);
            if (known == m_scope->names.end())
                fail("I don't know what " + word + " is.");
            put(c, Number, known->second, 1);
        }
        Code code(bool voxel) // voxel: whether x, y and z mean the one being painted
        {
            Code c;
            m_deep = m_most = m_nested = 0;
            m_voxel = voxel;
            either(c);
            return c;
        }
        int number()
        {
            const Code c = code(false);
            work(c.size());
            return r.run(c, {0, 0, 0, m_scope ? m_scope->origin : Recipe::Frame{}, 0});
        }
        // A number for one voxel, or from:to, which doesn't include the last. Several stand side by
        // side on a line, so a minus with a space only before it starts the next one.
        void range(int &from, int &to)
        {
            from = std::clamp(number(), -100000, 100000);
            to = eat(":") ? std::clamp(number(), -100000, 100000) : from + 1;
        }

        void work(uint64_t much)
        {
            m_work += much;
            if (m_work > Recipe::MOST_WORK)
                fail("This asks for too much work. Paint smaller boxes, or repeat less.");
        }
        std::string word(const std::string &what)
        {
            const Token &t = (*m_line)[m_at];
            if (t.kind != 'w')
                fail("This needs " + what + ".");
            ++m_at;
            return t.text;
        }
        std::string newWord(const std::string &what)
        {
            const std::string w = word(what);
            const auto &materials = Recipe::materials();
            if (w == "x" || w == "y" || w == "z" || w == "if" || w == "seed" || std::find(materials.begin(), materials.end(), w) != materials.end() || std::find(VERBS.begin(), VERBS.end(), w) != VERBS.end())
                fail(w + " already means something. Choose another name.");
            return w;
        }

        // From a shape's own numbers to the world's
        void box(std::array<int, 3> from, std::array<int, 3> to, const Recipe::Frame &f, std::array<int, 3> &a, std::array<int, 3> &b)
        {
            for (int i : {0, 2})
                to[i] = std::max(to[i], from[i]);
            const auto p = f.point(from[0], from[1], from[2]), q = f.point(to[0], to[1], to[2]);
            for (int i = 0; i < 3; ++i)
            {
                a[i] = std::clamp(i == 1 ? p[i] : std::min(p[i], q[i]), 0, static_cast<int>(i == 1 ? r.m_tall : r.m_size));
                b[i] = std::clamp(i == 1 ? q[i] : std::max(p[i], q[i]), 0, static_cast<int>(i == 1 ? r.m_tall : r.m_size));
            }
        }
        void paint(std::array<int, 3> from, std::array<int, 3> to, const Scope &scope, bool carve, const Code &extra = {})
        {
            Recipe::Step step{};
            step.origin = scope.origin;
            step.paint = carve ? Code{{Number, 0}} : code(true);
            if (eat("if"))
                step.when = code(true);
            if (!extra.empty())
            {
                const bool had = !step.when.empty();
                step.when.insert(step.when.end(), extra.begin(), extra.end());
                if (had)
                    step.when.push_back({And, 0});
            }
            uint64_t voxels = 1;
            box(from, to, scope.origin, step.from, step.to);
            for (int a = 0; a < 3; ++a)
            {
                voxels *= static_cast<uint64_t>(std::max(0, step.to[a] - step.from[a]));
            }
            closeGrove();
            work(voxels * (step.when.size() + (step.paint.size() > 1 ? step.paint.size() : 0) + 4) / 6);
            if (voxels == 0)
                return;
            if (r.m_steps.size() >= Recipe::MOST_STEPS)
                fail("This has too many steps.");
            r.m_steps.push_back(std::move(step));
        }
        static constexpr int INK = 11;
        static int rest_(int a, int b) { return (2 * a + (a < 0 ? -b : b)) / (2 * b); } // The nearest whole one
        std::array<int, 3> spot()
        {
            std::array<int, 3> at{};
            for (int &v : at) v = std::clamp(number(), -9999, 9999);
            return at;
        }
        void dab(std::array<int, 3> a, std::array<int, 3> b, int material) // Voxels from one to the other, both of them too
        {
            Recipe::Step step{};
            step.paint = Code{{Number, material}};
            for (size_t k = 0; k < 3; ++k)
            {
                const int most = static_cast<int>(k == 1 ? r.m_tall : r.m_size);
                step.from[k] = std::clamp(std::min(a[k], b[k]), 0, most), step.to[k] = std::clamp(std::max(a[k], b[k]) + 1, 0, most);
                if (step.from[k] >= step.to[k]) return;
            }
            closeGrove();
            work(8);
            if (r.m_steps.size() >= Recipe::MOST_STEPS) fail("This has too many steps.");
            r.m_steps.push_back(std::move(step));
        }
        // Plants that are sown one after the other grow together
        void closeGrove()
        {
            if (!m_sown)
                return;
            m_sown = false;
            int longest = 0;
            for (const auto &p : r.m_plants.back())
                longest = std::max(longest, p.genes.life + 1);
            moments(Recipe::Step::Sprout, static_cast<int>(r.m_plants.size()) - 1, longest);
        }
        void moments(Recipe::Step::Kind kind, int which, int count)
        {
            if (r.m_steps.size() + static_cast<size_t>(count) > Recipe::MOST_STEPS)
                fail("This has too many steps.");
            for (int i = 0; i < count; ++i)
            {
                Recipe::Step step{};
                step.kind = kind, step.which = which, step.moment = i;
                r.m_steps.push_back(std::move(step));
            }
        }
        void genes(Genes &g) // Words with a number each, in any order
        {
            static const std::vector<std::tuple<const char *, int Genes::*, int, int>> KNOWN{
                {"wood", &Genes::wood, 0, 255}, {"leaf", &Genes::leaf, 0, 255}, {"life", &Genes::life, 1, 200}, {"bare", &Genes::bare, 1, 200}, {"split", &Genes::split, 1, 100},
                {"angle", &Genes::angle, 0, 180}, {"around", &Genes::around, -360, 360}, {"share", &Genes::share, 0, 100}, {"up", &Genes::up, -40, 40},
                {"light", &Genes::light, -40, 40}, {"wander", &Genes::wander, 0, 40}, {"leaves", &Genes::leaves, 0, 15}, {"thick", &Genes::thick, 5, 60}};
            while ((*m_line)[m_at].kind != 'e')
            {
                const std::string name = word("the name of a gene, like life 60");
                const auto known = std::find_if(KNOWN.begin(), KNOWN.end(), [&](const auto &k) { return name == std::get<0>(k); });
                if (known == KNOWN.end())
                    fail("Plants have no gene called " + name + ".");
                g.*std::get<1>(*known) = std::clamp(number(), std::get<2>(*known), std::get<3>(*known));
            }
        }
        void solid(std::array<int, 3> from, std::array<int, 3> to, const Scope &scope, int material)
        {
            Recipe::Step step{};
            step.origin = scope.origin;
            step.paint = {{Number, material}};
            box(from, to, scope.origin, step.from, step.to);
            closeGrove();
            work(100);
            if (r.m_steps.size() >= Recipe::MOST_STEPS)
                fail("This has too many steps.");
            r.m_steps.push_back(std::move(step));
        }
        static void push(Code &c, uint8_t op, int v = 0) { c.push_back({op, v}); }
        // (2x - a)^2, for round things. Twice the size, so that a middle can be between two voxels.
        static void square(Code &c, uint8_t axis, int middle)
        {
            for (int i = 0; i < 2; ++i)
                push(c, Number, 2), push(c, axis), push(c, Times), push(c, Number, middle), push(c, Subtract), i ? push(c, Times) : void();
        }

        void block(size_t from, size_t to, Scope &scope, int deep)
        {
            if (deep > 12)
                fail("Shapes inside shapes inside shapes: this goes too deep.");
            for (size_t i = from; i < to; ++i)
            {
                r.m_line = static_cast<int>(i) + 1;
                work(40);
                m_line = &m_lines[i];
                m_scope = &scope;
                m_at = 0;
                m_spaced = false;
                if ((*m_line)[0].kind == 'e')
                    continue;
                const std::string verb = word("a verb to start with");
                if (verb == "end")
                    continue;
                if (verb == "repeat")
                {
                    const std::string name = newWord("a name to count with, like repeat i 0:5");
                    int a, b;
                    range(a, b);
                    done();
                    const bool had = scope.names.count(name);
                    const int before = had ? scope.names[name] : 0;
                    for (int v = a; v < b; ++v)
                    {
                        scope.names[name] = v;
                        work(20);
                        block(i + 1, m_ends[i], scope, deep + 1);
                    }
                    if (had) scope.names[name] = before; else scope.names.erase(name);
                    i = m_ends[i];
                    continue;
                }
                if (verb == "if")
                {
                    m_spaced = false;
                    const bool so = number();
                    done();
                    if (so)
                        block(i + 1, m_ends[i], scope, deep + 1);
                    i = m_ends[i];
                    continue;
                }
                if (verb == "lit") // lit f1 layer==0
                {
                    if (deep > 0 || m_events.size() >= 64)
                        fail(deep > 0 ? "lit can't be inside of anything else." : "That is more than 64 things that can happen.");
                    Recipe::Memory::Event e{Recipe::Memory::Event::Lit, word("the name of a key, like lit f1 score>3"), i, m_at, i + 1, i + 1};
                    number();
                    done();
                    m_events.push_back(e);
                    continue;
                }
                if (verb == "key" || verb == "when")
                {
                    if (deep > 0)
                        fail("A " + verb + " can't be inside of anything else.");
                    if (m_events.size() >= 64)
                        fail("That is more than 64 things that can happen.");
                    using Event = Recipe::Memory::Event;
                    Event e{Event::True, "", i, 1, i + 1, m_ends[i]};
                    if (verb == "key")
                    {
                        static const std::vector<std::string> KEYS{"f1", "f2", "f3", "f4", "f5", "up", "down", "left", "right", "draw", "next", "prev", "flip", "number"};
                        e.kind = Event::Key, e.key = word("the name of a key, like key f1 more");
                        if (std::find(KEYS.begin(), KEYS.end(), e.key) == KEYS.end())
                            fail("There is no key " + e.key + ". There are f1 to f5, up, down, left, right, draw, next, prev, flip and number.");
                        r.m_keys.push_back({e.key, (*m_line)[m_at].kind == 's' ? (*m_line)[m_at].text : ""});
                    }
                    else
                    {
                        const std::string &first = (*m_line)[m_at].text, &second = (*m_line)[std::min(m_at + 1, m_line->size() - 1)].text;
                        if (first == "tap" || first == "start") e.kind = first == "tap" ? Event::Tap : Event::Start, ++m_at;
                        else if ((first == "every" || first == "near") && second != "(") e.kind = first == "every" ? Event::Every : Event::Near, ++m_at;
                        e.at = m_at;
                        Scope with = scope; // What comes with it is known here too
                        for (const auto &[name, v] : COMES_WITH_IT)
                            with.names[name] = v;
                        m_scope = &with;
                        std::vector<int> asked;
                        m_spaced = e.kind != Event::True;
                        while ((*m_line)[m_at].kind != 'e' && asked.size() < 4)
                            asked.push_back(number());
                        done();
                        const size_t needs = e.kind == Event::Every || e.kind == Event::True ? 1 : e.kind == Event::Near ? 3 : 0;
                        if (asked.size() != needs)
                            m_scope = &scope, fail(e.kind == Event::Near ? "Say where and how near, like when near 40 60 12." : e.kind == Event::Every ? "Say how often, in thousandths of a second, like when every 500." : "Say when, like when score>=10, when tap, when start, when every 500, or when near 40 60 12.");
                        m_scope = &scope;
                    }
                    m_events.push_back(e);
                    i = m_ends[i];
                    continue;
                }
                if (verb == "live")
                {
                    Recipe::Life life;
                    life.origin = scope.origin;
                    m_spaced = true;
                    std::array<int, 3> from, to;
                    for (int a = 0; a < 3; ++a)
                        range(from[a], to[a]);
                    box(from, to, scope.origin, life.from, life.to);
                    for (int a = 0; a < 3; ++a)
                        life.to[a] = std::max(life.to[a], life.from[a]);
                    const int steps = std::clamp(number(), 0, 400);
                    done();
                    closeGrove();
                    if (r.m_lives.size() >= 64)
                        fail("That is more than 64 automata.");
                    for (size_t j = i + 1; j < m_ends[i]; ++j)
                    {
                        r.m_line = static_cast<int>(j) + 1;
                        m_line = &m_lines[j];
                        m_at = 0;
                        m_spaced = false;
                        if ((*m_line)[0].kind == 'e')
                            continue;
                        if (word("a rule, like become wood if near(wood)==1") != "become")
                            fail("Only rules go in here, like: become wood if near(wood)==1");
                        Code what = code(true), when;
                        if (eat("if"))
                            when = code(true);
                        done();
                        work(what.size() + when.size());
                        life.rules.emplace_back(std::move(what), std::move(when));
                    }
                    work(static_cast<uint64_t>(life.to[0] - life.from[0]) * (life.to[1] - life.from[1]) * (life.to[2] - life.from[2]));
                    for (const auto &[what, when] : life.rules)
                        for (const auto *c : {&what, &when})
                            for (const auto &op : *c)
                                life.restless |= op.code == Moment;
                    r.m_lives.push_back(std::move(life));
                    moments(Recipe::Step::Live, static_cast<int>(r.m_lives.size()) - 1, steps);
                    i = m_ends[i];
                    continue;
                }
                if (verb == "make")
                {
                    Shape shape{i + 1, m_ends[i], {}};
                    const std::string name = newWord("a name for the shape");
                    while ((*m_line)[m_at].kind != 'e')
                        shape.names.push_back(newWord("a name for each number the shape needs"));
                    m_shapes[name] = shape;
                    i = m_ends[i];
                    continue;
                }
                if (verb == "put")
                {
                    const std::string name = word("the name of a shape, like put stool 60 0 21");
                    const auto known = m_shapes.find(name);
                    if (known == m_shapes.end())
                        fail("No shape called " + name + " has been made yet.");
                    const Shape shape = known->second;
                    work(400);
                    Scope inside = scope;
                    m_spaced = true;
                    std::array<int, 3> to;
                    for (int a = 0; a < 3; ++a)
                        to[a] = std::clamp(number(), -100000, 100000);
                    inside.origin.at = scope.origin.point(to[0], to[1], to[2]);
                    for (int &a : inside.origin.at)
                        a = std::clamp(a, -100000, 100000);
                    for (const std::string &n : shape.names)
                        inside.names[n] = number();
                    if (eat("turn")) // Quarter turns
                        inside.origin.turn = (scope.origin.turn + rest(number(), 4)) % 4;
                    done();
                    block(shape.from, shape.to, inside, deep + 1);
                    r.m_line = static_cast<int>(i) + 1;
                    continue;
                }
                if (m_out && (verb == "world" || verb == "person" || verb == "walk" || verb == "stand" || verb == "spot" || verb == "lamp" || verb == "wire" || verb == "power" || verb == "grill" || verb == "gravity" || verb == "wind" || verb == "sway" || verb == "grip" || verb == "start" || verb == "hour" || verb == "day" || verb == "look" || verb == "slider" || verb == "value"))
                    fail("It is too late for " + verb + " once it has grown. That belongs outside of key and when.");
                if (verb == "set" || verb == "say" || verb == "buzz" || verb == "go" || verb == "again" || verb == "open")
                    does(verb, scope);
                else
                    simple(verb, scope);
                done();
            }
        }
        std::string filled(const std::string &text) // {score} becomes what score is
        {
            std::string said;
            for (size_t i = 0; i < text.size();)
            {
                const size_t close = text[i] == '{' ? text.find('}', i) : std::string::npos;
                if (close == std::string::npos)
                {
                    said += text[i++];
                    continue;
                }
                const auto *line = m_line;
                const size_t at = m_at;
                const std::vector<Token> inside = split(std::string_view(text).substr(i + 1, close - i - 1));
                m_line = &inside, m_at = 0, m_spaced = false;
                const std::string shown = std::to_string(number());
                done();
                m_line = line, m_at = at;
                said += shown;
                i = close + 1;
            }
            return said;
        }
    public:
        std::vector<Recipe::Shown> shown()
        {
            std::vector<Recipe::Shown> out;
            Scope scope = m_last;
            for (const auto &[name, v] : r.m_state)
                scope.names[name] = v;
            for (const auto &key : r.m_keys)
            {
                m_scope = &scope, m_work = 0;
                Recipe::Shown one{filled(key.label), false};
                for (const auto &e : m_events)
                    if (e.kind == Recipe::Memory::Event::Lit && e.key == key.name)
                        one.lit = one.lit || asks(e, {}).at(0) != 0;
                out.push_back(one);
            }
            m_scope = nullptr;
            return out;
        }
    private:
        // What only something that happens can do
        void does(const std::string &verb, Scope &scope)
        {
            if (!m_out)
                fail(verb + " belongs in a key or a when.");
            Recipe::Happened &out = *m_out;
            m_spaced = true;
            if (verb == "set") // set score score+1
            {
                const std::string name = word("the name of a slider or a value, like set score score+1");
                const auto known = m_changeable.find(name);
                if (known == m_changeable.end())
                    fail(name + " is not a slider or a value. Say value " + name + " 0 first, outside of this.");
                eat("=");
                m_spaced = false;
                const int before = r.m_state[name], now = std::clamp(number(), known->second.least, known->second.most);
                r.m_state[name] = scope.names[name] = now;
                out.again = out.again || (known->second.slider && now != before);
            }
            else if (verb == "say") // say You have {score}
            {
                const std::string text = (*m_line)[m_at++].text;
                out.said = filled(text);
            }
            else if (verb == "buzz")
                out.buzz = (*m_line)[m_at].kind == 'e' ? 1 : std::clamp(number(), 0, 3);
            else if (verb == "go") // go x z, and the way to face
            {
                const int x = number(), z = number();
                const auto at = scope.origin.voxel(std::clamp(x, -9999, 9999), 0, std::clamp(z, -9999, 9999));
                out.go = {at[0], at[2], (*m_line)[m_at].kind == 'e' ? -1 : rest(number(), 360)};
            }
            else if (verb == "again")
                out.again = true;
            else
                out.open = word("the name of a program, like open town");
        }
        void done()
        {
            if ((*m_line)[m_at].kind != 'e')
                fail("I didn't expect " + (*m_line)[m_at].text + " here.");
        }

        void simple(const std::string &verb, Scope &scope)
        {
            m_spaced = true;
            const bool carve = verb == "carve";
            if (verb == "box" || carve)
            {
                std::array<int, 3> from, to;
                for (int a = 0; a < 3; ++a)
                    range(from[a], to[a]);
                m_spaced = false;
                paint(from, to, scope, carve);
            }
            else if (verb == "ball" || verb == "tube") // ball x y z size, tube x from:to z size
            {
                std::array<int, 3> from, to, at;
                int high = 0;
                range(at[0], high);
                range(from[1], to[1]);
                at[1] = from[1];
                range(at[2], high);
                const int wide = std::clamp(number(), 0, 1000);
                m_spaced = false;
                Code round;
                const int even = wide % 2 == 0; // Its middle is then between two voxels
                square(round, X, 2 * at[0] - even);
                square(round, Z, 2 * at[2] - even);
                push(round, Add);
                if (verb == "ball")
                {
                    square(round, Y, 2 * at[1] - even);
                    push(round, Add);
                    from[1] = at[1] - wide / 2, to[1] = at[1] + wide / 2 + 1;
                }
                push(round, Number, wide * wide);
                push(round, Less);
                for (int a : {0, 2})
                    from[a] = at[a] - wide / 2, to[a] = at[a] + wide / 2 + 1;
                paint(from, to, scope, false, round);
            }
            else if (verb == "gravity") // gravity 40, in percent
                r.m_gravity = std::clamp(number(), 5, 300);
            else if (verb == "wind") r.m_wind = std::clamp(number(), 0, 100);
            else if (verb == "sway") r.m_sway = std::clamp(number(), 0, 100);
            else if (verb == "grip") // grip glass 15: how well that holds a foot, in percent
            {
                const int what = number();
                r.m_grips[what] = std::clamp(number(), 2, 200);
            }
            else if (verb == "start") // start 40 60, where someone can start to practise
            {
                const int x = number(), z = number();
                const auto at = scope.origin.point(x, 0, z);
                if (r.m_starts.size() < 200) r.m_starts.push_back({at[0], at[2]});
            }
            else if (verb == "hour") // hour 14, and minutes
            {
                const int hour = rest(number(), 24);
                r.m_hour = hour * 60 + ((*m_line)[m_at].kind == 'e' ? 0 : std::clamp(number(), 0, 59));
            }
            else if (verb == "day") // day 120, in seconds
            {
                r.m_day = std::clamp(number(), 0, 86400);
                if (r.m_day && r.m_day < 10) r.m_day = 10;
                if (r.m_hour < 0) r.m_hour = 8 * 60;
            }
            else if (verb == "model") // model cat 60 0 40 turn 1: its middle, and its foot
            {
                const std::string name = word("the name of a model, like model cat 60 0 40");
                std::array<int, 3> to;
                for (int &v : to) v = std::clamp(number(), -9999, 9999);
                Recipe::Step s;
                s.kind = Recipe::Step::Stamp;
                s.origin.at = scope.origin.point(to[0], to[1], to[2]);
                s.origin.turn = scope.origin.turn;
                if (eat("turn")) s.origin.turn = (scope.origin.turn + rest(number(), 4)) % 4;
                const auto known = Recipe::models().find(name);
                if (known == Recipe::models().end() || !known->second.tree)
                {
                    if (std::find(r.m_missing.begin(), r.m_missing.end(), name) == r.m_missing.end()) r.m_missing.push_back(name);
                    work(10);
                    // Something has to be there, or a place of nothing but models would be empty
                    s.from = s.to = {0, 0, 0}, s.which = -1;
                }
                else
                {
                    const Recipe::Model &m = known->second;
                    const auto [up, down] = Recipe::scale(r.m_fine, m.fine);
                    std::array<int, 3> size;
                    for (int a = 0; a < 3; ++a) size[a] = std::max(1, (m.to[a] - m.from[a]) * up / down);
                    work(static_cast<uint64_t>(size[0]) * size[1] * size[2] + 1000);
                    const auto a = s.origin.point(-size[0] / 2, 0, -size[2] / 2), b = s.origin.point(size[0] - size[0] / 2, size[1], size[2] - size[2] / 2);
                    const std::array<int, 3> most{static_cast<int>(r.m_size), static_cast<int>(r.m_tall), static_cast<int>(r.m_size)};
                    for (int i = 0; i < 3; ++i) s.from[i] = std::clamp(std::min(a[i], b[i]), 0, most[i]), s.to[i] = std::clamp(std::max(a[i], b[i]), 0, most[i]);
                    s.which = static_cast<int>(r.m_models.size());
                    r.m_models.push_back(m);
                    if (!m_out) r.m_placed.push_back({name, s.from, s.to, r.m_line});
                }
                closeGrove();
                r.m_steps.push_back(std::move(s));
                if (r.m_steps.size() > Recipe::MOST_STEPS) fail("That is too many steps.");
            }
            else if (verb == "map") // map walls edge(house, x, z)>0
            {
                const std::string name = newWord("a name for the map");
                m_spaced = false;
                const Code c = code(true);
                const int MAP = m_map;
                work(MAP * MAP * c.size() / 6);
                if (r.m_maps.size() >= 32)
                    fail("That is more than 32 things grown.");
                std::vector<uint8_t> out(MAP * MAP);
                for (int z = 0; z < MAP; ++z)
                    for (int x = 0; x < MAP; ++x)
                        out[z * MAP + x] = static_cast<uint8_t>(std::clamp(r.run(c, {x, 0, z, {}, 0}), 0, 255));
                r.m_maps.push_back(std::move(out));
                m_maps[name] = static_cast<int32_t>(r.m_maps.size()) - 1;
            }
            else if (verb == "kind") // kind pine life 70 angle 80 ...
            {
                const std::string name = newWord("a name for a kind of plant");
                Genes g;
                g.wood = scope.names["wood"], g.leaf = scope.names["matcha"];
                genes(g);
                m_kinds[name] = g;
            }
            else if (verb == "sprout") // sprout x y z pine, and any genes of its own
            {
                Recipe::Plant p;
                std::array<int, 3> own;
                for (int &v : own)
                    v = std::clamp(number(), -9999, 9999);
                const auto at = scope.origin.voxel(own[0], own[1], own[2]);
                p.x = at[0], p.y = at[1], p.z = at[2];
                const std::string name = word("a kind of plant, like sprout 40 0 64 pine");
                const auto known = m_kinds.find(name);
                if (known == m_kinds.end())
                    fail("There is no kind of plant called " + name + " yet. Say what it is like first: kind " + name + " life 60");
                p.genes = known->second;
                genes(p.genes);
                if (!m_sown)
                    r.m_plants.emplace_back(), m_sown = true;
                if (++m_plants > 400)
                    fail("That is more than 400 plants.");
                work(150000);
                r.m_plants.back().push_back(p);
            }
            else if (verb == "rooms") // rooms name x0:x1 z0:z1 count widest, and where they may be
            {
                const std::string name = newWord("a name for the plan");
                std::array<int, 4> in{};
                const int MAP = m_map;
                range(in[0], in[1]), range(in[2], in[3]);
                for (int &v : in)
                    v = std::clamp(v, 0, MAP);
                const int count = std::clamp(number(), 0, 255), widest = std::clamp(number(), 1, MAP);
                std::vector<uint8_t> free(MAP * MAP, 1);
                m_spaced = false;
                if (eat("if"))
                {
                    const Code c = code(true);
                    work(MAP * MAP * c.size() / 6);
                    for (int z = 0; z < MAP; ++z)
                        for (int x = 0; x < MAP; ++x)
                            free[z * MAP + x] = r.run(c, {x, 0, z, {}, 0}) != 0;
                }
                if (r.m_maps.size() >= 32)
                    fail("That is more than 32 things grown.");
                work(1500000);
                r.m_maps.push_back(rooms(m_map, m_seed + static_cast<uint32_t>(r.m_maps.size()) * 7919, std::move(free), in, count, widest));
                m_maps[name] = static_cast<int32_t>(r.m_maps.size()) - 1;
            }
            else if (verb == "write") // write x y z size ink SALOON. As read from in front, which is from -z.
            {
                // Letters three wide and five high, a digit for each row from the top
                static const std::map<char, std::string> LETTERS{
                    {'A', "25755"}, {'B', "65656"}, {'C', "34443"}, {'D', "65556"}, {'E', "74647"}, {'F', "74644"}, {'G', "34553"}, {'H', "55755"}, {'I', "72227"},
                    {'J', "11152"}, {'K', "55655"}, {'L', "44447"}, {'M', "57755"}, {'N', "65555"}, {'O', "25552"}, {'P', "65644"}, {'Q', "25573"}, {'R', "65655"},
                    {'S', "34216"}, {'T', "72222"}, {'U', "55557"}, {'V', "55552"}, {'W', "55775"}, {'X', "55255"}, {'Y', "55222"}, {'Z', "71247"},
                    {'0', "75557"}, {'1', "26227"}, {'2', "61247"}, {'3', "61216"}, {'4', "55711"}, {'5', "74616"}, {'6', "34757"}, {'7', "71222"}, {'8', "75757"}, {'9', "75716"}};
                std::array<int, 3> at;
                for (int &v : at)
                    v = std::clamp(number(), -9999, 9999);
                const int size = std::clamp(number(), 1, 16), ink = number();
                std::string words;
                while ((*m_line)[m_at].kind != 'e')
                    words += (words.empty() ? "" : " ") + (*m_line)[m_at++].text;
                int x = at[0] + (static_cast<int>(words.size()) * 4 - 1) * size / 2; // x is the middle
                for (char c : words)
                {
                    const auto letter = LETTERS.find(c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c);
                    if (letter != LETTERS.end())
                        for (int row = 0; row < 5; ++row)
                            for (int i = 0; i < 3; ++i)
                                if ((letter->second[row] - '0') >> (2 - i) & 1)
                                    solid({x - (i + 1) * size, at[1] + (4 - row) * size, at[2]}, {x - i * size, at[1] + (5 - row) * size, at[2] + 1}, scope, ink);
                    x -= 4 * size;
                }
            }
            else if (verb == "world")
            {
                const int size = number();
                if (size != 16 && size != 32 && size != 64 && size != 128 && size != 256 && size != 512 && size != 1024)
                    fail("A world is 16, 32, 64, 128, 256, 512 or 1024 voxels wide.");
                int tall = std::min(size, 256);
                if (eat("fine"))
                    r.m_fine = number();
                if (eat("tall"))
                    tall = std::clamp(number(), 16, 384);
                if (r.m_fine != 1 && r.m_fine != 2)
                    fail("fine is 1, or 2 for voxels half as long.");
                if (!r.m_maps.empty() && size > m_map)
                    fail("Say how big the world is before growing anything in it.");
                m_map = std::max(LEAST_MAP, size);
                if (!r.m_steps.empty())
                    fail("Say how big the world is before painting in it.");
                r.m_size = static_cast<uint32_t>(size), r.m_tall = static_cast<uint32_t>(tall);
            }
            else if (verb == "let")
            {
                const std::string name = newWord("a name, like let wall 40");
                eat("=");
                m_spaced = false;
                scope.names[name] = number();
            }
            else if (verb == "slider") // slider steps 12 3:40    # What it is, for whoever moves it
            {
                const std::string name = newWord("a name, like slider steps 12 3:40");
                m_spaced = true;
                int value = number();
                const int least = number();
                need(":", "A slider needs a number, and from where to where it can go, like slider steps 12 3:40.");
                const int most = number();
                if (most <= least || value < least || value > most)
                    fail(name + " is " + std::to_string(value) + ", and should be from " + std::to_string(least) + " to " + std::to_string(most) + ".");
                if (const auto now = r.m_state.find(name); now != r.m_state.end())
                    value = std::clamp(now->second, least, most);
                m_changeable[name] = {true, least, most};
                r.m_sliders.push_back(name);
                scope.names[name] = r.m_state[name] = value;
            }
            else if (verb == "look") // look fog mist, or look shape 1, which counts from 0
            {
                const auto listed = [](const auto &all, const auto &name) { std::string out; for (const auto &one : all) out += (out.empty() ? "" : ", ") + name(one); return out; };
                const std::string kinds = listed(Recipe::LOOKS(), [](const auto &l) { return l.first; }), what = word("what to look at: " + kinds);
                const auto kind = std::find_if(Recipe::LOOKS().begin(), Recipe::LOOKS().end(), [&](const auto &l) { return l.first == what; });
                if (kind == Recipe::LOOKS().end()) fail("There is no look " + what + ". There are " + kinds + ".");
                const Token &t = (*m_line)[m_at];
                const auto which = std::find(kind->second.begin(), kind->second.end(), t.text);
                if (t.kind == 'w' && which != kind->second.end()) ++m_at, r.m_look[what] = *which;
                else if (t.kind == 'e' || (t.kind == 'w' && !scope.names.count(t.text))) fail("look " + what + " is one of " + listed(kind->second, [](const auto &w) { return w; }) + ", or a number that counts them from 0.");
                else r.m_look[what] = kind->second[static_cast<size_t>(rest(number(), static_cast<int>(kind->second.size())))];
            }
            else if (verb == "jelly") // jelly cream 5
            {
                const int material = number();
                r.m_jelly[std::clamp(material, 0, static_cast<int>(Recipe::materials().size()) - 1)] = std::clamp(number(), 0, 100);
            }
            else if (verb == "value") // A number that can change without growing it all again
            {
                const std::string name = newWord("a name, like value score 0");
                m_spaced = false;
                const int value = number();
                m_changeable[name] = {false, INT32_MIN, INT32_MAX};
                scope.names[name] = r.m_state.try_emplace(name, value).first->second;
            }
            else if (verb == "origin")
            {
                for (int a = 0; a < 3; ++a)
                    scope.origin.at[a] = std::clamp(number(), -100000, 100000);
            }
            else if (verb == "grow" || verb == "rule")
            {
                const std::string name = newWord("a name for what grows");
                if (r.m_maps.size() >= 32)
                    fail("That is more than 32 things grown.");
                if (verb == "rule") // rule cloth 90, and maybe wide 64 after 100 if x==32
                {
                    const int code_ = std::clamp(number(), 0, 255);
                    int wide = 0, after = 0;
                    if (eat("wide")) wide = std::clamp(number(), 1, m_map);
                    if (eat("after")) after = std::clamp(number(), 0, 2000);
                    m_spaced = false;
                    if (!eat("if") && !wide && !after)
                        r.m_maps.push_back(stripes(m_map, code_));
                    else
                    {
                        const bool open = wide == 0; // With so much room at its sides that it can't come round into sight
                        const int side = open ? m_map + after : 0, all = open ? m_map + 2 * side : wide;
                        std::vector<uint8_t> row(static_cast<size_t>(all));
                        const Code start = (*m_line)[m_at].kind == 'e' ? Code{} : code(true);
                        work(static_cast<uint64_t>(all) * (m_map + after) / 4 + static_cast<uint64_t>(all) * start.size());
                        for (int x = 0; x < all; ++x)
                            row[static_cast<size_t>(x)] = start.empty() ? x == all / 2 : r.run(start, {x - side, 0, 0, {}, 0}) != 0;
                        r.m_maps.push_back(stripes(m_map, code_, std::move(row), side, after));
                    }
                }
                else
                {
                    const int percent = std::clamp(number(), 0, 100);
                    const int salt = (*m_line)[m_at].kind == 'e' ? static_cast<int>(r.m_maps.size()) * 7919 : number();
                    const int steps = (*m_line)[m_at].kind == 'e' ? 4 : std::clamp(number(), 0, 40);
                    work(100000 * static_cast<uint64_t>(steps + 1));
                    r.m_maps.push_back(blots(m_map, m_seed + static_cast<uint32_t>(salt), percent, steps));
                }
                m_maps[name] = static_cast<int32_t>(r.m_maps.size()) - 1;
            }
            else if (verb == "person")
            {
                const std::string name = word("who it is, like person manager 40 64");
                const auto &looks = Recipe::looks();
                const auto look = std::find(looks.begin(), looks.end(), name);
                if (look == looks.end())
                    fail("I don't know anyone called " + name + ".");
                if (r.m_people.size() >= 8)
                    fail("Eight people are the most there can be.");
                Recipe::Person p;
                p.look = static_cast<int>(look - looks.begin());
                const auto place = [&](int &x, int &z) { x = std::clamp(x, -9999, 9999), z = std::clamp(z, -9999, 9999); const auto at = scope.origin.voxel(x, 0, z); x = at[0], z = at[2]; };
                p.x = number();
                p.z = number();
                place(p.x, p.z);
                p.fromX = p.x - 24, p.toX = p.x + 24, p.fromZ = p.z - 24, p.toZ = p.z + 24;
                if ((*m_line)[m_at].kind != 'e') // Where they may go
                {
                    range(p.fromX, p.toX), range(p.fromZ, p.toZ);
                    place(p.fromX, p.fromZ), place(p.toX, p.toZ);
                    if (p.fromX > p.toX) std::swap(p.fromX, p.toX);
                    if (p.fromZ > p.toZ) std::swap(p.fromZ, p.toZ);
                }
                const int most = static_cast<int>(r.m_size) - 1;
                for (int *v : {&p.x, &p.z, &p.fromX, &p.toX, &p.fromZ, &p.toZ})
                    *v = std::clamp(*v, 0, most);
                r.m_people.push_back(p);
            }
            else if (verb == "stand" || verb == "walk") // stand x y z [degrees], walk x z [degrees]
            {
                std::array<int, 3> own{};
                own[0] = std::clamp(number(), -9999, 9999);
                own[1] = verb == "stand" ? std::clamp(number(), -9999, 9999) : 0;
                own[2] = std::clamp(number(), -9999, 9999);
                const auto at = scope.origin.voxel(own[0], own[1], own[2]);
                r.m_view = {at[0], at[1], at[2], 0, 0}; // To walk, the height is that of the ground there
                r.m_view[3] = rest(((*m_line)[m_at].kind == 'e' ? 0 : rest(number(), 360)) + 90 * scope.origin.turn, 360);
                r.m_view[4] = verb == "walk";
            }
            else if (verb == "spot") // spot kind x z
            {
                Recipe::Spot spot;
                spot.kind = std::clamp(number(), 0, 2);
                const int x = std::clamp(number(), -9999, 9999), z = std::clamp(number(), -9999, 9999);
                const auto at = scope.origin.voxel(x, 0, z);
                const int most = static_cast<int>(r.m_size) - 1;
                spot.x = std::clamp(at[0], 0, most), spot.z = std::clamp(at[2], 0, most);
                if (r.m_spots.size() >= 32)
                    fail("That is more than 32 spots.");
                r.m_spots.push_back(spot);
            }
            else if (verb == "lamp") // lamp x y z colour [reach] [flame or bulb]
            {
                Recipe::Lamp lamp;
                const auto own = spot();
                lamp.at = scope.origin.voxel(own[0], own[1], own[2]);
                lamp.material = std::clamp(number(), 1, static_cast<int>(Recipe::materials().size()) - 1);
                if ((*m_line)[m_at].kind != 'e' && (*m_line)[m_at].text != "flame" && (*m_line)[m_at].text != "bulb") lamp.reach = std::clamp(number(), 4, 200);
                if (eat("bulb")) lamp.flame = false;
                else eat("flame");
                if (r.m_lamps.size() >= Recipe::MOST_LAMPS) fail("That is more than 64 lamps.");
                r.m_lamps.push_back(lamp);
                dab(lamp.at, lamp.at, lamp.material);
            }
            else if (verb == "wire") // wire x y z x y z [how far it hangs down]
            {
                const auto a = spot(), b = spot();
                const int sag = (*m_line)[m_at].kind == 'e' ? 0 : std::clamp(number(), 0, 200);
                if (r.m_wires.size() >= Recipe::MOST_WIRES) fail("That is more than 96 wires.");
                const auto p = scope.origin.voxel(a[0], a[1], a[2]), q = scope.origin.voxel(b[0], b[1], b[2]);
                const int long_ = std::min(2000, std::max({std::abs(q[0] - p[0]), std::abs(q[1] - p[1]) + 4 * sag, std::abs(q[2] - p[2]), 1}));
                Recipe::Wire wire;
                for (int i = 0; i <= long_; ++i)
                {
                    const auto between = [&](int from, int to) { return from + rest_((to - from) * i, long_); };
                    const std::array<int, 3> at{between(p[0], q[0]), between(p[1], q[1]) - rest_(4 * sag * i / long_ * (long_ - i), long_), between(p[2], q[2])};
                    if (wire.along.empty() || wire.along.back() != at) wire.along.push_back(at);
                }
                for (size_t i = 0, j; i < wire.along.size(); i = j) // As long pieces as go straight on
                {
                    int along = -1;
                    for (j = i + 1; j < wire.along.size(); ++j)
                    {
                        int changes = 0, which = 0;
                        for (int k = 0; k < 3; ++k) if (wire.along[j][static_cast<size_t>(k)] != wire.along[j - 1][static_cast<size_t>(k)]) ++changes, which = k;
                        if (changes != 1 || (along >= 0 && which != along)) break;
                        along = which;
                    }
                    dab(wire.along[i], wire.along[j - 1], INK);
                }
                r.m_wires.push_back(std::move(wire));
            }
            else if (verb == "power") // power x y z: what touches this has it
            {
                const auto own = spot();
                if (r.m_powers.size() >= 16) fail("That is more than 16 places where power comes from.");
                r.m_powers.push_back(scope.origin.voxel(own[0], own[1], own[2]));
            }
            else if (verb == "grill")
            {
                std::array<int, 3> at;
                for (int a = 0; a < 3; ++a)
                    at[a] = std::clamp(number(), -9999, 9999);
                at = scope.origin.voxel(at[0], at[1], at[2]);
                r.m_grill = at;
            }
            else
                fail("I don't know how to " + verb + ".");
        }

        using Shape = RecipeShape;
        Recipe &r;
        uint32_t m_seed;
        std::vector<std::vector<Token>> m_lines;
        std::vector<size_t> m_ends;
        std::map<std::string, int32_t> m_maps;
        std::map<std::string, Shape> m_shapes;
        std::map<std::string, Genes> m_kinds;
        std::map<std::string, Recipe::Memory::Changeable> m_changeable;
        std::vector<Recipe::Memory::Event> m_events;
        Scope m_last;
        Recipe::Happened *m_out{nullptr}; // While something happens: what comes of it
        int m_map{LEAST_MAP};
        bool m_sown{false};
        int m_plants{0};
        const std::vector<Token> *m_line{nullptr};
        const Scope *m_scope{nullptr};
        size_t m_at{0};
        uint64_t m_work{0};
        int m_deep{0}, m_most{0}, m_nested{0};
        bool m_voxel{false}, m_spaced{false};
    };

    Recipe::Recipe(std::string_view text, uint32_t seed, State state) : m_seed(seed), m_state(std::move(state))
    {
        try
        {
            RecipeReader reader(*this, text, seed);
            if (m_steps.empty())
                m_line = 0, m_error = "There is nothing in this place yet. Try: box 0:128 0:4 0:128 cream";
            else if (!reader.events().empty())
            {
                // Everything is tried once, to find what is wrong with it now and not when it happens
                const State before = m_state;
                const size_t steps = m_steps.size(), maps = m_maps.size(), lives = m_lives.size(), plants = m_plants.size();
                const auto events = reader.events();
                for (const auto &e : events)
                {
                    Happened tried;
                    reader.happen(e, COMES_WITH_IT, tried);
                    m_state = before;
                    m_steps.resize(steps), m_maps.resize(maps), m_lives.resize(lives), m_plants.resize(plants);
                }
            }
            if (!m_keys.empty())
                reader.shown();
            m_memory = std::make_shared<Memory>();
            reader.remember(*m_memory);
            std::erase_if(m_state, [&](const auto &s) { return !m_memory->changeable.count(s.first); });
        }
        catch (const std::exception &e)
        {
            m_error = e.what();
            m_steps.clear();
            m_people.clear();
            m_spots.clear();
            m_lamps.clear(), m_wires.clear(), m_powers.clear();
            m_keys.clear();
        }
        if (m_error.empty())
            m_line = 0;
        m_voxels.clear(static_cast<int>(m_size), static_cast<int>(m_tall));
    }

    std::vector<char> Recipe::shining() const
    {
        const auto there = [&](const std::array<int, 3> &p) { return p[0] >= 0 && p[1] >= 0 && p[2] >= 0 && static_cast<uint32_t>(std::max(p[0], p[2])) < m_size && static_cast<uint32_t>(p[1]) < m_tall && this->get(static_cast<uint32_t>(p[0]), static_cast<uint32_t>(p[1]), static_cast<uint32_t>(p[2])) != 0; };
        const auto touch = [](const std::array<int, 3> &a, const std::array<int, 3> &b) { return std::abs(a[0] - b[0]) <= 2 && std::abs(a[1] - b[1]) <= 2 && std::abs(a[2] - b[2]) <= 2; };
        std::vector<char> whole(m_wires.size(), 1), live(m_wires.size(), 0), out(m_lamps.size(), 0);
        for (size_t i = 0; i < m_wires.size(); ++i)
            for (const auto &p : m_wires[i].along)
                if (!there(p)) { whole[i] = 0; break; }
        std::vector<size_t> next;
        const auto reach = [&](const std::array<int, 3> &at) { for (size_t i = 0; i < m_wires.size(); ++i) if (whole[i] && !live[i] && (touch(at, m_wires[i].along.front()) || touch(at, m_wires[i].along.back()))) live[i] = 1, next.push_back(i); };
        for (const auto &p : m_powers) if (there(p)) reach(p);
        while (!next.empty())
        {
            const Wire &w = m_wires[next.back()];
            next.pop_back();
            reach(w.along.front()), reach(w.along.back());
        }
        for (size_t i = 0; i < m_lamps.size(); ++i)
        {
            const Lamp &l = m_lamps[i];
            if (!there(l.at)) continue;
            out[i] = l.flame || std::any_of(m_powers.begin(), m_powers.end(), [&](const auto &p) { return there(p) && touch(p, l.at); });
            for (size_t w = 0; !out[i] && w < m_wires.size(); ++w) out[i] = live[w] && (touch(l.at, m_wires[w].along.front()) || touch(l.at, m_wires[w].along.back()));
        }
        return out;
    }
    bool Recipe::lively() const { return m_memory && !m_memory->events.empty(); }

    bool Recipe::timed() const
    {
        return m_memory && std::any_of(m_memory->events.begin(), m_memory->events.end(), [](const auto &e) { return e.kind == Memory::Event::Every || e.kind == Memory::Event::Near; });
    }
    bool Recipe::taps() const
    {
        return m_memory && std::any_of(m_memory->events.begin(), m_memory->events.end(), [](const auto &e) { return e.kind == Memory::Event::Tap; });
    }
    void Recipe::follow(const Recipe &before)
    {
        m_started = before.m_started, m_you = before.m_you;
        if (m_memory && before.m_memory && m_memory->events.size() == before.m_memory->events.size())
            for (size_t i = 0; i < m_memory->events.size(); ++i)
                m_memory->events[i].held = before.m_memory->events[i].held, m_memory->events[i].waited = before.m_memory->events[i].waited;
    }
    bool Recipe::goOn(Recipe &before)
    {
        if (!good() || !before.good() || m_done || before.m_done < before.m_steps.size() || before.m_steps.size() > m_steps.size() || m_seed != before.m_seed || m_size != before.m_size || m_tall != before.m_tall || m_fine != before.m_fine)
            return false;
        for (size_t i = 0; i < before.m_plants.size(); ++i) // Another plant sown next to one would have grown with it
            if (i >= m_plants.size() || m_plants[i].size() != before.m_plants[i].size())
                return false;
        m_voxels = std::move(before.m_voxels);
        m_groves = std::move(before.m_groves);
        m_dirty = std::move(before.m_dirty);
        m_life = before.m_life;
        m_done = before.m_steps.size();
        before.m_steps.clear(), before.m_done = 0;
        return true;
    }
    std::optional<Recipe::Touched> Recipe::look(std::array<double, 3> from, std::array<double, 3> way, double most) const
    {
        const std::array<double, 3> size{static_cast<double>(m_size), static_cast<double>(m_tall), static_cast<double>(m_size)};
        double t = 0;
        for (int a = 0; a < 3; ++a) // To where it enters
            if (way[a] != 0)
                t = std::max(t, std::min(-from[a] / way[a], (size[a] - from[a]) / way[a]));
        std::array<int, 3> at, step;
        std::array<double, 3> next, each;
        for (int a = 0; a < 3; ++a)
        {
            const double p = from[a] + way[a] * (t + 1e-6);
            if (!(p > -2 && p < size[a] + 2))
                return {};
            at[a] = static_cast<int>(std::floor(p)), step[a] = way[a] > 0 ? 1 : -1;
            each[a] = way[a] != 0 ? std::abs(1 / way[a]) : 1e30;
            next[a] = way[a] != 0 ? (at[a] + (way[a] > 0) - from[a]) / way[a] : 1e30;
        }
        auto beside = at;
        for (int i = 0; i < 4000 && t <= most; ++i)
        {
            if (voxel(at[0], at[1], at[2]))
                return Touched{at, beside};
            const int a = next[0] <= next[1] && next[0] <= next[2] ? 0 : next[1] <= next[2] ? 1 : 2;
            beside = at, at[a] += step[a], t = next[a], next[a] += each[a];
        }
        return {};
    }
    std::vector<Recipe::Shown> Recipe::shown()
    {
        if (!good() || !m_memory)
            return {};
        RecipeReader reader(*this, std::move(*m_memory));
        std::vector<Shown> out;
        try { out = reader.shown(); }
        catch (const std::exception &)
        {
            for (const Key &key : m_keys)
                out.push_back({key.label, false});
        }
        reader.remember(*m_memory);
        return out;
    }

    // which says for each event whether it is one that happens now
    template <class Which>
    Recipe::Happened Recipe::happen(Which which, const State &given)
    {
        Happened out;
        if (!good() || !lively() || m_done < m_steps.size())
            return out;
        State all = COMES_WITH_IT;
        all["youx"] = m_you[0], all["youz"] = m_you[1];
        for (const auto &[name, v] : given)
            all[name] = v;
        RecipeReader reader(*this, std::move(*m_memory));
        const size_t maps = m_maps.size();
        const auto clean = [&] { m_steps.clear(), m_lives.clear(), m_plants.clear(), m_groves.clear(), m_maps.resize(maps), m_done = 0; };
        const auto run_ = [&](size_t i)
        {
            clean();
            const auto e = reader.events()[i];
            reader.happen(e, all, out);
            out.painted = out.painted || !m_steps.empty();
            grow(m_steps.size());
        };
        try
        {
            using Event = Memory::Event;
            for (size_t i = 0; i < reader.events().size(); ++i)
                if (reader.events()[i].kind != Event::True && reader.events()[i].kind != Event::Lit && which(reader, reader.events()[i], all))
                    run_(i);
            // What has become true because of it. That can make something else true, but not for ever.
            for (int round = 0, more = 1; more && round < 8; ++round)
            {
                more = 0;
                for (size_t i = 0; i < reader.events().size(); ++i)
                    if (reader.events()[i].kind == Event::True)
                    {
                        const bool so = reader.asks(reader.events()[i], all).at(0) != 0, was = reader.events()[i].held;
                        reader.events()[i].held = so;
                        if (so && !was)
                            run_(i), more = 1;
                    }
            }
            m_line = 0;
        }
        catch (const std::exception &e)
        {
            out.wrong = e.what(), out.any = true;
        }
        clean();
        reader.remember(*m_memory);
        return out;
    }
    Recipe::Happened Recipe::press(const std::string &key, int typed)
    {
        return happen([&](RecipeReader &, const Memory::Event &e, const State &) { return e.kind == Memory::Event::Key && e.key == key; }, {{"typed", typed}});
    }
    Recipe::Happened Recipe::tap(std::array<int, 3> at, std::array<int, 3> beside)
    {
        const Frame &f = m_memory ? m_memory->scope.origin : Frame{};
        const auto a = f.inside(at[0], at[1], at[2]), b = f.inside(beside[0], beside[1], beside[2]);
        return happen([](RecipeReader &, const Memory::Event &e, const State &) { return e.kind == Memory::Event::Tap; },
                      {{"tapx", a[0]}, {"tapy", a[1]}, {"tapz", a[2]}, {"besidex", b[0]}, {"besidey", b[1]}, {"besidez", b[2]}});
    }
    Recipe::Happened Recipe::pass(int time, int x, int z)
    {
        if (!m_memory || m_done < m_steps.size())
            return {};
        const auto you = m_memory->scope.origin.inside(x, 0, z);
        if (x > -100000)
            m_you = {you[0], you[2]};
        const bool starts = !m_started;
        m_started = true;
        return happen([&](RecipeReader &reader, Memory::Event &e, const State &all)
        {
            if (e.kind == Memory::Event::Start)
                return starts;
            if (e.kind == Memory::Event::Every)
            {
                const int often = std::max(16, reader.asks(e, all).at(0));
                e.waited += time;
                if (e.waited < often)
                    return false;
                e.waited = std::min(e.waited - often, often); // If it can't keep up, it doesn't try to catch up for ever
                return true;
            }
            if (e.kind != Memory::Event::Near || x < -99999)
                return false;
            const auto where = reader.asks(e, all);
            const int64_t dx = you[0] - where.at(0), dz = you[2] - where.at(1), far = where.at(2) + (e.held ? 3 : 0); // Not in and out at its edge
            const bool so = dx * dx + dz * dz <= far * far, was = e.held;
            e.held = so;
            return so && !was;
        }, {});
    }

    void Recipe::grow(size_t step)
    {
        m_dirty.resize(static_cast<size_t>(chunks()) * chunks() * stories());
        for (; m_done < std::min(step, m_steps.size()); ++m_done)
        {
            const Step &s = m_steps[m_done];
            if (s.kind == Step::Live)
            {
                live(m_lives[s.which], s.moment);
                continue;
            }
            if (s.kind == Step::Sprout)
            {
                if (s.moment == 0)
                {
                    m_groves.emplace_back(static_cast<int>(m_size), mix(m_seed, static_cast<uint32_t>(s.which)));
                    for (const Plant &p : m_plants[s.which])
                        m_groves.back().plant(p.x, p.y, p.z, p.genes);
                }
                const int n = static_cast<int>(m_size), t = static_cast<int>(m_tall);
                const auto inside = [n, t](int x, int y, int z) { return x >= 0 && y >= 0 && z >= 0 && x < n && y < t && z < n; };
                m_groves.back().grow([&](int x, int y, int z) { return inside(x, y, z) ? voxel(x, y, z) : -1; },
                                     [&](int x, int y, int z, int m) { if (inside(x, y, z) && m < static_cast<int>(materials().size())) m_voxels.set(x, y, z, static_cast<uint8_t>(m)), changed(x, y, z); });
                continue;
            }
            if (s.kind == Step::Stamp && (s.which < 0 || s.which >= static_cast<int>(m_models.size()) || s.from[0] >= s.to[0] || s.from[1] >= s.to[1] || s.from[2] >= s.to[2]))
                continue;
            for (int z = s.from[2] - 1; z <= s.to[2] + CHUNK - 1; z += CHUNK)
                for (int y = s.from[1] - 1; y <= s.to[1] + CHUNK - 1; y += CHUNK)
                    for (int x = s.from[0] - 1; x <= s.to[0] + CHUNK - 1; x += CHUNK)
                        changed(std::min(x, s.to[0]), std::min(y, s.to[1]), std::min(z, s.to[2]));
            if (s.kind == Step::Stamp)
            {
                const Model &m = m_models[static_cast<size_t>(s.which)];
                const auto [up, down] = scale(m_fine, m.fine);
                const int wide = std::max(1, (m.to[0] - m.from[0]) * up / down), deep = std::max(1, (m.to[2] - m.from[2]) * up / down);
                for (int z = s.from[2]; z < s.to[2]; ++z)
                    for (int y = s.from[1]; y < s.to[1]; ++y)
                        for (int x = s.from[0]; x < s.to[0]; ++x)
                        {
                            const auto at = s.origin.inside(x, y, z);
                            const std::array<int, 3> own{m.from[0] + (at[0] + wide / 2) * down / up, m.from[1] + at[1] * down / up, m.from[2] + (at[2] + deep / 2) * down / up};
                            if (own[0] < m.from[0] || own[1] < m.from[1] || own[2] < m.from[2] || own[0] >= m.to[0] || own[1] >= m.to[1] || own[2] >= m.to[2]) continue;
                            if (const Material what = m.tree->get(static_cast<uint32_t>(own[0]), static_cast<uint32_t>(own[1]), static_cast<uint32_t>(own[2]))) m_voxels.set(x, y, z, static_cast<uint8_t>(what));
                        }
                continue;
            }
            const bool plain = s.paint.size() == 1 && s.paint[0].code == Number;
            const int most = static_cast<int>(materials().size());
            for (int z = s.from[2]; z < s.to[2]; ++z)
                for (int y = s.from[1]; y < s.to[1]; ++y)
                    for (int x = s.from[0]; x < s.to[0]; ++x)
                    {
                        const auto [u, v, w] = s.origin.inside(x, y, z);
                        const Where at{u, v, w, s.origin, 0};
                        if (!s.when.empty() && !run(s.when, at))
                            continue;
                        const int m = plain ? s.paint[0].value : run(s.paint, at);
                        m_voxels.set(x, y, z, static_cast<uint8_t>(m >= 0 && m < most ? m : 0));
                    }
        }
    }

    // Every voxel looks around, and then all of them change at once. Empty space far from anything
    // is not asked, so nothing comes from nothing.
    void Recipe::live(const Life &life, int moment)
    {
        const int n = static_cast<int>(m_size), t = static_cast<int>(m_tall);
        const auto open = [&](int at) // The voxels around this one, that have something next to them now
        {
            const int x = at % n, y = at / n % t, z = at / n / t;
            for (int k = std::max(z - 1, life.from[2]); k <= std::min(z + 1, life.to[2] - 1); ++k)
                for (int j = std::max(y - 1, life.from[1]); j <= std::min(y + 1, life.to[1] - 1); ++j)
                    for (int i = std::max(x - 1, life.from[0]); i <= std::min(x + 1, life.to[0] - 1); ++i)
                        if (!m_seen.get(i, j, k))
                            m_seen.set(i, j, k, 1), m_close.push_back((k * t + j) * n + i);
        };
        if (moment == 0)
        {
            m_close.clear();
            m_seen.clear(n, t);
            for (int z = std::max(0, life.from[2] - 1); z < std::min(n, life.to[2] + 1); ++z)
                for (int y = std::max(0, life.from[1] - 1); y < std::min(t, life.to[1] + 1); ++y)
                    for (int x = std::max(0, life.from[0] - 1); x < std::min(n, life.to[0] + 1); ++x)
                        if (m_voxels.get(x, y, z))
                            open((z * t + y) * n + x);
        }
        else if (!life.restless)
        { // The rules only feel what is next to them. Where nothing has changed, nothing will.
            for (int at : m_close)
                m_seen.set(at % n, at / n % t, at / n / t, 0);
            m_close.clear();
            for (int at : m_changed)
                open(at);
        }
        std::vector<std::pair<int, uint8_t>> changes;
        for (int at : m_close)
        {
            const auto own = life.origin.inside(at % n, at / n % t, at / n / t);
            const Where w{own[0], own[1], own[2], life.origin, moment};
            for (const auto &[what, when] : life.rules)
            {
                m_life -= static_cast<int64_t>(when.size() + 2);
                for (const Op &op : when)
                    m_life -= op.code == Near || op.code == Side ? 25 : 0;
                if (!when.empty() && !run(when, w))
                    continue;
                const int m = run(what, w);
                const auto become = static_cast<uint8_t>(m >= 0 && m < static_cast<int>(materials().size()) ? m : 0);
                if (become != m_voxels.get(at % n, at / n % t, at / n / t))
                    changes.emplace_back(at, become);
                break;
            }
            if (m_life < 0) // It has used up what one place may ask for, and stays as it is
            {
                m_changed.clear();
                return;
            }
        }
        m_changed.clear();
        for (const auto &[at, m] : changes)
        {
            m_voxels.set(at % n, at / n % t, at / n / t, m);
            changed(at % n, at / n % t, at / n / t);
            m_changed.push_back(at);
            if (m && life.restless)
                open(at);
        }
    }

    // A voxel at the edge of a chunk also shows or hides faces of the next one
    void Recipe::changed(int x, int y, int z)
    {
        const int n = static_cast<int>(m_size), t = static_cast<int>(m_tall), c = chunks();
        for (int k = std::max(0, z - 1) / CHUNK; k <= std::min(n - 1, z + 1) / CHUNK; ++k)
            for (int j = std::max(0, y - 1) / CHUNK; j <= std::min(t - 1, y + 1) / CHUNK; ++j)
                for (int i = std::max(0, x - 1) / CHUNK; i <= std::min(n - 1, x + 1) / CHUNK; ++i)
                    m_dirty[(k * stories() + j) * c + i] = 1;
    }
    void Recipe::put(int x, int y, int z, Material material)
    {
        const int n = static_cast<int>(m_size);
        if (x < 0 || y < 0 || z < 0 || x >= n || z >= n || y >= static_cast<int>(m_tall) || m_voxels.empty()) return;
        m_voxels.set(x, y, z, static_cast<uint8_t>(material)), changed(x, y, z);
    }
    std::vector<int16_t> Recipe::floors(int most, int x0, int z0, int x1, int z1) const
    {
        const int t = static_cast<int>(m_tall), need = 30 * m_fine;
        std::vector<int16_t> out(static_cast<size_t>((x1 - x0) * (z1 - z0) * most), -1);
        for (int z = z0; z < z1; ++z)
            for (int x = x0; x < x1; ++x)
            {
                int16_t *here = &out[static_cast<size_t>(((z - z0) * (x1 - x0) + x - x0) * most)];
                int solid = -1, found = 0;
                for (int y = 0; y < t && found < most; ++y)
                    if (this->voxel(x, y, z)) solid = y;
                    else if (solid >= 0 && y - solid == need) here[found++] = static_cast<int16_t>(solid + 1);
                if (found < most && solid >= 0 && solid + 1 < t && t - 1 - solid < need) here[found] = static_cast<int16_t>(solid + 1);
            }
        return out;
    }
    std::vector<int> Recipe::changes()
    {
        std::vector<int> out;
        for (size_t i = 0; i < m_dirty.size(); ++i)
            if (m_dirty[i])
                out.push_back(static_cast<int>(i)), m_dirty[i] = 0;
        return out;
    }
    std::vector<MeshVertex> Recipe::chunk(int which, uint32_t step) const
    {
        const int c = chunks(), x0 = which % c * CHUNK, y0 = which / c % stories() * CHUNK, z0 = which / c / stories() * CHUNK;
        if (step > 1)
        {
            VoxDag tree{6};
            tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material { return static_cast<Material>(voxel(x0 + x, y0 + y, z0 + z)); });
            return meshTree(tree, step, {}, true);
        }
        constexpr int M = CHUNK + 2;
        const int n = static_cast<int>(m_size), t = static_cast<int>(m_tall);
        std::vector<uint8_t> grid(static_cast<size_t>(M) * M * M);
        for (int z = std::max(0, z0 - 1); z < std::min(n, z0 + CHUNK + 1); ++z)
            for (int y = std::max(0, y0 - 1); y < std::min(t, y0 + CHUNK + 1); ++y)
            {
                uint8_t *row = &grid[static_cast<size_t>(((z - z0 + 1) * M + y - y0 + 1) * M + 1)];
                for (int x = std::max(0, x0 - 1), to = std::min(n, x0 + CHUNK + 1); x < to;)
                {
                    const int next = std::min(to, (x | (Blocks::SIDE - 1)) + 1);
                    if (const uint8_t *b = m_voxels.block(x >> Blocks::SHIFT, y >> Blocks::SHIFT, z >> Blocks::SHIFT))
                        std::copy(b + Blocks::within(x, y, z), b + Blocks::within(x, y, z) + (next - x), row + (x - x0));
                    x = next;
                }
            }
        return meshGrid(grid, CHUNK);
    }

    std::vector<int16_t> Recipe::floors(int most) const
    {
        const int n = static_cast<int>(m_size), t = static_cast<int>(m_tall), need = 30 * m_fine;
        constexpr int S = Blocks::SIDE;
        std::vector<int16_t> out(static_cast<size_t>(n) * n * most, -1);
        std::array<int, S * S> solid, found; // Of the columns over one block
        for (int k = 0; k < n; k += S)
            for (int i = 0; i < n; i += S)
            {
                solid.fill(-1), found.fill(0);
                const auto here = [&](int c) { return &out[(static_cast<size_t>(k + c / S) * n + i + c % S) * most]; };
                for (int j = 0; j < t; j += S)
                {
                    const uint8_t *b = m_voxels.block(i / S, j / S, k / S);
                    for (int c = 0; c < S * S; ++c)
                    {
                        if (!b)
                        { // Nothing but air, so either it is high enough by its end or it isn't
                            if (solid[c] >= 0 && found[c] < most && solid[c] + need >= j && solid[c] + need < std::min(t, j + S))
                                here(c)[found[c]++] = static_cast<int16_t>(solid[c] + 1);
                            continue;
                        }
                        const uint8_t *column = b + Blocks::within(c % S, 0, c / S);
                        for (int y = 0; y < S && j + y < t; ++y)
                            if (column[y * S])
                                solid[c] = j + y;
                            else if (solid[c] >= 0 && j + y - solid[c] == need && found[c] < most)
                                here(c)[found[c]++] = static_cast<int16_t>(solid[c] + 1);
                    }
                }
                for (int c = 0; c < S * S; ++c) // The last has the sky above it
                    if (found[c] < most && solid[c] >= 0 && solid[c] + 1 < t && t - 1 - solid[c] < need)
                        here(c)[found[c]] = static_cast<int16_t>(solid[c] + 1);
            }
        return out;
    }

    VoxDag Recipe::tree() const
    {
        uint32_t levels = 0;
        while (uint32_t{1} << levels < std::max(m_size, m_tall))
            ++levels;
        VoxDag tree{levels};
        tree.build([this](uint32_t x, uint32_t y, uint32_t z) { return x < m_size && z < m_size ? get(x, y, z) : 0u; });
        return tree;
    }

    int Recipe::floor(int x, int z, int from) const
    {
        const int n = static_cast<int>(m_size), t = static_cast<int>(m_tall), need = 30 * m_fine;
        if (x < 0 || z < 0 || x >= n || z >= n)
            return -1;
        int solid = -1; // The last voxel that was not air
        for (int y = std::max(0, from - 1); y < t; ++y)
            if (get(x, y, z))
                solid = y;
            else if (solid >= 0 && y - solid >= need)
                return solid + 1;
        return solid >= 0 && solid + 1 < t ? solid + 1 : -1;
    }
}
