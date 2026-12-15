// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The module lists the routines that have no body yet. One unit names
// none. The other awaits the campaign file count.

#include "oa/kingdoms/data/campaign_runtime.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "tdf_load_campaign_directory",
};

void check_listed_names() {
    using oa::kingdoms::data::campaign_runtime::not_implemented_count;
    using oa::kingdoms::data::campaign_runtime::not_implemented_routines;
    const auto live = oa::kingdoms::data::campaign_runtime::instance::not_implemented_routines();
    const auto files = oa::kingdoms::data::campaign_runtime::progress::not_implemented_routines();
    const auto listed = not_implemented_routines();
    std::printf("not implemented %zu\n", listed.size());
    for (const std::string_view name : listed) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(not_implemented_count == 1);
    OA_CHECK(listed.size() == 1);
    OA_CHECK(live.empty());
    OA_CHECK(files.size() == 1);
    OA_CHECK(listed.size() == live.size() + files.size());
    for (std::size_t i = 0; i < listed.size(); ++i) {
        OA_CHECK(listed[i] == k_expected[i]);
        OA_CHECK(listed[i] == files[i]);
    }
}

} // namespace

int main() {
    check_listed_names();
    return oa::test::check_exit_status();
}
