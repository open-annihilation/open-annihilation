// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.h"

#include <span>
#include <string_view>

namespace oa::kingdoms::present::model {

/// Updates the model and its root piece when the unit turns far enough.
void render_store_object_angles(
    KingdomsModelObject& object, KingdomsModelPiece& root, const KingdomsUnit& unit
) noexcept;

/// Lists the operations still to implement for live pieces and transforms.
[[nodiscard]] std::span<const std::string_view> pieces_not_implemented() noexcept;

} // namespace oa::kingdoms::present::model
