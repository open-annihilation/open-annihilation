// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units/expression.hpp"

#include "oa/formats/tdf.hpp"

#include <iterator>
#include <list>
#include <stdexcept>
#include <string>
#include <vector>

namespace oa::kingdoms::data::defs_units {
namespace {

/// A zero operation marks a resolved operand, even for the empty set.
struct Term {
    char operation{};
    CategoryMask bits{};
};

using Terms = std::list<Term>;
using Position = Terms::iterator;

/// Resolves a category only when a type lookup misses or a complement needs ALL.
const CategoryMask* category(const CategoryNames& names, std::string_view key) {
    if (!names.category)
        throw std::invalid_argument("missing category lookup");
    return names.category(names.context, key);
}

/// Matches a complete word. Only a literal space separates consecutive names.
char keyword(std::string_view word) {
    static constexpr struct {
        const char* name;
        char operation;
    } operators[] = {{"MINUS", '-'}, {"NOT", '!'}, {"AND", '&'}, {"XOR", '^'}, {"OR", '|'}};

    const std::string name(word);
    for (const auto& item : operators)
        if (!formats::tdf::compare_nocase(name.c_str(), item.name))
            return item.operation;
    return 0;
}

/// Resolves all operands in input order before evaluating any operators.
Terms read_terms(std::string_view text, const CategoryNames& names) {
    Terms terms;
    while (!text.empty()) {
        if (text.front() == ' ') {
            text.remove_prefix(1);
            continue;
        }
        const auto end = text.find_first_of(" ()-!~&^|");
        const auto word = text.substr(0, end == 0 ? 1 : end);
        text.remove_prefix(word.size());
        auto& term = terms.emplace_back();
        term.operation = end == 0 ? word.front() : keyword(word);
        if (term.operation)
            continue;

        // Both lookups see the cleared text of this operand.
        if (!names.unit)
            throw std::invalid_argument("missing unit type lookup");
        const auto id = names.unit(names.context, "");
        if (id)
            term.bits.at(id >> 5) = 1u << (id & 31u);
        else if (const auto* mask = category(names, ""))
            term.bits = *mask;
    }
    return terms;
}

/// Both neighbours must be values inside the current parentheses.
bool has_pair(Position first, Position op, Position end) {
    return op != first && std::next(op) != end && !std::prev(op)->operation &&
           !std::next(op)->operation;
}

/// Intersects, takes the symmetric difference or joins two complete masks.
void combine(CategoryMask& left, char operation, const CategoryMask& right) {
    for (std::size_t i = 0; i < left.size(); ++i) {
        if (operation == '&')
            left[i] &= right[i];
        else if (operation == '^')
            left[i] ^= right[i];
        else
            left[i] |= right[i];
    }
}

/// Leaves a single value in the group, or rejects a missing operand or ALL mask.
bool reduce(Terms& terms, Position first, Position end, const CategoryNames& names) {
    if (first == end)
        return false;
    // Expand subtraction before resolving unary operators. An incomplete
    // subtraction stops this pass, leaving the group invalid.
    for (auto at = first; at != end; ++at) {
        if (at->operation != '-')
            continue;
        if (!has_pair(first, at, end))
            break;
        at->operation = '&';
        terms.insert(std::next(at), Term{'!'});
    }
    for (auto at = first; at != end;) {
        if (at->operation != '!' && at->operation != '~') {
            ++at;
            continue;
        }
        const auto next = std::next(at);
        if (next == end || next->operation)
            return false;
        const auto* all = category(names, "ALL");
        if (!all)
            return false;
        for (std::size_t i = 0; i < next->bits.size(); ++i)
            next->bits[i] = (*all)[i] & ~next->bits[i];
        if (at == first)
            first = next;
        at = terms.erase(at);
    }
    for (const char operation : {'&', '^', '|'}) {
        for (auto at = first; at != end;) {
            if (at->operation != operation) {
                ++at;
                continue;
            }
            if (!has_pair(first, at, end))
                return false;
            combine(std::prev(at)->bits, operation, std::next(at)->bits);
            at = terms.erase(at, std::next(at, 2));
        }
    }
    if (first->operation)
        return false;
    for (auto at = std::next(first); at != end;) {
        if (at->operation)
            return false;
        combine(first->bits, '|', at->bits);
        at = terms.erase(at);
    }
    return true;
}

} // namespace

CategoryMask defs_compile_category_mask(std::string_view text, const CategoryNames& names) {
    auto terms = read_terms(text, names);
    std::vector<Position> openings;
    for (auto at = terms.begin(); at != terms.end();) {
        if (at->operation == '(')
            openings.push_back(at);
        if (at->operation != ')') {
            ++at;
            continue;
        }
        if (openings.empty())
            return {};
        const auto first = terms.erase(openings.back());
        openings.pop_back();
        if (!reduce(terms, first, at, names))
            return {};
        at = terms.erase(at);
    }
    if (!openings.empty() || !reduce(terms, terms.begin(), terms.end(), names))
        return {};
    return terms.front().bits;
}

} // namespace oa::kingdoms::data::defs_units
