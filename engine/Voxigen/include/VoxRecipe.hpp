/**
 * @file VoxRecipe.hpp
 * @brief Places written down as a short text, and grown from it. The language is described in
 * recipes/LANGUAGE.md.
 *
 * A recipe is only data. It can't do anything but fill a cube of voxels and say who stands where,
 * its numbers are whole numbers, and there are limits on its length and on the work it may ask
 * for. So one from a stranger is safe to grow, and the same text and seed give the same place on
 * every device.
 */
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "VoxDag.hpp"
#include "VoxGrove.hpp"
#include "VoxMesh.hpp"

namespace voxigen
{
    /// Many voxels, most of them air. Kept in blocks of 16 a side, and only those with something in them.
    class Blocks
    {
    public:
        static constexpr int SIDE = 16, SHIFT = 4;
        static constexpr size_t MOST = 32768; ///< 128 MB of them. After that, nothing more is kept.
        void clear(int wide, int tall)
        {
            m_wide = (wide + SIDE - 1) >> SHIFT, m_tall = (tall + SIDE - 1) >> SHIFT, m_count = 0;
            m_blocks.clear();
            m_blocks.resize(static_cast<size_t>(m_wide) * m_wide * m_tall);
        }
        bool empty() const { return m_blocks.empty(); }
        size_t count() const { return m_count; }
        const uint8_t *block(int i, int j, int k) const { return m_blocks[(static_cast<size_t>(k) * m_tall + j) * m_wide + i].get(); }
        static int within(int x, int y, int z) { return ((z & (SIDE - 1)) << (2 * SHIFT)) | ((y & (SIDE - 1)) << SHIFT) | (x & (SIDE - 1)); }
        uint8_t get(int x, int y, int z) const
        {
            const uint8_t *b = block(x >> SHIFT, y >> SHIFT, z >> SHIFT);
            return b ? b[within(x, y, z)] : uint8_t{0};
        }
        void set(int x, int y, int z, uint8_t m)
        {
            auto &b = m_blocks[(static_cast<size_t>(z >> SHIFT) * m_tall + (y >> SHIFT)) * m_wide + (x >> SHIFT)];
            if (!b)
            {
                if (!m || m_count >= MOST)
                    return;
                b = std::make_unique<uint8_t[]>(SIDE * SIDE * SIDE), ++m_count;
            }
            b[within(x, y, z)] = m;
        }

    private:
        int m_wide{0}, m_tall{0};
        size_t m_count{0};
        std::vector<std::unique_ptr<uint8_t[]>> m_blocks;
    };

    class Recipe
    {
    public:
        static constexpr size_t LONGEST = 24000;         ///< Characters
        static constexpr size_t MOST_STEPS = 20000;      ///< After every repeat has been written out
        static constexpr uint64_t MOST_WORK = 600000000; ///< Voxels looked at
        static constexpr int64_t MOST_LIFE = 250000000;  ///< Work that everything alive may do together

        struct Person
        {
            int look{0}, x{0}, z{0}, fromX{0}, toX{0}, fromZ{0}, toZ{0};
        };

        /// Somewhere people may want to be: 0 a dry trough, 1 water, 2 a place worth seeing
        struct Spot
        {
            int kind{0}, x{0}, z{0};
        };

        /// The numbers of a program that can change: its sliders and its values
        using State = std::map<std::string, int32_t>;

        /// Reads a recipe. If something is wrong with it, error() says what, and line() where.
        /// Sliders and values that are in the state are what it says there.
        Recipe(std::string_view text, uint32_t seed, State state = {});

        // --- A recipe that says what keys do, or what happens when, is a program. Nothing happens until
        // it has grown. What happens can paint, and change its numbers.
        struct Key
        {
            std::string name, label; ///< Its label as it is written. name is f1 to f5, up, down, left, right, draw, next, prev, flip, number
        };
        const std::vector<Key> &keys() const { return m_keys; }
        struct Shown
        {
            std::string label; ///< With its numbers filled in
            bool lit{false};
        };
        std::vector<Shown> shown(); ///< How each of the keys is now
        bool timed() const;         ///< Whether anything in it waits for time to go by
        bool taps() const;          ///< Whether it wants to know what is touched
        /// Goes on from how it was before it was grown again: what has started has started
        void follow(const Recipe &before);
        struct Touched
        {
            std::array<int, 3> at, beside;
        };
        /// The first voxel along a ray, in voxels, no further than this
        std::optional<Touched> look(std::array<double, 3> from, std::array<double, 3> way, double most) const;
        const std::vector<std::string> &sliders() const { return m_sliders; }
        const std::map<int, int> &jelly() const { return m_jelly; } ///< Materials that can be seen through, and how dense they are, in percent
        /// How it is seen, where it says so: what, and which of its LOOKS. Everything else is up to whoever shows it.
        const std::map<std::string, std::string> &seen() const { return m_look; }
        static const std::vector<std::pair<std::string, std::vector<std::string>>> &LOOKS();
        static const std::vector<std::string> &STYLES(); ///< The ways to draw that there are, from the plainest on
        bool lively() const; ///< Whether anything can happen in it at all
        const State &state() const { return m_state; }
        struct Happened
        {
            bool any{false};    ///< Whether there was something to do
            bool again{false};  ///< It should be grown again from the start, with its new state
            bool painted{false}; ///< Voxels may have changed: see changes()
            int buzz{0};
            std::string said, open;           ///< open is the name of another program to go to
            std::optional<std::array<int, 3>> go; ///< Where you are to be now: x and z, and the way you face or -1
            std::string wrong;                ///< If it went wrong, why. line() is where.
        };
        /// A key. typed is the number that was typed before it, or -1.
        Happened press(const std::string &key, int typed = -1);
        /// A finger on a voxel, and the place in front of it that it was touched from
        Happened tap(std::array<int, 3> at, std::array<int, 3> beside);
        /// Time goes by, in thousandths of a second, while you are at x, z in its voxels. The first time it also starts.
        Happened pass(int time, int x = -100000, int z = -100000);

        bool good() const { return m_error.empty(); }
        const std::string &error() const { return m_error; }
        int line() const { return m_line; }

        const std::string &name() const { return m_name; }
        uint32_t size() const { return m_size; } ///< How many voxels wide: 16 to 1024
        uint32_t tall() const { return m_tall; } ///< And how high. As much as it is wide, unless it says otherwise.
        int fine() const { return m_fine; }      ///< How many of its voxels are as long as one of the world's: 1 or 2
        size_t steps() const { return m_steps.size(); }
        const std::vector<Person> &people() const { return m_people; }
        const std::vector<Spot> &spots() const { return m_spots; }
        /// Something that shines once it gets dark, how far, and in the colour of which material. A flame needs nothing. A bulb needs power.
        struct Lamp { std::array<int, 3> at{}; int material{1}, reach{40}; bool flame{true}; };
        struct Wire { std::vector<std::array<int, 3>> along; }; ///< Every voxel of it, from one end to the other
        static constexpr size_t MOST_LAMPS = 64, MOST_WIRES = 96;
        const std::vector<Lamp> &lamps() const { return m_lamps; }
        /// Whether each lamp can shine as things are now: it is still there, and, for a bulb, wires that are whole lead from it to where power comes from
        std::vector<char> shining() const;
        /// Where you are: x, y, z of your eyes, the way you face in degrees, and whether you can walk
        const std::array<int, 5> &view() const { return m_view; }
        const std::optional<std::array<int, 3>> &grill() const { return m_grill; }

        int wind() const { return m_wind; }       ///< For bodies that learned to move, in percent of a storm
        int sway() const { return m_sway; }       ///< How much it tips about, like a ship
        int grip(int material) const { return m_grips.contains(material) ? m_grips.at(material) : 100; } ///< In percent
        const std::vector<std::array<int, 2>> &starts() const { return m_starts; } ///< Where someone can start to practise
        int gravity() const { return m_gravity; } ///< In percent of what it is here
        int hour() const { return m_hour; }       ///< The time of day it starts at, in minutes, or -1 if it doesn't say
        int day() const { return m_day; }         ///< How many seconds a day takes. 0 is a day that stands still.

        /// Models that a recipe can put somewhere by name, with model. fine is how often its voxels were halved.
        struct Model
        {
            std::shared_ptr<const VoxDag> tree;
            int fine{0};
            std::array<int, 3> from{}, to{}; ///< What it takes up of its box
        };
        static std::map<std::string, Model> &models();
        struct Placed ///< Where one was put: its middle, its foot, and the room it takes
        {
            std::string name;
            std::array<int, 3> from, to;
            int line; ///< Of the text
        };
        const std::vector<Placed> &placed() const { return m_placed; }
        const std::vector<std::string> &missing() const { return m_missing; } ///< Models it asks for that aren't here

        /// Goes on from where another one is, if this is the same with more lines at its end. Then only those are left to do.
        bool goOn(Recipe &before);

        /// Does the steps from the last one done up to this one, so that it can be watched
        void grow(size_t step);
        Material get(uint32_t x, uint32_t y, uint32_t z) const { return y < m_tall ? m_voxels.get(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)) : 0u; }
        /// Changes one voxel, after it has grown. chunks() that look different are in changes() then.
        void put(int x, int y, int z, Material material);
        VoxDag tree() const;
        /// The same in pieces of 64 a side, counted along x, then y, then z
        static constexpr int CHUNK = 64;
        int chunks() const { return (static_cast<int>(m_size) + CHUNK - 1) / CHUNK; } ///< Across
        int stories() const { return (static_cast<int>(m_tall) + CHUNK - 1) / CHUNK; } ///< And up
        std::vector<int> changes(); ///< Those that have changed since this was last asked
        std::vector<MeshVertex> chunk(int which, uint32_t step) const;
        /// The height of the ground at x, z: the lowest place where someone 30 voxels tall can
        /// stand. -1 where nobody can. In its own voxels, as everything here. Looks from a height upwards.
        int floor(int x, int z, int from = 0) const;
        /// All of them at once: for every x and z, x the fastest, up to this many, the lowest first
        std::vector<int16_t> floors(int most) const;
        /// The same only for x from, z from, up to but without x to and z to
        std::vector<int16_t> floors(int most, int x0, int z0, int x1, int z1) const;

        /// Every material's name, in order of its number
        static const std::vector<std::string> &materials();
        static const std::vector<std::string> &looks();

    private:
        struct Op
        {
            uint8_t code;
            int32_t value;
        };
        using Code = std::vector<Op>;
        struct Frame // Where a shape's own 0 0 0 is, and how many quarter turns it has made
        {
            std::array<int, 3> at{};
            int turn{0};
            std::array<int, 3> point(int x, int y, int z) const // A corner between voxels
            {
                switch (turn)
                {
                case 1: return {at[0] - z, at[1] + y, at[2] + x};
                case 2: return {at[0] - x, at[1] + y, at[2] - z};
                case 3: return {at[0] + z, at[1] + y, at[2] - x};
                default: return {at[0] + x, at[1] + y, at[2] + z};
                }
            }
            std::array<int, 3> voxel(int x, int y, int z) const // The voxel from there to one further
            {
                const auto p = point(x, y, z);
                return {p[0] - (turn == 1 || turn == 2), p[1], p[2] - (turn == 2 || turn == 3)};
            }
            std::array<int, 3> inside(int x, int y, int z) const // And back again
            {
                switch (turn)
                {
                case 1: return {z - at[2], y - at[1], at[0] - 1 - x};
                case 2: return {at[0] - 1 - x, y - at[1], at[2] - 1 - z};
                case 3: return {at[2] - 1 - z, y - at[1], x - at[0]};
                default: return {x - at[0], y - at[1], z - at[2]};
                }
            }
        };
        struct Scope
        {
            std::map<std::string, int32_t> names;
            Frame origin;
        };
        struct Step // One box, already in its place, or one moment in the life of something
        {
            enum Kind : uint8_t { Paint, Live, Sprout, Stamp } kind{Paint};
            std::array<int, 3> from, to;
            Frame origin;
            Code paint, when;
            int which{0}, moment{0};
        };
        struct Life // A cellular automaton in space: the first rule that holds for a voxel decides
        {
            std::array<int, 3> from, to;
            Frame origin;
            std::vector<std::pair<Code, Code>> rules; // What it becomes, and when
            bool restless{false}; // Whether the rules look at the time
        };
        struct Plant
        {
            int x, y, z;
            Genes genes;
        };
        struct Where // What a formula can feel
        {
            int x{0}, y{0}, z{0}; // From the origin
            Frame origin{};
            int moment{0};
        };
        struct Token
        {
            std::string text;
            char kind; // n number, w word, o operator, e end
            bool starts{false}; // A minus that starts a number: a space before it and none after
        };
        /// How many voxels of a place there are for so many of a model
        static std::pair<int, int> scale(int fine, int halved)
        {
            const int own = 1 << halved;
            return own >= fine ? std::pair{1, own / fine} : std::pair{fine / own, 1};
        }
        friend class RecipeReader;
        struct Memory; // What the reader knew at the end, for when something happens

        int32_t run(const Code &code, const Where &at) const;
        int voxel(int x, int y, int z) const // Air outside
        {
            const int n = static_cast<int>(m_size), t = static_cast<int>(m_tall);
            return x < 0 || y < 0 || z < 0 || x >= n || y >= t || z >= n || m_voxels.empty() ? 0 : m_voxels.get(x, y, z);
        }
        void live(const Life &life, int moment);

        std::string m_error, m_name{"A place"};
        int m_line{0};
        uint32_t m_size{128}, m_tall{128};
        int m_fine{1};
        std::vector<uint8_t> m_dirty; // Which chunks have changed since they were last asked for
        void changed(int x, int y, int z);
        std::vector<Step> m_steps;
        std::vector<std::vector<uint8_t>> m_maps;
        std::vector<Life> m_lives;
        std::vector<std::vector<Plant>> m_plants;
        std::vector<Grove> m_groves;
        uint32_t m_seed{0};
        int64_t m_life{MOST_LIFE};
        std::vector<int> m_close;    // Voxels that have something next to them, while an automaton runs
        std::vector<int> m_changed;  // Voxels that changed in the step before
        Blocks m_seen;               // The same, by place
        std::vector<Person> m_people;
        std::vector<Spot> m_spots;
        std::vector<Lamp> m_lamps;
        std::vector<Wire> m_wires;
        std::vector<std::array<int, 3>> m_powers;
        std::array<int, 5> m_view{-1, 0, 0, 0, 1};
        std::optional<std::array<int, 3>> m_grill;
        size_t m_done{0};
        int m_wind{0}, m_sway{0};
        std::map<int, int> m_grips;
        std::vector<std::array<int, 2>> m_starts;
        int m_gravity{100}, m_hour{-1}, m_day{0};
        std::vector<Model> m_models; // Those that steps point to
        std::vector<Placed> m_placed;
        std::vector<std::string> m_missing;
        std::shared_ptr<Memory> m_memory;
        std::vector<Key> m_keys;
        std::vector<std::string> m_sliders;
        std::map<int, int> m_jelly;
        std::map<std::string, std::string> m_look;
        State m_state;
        bool m_started{false};
        std::array<int, 2> m_you{}; // Where you were last, as the program counts
        template <class Which> Happened happen(Which which, const State &given);
        Blocks m_voxels;
    };
}
