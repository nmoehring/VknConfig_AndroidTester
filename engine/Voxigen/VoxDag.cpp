#include "include/VoxDag.hpp"

#include <map>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace voxigen
{
    size_t VoxDag::NodeHash::operator()(const Node &node) const
    {
        uint64_t hash = 14695981039346656037ull;
        for (Ref ref : node)
        {
            hash ^= ref;
            hash *= 1099511628211ull;
            hash ^= hash >> 29;
        }
        return static_cast<size_t>(hash);
    }

    VoxDag::VoxDag(uint32_t levels) : m_levels{levels}
    {
        if (levels < 1 || levels > 20)
            throw std::invalid_argument("VoxDag needs between 1 and 20 levels.");
        this->clear();
    }

    void VoxDag::clear()
    {
        m_root = EMPTY;
        m_nodes.assign(1, Node{});
        m_representative.assign(1, 0u);
        m_lookup.clear();
    }

    Ref VoxDag::intern(const Node &node)
    {
        // A block made of eight equal cubes is just one larger cube (or empty space).
        if (!isNode(node[0]))
        {
            bool uniform{true};
            for (Ref ref : node)
                uniform = uniform && ref == node[0];
            if (uniform)
                return node[0];
        }

        auto found = m_lookup.find(node);
        if (found != m_lookup.end())
            return found->second;

        if (m_nodes.size() >= LEAF_BIT)
            throw std::length_error("VoxDag is out of node indices.");
        Ref ref = static_cast<Ref>(m_nodes.size());
        m_nodes.push_back(node);
        m_representative.push_back(this->mostCommon(node));
        m_lookup.emplace(node, ref);
        return ref;
    }

    Material VoxDag::representative(Ref ref) const
    {
        return isNode(ref) ? m_representative[ref] : leafMaterial(ref);
    }

    // The coarse stand-in for a node is the most common solid material among its children.
    Material VoxDag::mostCommon(const Node &node) const
    {
        Material best{0};
        int bestCount{0};
        for (Ref candidate : node)
        {
            Material material = this->representative(candidate);
            int count{0};
            for (Ref ref : node)
                count += this->representative(ref) == material;
            if (material && count > bestCount)
            {
                best = material;
                bestCount = count;
            }
        }
        return best;
    }

    void VoxDag::build(const std::function<Material(uint32_t, uint32_t, uint32_t)> &sample)
    {
        this->clear();
        m_root = this->buildRegion(sample, 0, 0, 0, m_levels);
    }

    void VoxDag::buildIn(Corner from, Corner to, const std::function<Material(uint32_t, uint32_t, uint32_t)> &sample)
    {
        this->clear();
        this->remakeIn(from, to, sample);
    }

    void VoxDag::remakeIn(Corner from, Corner to, const std::function<Material(uint32_t, uint32_t, uint32_t)> &sample)
    {
        const auto part = [&](const auto &self, uint32_t x, uint32_t y, uint32_t z, uint32_t level) -> Ref
        {
            const int long_ = 1 << level, at[3]{static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)};
            for (size_t a = 0; a < 3; ++a)
                if (at[a] >= to[a] || at[a] + long_ <= from[a])
                    return EMPTY;
            if (level == 0)
                return leafRef(sample(x, y, z));
            const uint32_t half = 1u << (level - 1);
            Node node;
            for (uint32_t i = 0; i < 8; ++i)
                node[i] = self(self, x + (i & 1) * half, y + (i >> 1 & 1) * half, z + (i >> 2) * half, level - 1);
            return this->intern(node);
        };
        m_root = part(part, 0, 0, 0, m_levels);
    }

    void VoxDag::changeIn(Corner from, Corner to, const std::function<Material(uint32_t, uint32_t, uint32_t, Material)> &sample)
    {
        const auto part = [&](const auto &self, Ref ref, uint32_t x, uint32_t y, uint32_t z, uint32_t level) -> Ref
        {
            const int wide = 1 << level, at[3]{static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)};
            for (size_t a = 0; a < 3; ++a)
                if (at[a] >= to[a] || at[a] + wide <= from[a])
                    return ref;
            if (level == 0)
                return leafRef(sample(x, y, z, leafMaterial(ref)));
            Node node;
            if (isNode(ref))
                node = m_nodes[ref];
            else
                node.fill(ref);
            const Node was = node;
            const uint32_t half = 1u << (level - 1);
            for (uint32_t i = 0; i < 8; ++i)
                node[i] = self(self, node[i], x + (i & 1) * half, y + (i >> 1 & 1) * half, z + (i >> 2) * half, level - 1);
            return node == was ? ref : this->intern(node);
        };
        m_root = part(part, m_root, 0, 0, 0, m_levels);
    }

    void VoxDag::eachIn(Corner from, Corner to, const std::function<void(uint32_t, uint32_t, uint32_t, Material)> &tell) const
    {
        const auto part = [&](const auto &self, Ref ref, int x, int y, int z, int size) -> void
        {
            if (ref == EMPTY || x >= to[0] || y >= to[1] || z >= to[2] || x + size <= from[0] || y + size <= from[1] || z + size <= from[2])
                return;
            if (isNode(ref))
            {
                const int half = size / 2;
                for (int i = 0; i < 8; ++i)
                    self(self, m_nodes[ref][static_cast<size_t>(i)], x + (i & 1) * half, y + (i >> 1 & 1) * half, z + (i >> 2) * half, half);
                return;
            }
            for (int k = std::max(z, from[2]); k < std::min(z + size, to[2]); ++k)
                for (int j = std::max(y, from[1]); j < std::min(y + size, to[1]); ++j)
                    for (int i = std::max(x, from[0]); i < std::min(x + size, to[0]); ++i)
                        tell(static_cast<uint32_t>(i), static_cast<uint32_t>(j), static_cast<uint32_t>(k), leafMaterial(ref));
        };
        part(part, m_root, 0, 0, 0, static_cast<int>(this->size()));
    }

    void VoxDag::each(const std::function<void(uint32_t, uint32_t, uint32_t, Material)> &tell) const
    {
        const auto part = [&](const auto &self, Ref ref, uint32_t x, uint32_t y, uint32_t z, uint32_t size) -> void
        {
            if (ref == EMPTY)
                return;
            if (isNode(ref))
            {
                const uint32_t half = size / 2;
                for (uint32_t i = 0; i < 8; ++i)
                    self(self, m_nodes[ref][i], x + (i & 1) * half, y + (i >> 1 & 1) * half, z + (i >> 2) * half, half);
                return;
            }
            for (uint32_t k = 0; k < size; ++k)
                for (uint32_t j = 0; j < size; ++j)
                    for (uint32_t i = 0; i < size; ++i)
                        tell(x + i, y + j, z + k, leafMaterial(ref));
        };
        part(part, m_root, 0, 0, 0, this->size());
    }

    // Copies something from another tree into this one, once for each different block
    Ref VoxDag::copied(const VoxDag &from, Ref ref, std::unordered_map<Ref, Ref> &done)
    {
        if (!isNode(ref))
            return ref;
        if (const auto known = done.find(ref); known != done.end())
            return known->second;
        const Node was = from.m_nodes[ref];
        Node node;
        for (size_t i = 0; i < 8; ++i)
            node[i] = this->copied(from, was[i], done);
        return done[ref] = this->intern(node);
    }

    VoxDag VoxDag::finer(uint32_t more) const
    {
        VoxDag out{m_levels + more};
        std::unordered_map<Ref, Ref> done;
        out.m_root = out.copied(*this, m_root, done);
        return out;
    }

    VoxDag VoxDag::coarser(uint32_t less, const std::function<bool(uint32_t, uint32_t, uint32_t)> &keep) const
    {
        if (less >= m_levels)
            throw std::invalid_argument("That is all of its levels.");
        const uint32_t levels = m_levels - less;
        VoxDag out{keep ? m_levels : levels};
        std::unordered_map<Ref, Ref> done;
        std::unordered_map<Ref, double> parts;
        const auto full = [&](const auto &self, Ref ref) -> double // How much of it
        {
            if (!isNode(ref))
                return ref != EMPTY;
            if (const auto known = parts.find(ref); known != parts.end())
                return known->second;
            double sum = 0;
            for (Ref child : m_nodes[ref])
                sum += self(self, child) / 8;
            return parts[ref] = sum;
        };
        const auto make = [&](const auto &self, Ref ref, uint32_t x, uint32_t y, uint32_t z, uint32_t level) -> Ref
        {
            if (!isNode(ref))
                return ref;
            if (level == 0)
            {
                if (keep && keep(x, y, z))
                    return out.copied(*this, ref, done);
                return full(full, ref) >= 0.5 ? leafRef(this->representative(ref)) : EMPTY;
            }
            const Node was = m_nodes[ref];
            const uint32_t half = 1u << (level - 1);
            Node node;
            for (uint32_t i = 0; i < 8; ++i)
                node[i] = self(self, was[i], x + (i & 1) * half, y + (i >> 1 & 1) * half, z + (i >> 2) * half, level - 1);
            return out.intern(node);
        };
        out.m_root = make(make, m_root, 0, 0, 0, levels);
        return out;
    }

    VoxDag VoxDag::where(const VoxDag &other, const std::function<bool(Material)> &wanted) const
    {
        if (other.m_levels != m_levels)
            throw std::invalid_argument("These are not the same size.");
        VoxDag out{m_levels};
        std::unordered_map<Ref, Ref> done;
        const auto make = [&](const auto &self, Ref mine, Ref theirs) -> Ref
        {
            if (mine == EMPTY)
                return EMPTY;
            if (!isNode(theirs))
                return wanted(leafMaterial(theirs)) ? out.copied(*this, mine, done) : EMPTY;
            Node node;
            for (size_t i = 0; i < 8; ++i)
                node[i] = self(self, isNode(mine) ? m_nodes[mine][i] : mine, other.m_nodes[theirs][i]);
            return out.intern(node);
        };
        out.m_root = make(make, m_root, other.m_root);
        return out;
    }

    void VoxDag::addUnder(const VoxDag &other)
    {
        if (other.m_levels != m_levels)
            throw std::invalid_argument("These are not the same size.");
        std::unordered_map<Ref, Ref> done;
        const auto make = [&](const auto &self, Ref mine, Ref theirs) -> Ref
        {
            if (mine == EMPTY)
                return this->copied(other, theirs, done);
            if (theirs == EMPTY || !isNode(mine))
                return mine;
            const Node was = m_nodes[mine];
            Node node;
            for (size_t i = 0; i < 8; ++i)
                node[i] = self(self, was[i], isNode(theirs) ? other.m_nodes[theirs][i] : theirs);
            return this->intern(node);
        };
        m_root = make(make, m_root, other.m_root);
    }

    VoxDag VoxDag::allOf(Material material) const
    {
        VoxDag out{m_levels};
        std::unordered_map<Ref, Ref> done;
        const auto make = [&](const auto &self, Ref ref) -> Ref
        {
            if (!isNode(ref))
                return ref == EMPTY ? EMPTY : leafRef(material);
            if (const auto known = done.find(ref); known != done.end())
                return known->second;
            Node node;
            for (size_t i = 0; i < 8; ++i)
                node[i] = self(self, m_nodes[ref][i]);
            return done[ref] = out.intern(node);
        };
        out.m_root = make(make, m_root);
        return out;
    }

    VoxDag VoxDag::part(uint32_t x, uint32_t y, uint32_t z, uint32_t levels) const
    {
        this->checkCube(x, y, z, 1u << levels);
        Ref ref = m_root;
        for (uint32_t level = m_levels; level > levels && isNode(ref); --level)
            ref = m_nodes[ref][(x >> (level - 1) & 1) | (y >> (level - 1) & 1) << 1 | (z >> (level - 1) & 1) << 2];
        VoxDag out{levels};
        std::unordered_map<Ref, Ref> done;
        out.m_root = out.copied(*this, ref, done);
        return out;
    }

    VoxDag::Box VoxDag::box() const
    {
        // The same block can be there in several sizes
        std::unordered_map<uint64_t, Box> done;
        const int n = static_cast<int>(this->size());
        const auto of = [&](const auto &self, Ref ref, int size) -> Box
        {
            if (ref == EMPTY)
                return {{n, n, n}, {0, 0, 0}};
            if (!isNode(ref))
                return {{0, 0, 0}, {size, size, size}};
            const uint64_t key = static_cast<uint64_t>(size) << 32 | ref;
            if (const auto known = done.find(key); known != done.end())
                return known->second;
            Box all{{n, n, n}, {0, 0, 0}};
            const int half = size / 2;
            for (int i = 0; i < 8; ++i)
            {
                const Box one = self(self, m_nodes[ref][static_cast<size_t>(i)], half);
                if (one.empty())
                    continue;
                for (int a = 0; a < 3; ++a)
                {
                    const int off = (i >> a & 1) * half;
                    all.from[static_cast<size_t>(a)] = std::min(all.from[static_cast<size_t>(a)], one.from[static_cast<size_t>(a)] + off);
                    all.to[static_cast<size_t>(a)] = std::max(all.to[static_cast<size_t>(a)], one.to[static_cast<size_t>(a)] + off);
                }
            }
            return done[key] = all;
        };
        return of(of, m_root, n);
    }

    void VoxDag::remake(const std::function<Material(uint32_t, uint32_t, uint32_t)> &sample)
    {
        m_root = this->buildRegion(sample, 0, 0, 0, m_levels);
    }

    void VoxDag::checkCube(uint32_t x, uint32_t y, uint32_t z, uint32_t size) const
    {
        this->checkBounds(x, y, z);
        if (size == 0 || (size & (size - 1)) || size > this->size() || ((x | y | z) & (size - 1)))
            throw std::invalid_argument("The cube must be a power of two in size, and lined up with it.");
    }

    bool VoxDag::isEmpty(uint32_t x, uint32_t y, uint32_t z, uint32_t size) const
    {
        this->checkCube(x, y, z, size);
        Ref ref = m_root;
        for (uint32_t half = this->size() / 2; isNode(ref) && half >= size && half; half /= 2)
            ref = m_nodes[ref][((x & half) != 0) | ((y & half) != 0) << 1 | ((z & half) != 0) << 2];
        return ref == EMPTY;
    }

    void VoxDag::edit(uint32_t x, uint32_t y, uint32_t z, uint32_t size, Edit how, Material material)
    {
        this->checkCube(x, y, z, size);
        m_root = this->editIn(m_root, x, y, z, m_levels, size, how, material);
    }

    Ref VoxDag::editIn(Ref ref, uint32_t x, uint32_t y, uint32_t z, uint32_t level, uint32_t size, Edit how, Material material)
    {
        if ((1u << level) == size)
        {
            std::unordered_map<Ref, Ref> done; // Shared blocks only need doing once
            return this->editAll(ref, how, material, done);
        }
        Node node;
        if (isNode(ref))
            node = m_nodes[ref];
        else
            node.fill(ref);
        const uint32_t bit = level - 1;
        const uint32_t child = (x >> bit & 1) | (y >> bit & 1) << 1 | (z >> bit & 1) << 2;
        node[child] = this->editIn(node[child], x, y, z, bit, size, how, material);
        return this->intern(node);
    }

    Ref VoxDag::editAll(Ref ref, Edit how, Material material, std::unordered_map<Ref, Ref> &done)
    {
        if (how == Edit::Take)
            return EMPTY;
        if (!isNode(ref))
            return (ref == EMPTY) == (how == Edit::Add) ? leafRef(material) : ref;
        if (auto found = done.find(ref); found != done.end())
            return found->second;
        Node node = m_nodes[ref];
        for (Ref &child : node)
            child = this->editAll(child, how, material, done);
        const Ref result = this->intern(node);
        done.emplace(ref, result);
        return result;
    }

    Ref VoxDag::buildRegion(const std::function<Material(uint32_t, uint32_t, uint32_t)> &sample,
                            uint32_t x, uint32_t y, uint32_t z, uint32_t level)
    {
        if (level == 0)
            return leafRef(sample(x, y, z));
        uint32_t half = 1u << (level - 1);
        Node node{};
        for (uint32_t i = 0; i < 8; ++i)
            node[i] = this->buildRegion(sample, x + (i & 1) * half, y + (i >> 1 & 1) * half,
                                        z + (i >> 2 & 1) * half, level - 1);
        return this->intern(node);
    }

    void VoxDag::checkBounds(uint32_t x, uint32_t y, uint32_t z) const
    {
        if (x >= this->size() || y >= this->size() || z >= this->size())
            throw std::out_of_range("Voxel position is outside the world.");
    }

    void VoxDag::set(uint32_t x, uint32_t y, uint32_t z, Material material)
    {
        this->checkBounds(x, y, z);
        m_root = this->setIn(m_root, x, y, z, m_levels, material);
    }

    // Shared nodes are never changed. An edit makes new nodes along one path only.
    Ref VoxDag::setIn(Ref ref, uint32_t x, uint32_t y, uint32_t z, uint32_t level, Material material)
    {
        if (level == 0)
            return leafRef(material);
        Node node;
        if (isNode(ref))
            node = m_nodes[ref];
        else
            node.fill(ref); // Split a solid or empty cube
        uint32_t bit = level - 1;
        uint32_t child = (x >> bit & 1) | (y >> bit & 1) << 1 | (z >> bit & 1) << 2;
        node[child] = this->setIn(node[child], x, y, z, bit, material);
        return this->intern(node);
    }

    Material VoxDag::get(uint32_t x, uint32_t y, uint32_t z) const
    {
        return this->getCoarse(x, y, z, m_levels);
    }

    Material VoxDag::getCoarse(uint32_t x, uint32_t y, uint32_t z, uint32_t maxDepth) const
    {
        this->checkBounds(x, y, z);
        Ref ref = m_root;
        for (uint32_t depth = 0; depth < m_levels && depth < maxDepth && isNode(ref); ++depth)
        {
            uint32_t bit = m_levels - 1 - depth;
            ref = m_nodes[ref][(x >> bit & 1) | (y >> bit & 1) << 1 | (z >> bit & 1) << 2];
        }
        return this->representative(ref);
    }

    std::vector<Material> VoxDag::grid(uint32_t step) const
    {
        if (step == 0 || (step & (step - 1)) || step > this->size())
            throw std::invalid_argument("The step must be a power of two that fits in the world.");
        const size_t side = this->size() / step;
        std::vector<Material> out(side * side * side, 0);
        // Empty space is skipped whole, at whatever size it occurs.
        const std::function<void(Ref, size_t, size_t, size_t, size_t)> fill =
            [&](Ref ref, size_t x, size_t y, size_t z, size_t width)
        {
            if (ref == EMPTY)
                return;
            if (width > 1 && isNode(ref))
            {
                const size_t half = width / 2;
                for (size_t i = 0; i < 8; ++i)
                    fill(m_nodes[ref][i], x + (i & 1) * half, y + (i >> 1 & 1) * half, z + (i >> 2) * half, half);
                return;
            }
            const Material material = this->representative(ref);
            for (size_t k = z; k < z + width; ++k)
                for (size_t j = y; j < y + width; ++j)
                    std::fill_n(out.begin() + (k * side + j) * side + x, width, material);
        };
        fill(m_root, 0, 0, 0, side);
        return out;
    }

    std::vector<uint32_t> VoxDag::flatten() const
    {
        std::vector<Ref> order;                // New index - 1 -> old index, coarse to fine
        std::unordered_map<Ref, Ref> newIndex; // Old index -> new index
        auto visit = [&](Ref ref) -> Ref
        {
            if (!isNode(ref))
                return ref;
            auto [entry, isNew] = newIndex.emplace(ref, static_cast<Ref>(order.size() + 1));
            if (isNew)
                order.push_back(ref);
            return entry->second;
        };

        std::vector<uint32_t> words(8, 0u);
        words[0] = visit(m_root);
        for (size_t i = 0; i < order.size(); ++i) // order grows while we walk it
        {
            Node node = m_nodes[order[i]];
            for (Ref ref : node)
                words.push_back(visit(ref));
        }
        return words;
    }

    bool VoxDag::load(uint32_t levels, const std::vector<uint32_t> &words)
    {
        const size_t count = words.size() / 8;
        if (levels < 1 || levels > 20 || words.size() < 8 || words.size() % 8 || count >= LEAF_BIT)
            return false;
        VoxDag fresh{levels};
        // Builds a node from its children up. A node may be used at several sizes, so what is
        // remembered is how many levels it needs. A loop would need endless levels.
        std::vector<Ref> here(count, EMPTY);
        std::vector<uint32_t> needs(count, 0);
        const std::function<bool(Ref, uint32_t)> make = [&](Ref n, uint32_t left) -> bool
        {
            if (n >= count || left == 0)
                return false;
            if (needs[n])
                return needs[n] <= left;
            Node node;
            uint32_t most{0};
            for (size_t i = 0; i < 8; ++i)
            {
                const Ref ref = words[static_cast<size_t>(n) * 8 + i];
                if (isNode(ref))
                {
                    if (!make(ref, left - 1))
                        return false;
                    most = std::max(most, needs[ref]);
                    node[i] = here[ref];
                }
                else if (ref == LEAF_BIT || leafMaterial(ref) > 0xFFFF)
                    return false;
                else
                    node[i] = ref;
            }
            here[n] = fresh.intern(node);
            needs[n] = most + 1;
            return true;
        };
        const Ref root = words[0];
        if (isNode(root) ? !make(root, levels) : root == LEAF_BIT || leafMaterial(root) > 0xFFFF)
            return false;
        fresh.m_root = isNode(root) ? here[root] : root;
        *this = std::move(fresh);
        return true;
    }

    std::optional<VoxDag::Hit> VoxDag::trace(std::array<float, 3> from, std::array<float, 3> dir) const
    {
        const float size = static_cast<float>(this->size());
        float t{0}, end{1e30f};
        int entered{-1};
        for (int k = 0; k < 3; ++k)
        {
            if (std::abs(dir[k]) < 1e-6f)
                dir[k] = 1e-6f;
            const float a = -from[k] / dir[k], b = (size - from[k]) / dir[k];
            if (std::min(a, b) > t)
            {
                t = std::min(a, b);
                entered = k;
            }
            end = std::min(end, std::max(a, b));
        }
        if (t >= end)
            return std::nullopt;
        int cell[3];
        for (int k = 0; k < 3; ++k)
            cell[k] = std::clamp(static_cast<int>(std::floor(from[k] + dir[k] * t)), 0, static_cast<int>(size) - 1);
        if (entered >= 0)
            cell[entered] = dir[entered] > 0 ? 0 : static_cast<int>(size) - 1;
        while (true)
        {
            const uint32_t x = cell[0], y = cell[1], z = cell[2];
            if (this->get(x, y, z))
                return Hit{x, y, z, entered < 0 ? 2u : static_cast<uint32_t>(entered * 2 + (dir[entered] > 0))};
            float nearest{1e30f};
            for (int k = 0; k < 3; ++k)
            {
                const float next = (static_cast<float>(cell[k] + (dir[k] > 0)) - from[k]) / dir[k];
                if (next < nearest)
                {
                    nearest = next;
                    entered = k;
                }
            }
            cell[entered] += dir[entered] > 0 ? 1 : -1;
            if (cell[entered] < 0 || cell[entered] >= static_cast<int>(size))
                return std::nullopt;
        }
    }

    void VoxDag::compact()
    {
        std::vector<uint32_t> words = this->flatten();
        this->clear();
        m_root = words[0];
        size_t count = words.size() / 8;
        m_nodes.resize(count);
        m_representative.resize(count);
        for (size_t n = 1; n < count; ++n)
            for (size_t i = 0; i < 8; ++i)
                m_nodes[n][i] = words[n * 8 + i];

        // Recompute lookups and stand-ins from the finest nodes upwards.
        std::vector<char> done(count, 0);
        done[0] = 1;
        std::function<void(Ref)> finish = [&](Ref ref)
        {
            if (!isNode(ref) || done[ref])
                return;
            done[ref] = 1;
            for (Ref child : m_nodes[ref])
                finish(child);
            m_representative[ref] = this->mostCommon(m_nodes[ref]);
            m_lookup.emplace(m_nodes[ref], ref);
        };
        finish(m_root);
    }

    std::array<double, 3> Moments::center() const
    {
        return mass > 0 ? std::array<double, 3>{first[0] / mass, first[1] / mass, first[2] / mass} : std::array<double, 3>{};
    }

    std::array<double, 6> Moments::inertia() const
    {
        const auto c = center();
        const double xx = second[0] - mass * c[0] * c[0], yy = second[1] - mass * c[1] * c[1], zz = second[2] - mass * c[2] * c[2];
        return {yy + zz, xx + zz, xx + yy, mass * c[0] * c[1] - second[3], mass * c[1] * c[2] - second[4], mass * c[2] * c[0] - second[5]};
    }

    Moments VoxDag::weigh(const std::function<double(Material)> &density) const
    {
        std::map<std::pair<Ref, uint32_t>, Moments> done;
        const std::function<Moments(Ref, uint32_t)> of = [&](Ref ref, uint32_t level) -> Moments
        {
            if (ref == EMPTY)
                return {};
            const auto known = done.find({ref, level});
            if (known != done.end())
                return known->second;
            Moments sum;
            const double size = static_cast<double>(uint64_t{1} << level);
            if (!isNode(ref)) // A solid cube
            {
                const double m = density(leafMaterial(ref)) * size * size * size, square = m * size * size;
                sum.mass = m;
                sum.first.fill(m * size / 2);
                sum.second = {square / 3, square / 3, square / 3, square / 4, square / 4, square / 4};
            }
            else
                for (uint32_t i = 0; i < 8; ++i)
                {
                    const Moments part = of(m_nodes[ref][i], level - 1);
                    if (part.mass == 0)
                        continue;
                    const double at[3]{(i & 1) * size / 2, (i >> 1 & 1) * size / 2, (i >> 2 & 1) * size / 2};
                    sum.mass += part.mass;
                    for (int a = 0; a < 3; ++a)
                    {
                        const int b = (a + 1) % 3;
                        sum.first[a] += part.first[a] + part.mass * at[a];
                        sum.second[a] += part.second[a] + 2 * at[a] * part.first[a] + part.mass * at[a] * at[a];
                        sum.second[3 + a] += part.second[3 + a] + at[a] * part.first[b] + at[b] * part.first[a] + part.mass * at[a] * at[b];
                    }
                }
            return done[{ref, level}] = sum;
        };
        return of(m_root, m_levels);
    }
}
