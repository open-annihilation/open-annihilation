// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/materials.hpp"

#include <algorithm>
#include <functional>

namespace oa::kingdoms::present::scene {

std::string map_archive_name(std::string_view path) {
    constexpr std::string_view folder = "maps/";
    constexpr std::string_view ending = ".tnt";
    path.remove_prefix(path.find_last_of("/\\") + 1);
    // A map's own name may hold a full stop, so only the ending goes.
    const bool ended =
        path.size() >= ending.size() &&
        std::ranges::equal(path.substr(path.size() - ending.size()), ending, [](char a, char b) {
            return (a >= 'A' && a <= 'Z' ? a - 'A' + 'a' : a) == b;
        });
    const std::string_view stem = path.substr(0, path.size() - (ended ? ending.size() : 0));
    if (stem.empty())
        return {};
    std::string name;
    name.reserve(folder.size() + stem.size() + ending.size());
    return name.append(folder).append(stem).append(ending);
}

oa::present::scene::PictureName
picture_name(const formats::gaf::Sequence& sequence, const formats::gaf::Frame& frame) noexcept {
    const auto* const first = sequence.frames.data();
    const std::less<const formats::gaf::Frame*> before;
    if (before(&frame, first) || !before(&frame, first + sequence.frames.size()))
        return {};
    return {sequence.name, static_cast<int32_t>(&frame - first)};
}

} // namespace oa::kingdoms::present::scene
