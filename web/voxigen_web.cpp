// The small part of Voxigen that the web page calls. Built by build.sh.
#include <emscripten/emscripten.h>

#include "Voxigen/include/VoxGrowth.hpp"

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
}
