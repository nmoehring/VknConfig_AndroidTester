// The small part of Voxigen that the web page calls. Built by build.sh.
#include <emscripten/emscripten.h>

#include <cmath>
#include <memory>

#include "Voxigen/include/VoxGrowth.hpp"
#include "Voxigen/include/VoxLand.hpp"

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
    EMSCRIPTEN_KEEPALIVE void vox_blank(int levels, int material)
    {
        if (g_tree.levels() == static_cast<uint32_t>(levels))
            g_tree.restore(voxigen::EMPTY); // The same tree, so this can be undone like any edit
        else
            keep(voxigen::VoxDag{static_cast<uint32_t>(levels)});
        const uint32_t middle = g_tree.size() / 2;
        g_tree.set(middle, 0, middle, static_cast<uint32_t>(material)); // One cell, where everything starts
    }
    EMSCRIPTEN_KEEPALIVE uint32_t *vox_incoming(int words)
    {
        g_incoming.assign(static_cast<size_t>(words), 0u);
        return g_incoming.data();
    }
    EMSCRIPTEN_KEEPALIVE int vox_load(int levels) { return g_tree.load(static_cast<uint32_t>(levels), g_incoming); }
    EMSCRIPTEN_KEEPALIVE uint32_t vox_root() { return g_tree.root(); }
    EMSCRIPTEN_KEEPALIVE void vox_restore(uint32_t root) { g_tree.restore(root); }
    EMSCRIPTEN_KEEPALIVE int vox_grow() { return static_cast<int>(voxigen::growOnce(g_tree)); }

    /// Uses a tool where a ray lands. tool: 0 adds, 1 takes away, 2 paints. brush is the size of the
    /// cube it works on. Returns how many voxels it covered, or 0 if the ray missed.
    EMSCRIPTEN_KEEPALIVE int vox_touch(float x, float y, float z, float dx, float dy, float dz, int tool, int brush, int material, int mirror)
    {
        const int size = static_cast<int>(g_tree.size());
        int at[3];
        if (auto hit = g_tree.trace({x, y, z}, {dx, dy, dz}))
        {
            at[0] = static_cast<int>(hit->x);
            at[1] = static_cast<int>(hit->y);
            at[2] = static_cast<int>(hit->z);
            if (tool == 0) // On the outside of the face it touched
                at[hit->face / 2] += hit->face % 2 ? -1 : 1;
        }
        else if (tool == 0 && dy < 0) // On the graph paper
        {
            at[0] = static_cast<int>(std::floor(x - dx * y / dy));
            at[1] = 0;
            at[2] = static_cast<int>(std::floor(z - dz * y / dy));
        }
        else
            return 0;
        for (int k = 0; k < 3; ++k)
        {
            if (at[k] < 0 || at[k] >= size)
                return 0;
            at[k] = at[k] / brush * brush;
        }
        int changed{0};
        for (int side = 0; side <= mirror; ++side)
            for (int k = 0; k < brush; ++k)
                for (int j = 0; j < brush; ++j)
                    for (int i = 0; i < brush; ++i)
                    {
                        const uint32_t vx = side ? size - 1 - (at[0] + i) : at[0] + i, vy = at[1] + j, vz = at[2] + k;
                        const bool full = g_tree.get(vx, vy, vz) != 0;
                        if (tool == 0 ? full : !full)
                            continue;
                        g_tree.set(vx, vy, vz, tool == 1 ? 0u : static_cast<uint32_t>(material));
                        ++changed;
                    }
        return changed;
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
    EMSCRIPTEN_KEEPALIVE const voxigen::MeshVertex *vox_mesh() { return g_mesh.data(); }
    EMSCRIPTEN_KEEPALIVE int vox_mesh_rectangles() { return static_cast<int>(g_mesh.size() / 4); }
}
