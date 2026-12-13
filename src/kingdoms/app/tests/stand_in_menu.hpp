// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms folder a test can build without the reference installation.
// data.hpi is a version-2 archive whose only file is the main menu, so the
// start has to mount the archive to open that screen.
#pragma once

#include "oa/formats/hpi.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app::stand_in {

/// One window record: kind, the common fields, the name, and a child count.
inline std::string window(std::string_view name, int width, int height, int children) {
    return "0 2 0 0 " + std::to_string(width) + " " + std::to_string(height) +
           " 1 1 0 0 3 0 0 0 0 1 0 0 1 0 " + std::to_string(name.size()) + " " + std::string(name) +
           " 0 1 0 0 0 2 0 0 " + std::to_string(children);
}

/// The main menu: MainMenu, 640 by 480, then its eight controls.
inline std::string menu_text() {
    std::string text = window("MainMenu", 640, 480, 8);
    const char* names[] = {
        "Version",
        "PlayComputer",
        "PlayStory",
        "Options",
        "PlayPlayer",
        "HelpText",
        "Exit",
        "Credits",
    };
    for (const char* name : names) {
        text += ' ';
        text += window(name, 1, 1, 0);
    }
    return text;
}

/// Writes one little-endian 32-bit value into `bytes` at `at`.
inline void put_u32(std::vector<uint8_t>& bytes, std::size_t at, uint32_t value) {
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8);
    bytes[at + 2] = static_cast<uint8_t>(value >> 16);
    bytes[at + 3] = static_cast<uint8_t>(value >> 24);
}

/// data.hpi bytes: the menu stored under guis/mainmenu1.gui.
inline std::vector<uint8_t> archive() {
    const std::string menu = menu_text();
    // Root, then the guis directory, then that directory's one file.
    std::vector<uint8_t> directory(64, 0);
    put_u32(directory, 4, 20);
    put_u32(directory, 8, 1);
    put_u32(directory, 20, 1);
    put_u32(directory, 32, 40);
    put_u32(directory, 36, 1);
    put_u32(directory, 40, 6);
    put_u32(directory, 44, oa::formats::hpi::HeaderSizeV2);
    put_u32(directory, 48, static_cast<uint32_t>(menu.size()));

    std::string names(1, '\0');
    names += "guis";
    names += '\0';
    names += "mainmenu1.gui";
    names += '\0';

    const auto directory_at = static_cast<uint32_t>(oa::formats::hpi::HeaderSizeV2 + menu.size());
    const auto name_at = directory_at + static_cast<uint32_t>(directory.size());
    std::vector<uint8_t> bytes(oa::formats::hpi::HeaderSizeV2, 0);
    put_u32(bytes, 0, oa::formats::hpi::HeaderMarker);
    put_u32(bytes, 4, oa::formats::hpi::VersionV2);
    put_u32(bytes, 8, directory_at);
    put_u32(bytes, 12, static_cast<uint32_t>(directory.size()));
    put_u32(bytes, 16, name_at);
    put_u32(bytes, 20, static_cast<uint32_t>(names.size()));
    put_u32(bytes, 24, oa::formats::hpi::HeaderSizeV2);
    // Each part is copied into room made for it first: inserting a string's
    // characters into the grown vector trips a false array-bounds warning
    // in an older standard library.
    const auto append = [&bytes](const auto& part) {
        const std::size_t at = bytes.size();
        bytes.resize(at + part.size());
        std::copy(part.begin(), part.end(), bytes.begin() + static_cast<std::ptrdiff_t>(at));
    };
    append(menu);
    append(directory);
    append(names);
    append(oa::formats::hpi::Trailer);
    return bytes;
}

} // namespace oa::kingdoms::app::stand_in
