// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign files, the iron plague check, and the result at the end of a
// mission. A call names the routine and ends the program.

#include "oa/kingdoms/data/campaign_runtime.hpp"

#include <iterator>

namespace oa::kingdoms::data::campaign_runtime::progress {
namespace {

constexpr std::string_view k_pending[] = {
    "tdf_load_campaign_directory",
    "campaign_free_file_list",
    "tdf_load_campaign_outcome",
    "campaign_has_iron_plague",
};

static_assert(std::size(k_pending) == not_implemented_count);

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_pending;
}

bool campaign_has_iron_plague() {
    not_implemented("campaign_has_iron_plague");
}

void campaign_free_file_list() {
    not_implemented("campaign_free_file_list");
}

} // namespace oa::kingdoms::data::campaign_runtime::progress
