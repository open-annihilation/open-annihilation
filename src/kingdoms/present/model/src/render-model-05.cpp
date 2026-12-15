// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/faces.hpp"

namespace oa::kingdoms::present::model {

std::span<const std::string_view> faces_not_implemented() noexcept {
    static constexpr std::string_view names[] = {
        "render_pick_model_piece",
    };
    return names;
}

} // namespace oa::kingdoms::present::model
