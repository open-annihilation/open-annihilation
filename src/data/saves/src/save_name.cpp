// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/saves/save_name.hpp"

#include "oa/base/text.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>

namespace oa::data::saves {
namespace {

/// Tells whether every system can keep a file whose name starts with this one.
///
/// @param name the name, without the save's ending
/// @return true when it can
bool new_name_allowed(std::string_view name) {
    constexpr std::string_view reserved = "\\/:*?\"<>|";
    if (name.find_first_not_of(' ') == std::string_view::npos || name.front() == '.')
        return false;
    for (const char byte : name)
        if (static_cast<unsigned char>(byte) < 0x20 || byte == 0x7f ||
            reserved.find(byte) != std::string_view::npos)
            return false;
    const auto stem = name.substr(0, name.find('.'));
    const auto device = stem.substr(0, stem.find_last_not_of(' ') + 1);
    // The clock is a device up to Windows 98.
    return !oa::platform::windows_device_name(device) && !oa::base::text::iequals(device, "clock$");
}

} // namespace

std::string save_file_name(
    std::string_view name, std::string_view ending, std::span<const std::string_view> files
) {
    std::string file(name);
    file += ending;
    if (std::ranges::find(files, file) != files.end())
        return file;
    const auto alike = std::ranges::find_if(files, [&](std::string_view other) {
        return oa::base::text::iequals(other, std::string_view(file));
    });
    if (alike != files.end())
        return std::string(*alike);
    return new_name_allowed(name) ? file : std::string{};
}

} // namespace oa::data::saves
