// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every computer-player profile in the Kingdoms installation.

#include "oa/kingdoms/data/defs_ai.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <string>

namespace {

constexpr char kDefaultProfile[] = "ai/default.txt";
constexpr uint32_t kProfileCount = 31;
constexpr uint32_t kWeightLines = 4519;
constexpr uint32_t kLimitLines = 4537;

std::string text_of(const oa::AssetData& data) {
    return std::string(data.bytes.begin(), data.bytes.end());
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the computer-player profiles");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());

    const auto paths = store.list_effective_in_mount_order("ai", ".txt");
    OA_CHECK(paths.size() == kProfileCount);

    uint32_t weights = 0;
    uint32_t limits = 0;
    bool saw_default = false;
    for (const std::string& path : paths) {
        OA_CHECK(path.size() >= 3 && path.compare(0, 3, "ai/") == 0);
        const auto data = store.read(path);
        const auto profile = oa::kingdoms::data::defs_ai::parse_profile(text_of(data));
        OA_CHECK(!profile.lines.empty());
        for (const auto& line : profile.lines) {
            if (line.kind == oa::kingdoms::data::defs_ai::ProfileLineKind::weight)
                ++weights;
            else
                ++limits;
        }
        if (path != kDefaultProfile)
            continue;
        saw_default = true;
        OA_CHECK(
            profile.lines.front().kind == oa::kingdoms::data::defs_ai::ProfileLineKind::weight
        );
        OA_CHECK(profile.lines.front().unit == "araarch");
        OA_CHECK(profile.lines.front().weight == 5.0F);
        bool saw_limit = false;
        for (const auto& line : profile.lines) {
            if (line.kind != oa::kingdoms::data::defs_ai::ProfileLineKind::limit)
                continue;
            OA_CHECK(line.unit == "araarch");
            OA_CHECK(line.limit == 16);
            saw_limit = true;
            break;
        }
        OA_CHECK(saw_limit);
        OA_CHECK(profile.lines.back().kind == oa::kingdoms::data::defs_ai::ProfileLineKind::limit);
        OA_CHECK(profile.lines.back().unit == "zonwolf");
        OA_CHECK(profile.lines.back().limit == 12);
    }
    OA_CHECK(saw_default);
    OA_CHECK(weights == kWeightLines);
    OA_CHECK(limits == kLimitLines);
    return oa::test::check_exit_status();
}
