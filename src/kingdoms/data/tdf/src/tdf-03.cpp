// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Document helpers grouped with definition text. The path cut is the shared one.

#include "oa/kingdoms/data/tdf.hpp"

#include "oa/base/text.hpp"

namespace oa::kingdoms::data::tdf::document {

char* cut_path_at_last_dot(char* path) noexcept {
    return oa::base::text::cut_at_last_dot(path);
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::data::tdf::document
