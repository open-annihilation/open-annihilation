// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// World shots: the pictures of the whole map a headless brain match writes
// into the folder --world-shots names. The processor draws the map in the
// strips a photo mode poster is drawn in, with the whole map shown, and each
// strip is reduced into the picture; the picture is written as a PNG named
// by its tick and listed in the folder's index.

#include "oa/app/runtime.hpp"

#include "oa/app/world_shots.hpp"
#include "oa/formats/png.hpp"
#include "oa/platform/files.hpp"
#include "oa/present/photo/photo_poster.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace oa::app {
namespace {

namespace photo = oa::present::photo;

/// Bytes of one pixel: red, green and blue.
constexpr std::size_t kPixelBytes = 3;
/// The widest and tallest strip the map is drawn in, in map pixels: no
/// larger than a battlefield the window itself shows, and whole 16-pixel
/// rows, which every scale divides.
constexpr int32_t kStripWidth = 2048;
constexpr int32_t kStripHeight = 1024;
/// What a picture's file is called until it is whole.
constexpr const char* kPartialSuffix = ".partial";

/// Whole milliseconds from a moment until now.
///
/// @param since the moment
/// @return the milliseconds
[[nodiscard]] long long milliseconds_since(std::chrono::steady_clock::time_point since) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now() - since
    )
        .count();
}

/// Writes a whole file under another name and renames it into place.
///
/// @param path the file
/// @param bytes its contents
/// @return false when the file could not be written or renamed
[[nodiscard]] bool write_whole_file(const fs::path& path, std::span<const uint8_t> bytes) {
    fs::path partial = path;
    partial += kPartialSuffix;
    std::FILE* file = oa::platform::open_file(partial, "wb");
    if (file == nullptr)
        return false;
    const bool written = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    const bool closed = std::fclose(file) == 0;
    std::error_code error;
    if (written && closed)
        fs::rename(partial, path, error);
    if (!written || !closed || error) {
        std::error_code remove_error;
        fs::remove(partial, remove_error);
        return false;
    }
    return true;
}

} // namespace

void Runtime::begin_world_shots() {
    const fs::path& folder = options_.world_shots;
    std::error_code error;
    fs::create_directories(folder, error);
    if (!fs::is_directory(folder, error))
        throw std::runtime_error(
            "--world-shots: cannot make the folder " + oa::platform::path_to_utf8(folder)
        );
    const fs::path index = folder / oa::platform::path_from_utf8(world_shot_index_name);
    std::FILE* file = oa::platform::open_file(index, "wb");
    if (file == nullptr || std::fclose(file) != 0)
        throw std::runtime_error(
            "--world-shots: cannot write " + oa::platform::path_to_utf8(index)
        );
}

bool Runtime::write_world_shot(uint32_t tick) {
    const auto refuse = [tick](const std::string& why) {
        std::cerr << "open-annihilation: world shot: tick " << tick << " not written: " << why
                  << '\n';
        return false;
    };
    if (!match_ || !selected_tnt_)
        return refuse("no match is running");
    const auto [map_width, map_height] = shown_map_size();
    WorldShot shot;
    shot.tick = tick;
    shot.scale = world_shot_fitted_scale(
        map_width, map_height, options_.world_shot_scale.value_or(world_shot_default_scale)
    );
    if (shot.scale == 0)
        return refuse(
            "a map of " + std::to_string(map_width) + " by " + std::to_string(map_height) +
            " pixels has no picture of at most " + std::to_string(world_shot_longest_side) +
            " pixels a side"
        );
    shot.width = world_shot_side(map_width, shot.scale);
    shot.height = world_shot_side(map_height, shot.scale);
    shot.map_width = map_width;
    shot.map_height = map_height;

    const auto draw_start = std::chrono::steady_clock::now();
    std::vector<uint8_t> picture(
        static_cast<std::size_t>(shot.width) * static_cast<std::size_t>(shot.height) * kPixelBytes
    );
    bool drawn = false;
    {
        // The whole map and every player's units: what is drawn changes, and
        // the match's sight grids and rules do not.
        struct WholeWorldDrawn {
            Runtime& self;

            ~WholeWorldDrawn() {
                self.whole_world_drawn_ = false;
                self.reset_sight_presentation();
            }
        } whole_world_drawn{*this};

        whole_world_drawn_ = true;
        reset_sight_presentation();
        photo::PosterArea area;
        area.width = map_width;
        area.height = map_height;
        drawn = draw_poster_strips(
            area,
            kStripWidth,
            kStripHeight,
            [&](const photo::PosterStrip& strip, const std::vector<uint8_t>& strip_drawn) {
                const std::size_t row_bytes = static_cast<std::size_t>(strip.width) * kPixelBytes;
                const std::size_t skipped = static_cast<std::size_t>(strip.skip_rows) * row_bytes;
                const std::size_t kept = static_cast<std::size_t>(strip.height) * row_bytes;
                if (strip.skip_rows < 0 || strip_drawn.size() != skipped + kept)
                    return false;
                return reduce_world_shot_piece(
                    std::span<const uint8_t>(strip_drawn).subspan(skipped, kept),
                    strip.width,
                    strip.height,
                    strip.dest_x,
                    strip.dest_y,
                    shot.scale,
                    picture,
                    shot.width,
                    shot.height
                );
            }
        );
    }
    if (!drawn)
        return refuse("the map could not be drawn");
    const long long draw_ms = milliseconds_since(draw_start);

    const auto write_start = std::chrono::steady_clock::now();
    oa::formats::png::Image image;
    image.header.width = static_cast<uint32_t>(shot.width);
    image.header.height = static_cast<uint32_t>(shot.height);
    image.header.bit_depth = 8;
    image.header.color_type = oa::formats::png::ColorType::rgb;
    image.header.interlace = oa::formats::png::Interlace::none;
    image.rows = picture;
    std::vector<uint8_t> encoded;
    if (!oa::formats::png::write(image, &encoded))
        return refuse("the picture could not be encoded");
    const std::string name = world_shot_file_name(tick);
    const fs::path path = options_.world_shots / oa::platform::path_from_utf8(name);
    if (!write_whole_file(path, encoded))
        return refuse("cannot write " + oa::platform::path_to_utf8(path));
    // The picture is whole before the index names it.
    const fs::path index =
        options_.world_shots / oa::platform::path_from_utf8(world_shot_index_name);
    const std::string line = world_shot_index_line(shot) + '\n';
    std::FILE* file = oa::platform::open_file(index, "ab");
    const bool listed =
        file != nullptr && std::fwrite(line.data(), 1, line.size(), file) == line.size();
    if ((file != nullptr && std::fclose(file) != 0) || !listed)
        return refuse("cannot write " + oa::platform::path_to_utf8(index));
    std::cerr << "open-annihilation: world shot: tick " << tick << ", " << shot.width << " by "
              << shot.height << " pixels at scale " << shot.scale << ", drawn in " << draw_ms
              << " ms, written in " << milliseconds_since(write_start) << " ms\n";
    return true;
}

} // namespace oa::app
