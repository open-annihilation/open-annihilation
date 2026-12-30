// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Counting model subtrees and putting live pieces into script order.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace oa::formats::objects3d {

/// Links use the model owner's reference convention.
struct PieceLinks {
    uint32_t child{};
    uint32_t sibling{};
};

/// Counts a linked piece, its descendants and the rest of its sibling chain.
/// @param root first piece
/// @param empty missing link in this representation
/// @param lookup returns links for a valid reference, nullopt on an invalid one
/// @return number of reachable pieces in the validated tree
template <class Lookup>
[[nodiscard]] uint32_t count_piece_tree(uint32_t root, uint32_t empty, const Lookup& lookup) {
    if (root == empty)
        return 0;
    const auto links = lookup(root);
    if (!links)
        return 0;
    uint32_t count = 1;
    if (links->child != empty)
        count += count_piece_tree(links->child, empty, lookup);
    if (links->sibling != empty)
        count += count_piece_tree(links->sibling, empty, lookup);
    return count;
}

/// Compares piece names without regard to ASCII case.
/// @param a name requested by the script
/// @param b name on the piece
/// @return true for an exact match after folding ASCII capitals
inline bool equal_piece_name(std::string_view a, std::string_view b) {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        auto ac = static_cast<unsigned char>(a[i]);
        auto bc = static_cast<unsigned char>(b[i]);
        if (ac >= 'A' && ac <= 'Z')
            ac = static_cast<unsigned char>(ac + ('a' - 'A'));
        if (bc >= 'A' && bc <= 'Z')
            bc = static_cast<unsigned char>(bc + ('a' - 'A'));
        if (ac != bc)
            return false;
    }
    return true;
}

/// Places each script name in its slot by exchanging whole pieces.
/// @param[in,out] pieces live records whose links will be rebuilt after sorting
/// @param names script names in slot order
/// @param name_of returns a piece's source name
/// @quirk Search begins at the current slot. A miss leaves that slot in place.
template <class Piece, class Name>
void order_script_pieces(
    std::span<Piece> pieces, std::span<const std::string_view> names, Name name_of
) {
    for (std::size_t slot = 0; slot < names.size() && slot < pieces.size(); ++slot) {
        for (std::size_t candidate = slot; candidate < pieces.size(); ++candidate) {
            if (equal_piece_name(names[slot], name_of(pieces[candidate]))) {
                if (candidate != slot)
                    std::swap(pieces[candidate], pieces[slot]);
                break;
            }
        }
    }
}

} // namespace oa::formats::objects3d
