// The small part of Voxigen that the web page calls. Built by build.sh.
#include <emscripten/emscripten.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>

#include "Voxigen/include/VoxAlgebra.hpp"
#include "Voxigen/include/VoxGrowth.hpp"
#include "Voxigen/include/VoxLand.hpp"
#include "Voxigen/include/VoxSculpt.hpp"
#include "Voxigen/include/VoxPerson.hpp"
#include "Voxigen/include/VoxRecipe.hpp"
#include "Voxigen/include/VoxWalker.hpp"

// The tree on show. Every program leaves its picture here, and the creator edits it in place.
static voxigen::VoxDag g_tree{1};
static std::vector<uint32_t> g_words;    // The tree as last read out
static std::vector<uint32_t> g_incoming; // A saved tree on its way in

static void keep(voxigen::VoxDag world) { g_tree = std::move(world); }

extern "C"
{
    EMSCRIPTEN_KEEPALIVE void vox_cake(int top, int middle, int bottom, int eaten, int seed)
    {
        voxigen::CakeRecipe recipe;
        recipe.top = static_cast<uint8_t>(top);
        recipe.middle = static_cast<uint8_t>(middle);
        recipe.bottom = static_cast<uint8_t>(bottom);
        recipe.eaten = static_cast<uint32_t>(eaten);
        recipe.seed = static_cast<uint32_t>(seed);
        keep(voxigen::growCake(7, recipe));
    }
    EMSCRIPTEN_KEEPALIVE void vox_crystal(int code)
    {
        keep(voxigen::growCrystal(7, voxigen::GrowthRule::fromCode(static_cast<uint32_t>(code))));
    }
    EMSCRIPTEN_KEEPALIVE void vox_rule(int rule)
    {
        keep(voxigen::growRule(7, static_cast<uint8_t>(rule)));
    }

    EMSCRIPTEN_KEEPALIVE void vox_graphilator() { keep(voxigen::growGraphilator()); }

    /// The tree in the layout described in VoxDag.hpp, ready for the GPU or to be saved.
    EMSCRIPTEN_KEEPALIVE const uint32_t *vox_words()
    {
        g_words = g_tree.flatten();
        return g_words.data();
    }
    EMSCRIPTEN_KEEPALIVE int vox_word_count() { return static_cast<int>(g_words.size()); }
    EMSCRIPTEN_KEEPALIVE int vox_levels() { return static_cast<int>(g_tree.levels()); }
    EMSCRIPTEN_KEEPALIVE int vox_color(int material) { return material > 0 && material < voxigen::MaterialCount ? static_cast<int>(voxigen::MATERIAL_COLORS[material]) : -1; }

    // --- The creator
    /// Starts again from a block (see VoxSculpt.hpp). At the same size this can be undone like any edit.
    EMSCRIPTEN_KEEPALIVE void vox_start(int levels, int block, int material)
    {
        if (g_tree.levels() != static_cast<uint32_t>(levels))
            keep(voxigen::VoxDag{static_cast<uint32_t>(levels)});
        voxigen::startBlock(g_tree, static_cast<voxigen::StartBlock>(block), static_cast<uint32_t>(material));
    }
    EMSCRIPTEN_KEEPALIVE uint32_t *vox_incoming(int words)
    {
        g_incoming.assign(static_cast<size_t>(words), 0u);
        return g_incoming.data();
    }
    EMSCRIPTEN_KEEPALIVE int vox_load(int levels) { return g_tree.load(static_cast<uint32_t>(levels), g_incoming); }
    EMSCRIPTEN_KEEPALIVE uint32_t vox_root() { return g_tree.root(); }
    EMSCRIPTEN_KEEPALIVE void vox_restore(uint32_t root) { g_tree.restore(root); }
    EMSCRIPTEN_KEEPALIVE int vox_morph(int how, int seed) { return static_cast<int>(voxigen::morph(g_tree, static_cast<voxigen::Morph>(how), static_cast<uint32_t>(seed))); }

    /// Uses a chisel where a ray lands. how: 0 adds, 1 takes away, 2 paints. Returns how many
    /// blocks it worked on, or 0 if the ray missed.
    EMSCRIPTEN_KEEPALIVE int vox_touch(float x, float y, float z, float dx, float dy, float dz, int how, int size, int count, int material, int mirror, int seed)
    {
        const voxigen::Chisel chisel{static_cast<voxigen::VoxDag::Edit>(how), static_cast<uint32_t>(size), static_cast<uint32_t>(count), static_cast<uint32_t>(material), mirror != 0};
        if (auto hit = g_tree.trace({x, y, z}, {dx, dy, dz}))
            return static_cast<int>(voxigen::chisel(g_tree, static_cast<int>(hit->x), static_cast<int>(hit->y), static_cast<int>(hit->z), hit->face, chisel, static_cast<uint32_t>(seed)));
        if (how != 0 || dy >= 0)
            return 0;
        // On the graph paper
        return static_cast<int>(voxigen::chisel(g_tree, static_cast<int>(std::floor(x - dx * y / dy)), -1, static_cast<int>(std::floor(z - dz * y / dy)), 2, chisel, static_cast<uint32_t>(seed)));
    }

    /// How much of its box the tree reaches across, in thousandths: how wide from the middle, or how tall
    EMSCRIPTEN_KEEPALIVE int vox_reach(int tall)
    {
        const std::vector<voxigen::Material> grid = g_tree.grid();
        const int n = static_cast<int>(g_tree.size());
        int most{0};
        for (int z = 0, i = 0; z < n; ++z)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x, ++i)
                    if (grid[i])
                        most = std::max(most, tall ? y + 1 : std::max(std::abs(2 * x + 1 - n), std::abs(2 * z + 1 - n)) + 1);
        return most * 1000 / n;
    }

    // --- Expressions. Text goes in and comes out as plain characters, in the language of VoxAlgebra.hpp.
    static std::string g_text;
    EMSCRIPTEN_KEEPALIVE char *vox_text(int length)
    {
        if (length >= 0)
            g_text.assign(static_cast<size_t>(length), ' ');
        return g_text.data();
    }
    EMSCRIPTEN_KEEPALIVE int vox_text_length() { return static_cast<int>(g_text.size()); }

    /// Rewrites the text. how: 0 only tidies it, 1 is the derivative and 2 the integral, by 'x' or 'z'.
    /// Returns 0 if it isn't an expression, 1 if it worked, 2 if part of an integral is left undone,
    /// and 3 if the numbers got too big. With 0 and 3 the text stays as it was.
    EMSCRIPTEN_KEEPALIVE int vox_algebra(int how, int by)
    {
        const auto f = voxigen::Algebra::read(g_text);
        if (!f)
            return 0;
        try
        {
            const voxigen::Algebra out = how == 1 ? f->derivative(static_cast<char>(by)) : how == 2 ? f->integral(static_cast<char>(by)) : *f;
            const std::string text = out.show();
            if (!voxigen::Algebra::read(text)) // Too long to read again
                return 3;
            g_text = text;
            return out.unfinished() ? 2 : 1;
        }
        catch (const std::exception &)
        {
            return 3;
        }
    }
    EMSCRIPTEN_KEEPALIVE int vox_uses(int variable)
    {
        const auto f = voxigen::Algebra::read(g_text);
        return f && f->has(static_cast<char>(variable));
    }
    EMSCRIPTEN_KEEPALIVE double vox_at(double x, double z)
    {
        const auto f = voxigen::Algebra::read(g_text);
        return f ? f->at(x, z) : 0;
    }
    EMSCRIPTEN_KEEPALIVE int vox_graph(int reach, int filled)
    {
        const auto f = voxigen::Algebra::read(g_text);
        if (!f)
            return 0;
        keep(voxigen::growGraph(7, *f, reach, filled != 0));
        return 1;
    }

    // --- The land. Meshes are left in one place, to be copied out before asking for the next.
    static std::unique_ptr<voxigen::Land> g_land;
    static std::vector<voxigen::MeshVertex> g_mesh;
    static std::vector<voxigen::Land::Thing> g_things;

    EMSCRIPTEN_KEEPALIVE void vox_land(int top, int middle, int bottom, int seed)
    {
        voxigen::CakeRecipe recipe;
        recipe.top = static_cast<uint8_t>(top);
        recipe.middle = static_cast<uint8_t>(middle);
        recipe.bottom = static_cast<uint8_t>(bottom);
        recipe.seed = static_cast<uint32_t>(seed);
        g_land = std::make_unique<voxigen::Land>(recipe);
    }
    EMSCRIPTEN_KEEPALIVE void vox_land_mesh(int px, int pz, int step) { g_mesh = g_land->mesh(px, pz, static_cast<uint32_t>(step)); }
    EMSCRIPTEN_KEEPALIVE void vox_land_forget(int px, int pz) { g_land->forget(px, pz); }
    EMSCRIPTEN_KEEPALIVE int vox_land_height(int x, int z) { return g_land->height(x, z); }
    EMSCRIPTEN_KEEPALIVE int vox_land_bytes() { return static_cast<int>(g_land->bytes()); }
    EMSCRIPTEN_KEEPALIVE int vox_land_pieces() { return static_cast<int>(g_land->pieces()); }
    EMSCRIPTEN_KEEPALIVE int vox_land_things(int px, int pz)
    {
        g_things = g_land->things(px, pz);
        return static_cast<int>(g_things.size());
    }
    EMSCRIPTEN_KEEPALIVE const voxigen::Land::Thing *vox_things() { return g_things.data(); }

    EMSCRIPTEN_KEEPALIVE void vox_cake_mesh(int top, int middle, int bottom, int seed, int step)
    {
        voxigen::CakeRecipe recipe;
        recipe.top = static_cast<uint8_t>(top);
        recipe.middle = static_cast<uint8_t>(middle);
        recipe.bottom = static_cast<uint8_t>(bottom);
        recipe.seed = static_cast<uint32_t>(seed);
        g_mesh = voxigen::meshTree(voxigen::growCake(7, recipe), static_cast<uint32_t>(step));
    }
    EMSCRIPTEN_KEEPALIVE void vox_tree_mesh(int kind, int step) { g_mesh = voxigen::meshTree(voxigen::growTree(static_cast<uint32_t>(kind)), static_cast<uint32_t>(step)); }
    EMSCRIPTEN_KEEPALIVE void vox_hop_mesh(int kind, int drawing, int step)
    {
        g_mesh = voxigen::meshTree(voxigen::drawHop(static_cast<uint32_t>(kind), static_cast<voxigen::HopDrawing>(drawing), static_cast<uint32_t>(step)));
    }

    /// Meshes a saved tree without touching the one on show.
    EMSCRIPTEN_KEEPALIVE int vox_incoming_mesh(int levels, int step)
    {
        voxigen::VoxDag tree{1};
        g_mesh.clear();
        if (!tree.load(static_cast<uint32_t>(levels), g_incoming))
            return 0;
        g_mesh = voxigen::meshTree(tree, static_cast<uint32_t>(step));
        return 1;
    }

    /// Four corners of eight bytes for each rectangle, as in VoxMesh.hpp.
    // --- Creatures with weight and balance (see VoxWalker.hpp), walking on the land
    static std::vector<std::unique_ptr<voxigen::Walker>> g_walkers;

    static double column(int x, int z) // The land's height, remembered, because every foot asks for it all the time
    {
        struct Known { int x, z, high; };
        static std::vector<Known> known(1 << 14);
        static const voxigen::Land *of = nullptr;
        if (of != g_land.get())
            known.assign(known.size(), {1 << 30, 0, 0}), of = g_land.get();
        Known &k = known[static_cast<size_t>((x & 127) << 7 | (z & 127))];
        if (k.x != x || k.z != z)
            k = {x, z, g_land->height(x, z)};
        return k.high;
    }
    static std::vector<float> g_floors; // In a place grown from a recipe: how high its ground is
    static int g_wide = 0, g_fine = 1; // How many voxels wide it is, and how many of them are as long as one of the land's
    static constexpr int FLOORS = 3; // One over the other
    /// Of the floors here, the highest that can be stepped up to from this height, or else the lowest
    static double floorAt(double x, double z, double from)
    {
        const float *here = &g_floors[static_cast<size_t>(std::clamp(static_cast<int>(std::floor(z * g_fine)), 0, g_wide - 1) * g_wide + std::clamp(static_cast<int>(std::floor(x * g_fine)), 0, g_wide - 1)) * FLOORS];
        double best = here[0];
        for (int i = 1; i < FLOORS; ++i)
            if (here[i] > 0 && here[i] <= from + 3.6)
                best = here[i];
        return best;
    }
    static double ground(double x, double z)
    {
        if (!g_floors.empty())
            return floorAt(x, z, -1);
        x -= 0.5, z -= 0.5;
        const int ix = static_cast<int>(std::floor(x)), iz = static_cast<int>(std::floor(z));
        const double u = x - ix, v = z - iz;
        return (column(ix, iz) * (1 - u) + column(ix + 1, iz) * u) * (1 - v) + (column(ix, iz + 1) * (1 - u) + column(ix + 1, iz + 1) * u) * v;
    }
    EMSCRIPTEN_KEEPALIVE void vox_walkers(int count)
    {
        g_walkers.clear();
        for (int i = 0; i < count; ++i)
            g_walkers.push_back(std::make_unique<voxigen::Walker>(ground));
    }
    EMSCRIPTEN_KEEPALIVE void vox_walker_place(int i, float x, float z, float way) { g_walkers[i]->place(x, z, way); }
    EMSCRIPTEN_KEEPALIVE void vox_walker_load(int i, int load) { g_walkers[i]->setLoad(static_cast<voxigen::Walker::Load>(load)); }
    EMSCRIPTEN_KEEPALIVE void vox_walker_order(int i, float forward, float turn) { g_walkers[i]->order(forward, turn); }
    EMSCRIPTEN_KEEPALIVE void vox_walker_jump(int i) { g_walkers[i]->jump(); }
    EMSCRIPTEN_KEEPALIVE void vox_walker_push(int i, float x, float y, float z, float above) { g_walkers[i]->push({x, y, z}, above); }
    EMSCRIPTEN_KEEPALIVE void vox_walker_reflexes(int i, int on) { g_walkers[i]->reflexes = on; }
    /// Moves one on by some sixtieths of a second, and leaves how it is: for each of its nine parts
    /// where it balances (3), its turn (x, y, z, w) and that place in its tree (3), and then its
    /// mass, whether it has fallen, its way, its effort, and whether it is jumping.
    EMSCRIPTEN_KEEPALIVE const float *vox_walker_step(int i, int frames)
    {
        static std::array<float, voxigen::Walker::PARTS * 10 + 5> out;
        voxigen::Walker &w = *g_walkers[i];
        for (; frames > 0; --frames)
            w.step();
        float *o = out.data();
        for (int p = 0; p < voxigen::Walker::PARTS; ++p)
        {
            const auto pose = w.pose(p);
            const auto c = w.center(p);
            for (double v : {pose.at.x, pose.at.y, pose.at.z, pose.turn.x, pose.turn.y, pose.turn.z, pose.turn.w, c.x, c.y, c.z})
                *o++ = static_cast<float>(v);
        }
        for (double v : {w.mass(), w.fallen() ? 1.0 : 0.0, w.way(), w.effort(), w.jumping() ? 1.0 : 0.0})
            *o++ = static_cast<float>(v);
        return out.data();
    }
    // --- People on two legs (see VoxPerson.hpp)
    static std::unique_ptr<voxigen::Recipe> g_place;
    static std::vector<double> g_stands; // The height each stands at
    static constexpr double STEP = 4;
    static std::vector<std::unique_ptr<voxigen::Person>> g_people;
    /// The people of the place that was read last
    EMSCRIPTEN_KEEPALIVE void vox_people()
    {
        g_people.clear();
        g_stands.assign(g_place->people().size(), 0);
        for (const auto &p : g_place->people())
        {
            // Whatever is more than a step higher or lower than where they stand is a wall, which
            // keeps them out. It is not ground, or a foot in a wall would be thrown up onto it.
            const size_t i = g_people.size();
            g_people.push_back(std::make_unique<voxigen::Person>([i](double x, double z)
            {
                const double y = floorAt(x, z, g_stands[i]);
                return std::abs(y - g_stands[i]) > STEP ? g_stands[i] : y;
            }, static_cast<voxigen::Person::Look>(p.look)));
        }
    }
    EMSCRIPTEN_KEEPALIVE void vox_person_place(int i, float x, float z, float way) { g_stands[i] = floorAt(x, z, -1), g_people[i]->place(x, z, way); }
    EMSCRIPTEN_KEEPALIVE void vox_person_order(int i, float forward, float turn, float look) { g_people[i]->order(forward, turn), g_people[i]->look(look); }
    EMSCRIPTEN_KEEPALIVE void vox_person_push(int i, float x, float y, float z, float above) { g_people[i]->push({x, y, z}, above); }
    /// As vox_walker_step, for fifteen parts, and then: whether they have fallen, their way, the share
    /// of their weight on the left foot and on the right, and whether they are stepping.
    EMSCRIPTEN_KEEPALIVE const float *vox_person_step(int i, int frames)
    {
        static std::array<float, voxigen::Person::PARTS * 10 + 5> out;
        voxigen::Person &p = *g_people[i];
        for (; frames > 0; --frames)
        {
            const auto at = p.pose(voxigen::Person::Pelvis).at;
            const double under = floorAt(at.x, at.z, g_stands[i]);
            if (std::abs(under - g_stands[i]) <= STEP)
                g_stands[i] = under;
            double dx = 0, dz = 0;
            for (auto [u, v] : {std::pair{5, 0}, std::pair{-5, 0}, std::pair{0, 5}, std::pair{0, -5}})
                if (std::abs(floorAt(at.x + u, at.z + v, g_stands[i]) - g_stands[i]) > STEP)
                    dx -= u, dz -= v;
            if (dx != 0 || dz != 0)
                p.push({dx * 0.03, 0, dz * 0.03}, 0);
            p.step();
        }
        float *o = out.data();
        for (int part = 0; part < voxigen::Person::PARTS; ++part)
        {
            const auto pose = p.pose(part);
            const auto c = p.center(part);
            const double k = 1 / voxigen::Person::SCALE; // Its middle in its own, smaller voxels
            for (double v : {pose.at.x, pose.at.y, pose.at.z, pose.turn.x, pose.turn.y, pose.turn.z, pose.turn.w, c.x * k, c.y * k, c.z * k})
                *o++ = static_cast<float>(v);
        }
        for (double v : {p.fallen() ? 1.0 : 0.0, p.way(), p.weightOn(0), p.weightOn(1), p.stepping() ? 1.0 : 0.0})
            *o++ = static_cast<float>(v);
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE void vox_person_mesh(int part, int look, int step) { g_mesh = voxigen::meshTree(voxigen::Person::growPart(part, static_cast<voxigen::Person::Look>(look)), static_cast<uint32_t>(step)); }

    // --- Places grown from a text (see VoxRecipe.hpp)
    /// Reads the recipe in vox_text, and says how many steps it has. If it can't be read, the
    /// answer is minus the line that is wrong, less one, and vox_text says why. If it can, vox_text
    /// is its name.
    EMSCRIPTEN_KEEPALIVE int vox_place(int seed)
    {
        g_place = std::make_unique<voxigen::Recipe>(g_text, static_cast<uint32_t>(seed));
        g_text = g_place->good() ? g_place->name() : g_place->error();
        return g_place->good() ? static_cast<int>(g_place->steps()) : -1 - g_place->line();
    }
    /// How wide it is and how fine its voxels are (all lengths are in those), the view (x, y, z, degrees, whether you walk), whether there is a grill and
    /// where (4), how many people there are, and for each: look, x, z, and from and to for both
    EMSCRIPTEN_KEEPALIVE const int *vox_place_about()
    {
        static std::vector<int> out;
        const voxigen::Recipe &p = *g_place;
        out = {static_cast<int>(p.size()), p.fine()};
        out.insert(out.end(), p.view().begin(), p.view().end());
        const auto grill = p.grill().value_or(std::array<int, 3>{});
        out.insert(out.end(), {p.grill().has_value(), grill[0], grill[1], grill[2], static_cast<int>(p.people().size())});
        for (const auto &q : p.people())
            out.insert(out.end(), {q.look, q.x, q.z, q.fromX, q.toX, q.fromZ, q.toZ});
        return out.data();
    }
    /// Grows it up to a step. The answer is a list of the chunks that are different now: how many, how
    /// many there are across and up, and then their numbers.
    EMSCRIPTEN_KEEPALIVE const int *vox_place_grow(int step)
    {
        static std::vector<int> out;
        g_place->grow(static_cast<size_t>(std::max(0, step)));
        const auto changes = g_place->changes();
        out = {static_cast<int>(changes.size()), g_place->chunks(), g_place->stories()};
        out.insert(out.end(), changes.begin(), changes.end());
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE void vox_place_chunk(int which, int step) { g_mesh = g_place->chunk(which, static_cast<uint32_t>(step)); }
    /// Its bare ground, one voxel thick, to lay around it: what grows on the ground goes on past
    /// the edges, and what is built on it does not. In voxels twice as large if there are 256.
    EMSCRIPTEN_KEEPALIVE void vox_place_around(int y, int step)
    {
        const voxigen::Recipe &p = *g_place;
        const uint32_t n = p.size(), k = n > 128 ? n / 128 : 1, h = static_cast<uint32_t>(std::clamp(y, 0, static_cast<int>(p.tall()) - 1));
        std::array<int, voxigen::MaterialCount> edge{};
        for (uint32_t i = 0; i < n; ++i)
            for (auto [x, z] : {std::pair{i, 0u}, std::pair{i, n - 1}, std::pair{0u, i}, std::pair{n - 1, i}})
                ++edge[p.get(x, h, z)];
        const auto common = static_cast<voxigen::Material>(std::max_element(edge.begin(), edge.end()) - edge.begin());
        uint32_t levels = 0;
        while (1u << levels < n / k)
            ++levels;
        voxigen::VoxDag tree{levels};
        tree.build([&](uint32_t x, uint32_t v, uint32_t z) -> voxigen::Material
        {
            if (v)
                return 0;
            x *= k, z *= k;
            for (uint32_t up = h + 1; up < p.tall(); ++up)
                if (p.get(x, up, z))
                    return common;
            const voxigen::Material m = p.get(x, h, z);
            return m ? m : common;
        });
        g_mesh = voxigen::meshTree(tree, static_cast<uint32_t>(step));
    }
    /// The ground is now the place's, lifted this much. -1 to go back to the land.
    EMSCRIPTEN_KEEPALIVE void vox_place_ground(int lift)
    {
        g_floors.clear();
        if (lift < 0)
            return;
        g_wide = static_cast<int>(g_place->size()), g_fine = g_place->fine();
        for (int z = 0; z < g_wide; ++z)
            for (int x = 0; x < g_wide; ++x)
                for (int k = 0, y = 0; k < FLOORS; ++k)
                {
                    y = y < 0 ? -1 : g_place->floor(x, z, y);
                    g_floors.push_back(y < 0 ? (k ? -1.0f : static_cast<float>(lift) - 1.0f) : static_cast<float>(lift) + static_cast<float>(y) / static_cast<float>(g_fine));
                    y = y < 0 ? -1 : y + 1;
                }
    }
    /// Whether there is something over this place
    EMSCRIPTEN_KEEPALIVE int vox_place_roof(float x, float y, float z)
    {
        const int n = static_cast<int>(g_place->size()), t = static_cast<int>(g_place->tall()), i = static_cast<int>(std::floor(x * g_fine)), k = static_cast<int>(std::floor(z * g_fine));
        if (i < 0 || k < 0 || i >= n || k >= n)
            return 0;
        for (int j = std::max(0, static_cast<int>(y * g_fine)); j < t; ++j)
            if (g_place->get(i, j, k))
                return 1;
        return 0;
    }
    /// The floor under someone whose feet are at this height
    EMSCRIPTEN_KEEPALIVE float vox_ground(float x, float z, float from) { return static_cast<float>(floorAt(x, z, from)); }
    /// A patty, done: 0 raw to 3 burnt on its lower and upper half
    EMSCRIPTEN_KEEPALIVE void vox_patty_mesh(int lower, int upper)
    {
        using namespace voxigen;
        static constexpr std::array<Material, 4> DONE{MiddleLight, TopDark, Chocolate, Ink};
        VoxDag tree{3};
        tree.build([&](uint32_t x, uint32_t y, uint32_t z) -> Material
        {
            const int u = 2 * static_cast<int>(x) - 6, v = 2 * static_cast<int>(z) - 6;
            return y < 2 && u * u + v * v < 46 ? DONE[static_cast<size_t>(y ? upper : lower)] : 0u;
        });
        g_mesh = meshTree(tree, 1);
    }

    EMSCRIPTEN_KEEPALIVE void vox_walker_mesh(int part, int load, int step)
    {
        g_mesh = voxigen::meshTree(voxigen::Walker::growPart(part, static_cast<voxigen::Walker::Load>(load)), static_cast<uint32_t>(step));
    }

    EMSCRIPTEN_KEEPALIVE const voxigen::MeshVertex *vox_mesh() { return g_mesh.data(); }
    EMSCRIPTEN_KEEPALIVE int vox_mesh_rectangles() { return static_cast<int>(g_mesh.size() / 4); }
}
