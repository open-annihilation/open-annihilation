// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/model_archive.hpp"

namespace oa::kingdoms::present::scene {

std::string unit_model_archive_name(std::string_view object_name, std::string_view unit_name) {
    constexpr std::string_view folder = "objects3d/";
    constexpr std::string_view ending = ".3do";
    const std::string_view name = object_name.empty() ? unit_name : object_name;
    std::string archive;
    archive.reserve(folder.size() + name.size() + ending.size());
    archive.append(folder).append(name).append(ending);
    return archive;
}

} // namespace oa::kingdoms::present::scene
