// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/numbered_pcx.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

namespace oa::present {
namespace {

// Room for a numbered file's number: at least four digits, and up to ten with
// a sign.
constexpr std::size_t numbered_file_number_bytes = 12;

struct HighestFrame {
    std::size_t prefix_length{};
    int32_t highest{};
};

void keep_highest_frame(void* user, const char* name) {
    auto& state = *static_cast<HighestFrame*>(user);
    if (std::strlen(name) < state.prefix_length)
        return;
    const auto number = static_cast<int32_t>(std::atoi(name + state.prefix_length));
    if (number > state.highest)
        state.highest = number;
}

} // namespace

bool save_numbered_pcx(
    const DisplayContext& display,
    const char* directory,
    const char* prefix,
    const NumberedFileHost& host
) noexcept {
    const std::size_t length = std::strlen(directory);
    const char* separator = length != 0 && directory[length - 1] != '\\' ? "\\" : "";
    if (display.use_active_surface == 0 || display.active_surface == nullptr)
        return false;
    // The paths are kept whole, however long the directory is; with no memory
    // to spell them, nothing is saved.
    std::string path;
    try {
        const std::string stem = std::string(directory) + separator + prefix;
        path = stem + "*.pcx";
        HighestFrame highest{std::strlen(prefix), 0};
        if (host.list != nullptr)
            host.list(host.context, path.c_str(), keep_highest_frame, &highest);
        char number[numbered_file_number_bytes];
        std::snprintf(number, sizeof number, "%04i", highest.highest + 1);
        path = stem + number + ".pcx";
    } catch (const std::bad_alloc&) {
        return false;
    }
    ByteStream stream{};
    if (host.open == nullptr || !host.open(host.context, path.c_str(), &stream))
        return false;
    const PcxStatus status = save_pcx_surface(stream, display.palette, *display.active_surface);
    if (stream.close != nullptr)
        stream.close(stream.user);
    return status == PcxStatus::ok;
}

} // namespace oa::present
