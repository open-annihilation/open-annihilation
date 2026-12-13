// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms folder a test can build without the reference installation.
// data.hpi is a version-2 archive whose only file is the main menu, so the
// start has to mount the archive to open that screen.
#pragma once

#include "oa/formats/hpi.hpp"

#include <algorithm>
#include <array>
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

/// A main menu whose first control is `width` by `height` at (x, y), opens in
/// `state` and names, for each of its two states, frame 0 and frame 1 of
/// sequence `sequence` in the picture list `list`, with the help text
/// `help`; then its eight controls.
inline std::string picture_menu_text(
    int x,
    int y,
    int width,
    int height,
    int state,
    std::string_view list,
    std::string_view sequence,
    std::string_view help = ""
) {
    const auto span = [](std::string_view text) {
        return std::to_string(text.size()) + " " + std::string(text);
    };
    std::string text = "0 2 " + std::to_string(x) + " " + std::to_string(y) + " " +
                       std::to_string(width) + " " + std::to_string(height) +
                       " 1 1 0 0 3 0 0 0 0 1 0 0 1 0 8 MainMenu " + std::to_string(state) +
                       " 2 2 1 " + span(list) + " " + span(sequence) + " 0 9 1 " + span(list) +
                       " " + span(sequence) + " 1 9 0 0 2 0 " +
                       (help.empty() ? std::string("0") : span(help)) + " 8";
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

/// A 24 by 8 JPEG picture: eight columns of black, eight of white and
/// eight of grey 128, drawn exactly by the fast integer transform.
inline constexpr uint8_t three_blocks_jpeg[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xff, 0xdb, 0x00, 0x43, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xff, 0xc0,
    0x00, 0x11, 0x08, 0x00, 0x08, 0x00, 0x18, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xff, 0xc4, 0x00, 0x15, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0b, 0x0a, 0xff, 0xc4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xc4,
    0x00, 0x14, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xff, 0xc4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xda, 0x00, 0x0c, 0x03, 0x01,
    0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3f, 0x00, 0x3f, 0xf0, 0x3f, 0xc0, 0x20, 0x1c, 0x1f, 0xff,
    0xd9,
};

/// An 8 by 8 JPEG picture of one grey channel.
inline constexpr uint8_t grey_jpeg[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xff, 0xc0, 0x00, 0x0b, 0x08, 0x00, 0x08,
    0x00, 0x08, 0x01, 0x01, 0x11, 0x00, 0xff, 0xc4, 0x00, 0x14, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0xff, 0xc4, 0x00, 0x14,
    0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xff, 0xda, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x3f, 0x00, 0x48, 0x0f, 0xff, 0xd9,
};

/// A length-prefixed string of a screen file.
inline std::string span(std::string_view text) {
    return std::to_string(text.size()) + " " + std::string(text);
}

/// A static control at (x, y), `width` by `height`, in the font `font`,
/// opening in `state` of 2, whose caption for both states is `text`.
inline std::string static_control(
    std::string_view name,
    int x,
    int y,
    int width,
    int height,
    std::string_view font,
    std::string_view text,
    int state = 1
) {
    const std::string caption = text.empty() ? "2 0 0" : "2 0 " + span(text);
    return "19 1 1 2 " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(width) +
           " " + std::to_string(height) + " 1 0 0 0 3 255 48 48 48 1 0 0 1 " + span(font) + " " +
           span(name) + " " + std::to_string(state) + " 2 2 1 0 0 0 0 1 0 0 0 0 2 " + caption +
           " " + caption + " 2 1 0 1 0 2 0 0 0";
}

/// A button at (x, y), `width` by `height`, opening in `state` of 3, whose
/// three states name frames 0, 1 and 2 of `sequence` in the picture file
/// `picture`, with the help caption `help`.
inline std::string button_control(
    std::string_view name,
    int x,
    int y,
    int width,
    int height,
    std::string_view picture,
    std::string_view sequence,
    int state = 2,
    std::string_view help = ""
) {
    std::string text = "4 1 1 2 " + std::to_string(x) + " " + std::to_string(y) + " " +
                       std::to_string(width) + " " + std::to_string(height) +
                       " 1 0 0 0 3 255 48 48 48 1 0 0 1 0 " + span(name) + " " +
                       std::to_string(state) + " 3 3";
    for (int frame = 0; frame < 3; ++frame)
        text += " 1 " + span(picture) + " " + span(sequence) + " " + std::to_string(frame) + " 9";
    return text + " 3 2 0 0 2 0 0 2 0 0 3 1 0 1 0 1 0 2 0 " +
           (help.empty() ? std::string("0") : span(help)) + " 0";
}

/// The picture menu's root (the three-block picture at (2, 1), 30 by 10),
/// whose help text names Options for Escape, then the Version static in the
/// font `font`, the Options button in `picture`'s `sequence` with the help
/// caption "OO", PlayComputer naming that same picture, a
/// HelpText static opening in state 0 showing "I", an Exit button opening in
/// state 0 in the same picture, and the other three controls as plain
/// windows.
inline std::string
controls_menu_text(std::string_view font, std::string_view picture, std::string_view sequence) {
    std::string text = picture_menu_text(2, 1, 30, 10, 1, "Pics.tsf", "AShown", "#Esc#Options");
    text.resize(text.find(" " + window("Version", 1, 1, 0)));
    text += " " + static_control("Version", 3, 2, 24, 7, font, "Version");
    text += " " + button_control("PlayComputer", 20, 8, 3, 2, picture, sequence);
    text += " " + window("PlayStory", 1, 1, 0);
    text += " " + button_control("Options", 12, 1, 3, 2, picture, sequence, 2, "OO");
    text += " " + window("PlayPlayer", 1, 1, 0);
    text += " " + static_control("HelpText", 20, 0, 10, 3, font, "I", 0);
    text += " " + button_control("Exit", 4, 8, 3, 2, picture, sequence, 0);
    text += " " + window("Credits", 1, 1, 0);
    return text;
}

/// One frame of a stand-in picture file: raw palette indices, row by row.
struct GafFrame {
    uint16_t width{};
    uint16_t height{};
    int16_t origin_x{};
    int16_t origin_y{};
    uint8_t key{};
    std::vector<uint8_t> pixels{};
};

/// Writes one little-endian 16-bit value into `bytes` at `at`.
inline void put_u16(std::vector<uint8_t>& bytes, std::size_t at, uint16_t value) {
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8);
}

/// Makes one sequence of frames, using raw palette indices unless a format is supplied.
inline std::vector<uint8_t>
gaf_file(std::string_view sequence, const std::vector<GafFrame>& frames, uint8_t format = 0) {
    const std::size_t sequence_at = 16;
    const std::size_t list_at = sequence_at + 40;
    const std::size_t records_at = list_at + 8 * frames.size();
    std::vector<uint8_t> bytes(records_at + 24 * frames.size(), 0);
    bytes[0] = 0x00;
    bytes[1] = 0x01;
    bytes[2] = 0x01;
    bytes[4] = 1;
    bytes[12] = static_cast<uint8_t>(sequence_at);
    put_u16(bytes, sequence_at, static_cast<uint16_t>(frames.size()));
    for (std::size_t at = 0; at < sequence.size() && at < 31; ++at)
        bytes[sequence_at + 8 + at] = static_cast<uint8_t>(sequence[at]);
    for (std::size_t index = 0; index < frames.size(); ++index) {
        const GafFrame& frame = frames[index];
        const std::size_t record = records_at + 24 * index;
        const auto record_at = static_cast<uint32_t>(record);
        for (int shift = 0; shift < 4; ++shift)
            bytes[list_at + 8 * index + static_cast<std::size_t>(shift)] =
                static_cast<uint8_t>(record_at >> (8 * shift));
        put_u16(bytes, record, frame.width);
        put_u16(bytes, record + 2, frame.height);
        put_u16(bytes, record + 4, static_cast<uint16_t>(frame.origin_x));
        put_u16(bytes, record + 6, static_cast<uint16_t>(frame.origin_y));
        bytes[record + 8] = frame.key;
        bytes[record + 9] = format;
        const std::size_t pixels_at = bytes.size();
        for (int shift = 0; shift < 4; ++shift)
            bytes[record + 16 + static_cast<std::size_t>(shift)] =
                static_cast<uint8_t>(pixels_at >> (8 * shift));
        bytes.resize(pixels_at + frame.pixels.size());
        std::copy(
            frame.pixels.begin(),
            frame.pixels.end(),
            bytes.begin() + static_cast<std::ptrdiff_t>(pixels_at)
        );
    }
    return bytes;
}

/// A version-5 picture that carries only a colour map: every colour black
/// except those `colours` names, each an index and its red, green and blue.
inline std::vector<uint8_t> palette_picture(const std::vector<std::array<uint8_t, 4>>& colours) {
    std::vector<uint8_t> bytes(128 + 1 + 768, 0);
    bytes[0] = 0x0a;
    bytes[1] = 5;
    bytes[128] = 0x0c;
    for (const auto& colour : colours)
        for (std::size_t channel = 0; channel < 3; ++channel)
            bytes[129 + static_cast<std::size_t>(colour[0]) * 3 + channel] = colour[channel + 1];
    return bytes;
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
