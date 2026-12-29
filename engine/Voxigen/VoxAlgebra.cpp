#include "include/VoxAlgebra.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace voxigen
{
    namespace
    {
        struct Overflow : std::runtime_error
        {
            Overflow() : std::runtime_error("The numbers are too big.") {}
        };

        // A fraction in lowest terms, with the sign on top
        struct Ratio
        {
            int64_t top{0}, under{1};

            static Ratio of(__int128 top, __int128 under)
            {
                if (under < 0)
                {
                    top = -top;
                    under = -under;
                }
                __int128 a = top < 0 ? -top : top, b = under;
                while (b)
                {
                    const __int128 rest = a % b;
                    a = b;
                    b = rest;
                }
                if (a > 1)
                {
                    top /= a;
                    under /= a;
                }
                constexpr __int128 most = 1'000'000'000'000'000;
                if (under == 0 || top > most || top < -most || under > most)
                    throw Overflow{};
                return {static_cast<int64_t>(top), static_cast<int64_t>(under)};
            }
            Ratio operator+(Ratio o) const { return of(static_cast<__int128>(top) * o.under + static_cast<__int128>(o.top) * under, static_cast<__int128>(under) * o.under); }
            Ratio operator*(Ratio o) const { return of(static_cast<__int128>(top) * o.top, static_cast<__int128>(under) * o.under); }
            bool is(int64_t n) const { return top == n && under == 1; }
            double value() const { return static_cast<double>(top) / static_cast<double>(under); }
        };
    }

    struct Algebra::Part
    {
        enum Kind
        {
            Number,
            Variable,
            Power,    // parts[0] to the parts[1]
            Log,
            Integral, // of parts[0], over `name`
            Product,
            Sum
        } kind;
        Ratio number{};
        char name{0};
        std::vector<Link> parts{};
        std::string text{}; // Written once, and used to tell whether two are the same
    };

    namespace
    {
        using Part = Algebra::Part;
        using Link = Algebra::Link;

        std::string writeNumber(Ratio n) // Never as a fraction: 2/3 is 2 times 3 to the -1
        {
            if (n.under == 1)
                return std::to_string(n.top);
            const std::string under = std::to_string(n.under) + "^-1";
            return n.top == 1 ? under : n.top == -1 ? "-1*" + under : std::to_string(n.top) + "*" + under;
        }

        bool simple(const Link &p) // Can be raised to a power, or be one, without brackets
        {
            return p->kind == Part::Variable || p->kind == Part::Log || p->kind == Part::Integral || (p->kind == Part::Number && p->number.under == 1);
        }
        std::string wrap(const Link &p, bool bare) { return bare ? p->text : "(" + p->text + ")"; }

        std::string writeProduct(const std::vector<Link> &parts)
        {
            std::string out;
            for (size_t i = 0; i < parts.size(); ++i)
            {
                const Link &p = parts[i];
                if (i == 0 && p->kind == Part::Number && p->number.is(-1))
                {
                    out = "-";
                    continue;
                }
                const std::string next = wrap(p, p->kind != Part::Sum);
                if (!out.empty() && (std::isdigit(static_cast<unsigned char>(next[0])) || next[0] == '-') && out != "-")
                    out += "*";
                out += next;
            }
            return out;
        }

        Link finish(Part part)
        {
            switch (part.kind)
            {
            case Part::Number: part.text = writeNumber(part.number); break;
            case Part::Variable: part.text = part.name; break;
            case Part::Power:
            {
                const Link &base = part.parts[0];
                part.text = wrap(base, simple(base) && !(base->kind == Part::Number && base->number.top < 0)) + "^" + wrap(part.parts[1], simple(part.parts[1]));
                break;
            }
            case Part::Log: part.text = "log(" + part.parts[0]->text + ")"; break;
            case Part::Integral: part.text = std::string("S") + part.name + "(" + part.parts[0]->text + ")"; break;
            case Part::Product: part.text = writeProduct(part.parts); break;
            case Part::Sum:
                for (const Link &p : part.parts)
                    part.text += (part.text.empty() ? "" : "+") + p->text;
                break;
            }
            return std::make_shared<const Part>(std::move(part));
        }

        Link number(Ratio n) { return finish({Part::Number, n}); }
        Link number(int64_t n) { return number(Ratio{n, 1}); }
        Link variable(char name) { return finish({Part::Variable, {}, name}); }
        bool is(const Link &p, int64_t n) { return p->kind == Part::Number && p->number.is(n); }

        bool contains(const Link &p, char name)
        {
            if (p->kind == Part::Variable)
                return p->name == name;
            return std::any_of(p->parts.begin(), p->parts.end(), [&](const Link &q)
                               { return contains(q, name); });
        }

        Link add(const std::vector<Link> &terms);
        Link multiply(const std::vector<Link> &factors);

        Link raise(const Link &base, const Link &power)
        {
            if (is(power, 0) || is(base, 1))
                return number(1);
            if (is(power, 1))
                return base;
            const bool whole = power->kind == Part::Number && power->number.under == 1;
            if (base->kind == Part::Number)
            {
                if (is(base, 0) && power->kind == Part::Number && power->number.top > 0)
                    return base;
                if (whole && std::abs(power->number.top) <= 12 && !is(base, 0))
                {
                    Ratio out{1, 1}, by = power->number.top < 0 ? Ratio::of(base->number.under, base->number.top) : base->number;
                    for (int64_t i = 0; i < std::abs(power->number.top); ++i)
                        out = out * by;
                    return number(out);
                }
            }
            // These are only true for whole powers: the root of a square is not what was squared.
            if (whole && base->kind == Part::Power)
                return raise(base->parts[0], multiply({base->parts[1], power}));
            if (whole && base->kind == Part::Product)
            {
                std::vector<Link> each;
                for (const Link &p : base->parts)
                    each.push_back(raise(p, power));
                return multiply(each);
            }
            return finish({Part::Power, {}, 0, {base, power}});
        }

        Link multiply(const std::vector<Link> &factors)
        {
            Ratio total{1, 1};
            std::map<std::string, std::pair<Link, std::vector<Link>>> bases; // Each base, and the powers it has
            std::vector<Link> open(factors.rbegin(), factors.rend());
            while (!open.empty())
            {
                const Link p = open.back();
                open.pop_back();
                if (p->kind == Part::Number)
                    total = total * p->number;
                else if (p->kind == Part::Product)
                    open.insert(open.end(), p->parts.rbegin(), p->parts.rend());
                else
                {
                    const Link base = p->kind == Part::Power ? p->parts[0] : p;
                    auto &entry = bases[base->text];
                    entry.first = base;
                    entry.second.push_back(p->kind == Part::Power ? p->parts[1] : number(1));
                }
            }
            if (total.top == 0)
                return number(0);
            std::vector<Link> out;
            for (auto &[text, entry] : bases)
            {
                const Link p = entry.second.size() == 1 ? raise(entry.first, entry.second[0]) : raise(entry.first, add(entry.second));
                if (p->kind == Part::Number)
                    total = total * p->number;
                else if (p->kind == Part::Product)
                    out.insert(out.end(), p->parts.begin(), p->parts.end());
                else
                    out.push_back(p);
            }
            // Numbers, then plain letters, then the rest
            std::stable_sort(out.begin(), out.end(), [](const Link &a, const Link &b)
                             {
                auto rank = [](const Link &p)
                {
                    const Part &base = p->kind == Part::Power ? *p->parts[0] : *p;
                    return base.kind == Part::Number ? 0 : base.kind == Part::Variable ? 1 : 2;
                };
                return rank(a) < rank(b); });
            if (!total.is(1) || out.empty())
                out.insert(out.begin(), number(total));
            // A number times a sum is shared out, so that like terms can meet
            if (out.size() == 2 && out[0]->kind == Part::Number && out[1]->kind == Part::Sum)
            {
                std::vector<Link> shared;
                for (const Link &p : out[1]->parts)
                    shared.push_back(multiply({out[0], p}));
                return add(shared);
            }
            return out.size() == 1 ? out[0] : finish({Part::Product, {}, 0, std::move(out)});
        }

        // Splits off the number in front
        std::pair<Ratio, Link> split(const Link &p)
        {
            if (p->kind == Part::Number)
                return {p->number, number(1)};
            if (p->kind == Part::Product && p->parts[0]->kind == Part::Number)
                return {p->parts[0]->number, multiply(std::vector<Link>(p->parts.begin() + 1, p->parts.end()))};
            return {{1, 1}, p};
        }

        double degree(const Link &p) // For putting big powers first
        {
            if (p->kind == Part::Variable)
                return 1;
            if (p->kind == Part::Power && p->parts[1]->kind == Part::Number)
                return degree(p->parts[0]) * p->parts[1]->number.value();
            double total{0};
            if (p->kind == Part::Product)
                for (const Link &q : p->parts)
                    total += degree(q);
            else if (p->kind == Part::Sum)
                for (const Link &q : p->parts)
                    total = std::max(total, degree(q));
            return total;
        }

        Link add(const std::vector<Link> &terms)
        {
            std::map<std::string, std::pair<Ratio, Link>> like;
            std::vector<Link> open(terms.rbegin(), terms.rend());
            while (!open.empty())
            {
                const Link p = open.back();
                open.pop_back();
                if (p->kind == Part::Sum)
                {
                    open.insert(open.end(), p->parts.rbegin(), p->parts.rend());
                    continue;
                }
                const auto [count, what] = split(p);
                auto [entry, isNew] = like.try_emplace(what->text, count, what);
                if (!isNew)
                    entry->second.first = entry->second.first + count;
            }
            std::vector<Link> out;
            for (const auto &[text, entry] : like)
                if (entry.first.top != 0)
                    out.push_back(multiply({number(entry.first), entry.second}));
            std::stable_sort(out.begin(), out.end(), [](const Link &a, const Link &b)
                             { return degree(a) > degree(b); });
            if (out.empty())
                return number(0);
            return out.size() == 1 ? out[0] : finish({Part::Sum, {}, 0, std::move(out)});
        }

        Link logarithm(const Link &p) { return is(p, 1) ? number(0) : finish({Part::Log, {}, 0, {p}}); }
        Link inverse(const Link &p) { return raise(p, number(-1)); }

        Link derive(const Link &p, char by)
        {
            if (!contains(p, by))
                return number(0);
            switch (p->kind)
            {
            case Part::Variable:
                return number(1);
            case Part::Sum:
            {
                std::vector<Link> out;
                for (const Link &q : p->parts)
                    out.push_back(derive(q, by));
                return add(out);
            }
            case Part::Product: // Each in turn changes while the others hold still
            {
                std::vector<Link> out;
                for (size_t i = 0; i < p->parts.size(); ++i)
                {
                    std::vector<Link> factors = p->parts;
                    factors[i] = derive(factors[i], by);
                    out.push_back(multiply(factors));
                }
                return add(out);
            }
            case Part::Power:
            {
                const Link &base = p->parts[0], &power = p->parts[1];
                return add({multiply({power, raise(base, add({power, number(-1)})), derive(base, by)}),
                            contains(power, by) ? multiply({p, logarithm(base), derive(power, by)}) : number(0)});
            }
            case Part::Log:
                return multiply({derive(p->parts[0], by), inverse(p->parts[0])});
            case Part::Integral:
                return p->name == by ? p->parts[0] : finish({Part::Integral, {}, p->name, {derive(p->parts[0], by)}});
            default:
                return number(0);
            }
        }

        Link expand(const Link &p) // Multiplies out brackets
        {
            if (p->kind == Part::Sum)
            {
                std::vector<Link> out;
                for (const Link &q : p->parts)
                    out.push_back(expand(q));
                return add(out);
            }
            std::vector<Link> factors;
            auto take = [&](const Link &q)
            {
                if (q->kind == Part::Power && q->parts[0]->kind == Part::Sum && q->parts[1]->kind == Part::Number && q->parts[1]->number.under == 1 && q->parts[1]->number.top > 0 && q->parts[1]->number.top <= 8)
                    factors.insert(factors.end(), static_cast<size_t>(q->parts[1]->number.top), q->parts[0]);
                else
                    factors.push_back(q);
            };
            if (p->kind == Part::Product)
                for (const Link &q : p->parts)
                    take(q);
            else
                take(p);
            std::vector<Link> terms{number(1)};
            for (const Link &q : factors)
            {
                std::vector<Link> next;
                for (const Link &term : terms)
                    if (q->kind == Part::Sum)
                        for (const Link &r : q->parts)
                            next.push_back(multiply({term, r}));
                    else
                        next.push_back(multiply({term, q}));
                if (next.size() > 400)
                    return p;
                const Link gathered = add(next);
                terms = gathered->kind == Part::Sum ? gathered->parts : std::vector<Link>{gathered};
            }
            return add(terms);
        }

        Link integrate(const Link &p, char by, int depth)
        {
            const Link v = variable(by);
            if (!contains(p, by))
                return multiply({p, v});
            if (p->kind == Part::Sum)
            {
                std::vector<Link> out;
                for (const Link &q : p->parts)
                    out.push_back(integrate(q, by, depth));
                return add(out);
            }

            // What doesn't change can wait outside.
            std::vector<Link> still, moving;
            if (p->kind == Part::Product)
                for (const Link &q : p->parts)
                    (contains(q, by) ? moving : still).push_back(q);
            else
                moving.push_back(p);
            auto done = [&](const Link &answer)
            {
                std::vector<Link> all = still;
                all.push_back(answer);
                return multiply(all);
            };
            const Link rest = multiply(moving);

            // One part whose inside changes steadily, or along with everything else that is there
            for (size_t i = 0; i < moving.size(); ++i)
            {
                const Link &q = moving[i];
                const Link inside = q->kind == Part::Power ? (contains(q->parts[1], by) ? q->parts[1] : q->parts[0]) : q->kind == Part::Log ? q->parts[0] : q;
                const Link rate = derive(inside, by);
                if (is(rate, 0))
                    continue;
                std::vector<Link> others;
                for (size_t j = 0; j < moving.size(); ++j)
                    if (j != i)
                        others.push_back(moving[j]);
                others.push_back(inverse(rate));
                Link share = multiply(others);
                if (contains(share, by))
                    share = multiply({expand(multiply(std::vector<Link>(others.begin(), others.end() - 1))), inverse(expand(rate))});
                if (contains(share, by))
                    continue;
                if (q->kind == Part::Power && !contains(q->parts[1], by))
                {
                    const Link next = add({q->parts[1], number(1)});
                    return done(multiply({share, is(next, 0) ? logarithm(inside) : multiply({raise(inside, next), inverse(next)})}));
                }
                if (q->kind == Part::Power && !contains(q->parts[0], by))
                    return done(multiply({share, q, inverse(logarithm(q->parts[0]))}));
                if (q->kind == Part::Log)
                    return done(multiply({share, add({multiply({inside, q}), multiply({number(-1), inside})})}));
                if (q->kind == Part::Variable || q->kind == Part::Sum)
                    return done(multiply({share, raise(inside, number(2)), number(Ratio{1, 2})}));
            }

            if (depth < 3)
            {
                const Link open = expand(rest);
                if (open->text != rest->text)
                    return done(integrate(open, by, depth + 1));
            }
            return done(finish({Part::Integral, {}, by, {rest}}));
        }

        double evaluate(const Link &p, double x, double z)
        {
            switch (p->kind)
            {
            case Part::Number: return p->number.value();
            case Part::Variable: return p->name == 'x' ? x : z;
            case Part::Sum:
            {
                double out{0};
                for (const Link &q : p->parts)
                    out += evaluate(q, x, z);
                return out;
            }
            case Part::Product:
            {
                double out{1};
                for (const Link &q : p->parts)
                    out *= evaluate(q, x, z);
                return out;
            }
            case Part::Power:
            {
                const double base = evaluate(p->parts[0], x, z), power = evaluate(p->parts[1], x, z);
                const Part &n = *p->parts[1];
                if (base < 0 && n.kind == Part::Number && n.number.under % 2) // Odd roots of negatives are fine
                    return (n.number.top % 2 ? -1 : 1) * std::pow(-base, power);
                return std::pow(base, power);
            }
            case Part::Log: return std::log(std::abs(evaluate(p->parts[0], x, z)));
            case Part::Integral: // Added up in thin slices from 0 (Simpson's rule)
            {
                constexpr int slices = 48;
                const double end = p->name == 'x' ? x : z, wide = end / slices;
                double out{0};
                for (int i = 0; i <= slices; ++i)
                {
                    const double at = i * wide;
                    out += (i == 0 || i == slices ? 1 : i % 2 ? 4 : 2) * evaluate(p->parts[0], p->name == 'x' ? at : x, p->name == 'z' ? at : z);
                }
                return out * wide / 3;
            }
            }
            return std::numeric_limits<double>::quiet_NaN();
        }

        std::string show(const Link &p, bool raised);

        // Side by side, with a sign between only where two would run together
        std::string showProduct(const std::vector<Link> &parts, bool raised)
        {
            std::string out;
            for (const Link &p : parts)
            {
                const std::string next = p->kind == Part::Sum ? "(" + show(p, raised) + ")" : show(p, raised);
                if (!out.empty() && (std::isdigit(static_cast<unsigned char>(next[0])) || next[0] == '-'))
                    out += "*";
                out += next;
            }
            return out.empty() ? "1" : out;
        }

        // raised: inside an exponent, where fractions are allowed
        std::string show(const Link &p, bool raised)
        {
            switch (p->kind)
            {
            case Part::Variable:
                return p->text;
            case Part::Log:
                return "log(" + show(p->parts[0], raised) + ")";
            case Part::Integral:
                return std::string("S") + p->name + "(" + show(p->parts[0], raised) + ")";
            case Part::Sum:
            {
                std::string out;
                for (const Link &q : p->parts)
                    out += (out.empty() ? "" : "+") + show(q, raised);
                return out;
            }
            case Part::Power:
            {
                const Link &base = p->parts[0];
                const bool bare = simple(base) && !(base->kind == Part::Number && base->number.top < 0);
                if (raised && p->parts[1]->kind == Part::Number && p->parts[1]->number.top < 0)
                    break; // Something divided, as below
                return (bare ? show(base, raised) : "(" + show(base, raised) + ")") + "^(" + show(p->parts[1], true) + ")";
            }
            default:
                break;
            }
            if (p->kind == Part::Number && p->number.under == 1)
                return std::to_string(p->number.top);

            // A fraction or a product, sorted into what multiplies and what divides
            const std::vector<Link> parts = p->kind == Part::Product ? p->parts : std::vector<Link>{p};
            std::vector<Link> over, under;
            bool negative{false};
            for (const Link &q : parts)
                if (q->kind == Part::Number)
                {
                    const Ratio n = q->number;
                    negative = n.top < 0;
                    if (std::abs(n.top) != 1 || (n.under == 1 && parts.size() == 1))
                        over.push_back(number(std::abs(n.top)));
                    if (n.under != 1)
                        (raised ? under : over).push_back(raised ? number(n.under) : finish({Part::Power, {}, 0, {number(n.under), number(-1)}}));
                }
                else if (raised && q->kind == Part::Power && q->parts[1]->kind == Part::Number && q->parts[1]->number.top < 0)
                    under.push_back(raise(q->parts[0], number(Ratio{-q->parts[1]->number.top, q->parts[1]->number.under})));
                else
                    over.push_back(q);
            const std::string top = showProduct(over, raised);
            return (negative ? "-" : "") + (under.empty() ? top : "[" + top + "|" + showProduct(under, raised) + "]");
        }

        // Reading: a sum of products of powers of atoms
        struct Reader
        {
            const std::string &text;
            size_t at{0};
            int deep{0};

            bool more() const { return at < text.size(); }
            char now() const { return more() ? text[at] : '\0'; }
            bool eat(char c)
            {
                if (now() != c)
                    return false;
                ++at;
                return true;
            }
            [[noreturn]] void fail() const { throw std::invalid_argument("Not an expression."); }

            Link sum()
            {
                if (++deep > 60)
                    this->fail();
                std::vector<Link> terms{this->product()};
                while (this->eat('+'))
                    terms.push_back(this->product());
                --deep;
                return add(terms);
            }
            bool starts() const { return std::isdigit(static_cast<unsigned char>(this->now())) || std::string("xz(l[S").find(this->now()) != std::string::npos; }
            Link product()
            {
                std::vector<Link> factors{this->power()};
                while (true)
                    if (this->eat('*') || (this->more() && this->starts()))
                        factors.push_back(this->power());
                    else
                        return multiply(factors);
            }
            Link power()
            {
                if (++deep > 60)
                    this->fail();
                Link out;
                if (this->eat('-')) // The sign belongs to everything after it, so -x^2 is below zero
                    out = multiply({number(-1), this->power()});
                else
                {
                    out = this->atom();
                    if (this->eat('^'))
                        out = raise(out, this->power());
                }
                --deep;
                return out;
            }
            Link atom()
            {
                if (this->eat('('))
                    return this->close(this->sum());
                if (this->eat('['))
                {
                    const Link over = this->sum();
                    if (!this->eat('|'))
                        this->fail();
                    const Link under = this->sum();
                    if (!this->eat(']'))
                        this->fail();
                    return multiply({over, inverse(under)});
                }
                if (this->eat('x'))
                    return variable('x');
                if (this->eat('z'))
                    return variable('z');
                if (text.compare(at, 4, "log(") == 0)
                {
                    at += 4;
                    return logarithm(this->close(this->sum()));
                }
                if (this->eat('S'))
                {
                    const char by = this->now();
                    if ((by != 'x' && by != 'z') || (++at, !this->eat('(')))
                        this->fail();
                    return finish({Part::Integral, {}, by, {this->close(this->sum())}});
                }
                if (!std::isdigit(static_cast<unsigned char>(this->now())))
                    this->fail();
                int64_t n{0};
                while (std::isdigit(static_cast<unsigned char>(this->now())))
                {
                    n = n * 10 + (text[at++] - '0');
                    if (n > 1'000'000'000)
                        throw Overflow{};
                }
                return number(n);
            }
            Link close(Link inside)
            {
                if (!this->eat(')') && this->more()) // Brackets left open at the end close themselves
                    this->fail();
                return inside;
            }
        };
    }

    std::optional<Algebra> Algebra::read(const std::string &text)
    {
        try
        {
            if (text.size() > 2000)
                return std::nullopt;
            Reader reader{text};
            Link part = reader.sum();
            if (reader.more())
                return std::nullopt;
            return Algebra{std::move(part)};
        }
        catch (const std::runtime_error &)
        {
        }
        catch (const std::invalid_argument &)
        {
        }
        return std::nullopt;
    }

    std::string Algebra::write() const { return m_part->text; }
    std::string Algebra::show() const { return voxigen::show(m_part, false); }
    Algebra Algebra::derivative(char by) const { return Algebra{derive(m_part, by)}; }
    Algebra Algebra::integral(char by) const { return Algebra{integrate(m_part, by, 0)}; }
    double Algebra::at(double x, double z) const { return evaluate(m_part, x, z); }
    bool Algebra::has(char variable) const { return contains(m_part, variable); }
    bool Algebra::unfinished() const
    {
        const std::function<bool(const Link &)> look = [&](const Link &p)
        { return p->kind == Part::Integral || std::any_of(p->parts.begin(), p->parts.end(), look); };
        return look(m_part);
    }

    VoxDag growGraph(uint32_t levels, const Algebra &f, double reach, bool filled)
    {
        VoxDag world{levels};
        const int size = static_cast<int>(world.size()), middle = size / 2;
        const double scale = reach / middle; // One voxel
        const bool band = !f.has('z');
        const int half = band ? std::max(2, size / 12) : size;

        // How high it is over the middle of each column, and one beyond each edge
        const int wide = size + 2;
        std::vector<double> heights(static_cast<size_t>(wide) * wide);
        for (int z = 0; z < wide; ++z)
            for (int x = 0; x < wide; ++x)
                heights[z * wide + x] = band && z ? heights[x] : f.at((x - 0.5 - middle) * scale, (z - 0.5 - middle) * scale) / scale + middle;

        // Which voxels each column fills
        struct Span
        {
            int low{1}, high{0};
        };
        std::vector<Span> spans(static_cast<size_t>(size) * size);
        for (int z = 0; z < size; ++z)
            for (int x = 0; x < size; ++x)
            {
                if (std::abs(2 * z + 1 - size) > 2 * half)
                    continue;
                const double *here = &heights[(z + 1) * wide + x + 1];
                if (!std::isfinite(*here))
                    continue;
                double low = *here - 1, high = *here;
                if (filled)
                {
                    low = std::min(low, static_cast<double>(middle));
                    high = std::max(high, static_cast<double>(middle));
                }
                // Reach half way to each neighbour, so that steep parts have no holes. A leap from one
                // end of the world to the other is a break in the graph, not a slope.
                for (int step : {-1, 1, -wide, wide})
                {
                    const double next = here[step];
                    const bool leap = !std::isfinite(next) || (std::abs(next - *here) > size && (next - middle) * (*here - middle) < 0);
                    if (leap)
                        continue;
                    low = std::min(low, (next + *here) / 2 - 0.5);
                    high = std::max(high, (next + *here) / 2);
                }
                if (high < 0 || low > size)
                    continue;
                spans[z * size + x] = {static_cast<int>(std::floor(std::max(low, 0.0))), static_cast<int>(std::ceil(std::min(high, static_cast<double>(size)))) - 1};
            }

        world.build([&](uint32_t vx, uint32_t vy, uint32_t vz) -> Material
                    {
                        const int x = static_cast<int>(vx), y = static_cast<int>(vy), z = static_cast<int>(vz);
                        const Span &span = spans[z * size + x];
                        if (y >= span.low && y <= span.high) // The highest is the first of the seven colours
                            return CrystalLast - std::min(6, y * 7 / size);
                        const bool ax = x == middle, ay = y == middle, az = z == middle;
                        return ax + ay + az >= 2 ? Ink : 0; });
        return world;
    }
}
