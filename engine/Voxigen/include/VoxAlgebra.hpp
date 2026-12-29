/**
 * @file VoxAlgebra.hpp
 * @brief Expressions in x and z, their derivatives and integrals, and their graphs in voxels.
 *
 * The language has parentheses, exponents, multiplication and addition, and nothing else.
 * Taking away is adding a negative, sharing out is multiplying by a power of -1, and a root is a
 * power too, so none of them needs a sign of its own:
 *     x + -1        x 2^-1        x^(2^-1)
 * Integrals can bring in log(...), and one that has no answer in this language stays an integral.
 *
 * The one exception is for the eye. Roots are easier to read as fractions, so inside an exponent
 * [a|b] stands for a over b. It means a b^-1, and can be read anywhere.
 *
 * As text, x^2 is a power and numbers may start with the sign '-'. Things side by side are
 * multiplied. "Sx(...)" is an integral over x that is still to be done.
 */
#pragma once

#include <memory>
#include <optional>
#include <string>

#include "VoxMaterial.hpp"

namespace voxigen
{
    class Algebra
    {
    public:
        /// Reads an expression, or gives nothing if it isn't one.
        static std::optional<Algebra> read(const std::string &text);

        /// Tidied up: like terms gathered, products of numbers done. Reading it gives the same thing.
        std::string write() const;
        /// The same, for people to look at and edit: every exponent is in brackets, x^(2), and
        /// inside them whatever is divided is a fraction, x^([1|2]).
        std::string show() const;

        Algebra derivative(char by) const;
        /// Leaves out the constant, which could be anything.
        Algebra integral(char by) const;

        /// Its height at a point, for drawing. Not a number where there is none.
        double at(double x, double z) const;
        bool has(char variable) const;
        /// Whether some integral in it could not be done
        bool unfinished() const;

        struct Part;
        using Link = std::shared_ptr<const Part>;
        explicit Algebra(Link part) : m_part{std::move(part)} {}

    private:
        Link m_part;
    };

    /**
     * The graph of y = f(x, z), from -reach to reach each way, with y = 0 half way up and the axes
     * marked in ink. One in x alone is drawn as a band. Filled in, it reaches to y = 0, which
     * shows what an integral adds up.
     */
    VoxDag growGraph(uint32_t levels, const Algebra &f, double reach, bool filled);
}
