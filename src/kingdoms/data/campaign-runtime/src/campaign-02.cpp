// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign books and the iron plague check. Two routines are named, and
// neither has a body yet. A call names the routine and ends the program.

#include "oa/kingdoms/data/campaign_runtime.hpp"

#include <iterator>

namespace oa::kingdoms::data::campaign_runtime::progress {
namespace {

constexpr std::string_view k_pending[] = {
    "campaign_free_file_list",
    "campaign_has_iron_plague",
};

static_assert(std::size(k_pending) == not_implemented_count);

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::data::campaign_runtime::progress
