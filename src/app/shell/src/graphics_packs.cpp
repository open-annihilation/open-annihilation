// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed graphics packs Settings lists, and the ones turned off.
#include "oa/app/shell/graphics_packs.hpp"

#include "oa/app/package_install/oagfx.hpp"
#include "oa/present/materials/installed_pack.hpp"

#include <algorithm>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

std::vector<std::string>& packs_off() {
    static std::vector<std::string> off;
    return off;
}

bool shader_packages{true};

} // namespace

std::vector<oa::ui::engine_settings::GraphicsPackRow>
graphics_pack_rows(const std::filesystem::path& user, std::string_view playing_id) {
    std::vector<oa::ui::engine_settings::GraphicsPackRow> rows;
    const std::filesystem::path graphics =
        user / std::filesystem::path(package_install::oagfx::graphics_folder_name);
    for (oa::present::materials::InstalledPack& pack :
         oa::present::materials::installed_packs(graphics, playing_id)) {
        if (!pack.for_this_game)
            continue;
        const bool listed = std::any_of(rows.begin(), rows.end(), [&](const auto& row) {
            return row.id == pack.id;
        });
        if (!listed)
            rows.push_back({std::move(pack.id), std::move(pack.name), std::move(pack.version)});
    }
    return rows;
}

void set_graphics_packs_off(std::span<const std::string> ids) {
    std::vector<std::string>& off = packs_off();
    off.assign(ids.begin(), ids.end());
    std::sort(off.begin(), off.end());
    off.erase(std::unique(off.begin(), off.end()), off.end());
}

std::span<const std::string> graphics_packs_off() noexcept {
    return packs_off();
}

void set_shader_packages(bool on) noexcept {
    shader_packages = on;
}

bool shader_packages_on() noexcept {
    return shader_packages;
}

} // namespace oa::app
