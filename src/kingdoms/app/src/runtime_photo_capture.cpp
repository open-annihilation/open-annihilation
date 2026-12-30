// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The photos photo mode takes of a battle: the sizes and posters it offers, the
// picture drawn for one, its look, its file and its place on the clipboard, and
// the look shown on the battlefield before it is taken.

#include "runtime_photo_parts.hpp"

#include "oa/app/photo/photo_clipboard.hpp"
#include "oa/app/photo/photo_saving.hpp"
#include "oa/app/shell/memory_guard.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/machine.hpp"
#include "oa/present/photo/looks.hpp"
#include "oa/present/photo/photo_texts.hpp"
#include "oa/present/photo/photo_tiles.hpp"
#include "oa/ui/photo_panel/crop.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <system_error>
#include <utility>

namespace oa::kingdoms::app {

namespace {

namespace panel = oa::ui::photo_panel;
namespace photo = oa::present::photo;
namespace policy = oa::app::render_policy;

/// The most photos waiting to be written.
constexpr int most_outstanding = 4;

photo::Field field_of(const BattlePhotoFacts& now) {
    return {now.width, now.height};
}

/// Copies one tile's kept rows into the assembled photo.
///
/// @param tile the piece
/// @param piece the tile's pixels, three bytes each
/// @param[in,out] photo the assembled picture
/// @param photo_width the assembled picture
/// @return false when the piece does not cover the rows it claims
bool copy_kept_tile(
    const photo::Tile& tile,
    const std::vector<uint8_t>& piece,
    std::vector<uint8_t>& photo,
    int32_t photo_width
) {
    if (tile.x < 0 || tile.y < 0 || tile.width <= 0 || tile.height <= 0 || photo_width < tile.x ||
        tile.width > photo_width - tile.x || tile.border_left < 0 || tile.border_top < 0 ||
        tile.border_left > tile.draw_width - tile.width ||
        tile.border_top > tile.draw_height - tile.height)
        return false;
    const std::size_t piece_bytes =
        static_cast<std::size_t>(tile.draw_width) * static_cast<std::size_t>(tile.draw_height) * 3U;
    if (piece.size() != piece_bytes)
        return false;
    for (int32_t row = 0; row < tile.height; ++row) {
        const std::size_t from = (static_cast<std::size_t>(row + tile.border_top) *
                                      static_cast<std::size_t>(tile.draw_width) +
                                  static_cast<std::size_t>(tile.border_left)) *
                                 3U;
        const std::size_t to =
            (static_cast<std::size_t>(tile.y + row) * static_cast<std::size_t>(photo_width) +
             static_cast<std::size_t>(tile.x)) *
            3U;
        if (to + static_cast<std::size_t>(tile.width) * 3U > photo.size())
            return false;
        std::memcpy(
            photo.data() + to, piece.data() + from, static_cast<std::size_t>(tile.width) * 3U
        );
    }
    return true;
}

/// The tiles of one photo, or one empty plan when the picture is drawn whole.
photo::TilePlan tiles_of(
    const BattlePhotoFacts& now,
    const photo::Machine& machine,
    const photo::Draw& draw,
    float zoom,
    int32_t blur
) {
    if (!machine.tiles || now.shared || machine.kind == photo::CaptureKind::processor)
        return {};
    if (machine.kind == photo::CaptureKind::turned) {
        photo::TurnedTileRequest request;
        request.width = draw.draw_width;
        request.height = draw.draw_height;
        request.zoom = zoom;
        request.draw_limit = photo::turned_tile_draw_limit(machine);
        request.tile_edge = machine.tile_edge;
        request.viewport_limit = machine.viewport_limit;
        request.viewport_samples = machine.viewport_samples;
        request.blur = blur;
        return photo::plan_turned_tiles(request);
    }
    photo::TileRequest request;
    request.width = draw.draw_width;
    request.height = draw.draw_height;
    request.zoom = zoom;
    request.supersample = std::max(machine.supersample, 1);
    request.grain = std::max(machine.grain, 1);
    request.texture_limit = std::max(machine.edge_limit, int32_t{0});
    request.tile_edge = machine.tile_edge;
    request.reach = photo::full_tile_reach(request.zoom);
    return photo::plan_tiles(request);
}

/// The ground's heights down one map column, for the haze.
void write_heights(void* user, int32_t x, int32_t first, int32_t* heights, int32_t count) {
    const auto& battle = *static_cast<const LiveBattle*>(user);
    for (int32_t row = 0; row < count; ++row)
        heights[row] = photo_ground_height(battle, x, first + row);
}

/// What of it the shroud keeps black.
void write_shroud(void* user, int32_t x, int32_t first, uint8_t* black, int32_t count) {
    const auto& battle = *static_cast<const LiveBattle*>(user);
    for (int32_t row = 0; row < count; ++row)
        if (photo_ground_black(battle, x, first + row))
            black[row] = 1;
}

/// The ground under a picture whose top left shows a map pixel.
oa::app::PhotoGround
ground_of(LiveBattle& battle, const BattlePhotoFacts& now, int32_t x, int32_t z, float zoom) {
    oa::app::PhotoGround ground;
    ground.heights = write_heights;
    ground.fog = write_shroud;
    ground.user = &battle;
    ground.map_columns = now.map_width;
    ground.map_rows = now.map_height;
    ground.camera_x = x;
    ground.camera_z = z;
    ground.zoom = zoom;
    return ground;
}

photo::Picture picture_of(std::vector<uint8_t>& rgb, uint32_t width, uint32_t height) {
    photo::Picture picture;
    picture.bytes = rgb.data();
    picture.width = static_cast<int32_t>(width);
    picture.height = static_cast<int32_t>(height);
    picture.stride = static_cast<int32_t>(width) * 3;
    return picture;
}

photo::GameKind kind_of(const BattlePhotoFacts& now) {
    if (now.shared)
        return photo::GameKind::multiplayer;
    if (now.recorded)
        return photo::GameKind::replay;
    return now.campaign ? photo::GameKind::campaign : photo::GameKind::skirmish;
}

} // namespace

std::filesystem::path PhotoMode::Parts::folder() const {
    return oa::app::screenshots_folder(runtime.user_folder, runtime_calls::played_mod(runtime));
}

bool PhotoMode::Parts::copies() const {
    const auto stored = runtime.oa_screens->preference(oa::app::kPhotoCopyPreference);
    return oa::app::photo_copy_on(stored);
}

bool PhotoMode::Parts::names_players() const {
    return runtime.oa_screens->preference(oa::app::kPhotoNamesPreference) != "0";
}

photo::Machine PhotoMode::Parts::machine(const BattlePhotoFacts& now) {
    photo::Machine machine;
    machine.kind = !now.on_card ? photo::CaptureKind::processor
                   : now.turned ? photo::CaptureKind::turned
                                : photo::CaptureKind::full;
    constexpr auto most = static_cast<uint32_t>(std::numeric_limits<int32_t>::max());
    const uint32_t limit = runtime.window ? runtime.window->texture_limit() : 0;
    const int32_t texture = static_cast<int32_t>(std::min(limit, most));
    const int32_t cap =
        machine.kind == photo::CaptureKind::turned ? photo::kTurnedEdge : photo::kProcessorEdge;
    machine.edge_limit = machine.kind == photo::CaptureKind::processor || texture == 0
                             ? cap
                             : std::min(cap, texture);
    if (machine.kind == photo::CaptureKind::full)
        machine.supersample = static_cast<int>(std::max(now.supersample, uint32_t{1}));
    if (machine.kind == photo::CaptureKind::turned) {
        machine.viewport_limit = texture;
        machine.viewport_samples = static_cast<int>(std::max(now.supersample, uint32_t{1}));
        machine.depth_of_field = std::clamp(visit->look_depth_of_field, 0, 32);
    }
    machine.zoom = now.zoom;
    machine.shared = now.shared;
    machine.tiles = !now.shared;
    if (visit->look_tilt_radius > 0) {
        machine.look_bytes_per_pixel = 3;
        machine.look_bytes = photo::kLookScratchBytes;
    }
    // The panel asks on every frame. The system is asked once a second.
    if (memory_read_ns == 0 || now_ns - memory_read_ns >= policy::memory_guard_sample_interval_ns) {
        memory_read = oa::platform::sample_system_memory(&memory);
        memory_read_ns = std::max(now_ns, uint64_t{1});
    }
    if (!memory_read || memory.physical == 0)
        return machine;
    const auto guard = policy::make_memory_guard(memory.physical);
    const uint64_t kept = oa::app::remembered_photo_bytes() + (writer ? writer->queued_bytes() : 0);
    const uint64_t room = oa::app::largest_photo_room([&](uint64_t bytes) {
        return bytes <= std::numeric_limits<uint64_t>::max() - kept &&
               policy::memory_guard_allows(guard, memory, bytes + kept);
    });
    // The picture on the screen is drawn already, and stays offered.
    constexpr uint64_t bytes_a_pixel = 6;
    const uint64_t screen = static_cast<uint64_t>(now.width) * static_cast<uint64_t>(now.height) *
                            static_cast<uint64_t>(machine.supersample) *
                            static_cast<uint64_t>(machine.supersample);
    machine.cpu_bytes = std::max(
        room,
        screen * (bytes_a_pixel + static_cast<uint64_t>(machine.look_bytes_per_pixel)) +
            machine.look_bytes
    );
    machine.gpu_bytes = std::max(room, screen * static_cast<uint64_t>(machine.bytes_per_texel) * 2);
    return machine;
}

photo::Plan
PhotoMode::Parts::sizes(const BattlePhotoFacts& now, const photo::Machine& machine) const {
    return photo::plan_sizes(field_of(now), machine, visit->size_factor, visit->smooth_factor);
}

oa::app::PhotoView PhotoMode::Parts::view_of(const BattlePhotoFacts& now) const {
    return {
        std::max(now.view_x, 0),
        std::max(now.view_z, 0),
        std::min(oa::app::photo_map_span(now.width, now.zoom), now.map_width),
        std::min(oa::app::photo_map_span(now.height, now.zoom), now.map_height),
        now.map_width,
        now.map_height
    };
}

photo::PosterPlan
PhotoMode::Parts::posters(const BattlePhotoFacts& now, const photo::Machine& machine) const {
    return oa::app::photo_poster_offers(
        &*visit, view_of(now), frozen(), visit->picture_held, machine
    );
}

oa::app::PhotoChoices PhotoMode::Parts::choices() {
    const auto now = facts();
    const auto drawn_by = machine(now);
    oa::app::keep_offered_photo(
        *visit,
        [&](int size, int smooth) {
            return photo::plan_sizes(field_of(now), drawn_by, size, smooth);
        },
        [&] { return posters(now, drawn_by); }
    );
    return {sizes(now, drawn_by), posters(now, drawn_by)};
}

bool PhotoMode::Parts::draw_poster(
    const BattlePhotoFacts& now,
    const photo::Machine& machine,
    std::vector<uint8_t>& rgb,
    uint32_t& width,
    uint32_t& height
) {
    const auto plan = posters(now, machine);
    const auto& offer = oa::app::photo_poster_extent(plan, visit->poster_extent);
    if (!offer.offered || offer.area.width <= 0 || offer.area.height <= 0)
        return false;
    const auto area = offer.area;
    constexpr std::size_t channels = 3;
    rgb.assign(
        static_cast<std::size_t>(area.width) * static_cast<std::size_t>(area.height) * channels, 0
    );
    std::vector<uint8_t> drawn;
    for (const auto& strip : photo::poster_strips(area, now.width, now.height)) {
        const PhotoShot shot{
            strip.width,
            strip.height + strip.skip_rows,
            1.0F,
            std::array<int32_t, 2>{strip.camera_x, strip.camera_z}
        };
        if (!draw_battle_photo(*runtime.battle, shot, drawn) ||
            !oa::app::lay_photo_strip(rgb, area.width, strip, drawn))
            return false;
    }
    width = static_cast<uint32_t>(area.width);
    height = static_cast<uint32_t>(area.height);
    visit->poster_recorded = true;
    visit->poster_recorded_x = area.x;
    visit->poster_recorded_z = area.z;
    return true;
}

bool PhotoMode::Parts::draw_photo(
    const BattlePhotoFacts& now,
    const photo::Machine& machine,
    std::vector<uint8_t>& rgb,
    uint32_t& width,
    uint32_t& height
) {
    visit->poster_recorded = false;
    if (visit->picture_held) {
        rgb = visit->held_rgb;
        width = visit->held_width;
        height = visit->held_height;
        return !rgb.empty();
    }
    if (visit->poster)
        return draw_poster(now, machine, rgb, width, height);
    const auto draw =
        photo::plan_draw(field_of(now), machine, visit->size_factor, visit->smooth_factor);
    if (!draw.offered)
        return false;
    if (draw.size_factor == 1 && draw.smooth == 1) {
        width = static_cast<uint32_t>(now.width);
        height = static_cast<uint32_t>(now.height);
        return read_battle_photo(*runtime.battle, rgb);
    }
    const auto times = static_cast<float>(draw.size_factor * draw.smooth);
    const float zoom = now.zoom * times;
    // The blur is drawn in a photo as much larger as the photo is.
    const int32_t blur = now.turned ? photo::photo_tilt_radius(
                                          std::clamp(visit->look_depth_of_field, 0, 32),
                                          draw.size_factor * draw.smooth
                                      )
                                    : 0;
    const auto tiles = tiles_of(now, machine, draw, zoom, blur);
    const bool whole = !tiles.fits || photo::draws_whole(tiles, draw.draw_width, draw.draw_height);
    std::vector<uint8_t> drawn;
    if (whole) {
        PhotoShot shot;
        shot.width = draw.draw_width;
        shot.height = draw.draw_height;
        shot.zoom = zoom;
        shot.blur = blur;
        if (!draw_battle_photo(*runtime.battle, shot, drawn))
            return false;
    } else {
        if (!tiles.fits)
            return false;
        drawn.assign(
            static_cast<std::size_t>(draw.draw_width) * static_cast<std::size_t>(draw.draw_height) *
                3U,
            0
        );
        std::vector<uint8_t> piece;
        for (const photo::Tile& tile : tiles.tiles) {
            PhotoShot shot;
            shot.zoom = zoom;
            shot.blur = blur;
            if (now.turned) {
                shot.width = draw.draw_width;
                shot.height = draw.draw_height;
                shot.piece = match_calls::PhotoPiece{
                    tile.draw_x,
                    tile.draw_y,
                    tile.draw_width,
                    tile.draw_height,
                    &tile != &tiles.tiles.front()
                };
            } else {
                shot.width = tile.draw_width;
                shot.height = tile.draw_height;
                shot.corner =
                    std::array<int32_t, 2>{now.view_x + tile.map_column, now.view_z + tile.map_row};
            }
            if (!draw_battle_photo(*runtime.battle, shot, piece) ||
                !copy_kept_tile(tile, piece, drawn, draw.draw_width))
                return false;
        }
    }
    return oa::app::reduce_photo(draw, drawn, rgb, width, height);
}

void PhotoMode::Parts::take_photo() {
    publish();
    // The view of play is drawn until photo mode's first picture is.
    if (!visit->drawn_since_enter && !visit->picture_held) {
        visit->capture_waiting = true;
        return;
    }
    visit->capture_waiting = false;
    (void)choices();
    if (!writer)
        writer = std::make_unique<oa::app::PhotoWriter>();
    if (writer->outstanding() >= most_outstanding) {
        refuse(oa::app::kPhotoQueueFull);
        return;
    }
    const bool kept = visit->picture_held;
    const auto now = kept ? held : facts();
    std::vector<uint8_t> rgb;
    uint32_t width = 0;
    uint32_t height = 0;
    if (!draw_photo(now, machine(now), rgb, width, height)) {
        refuse(oa::app::kPhotoNotDrawn);
        return;
    }
    // What the turned view's card drew by distance, which the file tells of.
    if (!kept) {
        const auto drawn_by_card = facts();
        visit->card_dof_pixels = drawn_by_card.card_blur;
        visit->card_haze = drawn_by_card.card_haze;
    }
    const uint32_t framed = width;
    const auto guide = static_cast<panel::Guide>(visit->guide);
    const auto crop =
        panel::crop_bounds(static_cast<int32_t>(width), static_cast<int32_t>(height), guide);
    const bool cropped = crop.width > 0 && crop.height > 0;
    panel::crop_centred(rgb, width, height, guide);
    // A larger photo draws its look larger, so it lies over the map as the
    // panel's preview does. A poster's pixel is a map pixel.
    const bool poster = visit->poster_recorded;
    const int size_factor =
        poster ? 1 : oa::app::photo_look_scale(kept ? 1 : visit->size_factor, framed, now.width);
    const int grain_factor =
        poster ? oa::app::photo_look_scale(1, static_cast<uint32_t>(view_of(now).width), now.width)
               : size_factor;
    const bool looks = oa::app::photo_look_changes(*visit, !now.turned);
    if (looks) {
        const auto ground =
            poster ? ground_of(
                         *runtime.battle, now, visit->poster_recorded_x, visit->poster_recorded_z, 1
                     )
                   : ground_of(*runtime.battle, now, now.view_x, now.view_z, now.zoom);
        oa::app::PhotoPaint paint;
        paint.visit = &*visit;
        paint.map = now.map;
        paint.tick = now.tick;
        paint.classic = !now.turned;
        paint.ground = &ground;
        paint.size_factor = size_factor;
        paint.grain_factor = poster ? grain_factor : 0;
        oa::app::paint_photo_look(
            picture_of(rgb, width, height), paint, cropped ? crop.x : 0, cropped ? crop.y : 0
        );
    }
    oa::app::keep_photo_thumbnail(*visit, rgb, width, height);

    const auto place = folder();
    std::error_code problem;
    std::filesystem::create_directories(place, problem);
    auto file =
        std::filesystem::is_directory(place, problem)
            ? oa::app::next_photo_file(oa::app::local_photo_moment(), now.map, place, writer.get())
            : std::nullopt;
    if (!file) {
        refuse(oa::app::kPhotoNotWritten);
        return;
    }
    photo::PhotoFacts told;
    told.map = now.map;
    told.engine = OA_ENGINE_VERSION;
    if (runtime.profile) {
        told.mod_id = runtime.profile->id;
        told.mod_version = runtime.profile->version;
    }
    told.kind = kind_of(now);
    told.tick = now.tick;
    told.speed = now.speed;
    for (const auto& player : now.players)
        told.players.push_back({player.name, player.side, player.colour, player.team});
    told.camera = {now.view_x, now.view_z, now.zoom, now.angles[0], now.angles[1]};
    if (poster)
        told.camera = {visit->poster_recorded_x, visit->poster_recorded_z, 1.0, 0.0, 0.0};
    told.size = {width, height, poster || kept ? 1 : visit->smooth_factor};
    told.created = oa::app::utc_photo_moment();
    told.player_names = names_players();
    if (looks || visit->card_dof_pixels > 0 || visit->card_haze > 0)
        told.look = oa::app::photo_look_fact(
            *visit, grain_factor, size_factor, !now.turned && visit->look_haze > 0
        );
    told.shots_folder = oa::platform::path_to_generic_utf8(place);
    if (now.recorded && !runtime.watched_file.empty()) {
        photo::ReplayFact recording;
        recording.file = oa::platform::path_to_utf8(runtime.watched_file.filename());
        recording.sha256 = oa::app::photo_recording_digest(*visit, runtime.watched_file);
        recording.tick = now.tick;
        told.replay = std::move(recording);
    }
    oa::app::PhotoWriter::Picture picture;
    picture.rgb = std::move(rgb);
    picture.width = width;
    picture.height = height;
    picture.path = std::move(file->path);
    picture.file_name = std::move(file->name);
    picture.texts = photo::photo_texts(told);
    if (!writer->enqueue(std::move(picture)))
        refuse(oa::app::kPhotoQueueFull);
}

void PhotoMode::Parts::tell(const std::string& line, std::string name, bool copied) {
    runtime.pending.push_back("Photo: " + line);
    if (open())
        oa::app::show_photo_notice(*visit, std::move(name), copied);
    else if (runtime.showing_battle && runtime.battle)
        tell_battle_player(*runtime.battle, line);
}

void PhotoMode::Parts::refuse(std::string_view reason) {
    const auto line = oa::app::photo_refused_words(reason);
    if (visit)
        oa::app::drop_photo_thumbnail(*visit);
    tell(line, line, false);
}

void PhotoMode::Parts::copy_last() {
    const auto copied = oa::app::copy_last_photo_again(oa::platform::running_in_steam_game_mode());
    if (!copied)
        return;
    const auto note = oa::app::photo_copy_note(copied->second);
    tell(
        oa::app::photo_saved_words(copied->first, note),
        copied->first,
        copied->second.result == oa::app::PhotoCopyResult::copied
    );
}

void PhotoMode::Parts::publish() {
    if (!writer)
        return;
    while (auto notice = writer->poll()) {
        if (!notice->saved) {
            refuse(notice->reason);
            continue;
        }
        oa::app::PhotoClipboardImage image;
        image.bytes = std::move(notice->clipboard);
        image.mime = notice->clipboard_mime;
        image.refusal = notice->copy_refusal;
        const auto report = oa::app::offer_photo_clipboard(
            notice->file_name,
            std::move(image),
            copies(),
            oa::platform::running_in_steam_game_mode(),
            oa::app::photo_clipboard_has_image(oa::app::this_photo_clipboard_system())
        );
        tell(
            oa::app::photo_saved_words(notice->file_name, oa::app::photo_copy_note(report)),
            notice->file_name,
            report.result == oa::app::PhotoCopyResult::copied
        );
    }
}

void PhotoMode::Parts::show_preview() {
    const bool kept = visit->picture_held;
    const auto now = kept ? held : facts();
    const bool looks = oa::app::photo_look_changes(*visit, !now.turned);
    if (!looks && !kept) {
        previewed.clear();
        return;
    }
    // Everything the painted picture is made from.
    const std::vector<int64_t> from{
        kept,
        kept ? visit->held_tick : scene().pictures,
        visit->guide,
        visit->look_preset,
        visit->look_vignette,
        visit->look_roundness,
        visit->look_grain,
        visit->look_grain_size,
        visit->look_frame,
        visit->look_tilt_centre,
        visit->look_tilt_width,
        visit->look_tilt_radius,
        visit->look_haze
    };
    if (from != previewed) {
        if (kept)
            preview = visit->held_rgb;
        else if (!read_battle_photo(*runtime.battle, preview))
            return;
        if (looks) {
            const auto ground = ground_of(*runtime.battle, now, now.view_x, now.view_z, now.zoom);
            oa::app::PhotoPaint paint;
            paint.visit = &*visit;
            paint.map = now.map;
            paint.tick = now.tick;
            paint.classic = !now.turned;
            paint.ground = &ground;
            oa::app::paint_photo_preview(
                picture_of(
                    preview, static_cast<uint32_t>(now.width), static_cast<uint32_t>(now.height)
                ),
                paint
            );
        }
        previewed = from;
    }
    show_battle_photo(*runtime.battle, preview, *runtime.frame);
}

} // namespace oa::kingdoms::app
