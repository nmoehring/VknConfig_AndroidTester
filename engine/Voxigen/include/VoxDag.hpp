/**
 * @file VoxDag.hpp
 * @brief A sparse voxel octree in which identical blocks are stored only once.
 *
 * Every node holds eight 32-bit references and nothing else. A node does not know
 * its position or its parent, so two regions with the same contents are the same
 * node. Positions are worked out while walking down from the root.
 *
 * A reference is one of:
 *   0                      empty space
 *   LEAF_BIT | material    a solid cube of one material, at whatever size it occurs
 *   anything else          the index of a child node
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <unordered_map>
#include <vector>

namespace voxigen
{
    using Ref = uint32_t;
    using Material = uint32_t; // 0 is empty space

    constexpr Ref EMPTY = 0u;
    constexpr Ref LEAF_BIT = 0x80000000u;

    inline bool isNode(Ref ref) { return ref != EMPTY && !(ref & LEAF_BIT); }
    inline Ref leafRef(Material material) { return material ? (LEAF_BIT | material) : EMPTY; }
    inline Material leafMaterial(Ref ref) { return ref & ~LEAF_BIT; }

    using Node = std::array<Ref, 8>; // Child index = x | y << 1 | z << 2

    /// What something weighs, and how that is spread out: the sums over all of it of its mass, of
    /// mass times position, and of mass times position times position (xx, yy, zz, xy, yz, zx).
    /// Positions are in voxels from the corner of the tree.
    struct Moments
    {
        double mass{0};
        std::array<double, 3> first{};
        std::array<double, 6> second{};

        /// Where it balances
        std::array<double, 3> center() const;
        /// How hard it is to turn about that point (xx, yy, zz, xy, yz, zx of the inertia tensor)
        std::array<double, 6> inertia() const;
    };

    class VoxDag
    {
    public:
        /// The world is a cube with 2^levels voxels on each side.
        explicit VoxDag(uint32_t levels);

        /// Replaces the whole world with the result of asking sample() for every voxel.
        void build(const std::function<Material(uint32_t x, uint32_t y, uint32_t z)> &sample);

        /// The same, where everything outside of these corners is empty and is not asked about
        using Corner = std::array<int, 3>;
        void buildIn(Corner from, Corner to, const std::function<Material(uint32_t x, uint32_t y, uint32_t z)> &sample);
        void remakeIn(Corner from, Corner to, const std::function<Material(uint32_t x, uint32_t y, uint32_t z)> &sample); ///< As remake() is to build()
        /// Changes only what lies between these corners. sample() is given what is there now. As with edit(), the old world can be restored.
        void changeIn(Corner from, Corner to, const std::function<Material(uint32_t x, uint32_t y, uint32_t z, Material now)> &sample);
        /// Goes through what is full between these corners
        void eachIn(Corner from, Corner to, const std::function<void(uint32_t x, uint32_t y, uint32_t z, Material material)> &tell) const;
        /// Goes through all that is full, in no particular order. Empty space costs nothing.
        void each(const std::function<void(uint32_t x, uint32_t y, uint32_t z, Material material)> &tell) const;

        // --- Whole trees at once, without ever unpacking them. They must all have the same size.
        /// The same with voxels half as long for each level more. It costs nothing: only what is made finer later does.
        VoxDag finer(uint32_t more) const;
        /// With voxels twice as long for each level less. A block is full if at least half of it is. keep: cubes
        /// of the new size where nothing changes. Then it stays as fine as it was, but only there.
        VoxDag coarser(uint32_t less, const std::function<bool(uint32_t x, uint32_t y, uint32_t z)> &keep = {}) const;
        /// Only what is where the other one has something that is wanted. wanted is asked about 0, for empty, too.
        VoxDag where(const VoxDag &other, const std::function<bool(Material)> &wanted) const;
        /// Takes whatever the other one has where this one is empty
        void addUnder(const VoxDag &other);
        VoxDag allOf(Material material) const; ///< The same shape, of one material
        VoxDag part(uint32_t x, uint32_t y, uint32_t z, uint32_t levels) const; ///< A cube of it, whose corner is a multiple of its size
        struct Box { Corner from, to; bool empty() const { return from[0] >= to[0]; } };
        Box box() const; ///< What is full is in here

        /// The same, but the old world can still be gone back to with restore().
        void remake(const std::function<Material(uint32_t x, uint32_t y, uint32_t z)> &sample);

        void set(uint32_t x, uint32_t y, uint32_t z, Material material);

        /// Works on a whole cube at once. The size is a power of two, and the corner a multiple of it.
        /// Add fills its empty voxels, Take empties it, and Paint changes its full ones.
        enum class Edit
        {
            Add,
            Take,
            Paint
        };
        void edit(uint32_t x, uint32_t y, uint32_t z, uint32_t size, Edit how, Material material = 0);
        /// Whether a cube, given the same way, is completely empty
        bool isEmpty(uint32_t x, uint32_t y, uint32_t z, uint32_t size) const;

        Material get(uint32_t x, uint32_t y, uint32_t z) const;

        /// Reads the world at reduced detail, stopping after maxDepth levels.
        Material getCoarse(uint32_t x, uint32_t y, uint32_t z, uint32_t maxDepth) const;

        /// Every voxel in a flat array, x fastest and z slowest. With a step of 2, 4, 8... each
        /// entry stands for a cube of that size, and is full if any part of it is.
        std::vector<Material> grid(uint32_t step = 1) const;

        /**
         * Copies the nodes in use into one flat array for the GPU, eight words per node.
         * Nodes are ordered from coarse to fine.
         * Word 0 is the root reference, words 1-7 are padding, node n starts at word n * 8.
         */
        std::vector<uint32_t> flatten() const;

        /**
         * Replaces the world with one that flatten() wrote, of 2^levels voxels a side.
         * The words may come from a file, so they are checked first. If anything about
         * them is wrong this returns false and changes nothing.
         */
        bool load(uint32_t levels, const std::vector<uint32_t> &words);

        /// Edits never change existing nodes, so an old root() is still the old world. This goes
        /// back to it. Roots are forgotten by build(), load() and compact().
        void restore(Ref root) { m_root = root; }

        struct Hit
        {
            uint32_t x, y, z;
            uint32_t face; ///< 0 to 5: +x, -x, +y, -y, +z, -z
        };
        /// The first full voxel along a ray, in voxels from the corner of the world.
        std::optional<Hit> trace(std::array<float, 3> from, std::array<float, 3> dir) const;

        /// Weighs everything. density() is the mass of one voxel of a material. Each different block
        /// is only weighed once, however often it occurs.
        Moments weigh(const std::function<double(Material)> &density) const;

        /// Drops nodes that edits have left behind.
        void compact();

        uint32_t levels() const { return m_levels; }
        uint32_t size() const { return 1u << m_levels; }
        Ref root() const { return m_root; }
        size_t reachableNodes() const { return flatten().size() / 8 - 1; }
        size_t bytes() const { return reachableNodes() * sizeof(Node); }

    private:
        struct NodeHash
        {
            size_t operator()(const Node &node) const;
        };

        Ref intern(const Node &node);
        Ref copied(const VoxDag &from, Ref ref, std::unordered_map<Ref, Ref> &done);
        Ref buildRegion(const std::function<Material(uint32_t, uint32_t, uint32_t)> &sample,
                        uint32_t x, uint32_t y, uint32_t z, uint32_t level);
        Ref editAll(Ref ref, Edit how, Material material, std::unordered_map<Ref, Ref> &done);
        Ref editIn(Ref ref, uint32_t x, uint32_t y, uint32_t z, uint32_t level, uint32_t size, Edit how, Material material);
        void checkCube(uint32_t x, uint32_t y, uint32_t z, uint32_t size) const;
        Ref setIn(Ref ref, uint32_t x, uint32_t y, uint32_t z, uint32_t level, Material material);
        Material representative(Ref ref) const;
        Material mostCommon(const Node &node) const;
        void checkBounds(uint32_t x, uint32_t y, uint32_t z) const;
        void clear();

        uint32_t m_levels;
        Ref m_root{EMPTY};
        std::vector<Node> m_nodes;                          // Index 0 is unused, because 0 means empty
        std::vector<Material> m_representative;             // Coarse stand-in for each node
        std::unordered_map<Node, Ref, NodeHash> m_lookup;   // Contents -> existing node
    };
}
