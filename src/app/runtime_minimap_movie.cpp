// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The minimap movie of a headless match (--minimap-movie) and its track
// (--minimap-track). The movie follows the running match: it reads the
// match's world after each tick and hears its deaths through an event
// listener, which reads and never writes, so the match plays as it would
// without them. This file is the only place the two files are written.

#include "oa/app/minimap_movie.hpp"
#include "oa/app/runtime.hpp"

#include "oa/core/game_state.h"
#include "oa/platform/files.hpp"
#include "oa/present/minimap_movie.hpp"
#include "oa/ui/hud/shared_views.hpp"

#include <array>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {
namespace {

namespace movie = oa::present::minimap_movie;

/// Bytes the track holds before it stops taking lines.
constexpr uint64_t track_byte_cap = uint64_t{1} << 30;
constexpr char track_full_line[] = "{\"kind\":\"full\"}\n";

/// Writes bytes to a stream in pieces a std::streamsize holds.
///
/// @param[in,out] out the stream
/// @param bytes the bytes
void write_bytes(std::ofstream& out, std::string_view bytes) {
    std::size_t done = 0;
    while (done < bytes.size()) {
        const std::size_t room = bytes.size() - done;
        const std::size_t step = room > (std::size_t{1} << 20) ? (std::size_t{1} << 20) : room;
        out.write(bytes.data() + done, static_cast<std::streamsize>(step));
        done += step;
    }
}

} // namespace

struct Runtime::MinimapMovieRun {
    movie::Movie film;
    /// The match the movie follows; null when it follows none.
    const oa::sim::match_runtime::Match* match{};
    oa::sim::match_runtime::EventListenerId listener{};
    bool refused_noted{};
    bool full_noted{};
    std::ofstream track;
    bool track_open{};
    bool track_full{};
    uint64_t track_bytes{};

    /// Writes the movie's track lines to the track file, as far as its cap.
    void flush_track() {
        std::string lines = film.take_track();
        if (!track_open || track_full || lines.empty())
            return;
        const uint64_t full_bytes = sizeof track_full_line - 1;
        if (track_bytes + lines.size() + full_bytes > track_byte_cap) {
            write_bytes(track, track_full_line);
            track.flush();
            track_full = true;
            std::cerr << "minimap track is full\n";
            return;
        }
        write_bytes(track, lines);
        track_bytes += lines.size();
    }
};

void Runtime::destroy_minimap_movie(MinimapMovieRun* state) noexcept {
    delete state;
}

void Runtime::minimap_movie_death(
    void* context,
    const oa::World& world,
    uint16_t unit,
    const oa::sim::match_runtime::KillOutcome&,
    bool
) noexcept {
    auto* run = static_cast<MinimapMovieRun*>(context);
    if (run == nullptr)
        return;
    try {
        run->film.note_death(world, unit);
    } catch (const std::exception&) {
    }
}

void Runtime::open_minimap_movie_files() {
    if (options_.minimap_movie.empty() && options_.minimap_track.empty())
        return;
    if (minimap_movie_ == nullptr)
        minimap_movie_.reset(new MinimapMovieRun());
    MinimapMovieRun& run = *minimap_movie_;
    if (!options_.minimap_movie.empty()) {
        // The movie is written whole at the end; this makes sure it can be.
        std::ofstream probe(
            oa::platform::path_from_utf8(options_.minimap_movie), std::ios::binary | std::ios::trunc
        );
        if (!probe)
            throw std::runtime_error("cannot create the minimap movie " + options_.minimap_movie);
    }
    if (!options_.minimap_track.empty()) {
        run.track.open(
            oa::platform::path_from_utf8(options_.minimap_track), std::ios::binary | std::ios::trunc
        );
        if (!run.track)
            throw std::runtime_error("cannot create the minimap track " + options_.minimap_track);
        run.track_open = true;
    }
}

void Runtime::observe_minimap_movie() {
    if (minimap_movie_ == nullptr || !match_)
        return;
    // Nothing the movie meets may reach the tick around it.
    try {
        follow_minimap_movie();
    } catch (const std::exception& error) {
        MinimapMovieRun& run = *minimap_movie_;
        if (!run.refused_noted)
            std::cerr << "minimap movie: " << error.what() << '\n';
        run.refused_noted = true;
    }
}

void Runtime::follow_minimap_movie() {
    MinimapMovieRun& run = *minimap_movie_;
    const oa::World& world = match_->state();
    if (run.match != match_.get()) {
        // A match the movie does not follow yet: the movie starts again on it.
        run.match = nullptr;
        run.listener = 0;
        movie::Start start;
        start.settings.speed_hundredths =
            options_.minimap_movie_speed.value_or(movie::default_speed_hundredths);
        start.settings.frames_per_second =
            options_.minimap_movie_fps.value_or(movie::default_frames_per_second);
        start.settings.scale = options_.minimap_movie_scale.value_or(movie::default_scale);
        start.settings.pictures = !options_.minimap_movie.empty();
        const auto palette = load_active_palette(assets_);
        start.palette_rgbx = palette;
        start.map_pixel_width = world.game.map_pixel_width;
        start.map_pixel_height = world.game.map_pixel_height;
        if (selected_tnt_ && selected_tnt_->minimap)
            start.picture = movie::picture_from_minimap(
                selected_tnt_->minimap->palette_indices,
                selected_tnt_->minimap->width,
                selected_tnt_->minimap->height,
                start.map_pixel_width,
                start.map_pixel_height
            );
        if (start.picture.pixels.empty() && selected_tnt_) {
            movie::TileSource tiles;
            tiles.tile_map = selected_tnt_->tile_indices;
            tiles.tiles_across = selected_tnt_->tile_width;
            tiles.tile_pixels = selected_tnt_->tile_palette_indices;
            start.picture =
                movie::picture_from_tiles(tiles, start.map_pixel_width, start.map_pixel_height);
        }
        if (start.picture.pixels.empty()) {
            // No picture of the map: the dots move over black ground.
            start.picture.width = movie::tile_picture_side;
            start.picture.height = movie::tile_picture_side;
            start.picture.pixels.assign(
                static_cast<std::size_t>(start.picture.width) * start.picture.height, 0
            );
        }
        std::array<uint32_t, OA_PLAYER_COUNT> units{};
        for (uint32_t slot = 1; slot < world.unit_slot_count && world.units != nullptr; ++slot) {
            const oa::Unit& unit = world.units[slot];
            if (unit.type_index != 0 && unit.owner_index < OA_PLAYER_COUNT)
                ++units[unit.owner_index];
        }
        for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
            const oa::Player& record = world.game.players[player];
            start.player_colours[player] = oa::ui::hud::player_dot_color(world, player);
            start.listed[player] = record.in_use != 0 && record.status != OA_PLAYER_STATUS_FREE &&
                                   record.status != OA_PLAYER_STATUS_CLOSED && units[player] != 0;
        }
        start.map_name =
            options_.brain_map.empty() ? selected_map_name_runtime_ : options_.brain_map;
        if (!run.film.begin(start, world)) {
            if (!run.refused_noted) {
                std::cerr << "minimap movie: the movie of this match cannot start";
                if (run.film.refusal() != oa::formats::apng::Refusal::none)
                    std::cerr << ": " << oa::formats::apng::refusal_text(run.film.refusal());
                std::cerr << '\n';
            }
            run.refused_noted = true;
            return;
        }
        oa::sim::match_runtime::EventHooks hooks;
        hooks.context = &run;
        hooks.unit_died = &Runtime::minimap_movie_death;
        run.listener = match_->add_event_listener(hooks);
        if (run.listener == 0)
            std::cerr << "minimap movie: the match holds no room for another listener; "
                         "deaths are not shown\n";
        run.match = match_.get();
    }
    run.film.observe(world);
    run.flush_track();
    if (run.film.full() && !run.full_noted) {
        run.full_noted = true;
        std::cerr << "minimap movie is full: no frame after tick " << run.film.last_tick()
                  << " is drawn\n";
    }
}

void Runtime::forget_minimap_movie_match() noexcept {
    if (minimap_movie_ == nullptr)
        return;
    // The listener goes with the match.
    minimap_movie_->match = nullptr;
    minimap_movie_->listener = 0;
}

int Runtime::finish_minimap_movie(int status) {
    if (minimap_movie_ == nullptr)
        return status;
    MinimapMovieRun& run = *minimap_movie_;
    const int failed = status == 0 ? 1 : status;
    if (!run.film.started()) {
        if (run.track_open)
            run.track.close();
        std::cerr << "minimap movie: no match was played; nothing was written\n";
        return failed;
    }
    const bool following = run.match != nullptr && match_ && run.match == match_.get();
    run.film.end(following ? &match_->state() : nullptr);
    if (following && run.listener != 0)
        std::ignore = match_->remove_event_listener(run.listener);
    run.match = nullptr;
    run.listener = 0;
    run.flush_track();
    if (run.track_open) {
        run.track.close();
        if (!run.track) {
            std::cerr << "minimap track: cannot write " << options_.minimap_track << '\n';
            return failed;
        }
    }
    if (options_.minimap_movie.empty())
        return status;
    std::vector<uint8_t> file;
    if (!run.film.write(file)) {
        std::cerr << "minimap movie: cannot be written: "
                  << oa::formats::apng::refusal_text(run.film.refusal()) << '\n';
        return failed;
    }
    std::ofstream out(
        oa::platform::path_from_utf8(options_.minimap_movie), std::ios::binary | std::ios::trunc
    );
    write_bytes(out, {reinterpret_cast<const char*>(file.data()), file.size()});
    out.close();
    if (!out) {
        std::cerr << "minimap movie: cannot write " << options_.minimap_movie << '\n';
        return failed;
    }
    std::cout << "minimap movie: frames " << run.film.frames_taken() << " stored "
              << run.film.frames_stored() << " size " << run.film.width() << 'x'
              << run.film.height() << " bytes " << file.size() << " ticks " << run.film.first_tick()
              << " to " << run.film.last_tick() << '\n';
    std::cout.flush();
    return status;
}

void note_minimap_movie_tick(Runtime& runtime) {
    runtime.observe_minimap_movie();
}

} // namespace oa::app
