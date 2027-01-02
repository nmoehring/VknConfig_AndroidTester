// The small part of Voxigen that the web page calls. Built by build.sh.
#include <emscripten/emscripten.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>

#include "Voxigen/include/VoxAlgebra.hpp"
#include "Voxigen/include/VoxBuild.hpp"
#include "Voxigen/include/VoxGrowth.hpp"
#include "Voxigen/include/VoxLand.hpp"
#include "Voxigen/include/VoxSculpt.hpp"
#include "Voxigen/include/VoxMind.hpp"
#include "Voxigen/include/VoxPerson.hpp"
#include "Voxigen/include/VoxFolk.hpp"
#include "Voxigen/include/VoxRecipe.hpp"
#include "Voxigen/include/VoxRuin.hpp"
#include "Voxigen/include/VoxShell.hpp"
#include "Voxigen/include/VoxMotion.hpp"
#include "Voxigen/include/VoxPosing.hpp"
#include "Voxigen/include/VoxFollow.hpp"
#include "Voxigen/include/VoxWalker.hpp"
#include "Voxigen/include/VoxWorkshop.hpp"

// The tree on show. Every program leaves its picture here, and the creator edits it in place.
static voxigen::VoxDag g_tree{1};
static std::vector<uint32_t> g_words;    // The tree as last read out
static std::vector<uint32_t> g_incoming; // A saved tree on its way in

static void keep(voxigen::VoxDag world) { g_tree = std::move(world); }

extern "C"
{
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
    /// How many voxels it changed, or -1 if it is too large with voxels so small
    EMSCRIPTEN_KEEPALIVE int vox_morph(int how, int seed)
    {
        try { return static_cast<int>(voxigen::morph(g_tree, static_cast<voxigen::Morph>(how), static_cast<uint32_t>(seed))); }
        catch (const std::exception &) { return -1; }
    }

    /// How much of its box the tree reaches across, in thousandths: how wide from the middle, or how tall
    EMSCRIPTEN_KEEPALIVE int vox_reach(int tall)
    {
        const auto b = g_tree.box();
        const int n = static_cast<int>(g_tree.size());
        if (b.empty())
            return 0;
        const int most = tall ? b.to[1] : std::max({n - 2 * b.from[0], 2 * b.to[0] - n, n - 2 * b.from[2], 2 * b.to[2] - n});
        return static_cast<int>(static_cast<int64_t>(most) * 1000 / n);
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

    // --- The workshop (see VoxWorkshop.hpp). Tools read g_tree, and leave what they would make of it in
    // g_shown, to be looked at and then kept or not. g_tool is another model that is used on it.
    // A body that moves isn't made into a tree for every picture. Where its pieces are is enough to draw it (see vox_body), and the
    // tree is only made if somebody asks for its words.
    struct Shown
    {
        voxigen::VoxDag tree{1};
        std::function<voxigen::VoxDag()> later;
        Shown &operator=(voxigen::VoxDag t) { tree = std::move(t), later = nullptr; return *this; }
        voxigen::VoxDag &now() { if (later) { auto f = std::move(later); later = nullptr; tree = f(); } return tree; }
    };
    static Shown g_shown;
    static voxigen::VoxDag g_off{1}, g_tool{1};
    static voxigen::TriangleModel g_model;
    static std::vector<voxigen::VoxDag> g_pieces;
    static voxigen::VoxDag &treeOf(int which) { return which == 1 ? g_shown.now() : which == 2 ? g_off : which == 3 ? g_tool : g_tree; }

    /// The words of a tree, as vox_words: 0 the one being made, 1 the one shown, 2 what came off, 3 the tool
    EMSCRIPTEN_KEEPALIVE const uint32_t *vox_words_of(int which)
    {
        g_words = treeOf(which).flatten();
        return g_words.data();
    }
    EMSCRIPTEN_KEEPALIVE int vox_levels_of(int which) { return static_cast<int>(treeOf(which).levels()); }
    /// Puts what came in into one of them
    EMSCRIPTEN_KEEPALIVE int vox_take_in(int which, int levels)
    {
        voxigen::VoxDag tree{static_cast<uint32_t>(levels)};
        if (!tree.load(static_cast<uint32_t>(levels), g_incoming))
            return 0;
        treeOf(which) = std::move(tree);
        return 1;
    }
    static int failed(const std::exception &error) { g_text = error.what(); return 0; }

    /// Grows a recipe in the text as a model. Returns 1, or minus the line that is wrong and 1 less, with why in the text.
    EMSCRIPTEN_KEEPALIVE int vox_part(int seed, int least)
    {
        voxigen::Recipe recipe{g_text, static_cast<uint32_t>(seed)};
        if (recipe.good() && std::max(recipe.size(), recipe.tall()) > 128)
        {
            g_text = "A model can be 128 wide and high. This is a place.";
            return -1;
        }
        if (recipe.good())
            recipe.grow(recipe.steps());
        if (!recipe.good())
        {
            const int line = recipe.line();
            g_text = recipe.error();
            return -1 - line;
        }
        g_shown = voxigen::fitted(recipe.tree(), static_cast<uint32_t>(least));
        return 1;
    }

    /// Room for a model made of triangles. what: 0 nine numbers for each, 1 six numbers for each, 2 a colour each, 3 a picture each
    EMSCRIPTEN_KEEPALIVE void *vox_model_room(int what, int triangles)
    {
        const auto n = static_cast<size_t>(triangles);
        if (what == 0)
        {
            g_model = {};
            g_model.places.assign(n * 9, 0);
            return g_model.places.data();
        }
        if (what == 1) { g_model.onPicture.assign(n * 6, 0); return g_model.onPicture.data(); }
        if (what == 2) { g_model.colors.assign(n, 0xffffffffu); return g_model.colors.data(); }
        g_model.pictures.assign(n, -1);
        return g_model.pictures.data();
    }
    EMSCRIPTEN_KEEPALIVE void *vox_model_picture(int wide, int tall)
    {
        g_model.all.push_back({wide, tall, std::vector<uint32_t>(static_cast<size_t>(wide) * static_cast<size_t>(tall))});
        return g_model.all.back().pixels.data();
    }
    EMSCRIPTEN_KEEPALIVE void vox_model_forget() { g_model = {}; }
    // size is in voxels of the usual length. fine: 1 for voxels half as long, 2 for a quarter
    static voxigen::VoxDag voxels(int size, int solid, int up, int turn, int fine, bool numbered = false, std::vector<std::array<double, 3>> *points = nullptr)
    {
        voxigen::VoxDag tree = voxigen::voxelize(g_model, {size << fine, solid != 0, up, turn, numbered}, points);
        uint32_t levels = 5; // The box it would be in with voxels of the usual size
        while ((1 << levels) < size) ++levels;
        levels += static_cast<uint32_t>(fine);
        if (levels == tree.levels()) return tree;
        const double by = (static_cast<double>(1u << levels) - tree.size()) / 2;
        if (points)
            for (auto &p : *points) p[0] += by, p[2] += by;
        return voxigen::inBox(tree, levels);
    }
    EMSCRIPTEN_KEEPALIVE int vox_voxelize(int size, int solid, int up, int turn, int fine)
    {
        try { g_shown = voxels(size, solid, up, turn, fine); return 1; }
        catch (const std::exception &error) { return failed(error); }
    }
    /// Cuts. how: -1 only shows it, and the rest are as in voxigen::Cut. Shape 5 is the tool.
    EMSCRIPTEN_KEEPALIVE void vox_cut(int shape, float x, float y, float z, float sx, float sy, float sz, float turn, float tilt, int how, int material)
    {
        voxigen::Cutter c;
        c.shape = static_cast<voxigen::Cutter::Shape>(shape);
        c.at[0] = x, c.at[1] = y, c.at[2] = z;
        c.size[0] = sx, c.size[1] = sy, c.size[2] = sz;
        c.turn = turn, c.tilt = tilt, c.model = &g_tool;
        if (how < 0)
            g_shown = voxigen::showCut(g_tree, c);
        else
            g_shown = voxigen::cut(g_tree, c, static_cast<voxigen::Cut>(how), static_cast<uint32_t>(material), how == 2 ? &g_off : nullptr);
    }
    /// Puts the tool into it, in a box with this many levels. The tool alone, in the same place, is left as what came off.
    EMSCRIPTEN_KEEPALIVE void vox_join(int levels, int x, int y, int z, int turn)
    {
        const voxigen::VoxDag empty{static_cast<uint32_t>(levels)};
        g_off = voxigen::join(empty, g_tool, x, y, z, turn);
        g_shown = voxigen::join(voxigen::inBox(g_tree, static_cast<uint32_t>(levels)), g_off, 0, 0, 0, 0);
    }
    /// How high to put the tool so that it comes to rest on what is there, or on the floor
    EMSCRIPTEN_KEEPALIVE int vox_rest(int levels, int x, int z, int turn)
    {
        const voxigen::VoxDag under = voxigen::inBox(g_tree, static_cast<uint32_t>(levels)), over = voxigen::join(voxigen::VoxDag{static_cast<uint32_t>(levels)}, g_tool, x, 0, z, turn);
        const size_t n = size_t{1} << levels;
        std::vector<int> top(n * n, 0), low(n * n, 1 << 20);
        under.each([&](uint32_t i, uint32_t j, uint32_t k, voxigen::Material) { top[k * n + i] = std::max(top[k * n + i], static_cast<int>(j) + 1); });
        over.each([&](uint32_t i, uint32_t j, uint32_t k, voxigen::Material) { low[k * n + i] = std::min(low[k * n + i], static_cast<int>(j)); });
        int high = 0;
        for (size_t i = 0; i < n * n; ++i)
            high = std::max(high, top[i] - low[i]);
        return high;
    }
    EMSCRIPTEN_KEEPALIVE void vox_in_box(int which, int levels) { g_shown = voxigen::inBox(treeOf(which), static_cast<uint32_t>(levels)); }
    /// The same in the smallest box, in the middle of its floor, as vox_part leaves things
    EMSCRIPTEN_KEEPALIVE void vox_fit(int which) { g_shown = voxigen::fitted(treeOf(which)); }
    /// How far it reaches: x from and to, y from and to, z from and to
    EMSCRIPTEN_KEEPALIVE const int *vox_bounds(int which)
    {
        static std::array<int, 6> out;
        const auto b = treeOf(which).box();
        out = {b.from[0], b.to[0], b.from[1], b.to[1], b.from[2], b.to[2]};
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE int vox_automaton(int levels, int corners, uint32_t birth, uint32_t stay, int steps, int chance, int material, int seed)
    {
        try
        {
            g_shown = voxigen::grow(voxigen::inBox(g_tree, static_cast<uint32_t>(levels)), {corners != 0, birth, stay, steps, chance, material, static_cast<uint32_t>(seed)});
            return 1;
        }
        catch (const std::exception &error) { return failed(error); }
    }
    /// Finds words for a tree. The text holds its name before, and the words after, or nothing if there are none.
    EMSCRIPTEN_KEEPALIVE int vox_describe(int which, int asShape)
    {
        g_text = voxigen::describe(treeOf(which), g_text, asShape != 0);
        return static_cast<int>(g_text.size());
    }

    // --- Models of several pieces
    EMSCRIPTEN_KEEPALIVE void vox_pieces_clear() { g_pieces.clear(); }
    EMSCRIPTEN_KEEPALIVE int vox_piece_add(int levels) // From what came in
    {
        voxigen::VoxDag tree{static_cast<uint32_t>(levels)};
        if (!tree.load(static_cast<uint32_t>(levels), g_incoming))
            return 0;
        g_pieces.push_back(std::move(tree));
        return 1;
    }
    /// All of them in one, to be shown
    EMSCRIPTEN_KEEPALIVE void vox_pieces_show()
    {
        voxigen::VoxDag all{g_pieces[0].levels()};
        for (const auto &p : g_pieces) all.addUnder(p);
        g_shown = std::move(all);
    }
    // --- The cube that is drawn along the surface, to take away, add or paint a layer of it
    static std::unique_ptr<voxigen::Shaver> g_shaver;
    static std::optional<voxigen::Shaver::Spot> g_spot;
    /// Starts with all the pieces that were lent
    EMSCRIPTEN_KEEPALIVE void vox_shave_begin() { g_shaver = std::make_unique<voxigen::Shaver>(g_pieces); g_spot.reset(); }
    /// Puts the cube where a ray lands. how: 0 adds, 1 takes away, 2 paints. The answer is 0 or 1, the corner
    /// of the cube, and where the ray met the surface.
    EMSCRIPTEN_KEEPALIVE const float *vox_shave_aim(float x, float y, float z, float dx, float dy, float dz, int how, int size, int depth, int grain)
    {
        static std::array<float, 7> out;
        out.fill(0);
        if (const auto spot = g_shaver->aim({x, y, z}, {dx, dy, dz}, static_cast<voxigen::VoxDag::Edit>(how), size, depth, grain))
        {
            g_spot = spot;
            out = {1, static_cast<float>(spot->from[0]), static_cast<float>(spot->from[1]), static_cast<float>(spot->from[2]), spot->at[0], spot->at[1], spot->at[2]};
        }
        return out.data();
    }
    /// Works there. Returns how many voxels changed.
    EMSCRIPTEN_KEEPALIVE int vox_shave(int how, int depth, int material, int mirror, int floorPiece)
    { return g_spot ? static_cast<int>(g_shaver->work(*g_spot, static_cast<voxigen::VoxDag::Edit>(how), depth, static_cast<uint32_t>(material), mirror != 0, static_cast<size_t>(floorPiece))) : 0; }
    EMSCRIPTEN_KEEPALIVE void vox_shave_again() { g_shaver->again(); }
    /// All of it in one, to be shown
    EMSCRIPTEN_KEEPALIVE void vox_shave_show()
    {
        voxigen::VoxDag all{g_shaver->trees()[0].levels()};
        for (const auto &p : g_shaver->trees()) all.addUnder(p);
        g_shown = std::move(all);
    }
    /// The words of one of its pieces, as vox_words
    EMSCRIPTEN_KEEPALIVE const uint32_t *vox_shave_words(int piece)
    {
        g_words = g_shaver->trees()[static_cast<size_t>(piece)].flatten();
        return g_words.data();
    }

    /// The first piece along a ray, or -1
    EMSCRIPTEN_KEEPALIVE int vox_piece_at(float x, float y, float z, float dx, float dy, float dz)
    {
        int best = -1;
        double least = 1e30;
        for (size_t i = 0; i < g_pieces.size(); ++i)
            if (const auto hit = g_pieces[i].trace({x, y, z}, {dx, dy, dz}))
                if (const double far = std::hypot(hit->x + 0.5 - x, hit->y + 0.5 - y, hit->z + 0.5 - z); far < least)
                    least = far, best = static_cast<int>(i);
        return best;
    }
    /// Where two of them touch: x, y, z, and how much
    EMSCRIPTEN_KEEPALIVE const float *vox_contact(int a, int b)
    {
        static std::array<float, 4> out;
        const auto [at, much] = voxigen::Build::contact(g_pieces[static_cast<size_t>(a)], g_pieces[static_cast<size_t>(b)]);
        out = {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), static_cast<float>(much)};
        return out.data();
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
    /// fine: how many of its levels are for voxels smaller than usual. They are left out.
    EMSCRIPTEN_KEEPALIVE int vox_incoming_mesh(int levels, int step, int fine)
    {
        voxigen::VoxDag tree{1};
        g_mesh.clear();
        if (!tree.load(static_cast<uint32_t>(levels), g_incoming))
            return 0;
        g_mesh = voxigen::meshTree(fine ? tree.coarser(static_cast<uint32_t>(fine)) : tree, static_cast<uint32_t>(step));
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
    static std::shared_ptr<voxigen::Field> g_field; // The ground of a world, to practise on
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
    static std::vector<std::unique_ptr<voxigen::Folk>> g_people;
    static std::vector<voxigen::Mind> g_minds; // Only where there are spots to want
    static std::vector<double> g_pain;
    static int g_lift = 0;
    /// Whether there is a voxel here that is no floor to someone who stands at this height
    static bool wallAt(voxigen::Vec3 p, double stands)
    {
        if (p.y < stands + 0.3 || (p.y < stands + STEP + 0.6 && p.y < floorAt(p.x, p.z, stands) + 0.3))
            return false; // The floor, or a step up from it. What stands on it is a wall all the way down, or whoever lies there would end up inside
        if (p.y < g_lift) return stands < -1e8; // Only for those who find the ground this way
        const int n = static_cast<int>(g_place->size()), x = static_cast<int>(std::floor(p.x * g_fine)), z = static_cast<int>(std::floor(p.z * g_fine));
        return x >= 0 && z >= 0 && x < n && z < n && g_place->get(static_cast<uint32_t>(x), static_cast<uint32_t>((p.y - g_lift) * g_fine), static_cast<uint32_t>(z)) != 0;
    }
    static std::vector<const voxigen::Rig *> g_others; // Whoever people may run into besides each other, as they were when they moved last
    static std::vector<std::unique_ptr<voxigen::Rig>> g_ghosts;
    static std::unique_ptr<voxigen::Ruin> g_ruin; // Once something has been hit in a place
    /// Bodies in units of another length, for those who touch them there
    static const voxigen::Rig *ghost(const voxigen::Rig &from, double k)
    {
        static std::map<std::pair<const voxigen::Shell *, double>, std::pair<std::shared_ptr<const voxigen::Shell>, std::shared_ptr<const voxigen::Shell>>> known;
        if (known.size() > 400) known.clear();
        auto to = std::make_unique<voxigen::Rig>();
        to->parts = from.parts, to->reach = from.reach * k;
        for (auto &p : to->parts) p.at = p.at * k, p.speed = p.speed * k, p.center = p.center * k;
        for (const auto &s : from.shells)
        {
            if (!s) { to->shells.push_back(nullptr); continue; }
            auto &both = known[{s.get(), k}];
            if (!both.second) both = {s, s->times(k)}; // It keeps the first, or another could come to be in its place
            to->shells.push_back(both.second);
        }
        g_ghosts.push_back(std::move(to));
        return g_ghosts.back().get();
    }
    // --- A model let go in a place (see VoxBuild.hpp)
    static std::vector<voxigen::Build::Link> g_links;
    static std::unique_ptr<voxigen::Build> g_build;
    EMSCRIPTEN_KEEPALIVE void vox_links_clear() { g_links.clear(); }
    EMSCRIPTEN_KEEPALIVE void vox_link_add(int a, int b, float x, float y, float z, float holds, float stiff) { g_links.push_back({a, b, {x, y, z}, holds, stiff}); }
    EMSCRIPTEN_KEEPALIVE int vox_build(float scale, float x, float z, float above)
    {
        g_build = g_pieces.empty() ? nullptr : std::make_unique<voxigen::Build>(g_pieces, g_links, scale, ground, x, z, above, g_place ? g_place->gravity() / 100.0 : 1.0);
        g_others.clear();
        if (g_build && g_place) // What is there is solid from all sides
            g_build->in([](voxigen::Vec3 p) { return wallAt(p, -1e9); }, 1.0 / g_fine);
        return g_build ? static_cast<int>(g_build->pieces()) : 0;
    }
    EMSCRIPTEN_KEEPALIVE void vox_build_push(int piece, float x, float y, float z) { g_build->push(piece, {x, y, z}); }
    /// Moves it on, with you in the way if tall is not 0. For each piece: where it balances (3), its turn
    /// (x, y, z, w) and that place in its tree (3). Then for each joint the pull on it, or -1 if it broke.
    EMSCRIPTEN_KEEPALIVE const float *vox_build_step(int frames, float x, float feet, float z, float vx, float vz, float tall)
    {
        static std::vector<float> out;
        std::vector<voxigen::Rig::Post> posts;
        if (tall > 0)
            posts.push_back({{x, feet, z}, {vx, 0, vz}, tall, 2.6});
        std::vector<const voxigen::Rig *> people;
        for (const auto &p : g_people) people.push_back(&p->rig());
        if (g_ruin) for (const auto &piece : g_ruin->pieces()) people.push_back(piece->rig.get());
        g_build->among(people);
        for (; frames > 0; --frames)
            g_build->step(posts);
        g_others = g_build->rigs();
        out.clear();
        for (int i = 0; i < static_cast<int>(g_build->pieces()); ++i)
        {
            const auto pose = g_build->pose(i);
            const auto c = g_build->center(i);
            for (double v : {pose.at.x, pose.at.y, pose.at.z, pose.turn.x, pose.turn.y, pose.turn.z, pose.turn.w, c.x, c.y, c.z})
                out.push_back(static_cast<float>(v));
        }
        for (size_t l = 0; l < g_links.size(); ++l)
            out.push_back(g_build->holds(l) ? static_cast<float>(g_build->pull(l)) : -1.0f);
        return out.data();
    }

    static std::string quoted(const std::string &s)
    {
        std::string out = "\"";
        for (char c : s)
            if (c == '"' || c == '\\') out += '\\', out += c;
            else if (static_cast<unsigned char>(c) >= 32) out += c;
        return out + '"';
    }
    // --- Skeletons and motions (see VoxMotion.hpp)
    static voxigen::Take g_take;
    static voxigen::Puppet g_puppet;
    static voxigen::Motion g_motion;
    static std::vector<float> g_poses; // Of a take that comes from the page
    static int g_poseFrames = 0;
    static std::vector<std::string> lines(const std::string &text)
    {
        std::vector<std::string> out;
        for (size_t at = 0; at <= text.size();)
        {
            const size_t end = std::min(text.find('\n', at), text.size());
            out.push_back(text.substr(at, end - at)), at = end + 1;
        }
        return out;
    }
    /// The colours of the triangles are the bones they are on, from 1, in a room of their own
    static std::vector<uint32_t> g_boneOf;
    EMSCRIPTEN_KEEPALIVE uint32_t *vox_bone_room(int triangles) { g_boneOf.assign(static_cast<size_t>(triangles), 0); return g_boneOf.data(); }
    /// A take from the page. vox_text has a line for each bone: which one it hangs on, and its name.
    /// The answer is room for seven numbers for each, x y z and its turn x y z w: at rest, and then in every frame.
    EMSCRIPTEN_KEEPALIVE float *vox_take_room(int bones, int frames, float rate)
    {
        g_take = {};
        g_take.rate = rate;
        const auto all = lines(g_text);
        for (int i = 0; i < bones; ++i)
        {
            const std::string &line = all[std::min(static_cast<size_t>(i), all.size() - 1)];
            const size_t space = line.find(' ');
            voxigen::Take::Bone b;
            b.above = std::atoi(line.c_str()), b.name = space == std::string::npos ? "" : line.substr(space + 1);
            if (b.above >= i) b.above = -1;
            g_take.bones.push_back(b);
        }
        g_poseFrames = frames;
        g_poses.assign(static_cast<size_t>(bones) * 7 * static_cast<size_t>(frames + 1), 0);
        return g_poses.data();
    }
    EMSCRIPTEN_KEEPALIVE void vox_take_done()
    {
        const float *p = g_poses.data();
        const auto pose = [&] { const voxigen::Rig::Pose q{{p[0], p[1], p[2]}, {p[6], p[3], p[4], p[5]}}; p += 7; return q; };
        for (auto &b : g_take.bones) b.rest = pose();
        g_take.frames.assign(static_cast<size_t>(g_poseFrames), {});
        for (auto &f : g_take.frames)
            for (size_t i = 0; i < g_take.bones.size(); ++i) f.push_back(pose());
        g_poses = {};
    }
    /// Reads a .bvh file from vox_text. Says how many frames it has, or 0 and why not.
    EMSCRIPTEN_KEEPALIVE int vox_take_bvh()
    {
        try { g_take = voxigen::Take::fromBvh(g_text); return static_cast<int>(g_take.frames.size()); }
        catch (const std::exception &error) { return failed(error); }
    }
    EMSCRIPTEN_KEEPALIVE float vox_take_rate() { return static_cast<float>(g_take.rate); }
    /// Finds the waves for frames from to to. how: 0 once, 1 a loop, 2 finds a loop in it, 3 guesses. close is in tenths of a
    /// degree. The motion is left in vox_text, called what was there, and the answer is how far off it is at most, in degrees, or -1.
    EMSCRIPTEN_KEEPALIVE float vox_take_fit(int how, int from, int to, int close, int exact)
    {
        try
        {
            double off = 0;
            voxigen::Motion m = voxigen::Motion::from(g_take, {static_cast<voxigen::Motion::Fit::Loop>(how), from, to, close / 10.0, exact != 0}, &off);
            if (!g_text.empty()) m.name = g_text;
            g_text = m.write();
            return static_cast<float>(off);
        }
        catch (const std::exception &error) { return static_cast<float>(failed(error)) - 1; }
    }
    /// Where in the motion that was read last something goes round best: from and to, in percent
    EMSCRIPTEN_KEEPALIVE const float *vox_motion_round() { static std::array<float, 2> out; const auto r = g_motion.round(); out = {static_cast<float>(r.first * 100), static_cast<float>(r.second * 100)}; return out.data(); }
    /// How well so many moments, all along the motion that was read last, go on from the one at that percent: in degrees off
    EMSCRIPTEN_KEEPALIVE const float *vox_motion_meets(float at, int many) { static std::vector<float> out; const auto all = g_motion.meets(at / 100, many); out.assign(all.begin(), all.end()); return out.data(); }
    /// The bones of the recording that was read last at one frame, as lines: x y z of both ends, over the middle of the hips. How many come first.
    EMSCRIPTEN_KEEPALIVE int vox_take_frames() { return static_cast<int>(g_take.frames.size()); }
    EMSCRIPTEN_KEEPALIVE const float *vox_take_lines(int frame)
    {
        static std::vector<float> out;
        out.assign(1, 0);
        if (g_take.frames.empty()) return out.data();
        const auto &now = g_take.frames[static_cast<size_t>(std::clamp(frame, 0, static_cast<int>(g_take.frames.size()) - 1))];
        for (size_t i = 0; i < now.size(); ++i)
            if (const int a = g_take.bones[i].above; a >= 0)
            {
                const voxigen::Vec3 p = now[static_cast<size_t>(a)].at - voxigen::Vec3{now[0].at.x, 0, now[0].at.z}, q = now[i].at - voxigen::Vec3{now[0].at.x, 0, now[0].at.z};
                for (double v : {p.x, p.y, p.z, q.x, q.y, q.z}) out.push_back(static_cast<float>(v));
                ++out[0];
            }
        return out.data();
    }
    /// A part of the motion that was read last, as words, in percent of how long it is
    EMSCRIPTEN_KEEPALIVE void vox_motion_part(float from, float to, int loop) { g_text = g_motion.part(from / 100.0, to / 100.0, loop != 0).write(); }
    /// Takes the pieces of a skeleton as the ones being worked on, and writes the bones in vox_text: the piece it hangs on and the
    /// place x y z of the joint, and its name
    static int taken(voxigen::Puppet puppet)
    {
        g_puppet = std::move(puppet);
        g_pieces = g_puppet.pieces();
        g_text = "{\"names\":[";
        std::string more;
        for (const auto &n : g_puppet.names()) g_text += std::exchange(more, ",") + quoted(n);
        g_text += "],\"links\":[", more.clear();
        for (const auto &j : g_puppet.joints())
            g_text += std::exchange(more, ",") + "{\"a\":" + std::to_string(j.a) + ",\"b\":" + std::to_string(j.b) + ",\"at\":[" + std::to_string(j.at.x) + "," + std::to_string(j.at.y) + "," + std::to_string(j.at.z) + "],\"holds\":0,\"stiff\":25}";
        g_text += "]}";
        return static_cast<int>(g_pieces.size());
    }
    EMSCRIPTEN_KEEPALIVE int vox_bones_person(int look) { return taken(voxigen::Puppet::person(look)); }
    /// Puts bones in the model that is being made. how: person, four legs or a snake
    EMSCRIPTEN_KEEPALIVE int vox_bones_plan(int kind, int facing, float a, float b, float c, float knees, float elbows, int count)
    {
        voxigen::Puppet::Plan p;
        p.kind = static_cast<voxigen::Puppet::Kind>(kind), p.facing = facing, p.knees = knees, p.elbows = elbows, p.count = count;
        if (kind == 0) p.hips = a, p.neck = b, p.wide = c;
        if (kind == 1) p.legs = a, p.front = b, p.back = c;
        try { return taken(voxigen::Puppet::planned(g_tree, p)); }
        catch (const std::exception &error) { return failed(error); }
    }
    /// The imported model in pieces, by the bones it came with
    EMSCRIPTEN_KEEPALIVE int vox_bones_model(int size, int solid, int up, int turn, int fine, int only)
    {
        try
        {
            const voxigen::VoxDag tree = voxels(size, solid, up, turn, fine);
            std::vector<std::array<double, 3>> points;
            for (const auto &b : g_take.bones) points.push_back({b.rest.at.x, b.rest.at.y, b.rest.at.z});
            std::swap(g_model.colors, g_boneOf);
            voxigen::VoxDag tags{1};
            try { tags = voxels(size, solid, up, turn, fine, true, &points); }
            catch (...) { std::swap(g_model.colors, g_boneOf); throw; }
            std::swap(g_model.colors, g_boneOf);
            auto bones = g_take.bones;
            for (size_t i = 0; i < bones.size(); ++i) bones[i].rest.at = {points[i][0], points[i][1], points[i][2]};
            voxigen::Puppet puppet = voxigen::Puppet::from(tree, tags, bones);
            if (fine && only) // The head and the hands stay as fine as they are, and the rest doesn't
            {
                std::vector<voxigen::VoxDag> pieces = puppet.pieces();
                for (size_t i = 0; i < pieces.size(); ++i)
                {
                    const std::string &name = puppet.names()[i];
                    const auto starts = [&](const char *with) { return name.rfind(with, 0) == 0; };
                    if (starts("head") || starts("hand") || starts("thumb") || starts("index") || starts("middle") || starts("ring") || starts("pinky") || starts("eye") || starts("jaw")) continue;
                    voxigen::VoxDag rough = pieces[i].coarser(static_cast<uint32_t>(fine)).finer(static_cast<uint32_t>(fine));
                    if (!rough.box().empty()) pieces[i] = std::move(rough);
                }
                puppet = {std::move(pieces), puppet.names(), puppet.joints()};
            }
            return taken(std::move(puppet));
        }
        catch (const std::exception &error) { return failed(error); }
    }
    EMSCRIPTEN_KEEPALIVE const uint32_t *vox_piece_words(int i) { g_words = g_pieces[static_cast<size_t>(i)].flatten(); return g_words.data(); }
    EMSCRIPTEN_KEEPALIVE int vox_pieces_count() { return static_cast<int>(g_pieces.size()); }
    /// A piece is drawn in cubes, as a corner of a mesh can be no further than 128 voxels away. which: 0 for what falls,
    /// 1 for what follows a motion. First how many there are, and then the corner of each.
    static const voxigen::VoxDag &pieceOf(int which, int piece) { return which ? g_puppet.pieces()[static_cast<size_t>(piece)] : g_build->tree(piece); }
    EMSCRIPTEN_KEEPALIVE const int *vox_piece_cubes(int which, int piece)
    {
        static std::vector<int> out;
        const auto &tree = pieceOf(which, piece);
        const auto b = tree.box();
        const int n = static_cast<int>(tree.size()), long_ = std::min(n, 128);
        out = {0};
        for (int z = 0; z < n; z += long_)
            for (int y = 0; y < n; y += long_)
                for (int x = 0; x < n; x += long_)
                    if (x < b.to[0] && y < b.to[1] && z < b.to[2] && x + long_ > b.from[0] && y + long_ > b.from[1] && z + long_ > b.from[2] && !tree.isEmpty(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z), static_cast<uint32_t>(long_)))
                        out.insert(out.end(), {x, y, z}), ++out[0];
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE void vox_piece_mesh(int which, int piece, int x, int y, int z, int step)
    {
        const auto &tree = pieceOf(which, piece);
        const int n = static_cast<int>(tree.size());
        g_mesh = voxigen::meshTree(tree.part(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z), std::min(7u, tree.levels())), static_cast<uint32_t>(step), [&](int i, int j, int k)
        {
            i += x, j += y, k += z;
            return i >= 0 && j >= 0 && k >= 0 && i < n && j < n && k < n && tree.get(static_cast<uint32_t>(i), static_cast<uint32_t>(j), static_cast<uint32_t>(k)) != 0;
        });
    }
    EMSCRIPTEN_KEEPALIVE int vox_piece_levels() { return g_pieces.empty() ? 0 : static_cast<int>(g_pieces[0].levels()); }
    /// Each piece in a colour of its own, to see the skeleton
    EMSCRIPTEN_KEEPALIVE void vox_pieces_colors()
    {
        static constexpr std::array<voxigen::Material, 8> COLORS{4, 2, 6, 21, 18, 12, 9, 22};
        if (g_pieces.empty()) return;
        voxigen::VoxDag all{g_pieces[0].levels()};
        for (size_t i = 0; i < g_pieces.size(); ++i) all.addUnder(g_pieces[i].allOf(COLORS[i % COLORS.size()]));
        g_shown = std::move(all);
    }
    /// What can move: the pieces and joints that were lent, with their names in vox_text, one on each line
    EMSCRIPTEN_KEEPALIVE void vox_puppet()
    {
        std::vector<voxigen::Puppet::Joint> joints;
        for (const auto &l : g_links) joints.push_back({l.a, l.b, l.at});
        g_puppet = {g_pieces, lines(g_text), joints};
    }
    /// The body that was shown last, for drawing it from its pieces: which body it is (another number, another body), how many pieces, how many
    /// of its voxels are as long as one of the box, whether there is a pale one as well, and whether there is ground. Then for each piece where its
    /// middle is in the box, and how it is turned, x, y, z, w. The same for the pale one. Then the ground, 64 by 64 places over three
    /// quarters of the box: how high it is in the box, and what it is made of. Pieces are had from vox_piece_mesh(1, ...), and their middles from vox_body_middle.
    static std::vector<float> g_body;
    static void bodyShown(const std::vector<voxigen::Rig::Pose> &poses, int levels, double small, const voxigen::Puppet::Floor &floor = {}, const std::vector<voxigen::Rig::Pose> &ghost = {})
    {
        constexpr int GROUND = 64;
        const size_t n = g_puppet.pieces().size();
        const double wide = 1 << levels, lift = floor ? wide / 8 : 0, shift = n ? (wide - static_cast<double>(g_puppet.pieces()[0].size()) / small) / 2 : 0;
        g_body = {static_cast<float>(g_puppet.mark()), static_cast<float>(n), static_cast<float>(small), ghost.empty() ? 0.0f : 1.0f, floor ? 1.0f : 0.0f};
        for (const auto *all : {&poses, &ghost})
        {
            if (all->empty()) continue;
            for (size_t p = 0; p < n; ++p)
            {
                const auto q = p < all->size() ? (*all)[p] : voxigen::Rig::Pose{{1e6, 0, 0}, {}};
                const voxigen::Vec3 at = q.at * (1 / small) + voxigen::Vec3{shift, lift, shift};
                for (double v : {at.x, at.y, at.z, q.turn.x, q.turn.y, q.turn.z, q.turn.w}) g_body.push_back(static_cast<float>(v));
            }
        }
        if (floor)
            for (int z = 0; z < GROUND; ++z)
                for (int x = 0; x < GROUND; ++x)
                {
                    const auto at = [&](int i) { return ((i + 0.5) / GROUND - 0.5) * 0.75 * wide * small; };
                    const auto [high, what] = floor(at(x), at(z));
                    g_body.push_back(static_cast<float>(high / small + lift)), g_body.push_back(static_cast<float>(what));
                }
        // Whoever the ground came from may be gone by then, so it goes by what was written down
        voxigen::Puppet::Floor kept;
        if (floor)
            kept = [ground = std::vector<float>(g_body.end() - 2 * GROUND * GROUND, g_body.end()), wide, small, lift](double x, double z) -> std::pair<double, voxigen::Material>
            {
                const auto cell = [&](double v) { return std::clamp(static_cast<int>((v / (0.75 * wide * small) + 0.5) * GROUND), 0, GROUND - 1); };
                const float *g = &ground[static_cast<size_t>(2 * (cell(z) * GROUND + cell(x)))];
                return {(g[0] - lift) * small, static_cast<voxigen::Material>(g[1])};
            };
        g_shown.later = [=] { return g_puppet.drawn(poses, static_cast<uint32_t>(levels), small, kept, ghost); };
    }
    EMSCRIPTEN_KEEPALIVE const float *vox_body() { return g_body.data(); }
    EMSCRIPTEN_KEEPALIVE const float *vox_body_middle(int piece)
    {
        static std::array<float, 3> out;
        const auto c = g_puppet.center(piece);
        out = {static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)};
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE void vox_mesh_soft(int soft) { voxigen::softMeshes(soft != 0); }
    /// The body that learns in body.js, to be drawn here: its pieces, and then the room for what its picture() gives, and the picture itself
    static std::vector<float> g_learner;
    /// Its bones are as the line in vox_text says, when that is asked for
    static voxigen::Bones g_learns = voxigen::Bones::before();
    EMSCRIPTEN_KEEPALIVE void vox_learner_bones() { g_learns = voxigen::Bones::read(g_text, voxigen::Bones::before()); }
    EMSCRIPTEN_KEEPALIVE float *vox_learner(int many)
    {
        static std::pair<voxigen::Bones, voxigen::Puppet> who{voxigen::Bones::before(), voxigen::Puppet::whole(3)};
        if (!(who.first == g_learns)) who = {g_learns, voxigen::Puppet::whole(3, g_learns)};
        if (g_puppet.mark() != who.second.mark()) g_puppet = who.second;
        g_learner.assign(static_cast<size_t>(many), 0);
        return g_learner.data();
    }
    EMSCRIPTEN_KEEPALIVE int vox_learner_show(int levels, int fine)
    {
        constexpr int GROUND = 64;
        constexpr double ACROSS = 96;
        const size_t n = g_puppet.pieces().size();
        const bool two = g_learner.size() == 14 * n + 2 * GROUND * GROUND;
        if (!two && g_learner.size() != 7 * n + 2 * GROUND * GROUND) return 0;
        std::vector<voxigen::Rig::Pose> poses, ghost;
        for (size_t p = 0; p < n * (two ? 2 : 1); ++p) { const float *q = &g_learner[7 * p]; (p < n ? poses : ghost).push_back({{q[0], q[1], q[2]}, {q[3], q[4], q[5], q[6]}}); }
        const float *ground = &g_learner[7 * n * (two ? 2 : 1)];
        bodyShown(poses, levels, 1 << fine, [ground](double x, double z) -> std::pair<double, voxigen::Material>
        {
            const auto cell = [](double v) { return std::clamp(static_cast<int>((v / ACROSS + 0.5) * GROUND), 0, GROUND - 1); };
            const float *g = ground + 2 * (cell(z) * GROUND + cell(x));
            return {g[0], g[1] > 0.5f ? voxigen::Paper : voxigen::Plate};
        }, ghost);
        return 1;
    }
    /// Moves a joint of what was lent to x, y, z. cut: divides the pieces again there. both: and its twin on the other side.
    /// The answer is as for vox_bones_plan.
    EMSCRIPTEN_KEEPALIVE int vox_joint_move(int joint, float x, float y, float z, int cut, int both)
    {
        const voxigen::Vec3 to{x, y, z};
        const int twin = both ? g_puppet.twin(joint) : -1;
        const voxigen::Vec3 there = g_puppet.mirrored(joint, to);
        voxigen::Puppet next = g_puppet.moved(joint, to, cut != 0);
        if (twin >= 0) next = next.moved(twin, there, cut != 0);
        return taken(std::move(next));
    }
    /// Where a joint goes that is dragged to under a finger: x, y, z and 1, or a 0 if there is nothing of its two pieces there
    EMSCRIPTEN_KEEPALIVE const float *vox_joint_middle(int joint, float x, float y, float z, float dx, float dy, float dz)
    {
        static std::array<float, 4> out;
        const auto p = g_puppet.middle(joint, {x, y, z}, {dx, dy, dz});
        out = {};
        if (p) out = {static_cast<float>(p->x), static_cast<float>(p->y), static_cast<float>(p->z), 1};
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE int vox_joint_twin(int joint) { return g_puppet.twin(joint); }
    EMSCRIPTEN_KEEPALIVE int vox_joint_child(int joint) { return g_puppet.child(joint); }
    /// Reads the motion in vox_text. The answer is 0 and what there is to say about it, or the line that is wrong and one more, and why.
    EMSCRIPTEN_KEEPALIVE int vox_motion()
    {
        try
        {
            g_motion = voxigen::Motion::read(g_text);
            g_text = "{\"name\":" + quoted(g_motion.name) + ",\"seconds\":" + std::to_string(g_motion.seconds) + ",\"loops\":" + (g_motion.loops ? "1" : "0") + ",\"go\":" + std::to_string(g_motion.go) + ",\"side\":" + std::to_string(g_motion.side) + ",\"turns\":" + std::to_string(g_motion.turns) + ",\"skills\":" + std::to_string(g_motion.skills.size()) + ",\"place\":" + quoted(g_motion.place) + ",\"recorded\":" + (g_motion.recorded() ? "1" : "0") + ",\"free\":" + (g_motion.free ? "1" : "0") + ",\"practice\":[" + std::to_string(g_motion.practice.ground) + "," + std::to_string(g_motion.practice.much) + "," + std::to_string(g_motion.practice.gravity) + "," + std::to_string(g_motion.practice.shoves) + "],\"learned\":" + (g_motion.learned.empty() ? "0" : "1") + ",\"bones\":[";
            std::string more;
            for (const auto &n : g_motion.bones()) g_text += std::exchange(more, ",") + quoted(n);
            g_text += "]}";
            return 0;
        }
        catch (const voxigen::Motion::Wrong &wrong) { g_text = wrong.why; return 1 + wrong.line; }
    }
    /// Shows it as it is at that moment, in a box of so many levels
    EMSCRIPTEN_KEEPALIVE void vox_motion_show(float seconds, int levels, int fine)
    {
        auto poses = g_puppet.pose(g_motion, seconds);
        if (g_motion.recorded() && !poses.empty()) // Whoever goes somewhere in a recording stays in the middle here
        {
            const voxigen::Vec3 off = poses[0].at - g_puppet.pose(g_motion, 0)[0].at;
            for (auto &p : poses) p.at.x -= off.x, p.at.z -= off.z;
        }
        bodyShown(poses, levels, 1 << fine);
    }
    /// How far joints go (see VoxJoints.hpp): takes what is said otherwise in vox_text, and leaves all of it there. Or why not, and 1.
    EMSCRIPTEN_KEEPALIVE int vox_bends()
    {
        std::string wrong;
        const auto all = voxigen::Joints::read(g_text, &wrong);
        g_text = wrong.empty() ? all.write() : wrong;
        return wrong.empty() ? 0 : 1;
    }
    /// Where a piece hangs while the motion begins: x, y, z in voxels, and which way the body looks: x, z
    EMSCRIPTEN_KEEPALIVE const float *vox_bend_at(int piece)
    {
        static std::array<float, 5> out;
        out = {};
        const auto joints = g_puppet.jointsAt(g_motion, 0);
        if (piece < 0 || static_cast<size_t>(piece) >= joints.size()) return out.data();
        const auto &at = joints[static_cast<size_t>(piece)];
        const auto looks = voxigen::turned(g_puppet.facing(), {1, 0, 0});
        out = {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), static_cast<float>(looks.x), static_cast<float>(looks.z)};
        return out.data();
    }
    /// The same numbers as vox_build_step, for the puppet standing at x, z and facing that way, with voxels that long
    EMSCRIPTEN_KEEPALIVE const float *vox_motion_step(float seconds, float scale, float x, float z, float way)
    {
        static std::vector<float> out;
        out.clear();
        const auto poses = g_puppet.pose(g_motion, seconds);
        const double half = g_puppet.pieces().empty() ? 0 : g_puppet.pieces()[0].size() / 2.0;
        const voxigen::Quat turn = voxigen::about({0, 1, 0}, -way) * voxigen::back(g_puppet.facing());
        for (size_t i = 0; i < poses.size(); ++i)
        {
            voxigen::Vec3 at = voxigen::turned(turn, (poses[i].at - voxigen::Vec3{half, 0, half}) * scale) + voxigen::Vec3{x, 0, z};
            at.y += g_field ? g_field->height(x * g_field->cell, z * g_field->cell) / g_field->cell + g_lift : floorAt(x, z, 1e9); // Under a roof, not on it
            const voxigen::Quat q = turn * poses[i].turn;
            const voxigen::Vec3 c = g_puppet.center(static_cast<int>(i)) * scale;
            for (double v : {at.x, at.y, at.z, q.x, q.y, q.z, q.w, c.x, c.y, c.z}) out.push_back(static_cast<float>(v));
        }
        return out.data();
    }
    // --- Posing by hand (see VoxPosing.hpp). Moments go from 0 to 1.
    static std::unique_ptr<voxigen::Posing> g_posing;
    /// With the puppet, and the motion that was read last, or none at all if still
    EMSCRIPTEN_KEEPALIVE void vox_posing_begin(int still) { g_posing = std::make_unique<voxigen::Posing>(g_puppet, still ? voxigen::Motion{} : g_motion); }
    EMSCRIPTEN_KEEPALIVE void vox_posing_about(float seconds, int loops) { g_posing->motion().seconds = seconds, g_posing->motion().loops = loops != 0; }
    /// What can be taken hold of: how many, and then the piece, its far end and its joint for each
    EMSCRIPTEN_KEEPALIVE const float *vox_posing_handles(float moment)
    {
        static std::vector<float> out;
        const auto all = g_posing->handles(moment);
        out = {static_cast<float>(all.size())};
        for (const auto &h : all)
            for (double v : {static_cast<double>(h.piece), h.at.x, h.at.y, h.at.z, h.from.x, h.from.y, h.from.z}) out.push_back(static_cast<float>(v));
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE void vox_posing_change() { g_posing->begin(); }
    EMSCRIPTEN_KEEPALIVE int vox_posing_undo() { return g_posing->undo(); }
    EMSCRIPTEN_KEEPALIVE void vox_posing_pull(int piece, float x, float y, float z, float moment, int both) { g_posing->pull(piece, {x, y, z}, moment, both != 0); }
    EMSCRIPTEN_KEEPALIVE void vox_posing_twist(int piece, float degrees, float moment, int both) { g_posing->twist(piece, degrees, moment, both != 0); }
    EMSCRIPTEN_KEEPALIVE void vox_posing_pin(float moment) { g_posing->pin(moment); }
    EMSCRIPTEN_KEEPALIVE int vox_posing_unpin(float moment) { return g_posing->unpin(moment); }
    EMSCRIPTEN_KEEPALIVE void vox_posing_swapped(float from, float to) { g_posing->swapped(from, to); }
    EMSCRIPTEN_KEEPALIVE const float *vox_posing_moments() // How many, and which
    {
        static std::vector<float> out;
        const auto all = g_posing->moments();
        out = {static_cast<float>(all.size())};
        for (double m : all) out.push_back(static_cast<float>(m));
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE void vox_posing_show(float moment, int levels, int fine) { bodyShown(g_posing->pose(moment), levels, 1 << fine); }
    /// Puts it into words, under the name in vox_text. Returns how many degrees they are off.
    EMSCRIPTEN_KEEPALIVE float vox_posing_write(float close)
    {
        double off = 0;
        voxigen::Motion made = g_posing->written(close, &off);
        made.name = g_text;
        g_text = made.write();
        return static_cast<float>(off);
    }
    // --- Learning to do a motion with weight (see VoxFollow.hpp)
    static std::unique_ptr<voxigen::Follower> g_follower, g_tried; // The one that is shown, and one to make tries with
    static std::unique_ptr<voxigen::Teacher> g_teacher;
    static voxigen::Knowledge g_knows;
    static std::vector<int> g_ranked;
    // --- the ground of a world, to practise on
    static std::vector<float> g_fieldNumbers;
    /// Of the place that has been grown, for the puppet, with its voxels that long. The answer is how many numbers say it all, which are in vox_field.
    EMSCRIPTEN_KEEPALIVE int vox_field_make(float scale)
    {
        using namespace voxigen;
        if (!g_place) return 0;
        const Field f = Field::of(*g_place, scale / (Follower::TALL / g_puppet.hips()));
        g_fieldNumbers = {static_cast<float>(f.wide), static_cast<float>(f.cell), static_cast<float>(f.tempo), static_cast<float>(f.wind), static_cast<float>(f.sway), static_cast<float>(f.starts.size()), 0, 0};
        for (const auto &at : f.starts) g_fieldNumbers.insert(g_fieldNumbers.end(), {at[0], at[1]});
        g_fieldNumbers.insert(g_fieldNumbers.end(), f.high.begin(), f.high.end()), g_fieldNumbers.insert(g_fieldNumbers.end(), f.grip.begin(), f.grip.end());
        for (const uint8_t what : f.made) g_fieldNumbers.push_back(what);
        return static_cast<int>(g_fieldNumbers.size());
    }
    EMSCRIPTEN_KEEPALIVE float *vox_field(int many) { if (many > 0) g_fieldNumbers.assign(static_cast<size_t>(many), 0); return g_fieldNumbers.data(); }
    /// Everybody practises there from now on, or, with 0, on a ground of their own
    EMSCRIPTEN_KEEPALIVE void vox_field_use(int on)
    {
        g_field.reset();
        if (!on || g_fieldNumbers.size() < 9) return;
        const float *f = g_fieldNumbers.data();
        auto field = std::make_shared<voxigen::Field>();
        const auto n = static_cast<size_t>(f[0]), many = static_cast<size_t>(f[5]);
        if (g_fieldNumbers.size() != 8 + 2 * many + 3 * n * n || !many) return;
        field->wide = static_cast<int>(n), field->cell = f[1], field->tempo = f[2], field->wind = f[3], field->sway = f[4];
        f += 8;
        for (size_t i = 0; i < many; ++i) field->starts.push_back({f[2 * i], f[2 * i + 1]});
        f += 2 * many;
        field->high.assign(f, f + n * n), field->grip.assign(f + n * n, f + 2 * n * n);
        for (size_t i = 0; i < n * n; ++i) field->made.push_back(static_cast<uint8_t>(f[2 * n * n + i]));
        g_field = std::move(field);
    }
    static std::vector<float> g_numbers;
    static std::optional<voxigen::Knowledge> knownBy(const voxigen::Motion &m) { return voxigen::Knowledge::read(m); }
    /// With the puppet and the motion that were read last. fresh: forgets what was learned. The answer is 0 if it has nothing to stand on.
    EMSCRIPTEN_KEEPALIVE int vox_teach_begin(int fresh)
    {
        g_follower = std::make_unique<voxigen::Follower>(g_puppet, g_motion);
        g_tried = std::make_unique<voxigen::Follower>(g_puppet, g_motion);
        if (g_field) for (auto *b : {g_follower.get(), g_tried.get()}) b->in(g_field, 1, g_field->starts[0][0], g_field->starts[0][1]);
        const auto known = fresh == 1 ? std::nullopt : knownBy(g_motion);
        g_knows = known ? *known : voxigen::Knowledge{voxigen::FollowNetwork::learned(g_follower ? g_follower->legs() : 2)};
        g_teacher = std::make_unique<voxigen::Teacher>(g_knows, 1, 0, known ? 0.9 : 0.5);
        return g_follower->stands();
    }
    /// Goes on from what it knows. onTop: with a new network on top of it, named in vox_text, of that many neurons. Whichever is on top
    /// learns, may grow up to most neurons, and those below change as much as loose says. The answer is how many networks there are.
    EMSCRIPTEN_KEEPALIVE int vox_teach_set(int onTop, int neurons, int most, float loose, float level)
    {
        g_ranked.clear();
        if (onTop && g_knows.skills.size() < voxigen::Knowledge::MOST) g_knows = voxigen::Teacher::onTop(g_knows, g_text, neurons, *g_tried, &g_ranked);
        g_teacher = std::make_unique<voxigen::Teacher>(g_knows, loose, most, level);
        g_teacher->ranked(g_ranked);
        return 1 + static_cast<int>(g_knows.skills.size());
    }
    /// The shape of what it knows, as a motion's words in vox_text, for someone who makes tries for it
    EMSCRIPTEN_KEEPALIVE void vox_teach_shape() { voxigen::Motion m = g_motion; g_teacher->now().write(m); g_text = m.write(); }
    EMSCRIPTEN_KEEPALIVE int vox_teach_take(float loose)
    {
        try
        {
            const auto known = knownBy(voxigen::Motion::read(g_text));
            if (!known) return 0;
            g_teacher = std::make_unique<voxigen::Teacher>(*known, loose, 0, 0.5);
            return 1;
        }
        catch (const voxigen::Motion::Wrong &) { return 0; }
    }
    /// How many tries there are in a round, how many numbers the network has, which round it is and how hard
    EMSCRIPTEN_KEEPALIVE const float *vox_teach_state()
    {
        static std::array<float, 9> out;
        const auto &k = g_teacher->knows();
        out = {2.0f * voxigen::Teacher::PAIRS, static_cast<float>(g_teacher->numbers().size()), static_cast<float>(g_teacher->round()), static_cast<float>(g_teacher->level()),
               static_cast<float>(g_teacher->grown()), 1.0f + static_cast<float>(k.skills.size()), k.skills.empty() ? 12.0f : static_cast<float>(k.skills.back().neurons), k.skills.empty() ? 0.0f : static_cast<float>(k.skills.back().links.size()), static_cast<float>(k.neurons())};
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE float *vox_teach_numbers() { g_numbers = g_teacher->numbers(); return g_numbers.data(); }
    /// Takes the numbers from there, to make tries for another teacher
    EMSCRIPTEN_KEEPALIVE void vox_teach_become(int round, float level) { g_teacher->become(g_numbers, static_cast<uint32_t>(round), level); }
    /// Makes one try. The answer is its score, and how much of the time it stayed up.
    EMSCRIPTEN_KEEPALIVE const float *vox_teach_try(int which)
    {
        static std::array<float, 2> out;
        double lasted = 0;
        out[0] = static_cast<float>(voxigen::Teacher::live(*g_tried, [&] { auto k = g_teacher->knows(); k.numbers(g_teacher->attempt(which)); return k; }(), g_teacher->meets(which), g_teacher->level(), &lasted));
        out[1] = static_cast<float>(lasted);
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE float *vox_teach_room(int many) { g_numbers.assign(static_cast<size_t>(many), 0); return g_numbers.data(); }
    /// The scores of the whole round, from that room
    EMSCRIPTEN_KEEPALIVE void vox_teach_learn(float lasted) { g_teacher->learn(g_numbers, lasted); g_knows = g_teacher->now(); }
    /// The one that is shown does as the teacher does now
    EMSCRIPTEN_KEEPALIVE void vox_teach_know() { g_knows = g_teacher->now(); }
    /// How it does alone, without a hand, shoved this hard: how much of the time it stays up, and how far off it is, in degrees
    EMSCRIPTEN_KEEPALIVE const float *vox_teach_exam(int which, float level)
    {
        static std::array<float, 2> out;
        double lasted = 0;
        const double score = voxigen::Teacher::live(*g_tried, g_teacher->now(), 900000u + static_cast<uint32_t>(which), level, &lasted);
        out = {static_cast<float>(lasted), static_cast<float>(score)};
        return out.data();
    }
    /// The motion's words, with what was learned in them
    EMSCRIPTEN_KEEPALIVE void vox_teach_write() { voxigen::Motion m = g_motion; g_knows.write(m); g_text = m.write(); }

    static double g_placedWay = 0;
    /// Puts the one that is shown somewhere, on its feet. In a world its voxels are that long.
    EMSCRIPTEN_KEEPALIVE int vox_follow_place(float x, float z, float way, float moment, float scale, int inWorld)
    {
        g_follower = std::make_unique<voxigen::Follower>(g_puppet, g_motion, inWorld ? std::function<double(double, double)>([k = scale / (voxigen::Follower::TALL / g_puppet.hips()), f = g_field](double a, double b) { return f ? f->height(a, b) + g_lift / k : floorAt(a * k, b * k, 1e9) / k; }) : std::function<double(double, double)>{});
        if (inWorld) g_knows = knownBy(g_motion).value_or(voxigen::Knowledge{voxigen::FollowNetwork::learned(g_follower ? g_follower->legs() : 2)});
        const double k = scale / g_follower->scale();
        const auto &as = g_motion.practice;
        if (inWorld) g_follower->gravity(g_field ? 1 : g_place->gravity() / 100.0);
        else g_follower->grip(as.grip / 100.0), g_follower->sways(as.sway / 100.0, as.dizzy / 100.0, static_cast<uint32_t>(moment * 1000)), g_follower->ground(as.ground, as.much / 100.0, static_cast<uint32_t>(moment * 1000)), g_follower->gravity(as.gravity / 100.0);
        if (!inWorld && (as.carry || as.pack || as.wind)) // As much as it will ever be
            g_follower->load(as.carry / 100.0, 0, as.pack / 100.0), g_follower->wind({as.wind / 400.0, 0, 0});
        else if (inWorld && (as.carry || as.pack)) g_follower->load(as.carry / 100.0, 0, as.pack / 100.0);
        if (!inWorld && g_field)
        {
            static uint32_t next = 0;
            const auto at = g_field->start(next += 7);
            g_follower->in(g_field, 1, at[0], at[1]), g_follower->gravity(1), g_follower->wind({g_field->wind / 4, 0, 0});
            g_follower->sways(g_field->sway, as.dizzy / 100.0, next);
            g_follower->place(at[0], at[1], at[2], moment);
            return g_follower->stands();
        }
        if (inWorld) // What this place has for those who practise
        {
            g_follower->sways(g_place->sway() / 100.0, 0, 3), g_follower->wind({g_place->wind() / 400.0, 0, 0});
            if (g_field) g_follower->slick([f = g_field](double a, double b) { return static_cast<double>(f->grip[f->at(a, b)]); });
            else g_follower->slick([k = scale / g_follower->scale()](double a, double b) {
                const auto cell = [](double v) { return static_cast<uint32_t>(std::max(0.0, v * g_fine)); };
                const double y = (floorAt(a * k, b * k, 1e9) - g_lift) * g_fine - 0.5;
                return y < 0 ? 1.0 : g_place->grip(static_cast<int>(g_place->get(cell(a * k), static_cast<uint32_t>(y), cell(b * k)))) / 100.0;
            });
        }
        if (inWorld && g_place)
            g_follower->amid([k](voxigen::Vec3 p) { const auto at = g_follower->at() * k; return wallAt(p * k, g_field ? g_field->height(at.x / k, at.z / k) * k + g_lift : floorAt(at.x, at.z, at.y)); }, 1.0 / (g_fine * k));
        g_follower->place(x / k, z / k, way, moment), g_placedWay = way;
        return g_follower->stands();
    }
    /// In a world whose field was made: a start near there, x and z, and a way with room ahead. again: another one than the nearest.
    EMSCRIPTEN_KEEPALIVE const float *vox_field_start(float x, float z, int again)
    {
        static std::array<float, 3> out;
        static std::mt19937 random{11};
        out = {x, z, 0};
        if (!g_field) return out.data();
        const double k = 1 / g_field->cell;
        std::vector<std::pair<double, size_t>> near;
        for (size_t i = 0; i < g_field->starts.size(); ++i) near.emplace_back(std::hypot(g_field->starts[i][0] * k - x, g_field->starts[i][1] * k - z), i);
        std::sort(near.begin(), near.end());
        const auto &s = g_field->starts[near[again ? random() % std::min<size_t>(4, near.size()) : 0].second];
        double way = 0;
        for (int i = 0; i < 12; ++i)
            if (way = static_cast<double>(random() % 6283) / 1000; g_field->avoid(s[0], s[1], way, 2.6) == 0) break;
        out = {static_cast<float>(s[0] * k), static_cast<float>(s[1] * k), static_cast<float>(way)};
        return out.data();
    }
    /// Which way to turn for someone who goes that way there
    EMSCRIPTEN_KEEPALIVE float vox_field_avoid(float x, float z, float way) { return g_field ? static_cast<float>(g_field->avoid(x * g_field->cell, z * g_field->cell, way, 2.6)) : 0; }
    /// How fast time goes for bodies there
    EMSCRIPTEN_KEEPALIVE float vox_field_tempo() { return g_field ? static_cast<float>(g_field->tempo) : 1; }
    /// Which way the one that is shown should turn, so that it doesn't walk into anything: -1, 0 or 1
    EMSCRIPTEN_KEEPALIVE float vox_follow_avoid() { return g_field ? static_cast<float>(g_field->avoid(g_follower->at().x, g_follower->at().z, g_follower->way(), 2.6)) : 0; }
    EMSCRIPTEN_KEEPALIVE void vox_follow_push(float x, float z) { g_follower->push({x, 0, z}); }
    /// Moves it on by so many sixtieths of a second, and shows it in a box. The answer is 1 once it has fallen.
    EMSCRIPTEN_KEEPALIVE int vox_follow_show(int frames, int levels, int fine)
    {
        static double turned = 0;
        for (int i = 0; i < frames; ++i)
        {
            if (g_field) turned = g_follower->fallen() ? 0 : turned + 0.02 * g_field->avoid(g_follower->at().x, g_follower->at().z, g_follower->way(), 2.6), g_follower->steer(turned + g_follower->base());
            g_follower->step(g_knows);
        }
        if (g_follower->ended()) g_follower->again();
        const double half = g_puppet.pieces().empty() ? 0 : g_puppet.pieces()[0].size() / 2.0;
        bodyShown(g_follower->drawn(half, g_puppet.low()), levels, 1 << fine, g_follower->floor());
        return g_follower->fallen() ? 1 : g_follower->givesUp() ? 2 : 0;
    }
    /// How the one that is shown feels: what is left of its energy, how much it hurts, and what hurts most: 0 nothing, 1 a joint, 2 rubbing, 3 how it landed.
    /// Then what it spends next to what the motion takes, and how fast it goes next to how fast that goes.
    EMSCRIPTEN_KEEPALIVE const float *vox_follow_feel()
    {
        static std::array<float, 5> out;
        const auto a = g_follower->aches();
        const std::array<double, 3> each{0.9 * a[0], 4 * a[1], 1.5 * a[2]};
        const auto most = std::max_element(each.begin(), each.end());
        out = {static_cast<float>(g_follower->energy()), static_cast<float>(g_follower->pain()), *most > 0.1 ? 1.0f + static_cast<float>(most - each.begin()) : 0.0f, static_cast<float>(g_follower->spends() / std::max(1e-6, g_follower->needs())), static_cast<float>(g_follower->pace())};
        return out.data();
    }
    /// The same in a world. The numbers are those of vox_motion_step, after whether it has fallen and which way it faces.
    static int g_ended = 0;
    EMSCRIPTEN_KEEPALIVE const float *vox_follow_step(int frames, float scale, float way, float x, float feet, float z, float vx, float vz, float tall)
    {
        static std::vector<float> out;
        if (g_follower->ended()) { if (++g_ended > 60) g_follower->again(), g_ended = 0; }
        else g_ended = 0;
        g_follower->steer(way - g_placedWay + g_follower->base()); // way is where it should face in the world, and base() what to steer to for the way it was placed
        const double k = scale / g_follower->scale(), own = 1 / k;
        g_ghosts.clear();
        std::vector<const voxigen::Rig *> people;
        std::vector<voxigen::Rig::Post> posts;
        const auto at_ = g_follower->at() * k;
        for (const auto &p : g_people)
            if (const auto q = p->pose(voxigen::Person::Pelvis).at; std::hypot(q.x - at_.x, q.z - at_.z) < 40) people.push_back(ghost(p->rig(), own));
        if (g_ruin)
            for (const auto &piece : g_ruin->pieces())
                if (const auto q = piece->rig->parts[0].at; std::hypot(q.x - at_.x, q.z - at_.z) < 60) people.push_back(ghost(*piece->rig, own));
        if (tall > 0) posts.push_back({voxigen::Vec3{x, feet, z} * own, voxigen::Vec3{vx, 0, vz} * own, tall * own, 2.6 * own});
        g_follower->among(people, posts);
        for (int i = 0; i < frames; ++i) g_follower->step(g_knows);
        g_ghosts.clear(), g_follower->among({}, {});
        g_others = {ghost(g_follower->rig(), k)};
        out = {g_follower->fallen() ? 1.0f : 0.0f, static_cast<float>(g_follower->way())};
        for (int i = 0; i < g_follower->pieces(); ++i)
        {
            const auto p = g_follower->pose(i);
            const voxigen::Vec3 at = p.at * k, c = g_follower->center(i) * k;
            for (double v : {at.x, at.y, at.z, p.turn.x, p.turn.y, p.turn.z, p.turn.w, c.x, c.y, c.z}) out.push_back(static_cast<float>(v));
        }
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE float vox_puppet_hips() { return static_cast<float>(g_puppet.hips()); }

    /// The lamps of the place: how many, and for each its middle (3, in the world), its colour (3), how far it reaches, whether it is a flame, and whether it can shine now
    EMSCRIPTEN_KEEPALIVE const float *vox_place_lamps(float lift)
    {
        static std::vector<float> out;
        out.assign(1, static_cast<float>(g_place->lamps().size()));
        const auto on = g_place->shining();
        for (size_t i = 0; i < on.size(); ++i)
        {
            const auto &l = g_place->lamps()[i];
            const auto fine = static_cast<float>(g_place->fine());
            const int c = vox_color(l.material);
            for (float v : {(static_cast<float>(l.at[0]) + 0.5f) / fine, (static_cast<float>(l.at[1]) + 0.5f) / fine + lift, (static_cast<float>(l.at[2]) + 0.5f) / fine,
                            static_cast<float>(c >> 16 & 255) / 255, static_cast<float>(c >> 8 & 255) / 255, static_cast<float>(c & 255) / 255, static_cast<float>(l.reach) / fine, l.flame ? 1.0f : 0.0f, on[i] ? 1.0f : 0.0f}) out.push_back(v);
        }
        return out.data();
    }
    /// The people of the place that was read last
    EMSCRIPTEN_KEEPALIVE void vox_people()
    {
        g_people.clear(), g_others.clear(), g_ruin.reset();
        g_stands.assign(g_place->people().size(), 0);
        for (const auto &p : g_place->people())
        {
            // Whatever is more than a step higher or lower than where they stand is a wall, which
            // keeps them out. It is not ground, or a foot in a wall would be thrown up onto it.
            const size_t i = g_people.size();
            g_people.push_back(std::make_unique<voxigen::Folk>([i](double x, double z)
            {
                const double y = floorAt(x, z, g_stands[i]);
                return std::abs(y - g_stands[i]) > STEP ? g_stands[i] : y;
            }, static_cast<voxigen::Person::Look>(p.look)));
            g_people.back()->rig().solid = [i](voxigen::Vec3 at) { return wallAt(at, g_stands[i]); };
            g_people.back()->rig().grain = 1.0 / g_fine;
        }
        g_minds.assign(g_place->spots().empty() ? 0 : g_people.size(), voxigen::Mind{});
        for (size_t i = 0; i < g_minds.size(); ++i) // Not all of them thirsty at once
            g_minds[i].needs() = {0.15 * static_cast<double>(i * 7 % 5), 0.15 * static_cast<double>(i * 3 % 5), 0.15 * static_cast<double>(i * 4 % 5), 0};
        g_pain.assign(g_people.size(), 0);
    }
    EMSCRIPTEN_KEEPALIVE void vox_person_place(int i, float x, float z, float way) { g_stands[i] = floorAt(x, z, -1), g_people[i]->place(x, z, way); }
    EMSCRIPTEN_KEEPALIVE void vox_person_order(int i, float forward, float turn, float look) { g_people[i]->order(forward, turn), g_people[i]->look(look); }
    static std::shared_ptr<const voxigen::Folk::Gait> gaitOf(int look) // That in vox_text, for one who looks like that
    {
        using voxigen::Folk;
        static std::map<std::pair<int, std::string>, std::shared_ptr<const Folk::Gait>> known;
        if (g_text.empty()) return nullptr;
        if (known.size() > 12) known.clear();
        const auto [at, fresh] = known.try_emplace({look, g_text});
        if (fresh)
        {
            try { at->second = Folk::Gait::of(voxigen::Motion::read(g_text), static_cast<voxigen::Person::Look>(look)); }
            catch (...) {}
        }
        return at->second;
    }
    /// How often someone falls who walks here and there like that for a minute, or -1 if nobody can walk with it
    EMSCRIPTEN_KEEPALIVE int vox_person_trial(int look)
    {
        const auto gait = gaitOf(look);
        if (!gait) return -1;
        voxigen::Folk p{[](double, double) { return 0.0; }, static_cast<voxigen::Person::Look>(look)};
        p.place(0, 0, 0), p.walks(gait);
        int falls = 0;
        double forward = 0, turn = 0;
        std::mt19937 random{5};
        bool was = false;
        for (int f = 0; f < 3600; ++f)
        {
            static double turns = 0;
            if (f % 80 == 0) turns = random() % 2 ? 0 : static_cast<double>(random() % 800) / 1000 - 0.4;
            const bool goes = f % 480 > 60;
            forward += std::clamp((goes ? 0.6 * (1 - std::abs(turns)) : 0.0) - forward, -0.02, 0.02), turn += std::clamp((goes ? turns : 0.0) - turn, -0.02, 0.02);
            if (p.down()) forward = turn = 0;
            p.order(forward, turn), p.step();
            falls += p.down() && !was, was = p.down();
        }
        return falls;
    }
    /// How that one walks from now on: a motion somebody learned, in vox_text, or, with nothing in it, as people did at first. The answer is whether they can.
    EMSCRIPTEN_KEEPALIVE int vox_person_walks(int i, int look)
    {
        const auto gait = gaitOf(look);
        if (i >= 0 && i < static_cast<int>(g_people.size())) g_people[static_cast<size_t>(i)]->walks(gait);
        return gait != nullptr;
    }
    /// Whether that one walks like that at the moment
    /// Whether all they do on their feet is done by the nerves they were given
    EMSCRIPTEN_KEEPALIVE int vox_person_nerved(int i) { return g_people[static_cast<size_t>(i)]->nerved(); }
    EMSCRIPTEN_KEEPALIVE int vox_person_walking(int i) { return g_people[static_cast<size_t>(i)]->walking(); }
    /// By you, if it hurts
    EMSCRIPTEN_KEEPALIVE void vox_person_push(int i, float x, float y, float z, float above, int hurts)
    {
        g_people[i]->push({x, y, z}, above);
        if (hurts)
            g_pain[i] = std::min(0.6, g_pain[i] + 0.5);
    }
    /// Everybody thinks once (see VoxMind.hpp). You are one of those they notice, if you are there.
    /// For each: whether there is somewhere they want to be, x and z of it, what it is (0 water, 1 someone,
    /// 2 a place), how thirsty, lonely, bored and sore they are, and how wary of each other, and of you.
    /// Returns 0 if nobody here has a mind of their own.
    EMSCRIPTEN_KEEPALIVE const float *vox_minds(float x, float z, int there)
    {
        using voxigen::Mind;
        static std::vector<float> out;
        if (g_minds.empty())
            return nullptr;
        std::vector<Mind::Thing> things;
        for (const auto &p : g_people)
        {
            const auto at = p->pose(voxigen::Person::Pelvis).at;
            things.push_back({Mind::Someone, at.x, at.z, true, p->down()});
        }
        things.push_back({Mind::Someone, there ? x : -9999.0, there ? z : -9999.0});
        for (const auto &spot : g_place->spots())
            things.push_back({spot.kind == 2 ? Mind::Place : Mind::Water, static_cast<double>(spot.x) / g_fine, static_cast<double>(spot.z) / g_fine, spot.kind == 1});
        out.clear();
        for (size_t i = 0; i < g_people.size(); ++i)
        {
            Mind &m = g_minds[i];
            m.think(things[i].x, things[i].z, things, static_cast<int>(i), g_pain[i]);
            g_pain[i] = 0;
            const int w = m.wants();
            const Mind::Thing t = w < 0 ? Mind::Thing{} : things[static_cast<size_t>(w)];
            for (double v : {w < 0 ? 0.0 : 1.0, t.x, t.z, static_cast<double>(t.kind), m.needs().thirst, m.needs().lonely, m.needs().bored, m.needs().sore})
                out.push_back(static_cast<float>(v));
            for (size_t k = 0; k <= g_people.size(); ++k)
                out.push_back(static_cast<float>(m.wary(static_cast<int>(k))));
        }
        return out.data();
    }
    /// Moves everybody on together, by some sixtieths of a second. You stand among them, unless tall is 0.
    EMSCRIPTEN_KEEPALIVE void vox_people_step(int frames, float x, float feet, float z, float vx, float vz, float tall)
    {
        std::vector<voxigen::Folk *> all;
        for (const auto &p : g_people)
            all.push_back(p.get());
        std::vector<voxigen::Rig::Post> posts;
        if (tall > 0)
            posts.push_back({{x, feet, z}, {vx, 0, vz}, tall, 2.6});
        for (; frames > 0; --frames)
        {
            for (size_t i = 0; i < all.size(); ++i)
            {
                voxigen::Folk &p = *all[i];
                const auto at = p.pose(voxigen::Person::Pelvis).at;
                const double under = floorAt(at.x, at.z, g_stands[i]);
                if (std::abs(under - g_stands[i]) <= STEP)
                    g_stands[i] = under;
                double dx = 0, dz = 0;
                bool near = false;
                for (auto [u, v] : {std::pair{5, 0}, std::pair{-5, 0}, std::pair{0, 5}, std::pair{0, -5}})
                {
                    const bool wall = std::abs(floorAt(at.x + u, at.z + v, g_stands[i]) - g_stands[i]) > STEP;
                    if (wall)
                        dx -= u, dz -= v;
                    near = near || wall || std::abs(floorAt(at.x + 2.6 * u, at.z + 2.6 * v, g_stands[i]) - g_stands[i]) > STEP;
                }
                near = near || p.down(); // Whoever lies there reaches much further than their hips tell
                for (int k = 0; k < 24 && !near; ++k) // Known before anyone falls into it, on whatever side it is
                    for (const double high : {-4.0, 6.0})
                        near = near || wallAt({at.x + (4 + 4.5 * (k / 8)) * std::cos(k * 0.7853982), at.y + high, at.z + (4 + 4.5 * (k / 8)) * std::sin(k * 0.7853982)}, g_stands[i]);
                p.rig().walled = near;
                if ((dx != 0 || dz != 0) && !p.down() && !p.nerved()) // The others see where walls are
                    p.push({dx * 0.03, 0, dz * 0.03}, 0);
            }
            auto others = g_others;
            if (g_ruin) for (const auto &piece : g_ruin->pieces()) others.push_back(piece->rig.get());
            for (voxigen::Folk *p : all) p->rig().others = others;
            voxigen::Folk::step(all, posts);
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i]->rig().bumped > 0.8 && !all[i]->down())
                    g_pain[i] = std::min(0.3, g_pain[i] + 0.02);
        }
    }
    /// How one of them is: as vox_walker_step, for fifteen parts, and then: whether they are down, their way, the share
    /// of their weight on the left foot and on the right, and whether they are stepping.
    EMSCRIPTEN_KEEPALIVE const float *vox_person(int i)
    {
        static std::array<float, voxigen::Person::PARTS * 10 + 5> out;
        voxigen::Folk &p = *g_people[i];
        float *o = out.data();
        for (int part = 0; part < voxigen::Person::PARTS; ++part)
        {
            const auto pose = p.pose(part);
            const auto c = p.center(part);
            const double k = 1 / voxigen::Person::SCALE; // Its middle in its own, smaller voxels
            for (double v : {pose.at.x, pose.at.y, pose.at.z, pose.turn.x, pose.turn.y, pose.turn.z, pose.turn.w, c.x * k, c.y * k, c.z * k})
                *o++ = static_cast<float>(v);
        }
        for (double v : {p.down() ? 1.0 : 0.0, p.way(), p.weightOn(0), p.weightOn(1), p.stepping() ? 1.0 : 0.0})
            *o++ = static_cast<float>(v);
        return out.data();
    }
    /// As others see them from near by: that part without its skin, and then the skins, of which vox_person_skin says whose, how much finer, and where
    EMSCRIPTEN_KEEPALIVE void vox_person_bare(int part, int look) { g_mesh = voxigen::meshTree(voxigen::Person::growBare(part, static_cast<voxigen::Person::Look>(look)), 1); }
    EMSCRIPTEN_KEEPALIVE void vox_person_skin_mesh(int which, int look, int step) { g_mesh = voxigen::meshTree(voxigen::Person::growSkin(which, static_cast<voxigen::Person::Look>(look)), static_cast<uint32_t>(step)); }
    EMSCRIPTEN_KEEPALIVE const float *vox_person_eyes(int look) { return voxigen::Person::eyes(static_cast<voxigen::Person::Look>(look)); }
    EMSCRIPTEN_KEEPALIVE const float *vox_person_skin(int which, int look)
    {
        static std::array<float, 5> out;
        const auto s = voxigen::Person::skin(which, static_cast<voxigen::Person::Look>(look));
        out = {static_cast<float>(s.part), static_cast<float>(s.finer), static_cast<float>(s.corner.x), static_cast<float>(s.corner.y), static_cast<float>(s.corner.z)};
        return out.data();
    }
    EMSCRIPTEN_KEEPALIVE void vox_person_mesh(int part, int look, int step) { g_mesh = voxigen::meshTree(voxigen::Person::growPart(part, static_cast<voxigen::Person::Look>(look)), static_cast<uint32_t>(step)); }

    // --- Programs: recipes that say what keys do. The one on the calculator's screen is 0, and the
    // place you are in is 1. What there is to say about them is written in JSON, in vox_text.
    static std::unique_ptr<voxigen::Recipe> g_program;
    static voxigen::Recipe::State g_given;
    static bool g_follows = false;
    static voxigen::Recipe &running(int which) { return which ? *g_place : *g_program; }
    static std::string about(voxigen::Recipe &p)
    {
        std::string out = "\"state\":{", more;
        for (const auto &[name, v] : p.state())
            out += std::exchange(more, ",") + quoted(name) + ":" + std::to_string(v);
        out += "},\"keys\":[", more.clear();
        const auto shown = p.shown();
        for (size_t i = 0; i < shown.size(); ++i)
            out += std::exchange(more, ",") + "[" + quoted(p.keys()[i].name) + "," + quoted(shown[i].label) + "," + (shown[i].lit ? "1]" : "0]");
        return out + "]";
    }
    /// The state the next one is to start with: a name and a number on each line of vox_text.
    /// follows: it goes on from the one before it
    EMSCRIPTEN_KEEPALIVE void vox_given(int follows)
    {
        g_given.clear();
        for (size_t at = 0; at < g_text.size();)
        {
            const size_t end = std::min(g_text.find('\n', at), g_text.size()), space = g_text.find(' ', at);
            if (space < end)
                g_given[g_text.substr(at, space - at)] = std::atoi(g_text.c_str() + space + 1);
            at = end + 1;
        }
        g_follows = follows;
    }
    /// Reads and grows the program in vox_text, onto the screen. The answer is 0, or the line that is
    /// wrong and one more, with why in vox_text.
    EMSCRIPTEN_KEEPALIVE int vox_program(int seed)
    {
        auto next = std::make_unique<voxigen::Recipe>(g_text, static_cast<uint32_t>(seed), std::exchange(g_given, {}));
        const bool follows = std::exchange(g_follows, false);
        if (!next->good())
        {
            g_text = next->error();
            return 1 + next->line();
        }
        if (follows && g_program)
            next->follow(*g_program);
        g_program = std::move(next);
        g_program->grow(g_program->steps());
        keep(g_program->tree());
        return 0;
    }
    EMSCRIPTEN_KEEPALIVE void vox_about(int which)
    {
        voxigen::Recipe &p = running(which);
        std::string out = "{\"name\":" + quoted(p.name()) + ",\"size\":" + std::to_string(p.size()) + ",\"lively\":" + (p.lively() ? "1" : "0") + ",\"timed\":" + (p.timed() ? "1" : "0") + ",\"taps\":" + (p.taps() ? "1" : "0") + ",\"sliders\":[", more;
        for (const auto &name : p.sliders())
            out += std::exchange(more, ",") + quoted(name);
        out += "],\"jelly\":{", more.clear();
        for (const auto &[material, percent] : p.jelly())
            out += std::exchange(more, ",") + quoted(std::to_string(material)) + ":" + std::to_string(percent);
        out += "},\"look\":{", more.clear();
        for (const auto &[what, which] : p.seen()) out += std::exchange(more, ",") + quoted(what) + ":" + quoted(which);
        out += "},\"gravity\":" + std::to_string(p.gravity()) + ",\"hour\":" + std::to_string(p.hour()) + ",\"day\":" + std::to_string(p.day()) + ",\"missing\":[", more.clear();
        for (const auto &name : p.missing()) out += std::exchange(more, ",") + quoted(name);
        out += "],\"placed\":[", more.clear();
        for (const auto &m : p.placed())
        {
            out += std::exchange(more, ",") + "[" + std::to_string(m.line);
            for (int v : {m.from[0], m.from[1], m.from[2], m.to[0], m.to[1], m.to[2]}) out += "," + std::to_string(v);
            out += "]";
        }
        g_text = out + "]," + about(p) + "}";
    }
    static int happened(int which, const voxigen::Recipe::Happened &h)
    {
        voxigen::Recipe &p = running(which);
        if (!which && h.painted)
            keep(p.tree());
        if (which && h.painted && g_ruin) g_ruin->renew();
        if (!h.any)
            return 0;
        g_text = "{" + about(p) + ",\"again\":" + (h.again ? "1" : "0") + ",\"painted\":" + (h.painted ? "1" : "0") + ",\"buzz\":" + std::to_string(h.buzz) + ",\"said\":" + quoted(h.said) + ",\"open\":" + quoted(h.open)
            + ",\"wrong\":" + quoted(h.wrong) + ",\"line\":" + std::to_string(p.line());
        if (h.go)
            g_text += ",\"go\":[" + std::to_string((*h.go)[0]) + "," + std::to_string((*h.go)[1]) + "," + std::to_string((*h.go)[2]) + "]";
        g_text += "}";
        return 1;
    }
    /// The key in vox_text. These three say whether anything happened, and what is in vox_text then.
    EMSCRIPTEN_KEEPALIVE int vox_press(int which, int typed) { const std::string key = g_text; return happened(which, running(which).press(key, typed)); }
    EMSCRIPTEN_KEEPALIVE int vox_pass(int which, int time, float x, float z) { return happened(which, running(which).pass(time, static_cast<int>(std::floor(x)), static_cast<int>(std::floor(z)))); }
    /// A finger, along this ray in voxels
    EMSCRIPTEN_KEEPALIVE int vox_tap(int which, float x, float y, float z, float dx, float dy, float dz, float most)
    {
        const auto t = running(which).look({x, y, z}, {dx, dy, dz}, most);
        return t ? happened(which, running(which).tap(t->at, t->beside)) : 0;
    }

    // --- Places grown from a text (see VoxRecipe.hpp)
    /// Reads the recipe in vox_text, and says how many steps it has. If it can't be read, the
    /// answer is minus the line that is wrong, less one, and vox_text says why. If it can, vox_text
    /// is its name.
    /// Models that worlds can put somewhere by name (see model in LANGUAGE.md). The words are those in vox_incoming, the name is in vox_text.
    EMSCRIPTEN_KEEPALIVE void vox_models_clear() { voxigen::Recipe::models().clear(); }
    EMSCRIPTEN_KEEPALIVE int vox_model_add(int levels, int fine)
    {
        auto tree = std::make_shared<voxigen::VoxDag>(static_cast<uint32_t>(levels));
        if (!tree->load(static_cast<uint32_t>(levels), g_incoming)) return 0;
        const auto b = tree->box();
        voxigen::Recipe::Model m{nullptr, fine, {}, {}};
        for (int a = 0; a < 3; ++a) m.from[a] = static_cast<int>(b.from[a]), m.to[a] = static_cast<int>(b.to[a]);
        if (!m.to[0]) return 0;
        m.tree = std::move(tree);
        voxigen::Recipe::models()[g_text] = std::move(m);
        return 1;
    }
    /// What the finger is on, in the place's own voxels: whether anything is, that voxel, and the empty one in front of it
    EMSCRIPTEN_KEEPALIVE const int *vox_place_look(float x, float y, float z, float dx, float dy, float dz, float most)
    {
        static std::array<int, 7> out;
        out = {};
        if (const auto hit = g_place->look({x, y, z}, {dx, dy, dz}, most)) out = {1, hit->at[0], hit->at[1], hit->at[2], hit->beside[0], hit->beside[1], hit->beside[2]};
        return out.data();
    }
    /// The text of the place with more at its end: what stands already stays. -1000000 if it can't be done that way.
    EMSCRIPTEN_KEEPALIVE int vox_place_more(int seed)
    {
        if (!g_place) return -1000000;
        auto next = std::make_unique<voxigen::Recipe>(g_text, static_cast<uint32_t>(seed));
        if (!next->good())
        {
            g_text = next->error();
            return -1 - next->line();
        }
        if (!next->goOn(*g_place)) return -1000000;
        g_ruin.reset(); // It speaks of the one before
        g_place = std::move(next);
        g_text = g_place->name();
        return static_cast<int>(g_place->steps());
    }
    EMSCRIPTEN_KEEPALIVE int vox_place(int seed)
    {
        g_ruin.reset();
        const auto before = std::move(g_place);
        g_place = std::make_unique<voxigen::Recipe>(g_text, static_cast<uint32_t>(seed), std::exchange(g_given, {}));
        if (std::exchange(g_follows, false) && before)
            g_place->follow(*before);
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
        g_wide = static_cast<int>(g_place->size()), g_fine = g_place->fine(), g_lift = lift;
        const auto all = g_place->floors(FLOORS);
        g_floors.reserve(all.size());
        for (size_t i = 0; i < all.size(); ++i)
            g_floors.push_back(all[i] < 0 ? (i % FLOORS ? -1.0f : static_cast<float>(lift) - 1.0f) : static_cast<float>(lift) + static_cast<float>(all[i]) / static_cast<float>(g_fine));
    }
    /// Throws an iron ball from one place to another
    EMSCRIPTEN_KEEPALIVE void vox_ruin_ball(float x, float y, float z, float tx, float ty, float tz)
    {
        if (!g_place) return;
        if (!g_ruin) g_ruin = std::make_unique<voxigen::Ruin>(*g_place, g_lift);
        const voxigen::Vec3 from{x, y, z}, d = voxigen::Vec3{tx, ty, tz} - from;
        const double much = g_place->gravity() / 100.0, takes = std::max(0.05, voxigen::length(d) / 170);
        g_ruin->ball(from, d * (1 / takes) + voxigen::Vec3{0, 70 * much * takes, 0});
    }
    /// Moves everything on that is breaking or falling. The answer: whether the place looks different now, how many pieces there are, and for each
    /// its number, where it balances (3), its turn (x, y, z, w), that place in its tree (3), and how many levels it has
    EMSCRIPTEN_KEEPALIVE const float *vox_ruin_step(int frames, float x, float feet, float z, float vx, float vz, float tall)
    {
        static std::vector<float> out;
        out = {0, 0};
        if (!g_ruin || !g_ruin->busy()) return out.data();
        std::vector<const voxigen::Rig *> others = g_others;
        for (const auto &p : g_people) others.push_back(&p->rig());
        std::vector<voxigen::Rig::Post> posts;
        if (tall > 0) posts.push_back({{x, feet, z}, {vx, 0, vz}, tall, 2.6});
        for (; frames > 0; --frames) g_ruin->step(others, posts);
        if (std::array<int, 4> w; g_ruin->changed(w))
        {
            out[0] = 1;
            const int x0 = std::max(0, w[0]), z0 = std::max(0, w[1]), x1 = std::min(g_wide, w[2] + 1), z1 = std::min(g_wide, w[3] + 1);
            const auto all = g_place->floors(FLOORS, x0, z0, x1, z1);
            for (int k = z0, i = 0; k < z1; ++k)
                for (int j = x0; j < x1; ++j)
                    for (int f = 0; f < FLOORS; ++f, ++i)
                        g_floors[static_cast<size_t>((k * g_wide + j) * FLOORS + f)] = all[static_cast<size_t>(i)] < 0 ? (f ? -1.0f : static_cast<float>(g_lift) - 1.0f) : static_cast<float>(g_lift) + static_cast<float>(all[static_cast<size_t>(i)]) / static_cast<float>(g_fine);
            for (size_t i = 0; i < g_people.size(); ++i) // Where the floor is gone, they fall with it
            {
                const auto at = g_people[i]->pose(voxigen::Person::Pelvis).at;
                if (const double under = floorAt(at.x, at.z, g_stands[i]); under < g_stands[i] - STEP && !wallAt({at.x, g_stands[i] - 0.6, at.z}, -1e9)) g_stands[i] = under;
            }
        }
        out[1] = static_cast<float>(g_ruin->pieces().size());
        for (const auto &p : g_ruin->pieces())
        {
            const auto &b = p->rig->parts[0];
            for (double v : {static_cast<double>(p->id), b.at.x, b.at.y, b.at.z, b.turn.x, b.turn.y, b.turn.z, b.turn.w, b.center.x, b.center.y, b.center.z, static_cast<double>(p->tree.levels())}) out.push_back(static_cast<float>(v));
        }
        return out.data();
    }
    static const voxigen::VoxDag *ruinTree(int id)
    {
        if (g_ruin) for (const auto &p : g_ruin->pieces()) if (p->id == id) return &p->tree;
        return nullptr;
    }
    EMSCRIPTEN_KEEPALIVE void vox_ruin_mesh(int id, int x, int y, int z, int step)
    {
        const auto *tree = ruinTree(id);
        if (!tree) { g_mesh.clear(); return; }
        const int n = static_cast<int>(tree->size());
        g_mesh = voxigen::meshTree(tree->part(static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z), std::min(7u, tree->levels())), static_cast<uint32_t>(step), [&](int i, int j, int k)
        {
            i += x, j += y, k += z;
            return i >= 0 && j >= 0 && k >= 0 && i < n && j < n && k < n && tree->get(static_cast<uint32_t>(i), static_cast<uint32_t>(j), static_cast<uint32_t>(k)) != 0;
        });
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
