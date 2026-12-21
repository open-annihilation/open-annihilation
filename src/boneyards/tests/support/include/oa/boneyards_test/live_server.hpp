// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The server a live check is given in OA_BY_LIVE_SERVER.
#pragma once

#include "oa/platform/files.hpp"

#include <filesystem>
#include <fstream>
#include <string>

namespace oa::boneyards_test {

/// Turns a server list line into a server list file; leaves a file name or a host as it is.
///
/// @param server a tab separated list line, a list file or a host
/// @param path the file a list line is written to
/// @return path for a list line, server otherwise; empty when the file cannot be written
[[nodiscard]] inline std::string
live_server_list(const std::string& server, const std::filesystem::path& path) {
    if (server.find('\t') == std::string::npos)
        return server;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << server;
    if (server.back() != '\n' && server.back() != '\r')
        out << "\r\n";
    out.close();
    return out ? oa::platform::path_to_utf8(path) : std::string{};
}

} // namespace oa::boneyards_test
