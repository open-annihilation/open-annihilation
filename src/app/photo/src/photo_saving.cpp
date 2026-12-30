// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A photo's name, its record's look and what the player is told of it.
#include "oa/app/photo/photo_saving.hpp"

#include "oa/base/sha256.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/present/photo/looks.hpp"

#include <algorithm>
#include <array>
#include <ctime>
#include <fstream>
#include <span>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace photo = oa::present::photo;
namespace fs = std::filesystem;

constexpr std::string_view kSaved = "Saved {name}";
constexpr std::string_view kNotSaved = "Photo not saved: {reason}";

/// Takes the parts of a broken-down time a moment holds.
template <class Moment>
Moment moment_of(const std::tm& parts) {
    Moment moment;
    moment.year = parts.tm_year + 1900;
    moment.month = parts.tm_mon + 1;
    moment.day = parts.tm_mday;
    moment.hour = parts.tm_hour;
    moment.minute = parts.tm_min;
    moment.second = parts.tm_sec;
    return moment;
}

} // namespace

std::string
fill_photo_words(std::string_view pattern, std::string_view token, std::string_view value) {
    std::string text(pattern);
    const std::size_t at = text.find(token);
    if (at == std::string::npos)
        return text;
    text.replace(at, token.size(), value);
    return text;
}

photo::LocalMoment local_photo_moment() {
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
#if defined(_WIN32)
    localtime_s(&parts, &now);
#else
    localtime_r(&now, &parts);
#endif
    return moment_of<photo::LocalMoment>(parts);
}

photo::UtcMoment utc_photo_moment() {
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
#if defined(_WIN32)
    gmtime_s(&parts, &now);
#else
    gmtime_r(&now, &parts);
#endif
    return moment_of<photo::UtcMoment>(parts);
}

std::string photo_clock_text(uint32_t tick) {
    const uint32_t seconds = tick / 30U;
    const auto two = [](uint32_t part) {
        const std::string digits = std::to_string(part);
        return part < 10U ? "0" + digits : digits;
    };
    return two(seconds / 3600U) + ":" + two(seconds / 60U % 60U) + ":" + two(seconds % 60U);
}

std::optional<PhotoFile> next_photo_file(
    const photo::LocalMoment& moment,
    std::string_view map,
    const fs::path& folder,
    const PhotoWriter* writer
) {
    const std::size_t folder_characters = folder.native().size();
    const std::size_t path_budget = oa::platform::longest_path();
    for (int copy = 1; copy < 10000; ++copy) {
        PhotoFile file;
        file.name = photo::photo_file_name(moment, map, copy, folder_characters, path_budget);
        file.path = folder / oa::platform::path_from_utf8(file.name);
        std::error_code error;
        if ((!folder.empty() && fs::exists(file.path, error)) ||
            (writer != nullptr && writer->holds(file.name)))
            continue;
        return file;
    }
    return std::nullopt;
}

photo::LookFact
photo_look_fact(const PhotoVisit& visit, int grain_times, int size_factor, bool classic_haze) {
    photo::LookFact fact;
    const int preset = std::clamp(static_cast<int>(visit.look_preset), 0, 5);
    fact.preset = photo::preset_key(static_cast<photo::Preset>(preset));
    fact.vignette = std::clamp(visit.look_vignette, 0, 100);
    fact.roundness = std::clamp(visit.look_roundness, 0, 100);
    fact.grain = std::clamp(visit.look_grain, 0, 100);
    fact.grain_size = std::clamp(visit.look_grain_size, 1, 16);
    fact.grain_pixels = photo::photo_grain_size(fact.grain_size, grain_times);
    const int frame = std::clamp(static_cast<int>(visit.look_frame), 0, 3);
    fact.frame = photo::frame_key(static_cast<photo::Frame>(frame));
    if (visit.look_tilt_radius > 0) {
        photo::TiltShiftFact tilt;
        tilt.centre = std::clamp(visit.look_tilt_centre, 0, 100);
        tilt.width = std::clamp(visit.look_tilt_width, 0, 160);
        tilt.width_pixels = photo::photo_tilt_width(tilt.width, grain_times);
        tilt.radius = std::clamp(visit.look_tilt_radius, 0, 32);
        tilt.radius_pixels = photo::photo_tilt_radius(tilt.radius, grain_times);
        fact.tilt_shift = tilt;
    }
    if (classic_haze || visit.card_haze > 0)
        fact.haze = std::clamp(visit.look_haze, 0, 100);
    if (visit.card_dof_pixels > 0) {
        photo::DepthOfFieldFact field;
        field.radius = std::clamp(visit.look_depth_of_field, 0, 32);
        // The saved picture's blur: the panel's times the photo's size.
        // The card drew it times smooth edges' step too, before the
        // reduction, and the frame after the photo is the preview's.
        field.radius_pixels = photo::photo_tilt_radius(field.radius, size_factor);
        fact.depth_of_field = field;
    }
    return fact;
}

std::string photo_recording_digest(PhotoVisit& visit, const fs::path& recording) {
    const std::string key = oa::platform::path_to_utf8(recording);
    if (visit.replay_digest_path == key && !visit.replay_digest_hex.empty())
        return visit.replay_digest_hex;
    std::ifstream file(recording, std::ios::binary);
    if (!file)
        return {};
    // Hashed a piece at a time: a recording of any length is never held.
    oa::base::sha256::Hasher hasher;
    std::vector<char> piece(std::size_t{1} << 20);
    uint64_t hashed = 0;
    while (file) {
        file.read(piece.data(), static_cast<std::streamsize>(piece.size()));
        const auto got = static_cast<std::size_t>(std::max<std::streamsize>(file.gcount(), 0));
        oa::base::sha256::update(
            hasher, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(piece.data()), got)
        );
        hashed += got;
    }
    if (hashed == 0 || file.bad())
        return {};
    const oa::base::sha256::Digest digest = oa::base::sha256::finish(hasher);
    const std::array<char, oa::base::sha256::hex_size> hex = oa::base::sha256::to_hex(digest);
    visit.replay_digest_hex.assign(hex.data(), hex.size());
    visit.replay_digest_path = key;
    return visit.replay_digest_hex;
}

std::string photo_copy_note(const PhotoCopyReport& report) {
    if (report.result == PhotoCopyResult::copied)
        return std::string(oa::data::languages::interface_text(kPhotoCopied));
    if (report.result != PhotoCopyResult::refused || report.reason.empty())
        return {};
    const std::string why(oa::data::languages::interface_text(report.reason));
    return fill_photo_words(oa::data::languages::interface_text(kPhotoNotCopied), "{reason}", why);
}

std::string photo_saved_words(std::string_view file_name, std::string_view copy_note) {
    std::string line =
        fill_photo_words(oa::data::languages::interface_text(kSaved), "{name}", file_name);
    if (!copy_note.empty()) {
        line += "  ";
        line += copy_note;
    }
    return line;
}

std::string photo_refused_words(std::string_view reason) {
    const std::string why(oa::data::languages::interface_text(reason));
    return fill_photo_words(oa::data::languages::interface_text(kNotSaved), "{reason}", why);
}

std::optional<std::pair<std::string, PhotoCopyReport>> copy_last_photo_again(bool game_mode) {
    if (!remembered_photo_exists())
        return std::nullopt;
    std::string file_name(remembered_photo_name());
    // Copy to clipboard governs only the copy after each photo. An explicit
    // Copy copies whatever that switch says, and says so when it cannot.
    const bool image = photo_clipboard_has_image(this_photo_clipboard_system());
    PhotoCopyReport report;
    if (game_mode || !image) {
        report.result = PhotoCopyResult::refused;
        report.reason = game_mode ? kPhotoCopyGameMode : kPhotoCopyTextOnly;
    } else {
        report = copy_remembered_photo(true, game_mode, image);
        if (report.result == PhotoCopyResult::skipped)
            return std::nullopt;
    }
    return std::pair{std::move(file_name), std::move(report)};
}

} // namespace oa::app
