// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/core/combat/model.h"

#include <span>
#include <string_view>

namespace oa::kingdoms::present::model {

/// Orders each piece before its texture names become pictures.
struct GeometryHooks {
    void* context{};
    /// Receives the piece reference, its node and the complete rebased faces.
    /// Moves whole faces and resets a present selection to zero. The caller
    /// writes both records back. Empty selects the normal height ordering.
    void (*render_sort_piece_faces)(
        void*, oa_ref32, KingdomsModelNode&, std::span<KingdomsModelFace>
    ){};
};

/// Binds a 3DO tree in place, leaving coordinates in file orientation.
///
/// The root starts at the beginning of the file. Each piece reaches face
/// ordering after its sibling and child subtrees, including pieces with no faces.
///
/// @param base reference of the first byte of the file
/// @param[in,out] file whole model, unchanged on decode failure
/// @param hooks optional override for the standard piece ordering
/// @param[out] height optional maximum Y in 16.16, including the parent offsets
/// @return the first decode error, or an empty error on success
/// @quirk Empty vertex, face and index arrays still receive the file base
///        when their stored offset is zero.
[[nodiscard]] base::bytes::DecodeError fs_relocate_object3d_tree(
    oa_ref32 base,
    std::span<uint8_t> file,
    const GeometryHooks& hooks = {},
    int32_t* height = nullptr
);

/// Lists the operations still to implement for geometry loading.
[[nodiscard]] std::span<const std::string_view> geometry_not_implemented() noexcept;

} // namespace oa::kingdoms::present::model
