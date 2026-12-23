// The small part of Voxigen that the web page calls. Built by build.sh.
#include <emscripten/emscripten.h>

#include <memory>

#include "Voxigen/include/VoxGrowth.hpp"
#include "Voxigen/include/VoxLand.hpp"

static std::vector<uint32_t> g_words;
static uint32_t g_levels{1};

static void keep(const voxigen::VoxDag &world)
{
    g_words = world.flatten();
    g_levels = world.levels();
}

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

    /// The tree in the layout described in VoxDag.hpp, ready for the GPU.
    EMSCRIPTEN_KEEPALIVE const uint32_t *vox_words() { return g_words.data(); }
    EMSCRIPTEN_KEEPALIVE int vox_word_count() { return static_cast<int>(g_words.size()); }
    EMSCRIPTEN_KEEPALIVE int vox_levels() { return static_cast<int>(g_levels); }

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
    EMSCRIPTEN_KEEPALIVE void vox_hop_mesh(int kind, int drawing, int drawings, int step)
    {
        g_mesh = voxigen::meshTree(voxigen::drawHop(static_cast<uint32_t>(kind), static_cast<uint32_t>(drawing), static_cast<uint32_t>(drawings)), static_cast<uint32_t>(step));
    }
    EMSCRIPTEN_KEEPALIVE float vox_hop_forward(float time) { return voxigen::hopForward(time); }
    EMSCRIPTEN_KEEPALIVE float vox_hop_up(float time) { return voxigen::hopUp(time); }

    /// Four corners of eight bytes for each rectangle, as in VoxMesh.hpp.
    EMSCRIPTEN_KEEPALIVE const voxigen::MeshVertex *vox_mesh() { return g_mesh.data(); }
    EMSCRIPTEN_KEEPALIVE int vox_mesh_rectangles() { return static_cast<int>(g_mesh.size() / 4); }
}
