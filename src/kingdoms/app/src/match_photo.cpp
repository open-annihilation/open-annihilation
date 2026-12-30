// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_photo.hpp"

#include "match_card.hpp"
#include "match_setup.hpp"

#include "oa/app/shell/camera_view.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/present/photo/photo_sizes.hpp"
#include "oa/sim/sight.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>
#include <span>
#include <utility>

namespace oa::kingdoms::app {
namespace match_calls {

PhotoScene::PhotoScene() = default;
PhotoScene::~PhotoScene() = default;

namespace {

using oa::ui::engine_settings::Renderer;

/// Stands a picture of another size in for the battle's own frame, and has the
/// card's picture made at the size that is shown.
class PhotoFrame {
  public:

    PhotoFrame(Setup& state, present::surface::Frame& canvas, present::core::PicturePoint shown)
        : state_(state), canvas_(canvas) {
        std::swap(state_.software->frame, canvas_);
        before_ = std::exchange(state_.software->picture_size, shown);
    }

    ~PhotoFrame() {
        std::swap(state_.software->frame, canvas_);
        state_.software->picture_size = before_;
    }

    PhotoFrame(const PhotoFrame&) = delete;
    PhotoFrame& operator=(const PhotoFrame&) = delete;

  private:

    Setup& state_;
    present::surface::Frame& canvas_;
    std::optional<present::core::PicturePoint> before_{};
};

/// Copies a part of a frame into one of the size shown.
///
/// @param from the frame
/// @param[out] to takes as much as both hold
/// @param left where the part starts in `from`
/// @param top and down
void take_part(
    const present::surface::Frame& from, present::surface::Frame& to, int32_t left, int32_t top
) {
    const int32_t width = std::min(from.width() - left, to.width());
    const int32_t height = std::min(from.height() - top, to.height());
    for (int32_t y = 0; y < height; ++y)
        std::copy_n(
            from.pixels() + static_cast<std::ptrdiff_t>(y + top) * from.stride() + left,
            width,
            to.pixels() + static_cast<std::ptrdiff_t>(y) * to.stride()
        );
}

bool same_place(const CameraStand& one, const CameraStand& other) {
    return one.corner == other.corner && one.zoom == other.zoom &&
           one.pose.yaw_degrees == other.pose.yaw_degrees &&
           one.pose.pitch_degrees == other.pose.pitch_degrees;
}

/// Remembers the ground under the middle of a turned picture just drawn, which
/// depth of field keeps sharp. A photo of any size keeps this point, so what
/// was sharp on the screen is sharp in the file.
void note_focus(Setup& state) {
    auto& photo = *state.photo;
    if (!state.camera->turned())
        return;
    const auto& area = state.camera->screen_area();
    const auto ground = state.camera->pick(
        static_cast<float>(area.x1 + area.x2 + 1) / 2.0F,
        static_cast<float>(area.y1 + area.y2 + 1) / 2.0F
    );
    if (!ground)
        return;
    const auto pixels = [](int32_t fixed) {
        constexpr float fraction = 65536.0F;
        return static_cast<float>(fixed) / fraction;
    };
    photo.focus = std::array<float, 3>{pixels(ground->x), pixels(ground->y), pixels(ground->z)};
}

/// Walks the battlefield and draws it, on the frame that stands in.
void walk_battlefield(Setup& state) {
    state.hooks.list_units(&state);
    state.hooks.refresh_desktop(&state, 1, 1);
}

/// Plays the ticks photo mode was asked for, as the battle would play them.
void play_ticks(Setup& state, uint32_t ticks) {
    namespace tick = sim::core::tick;
    auto& game = state.game;
    const tick::TickRecords records{&state.env, &state.walk, &state.queue, &state.sight};
    const auto prepared = game.tick_iterations;
    for (; ticks != 0 && state.load_failure.empty() && plays_on(state); --ticks) {
        game.tick_iterations = 1;
        tick::sim_tick(
            game, state.clock, (game.send_enable & 1U) != 0 ? 1 : 0, records, state.hooks
        );
    }
    game.tick_iterations = prepared;
}

/// Keeps the unit the view follows in its middle.
void follow(Setup& state) {
    auto& photo = *state.photo;
    if (photo.followed == 0 || photo.followed >= state.slots.size())
        return;
    const auto& unit = state.slots[photo.followed];
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
        photo.followed = 0;
        return;
    }
    state.camera->centre_on(
        oa::base::geometry::view_pixel(unit.pos_x) << 16,
        oa::base::geometry::view_row(unit.pos_y, unit.pos_z) << 16
    );
}

/// Reads the whole battle in a frame as three bytes a pixel.
bool read_whole_picture(
    const GroundPicture& ground, const present::surface::Frame& frame, std::vector<uint8_t>& rgb
) {
    constexpr std::size_t channels = 3;
    const auto pixels = ground.whole_picture(frame);
    rgb.resize(pixels.size() * channels);
    auto* to = rgb.data();
    for (const uint32_t pixel : pixels) {
        *to++ = static_cast<uint8_t>(pixel >> 16U);
        *to++ = static_cast<uint8_t>(pixel >> 8U);
        *to++ = static_cast<uint8_t>(pixel);
    }
    return !pixels.empty();
}

/// Has the battle's clock go on from now, without the time it was held.
void drop_held_time(Setup& state) {
    if (state.display_clock)
        state.game.last_clock = display_clock(state);
}

} // namespace
} // namespace match_calls

bool battle_photo_opens(const LiveBattle& battle) {
    if (!battle.state || !battle.ground || battle.run_ahead_to)
        return false;
    const auto& state = *battle.state;
    return state.presenting && state.camera && state.software && !state.photo &&
           state.load_failure.empty() && state.game.finish_clock < 0 && !dialog_open(state);
}

bool battle_photo_stays(const LiveBattle& battle) {
    const auto& state = *battle.state;
    return state.load_failure.empty() && state.game.finish_clock < 0 && !dialog_open(state);
}

match_calls::PhotoScene* battle_photo(LiveBattle& battle) {
    return battle.state ? battle.state->photo.get() : nullptr;
}

match_calls::MatchCamera& battle_photo_camera(LiveBattle& battle) {
    return *battle.state->camera;
}

void open_battle_photo(LiveBattle& battle, bool held) {
    auto& state = *battle.state;
    auto& game = state.game;
    auto photo = std::make_unique<PhotoScene>();
    photo->held = held;
    photo->play = state.camera->stand();
    photo->view_target_x = game.view_target_x;
    photo->view_target_y = game.view_target_y;
    photo->focus_unit = std::exchange(game.focus_unit, 0);
    photo->focus_object = std::exchange(game.focus_object, 0);
    photo->view_hold = static_cast<int16_t>(std::exchange(game.view_hold, 0));
    photo->first_message = game.ring_write;
    const auto& whole = state.software->frame;
    photo->frame.emplace(whole.width(), whole.height());
    const present::core::PictureRect area{0, 0, whole.width() - 1, whole.height() - 1};
    photo->zoom_range = std::array<float, 2>{
        oa::app::least_battlefield_zoom(
            oa::ui::engine_settings::ZoomOutLimit::whole_map,
            photo->play.zoom,
            static_cast<int32_t>(game.screen_div_x),
            static_cast<int32_t>(game.screen_div_y),
            whole.width(),
            whole.height()
        ),
        oa::present::photo::kClosestZoom
    };
    const auto size = world_frame_size(area);
    photo->canvas.emplace(size.x, size.y);
    auto wide = photo->play;
    wide.area = area;
    // The ground stays where it was on the screen, and more of it shows round it.
    const auto zoom = static_cast<double>(wide.zoom);
    wide.corner[0] -= photo->play.area.x1 / zoom;
    wide.corner[1] -= photo->play.area.y1 / zoom;
    wide.zoom_target = wide.zoom;
    state.photo = std::move(photo);
    state.camera->take_stand(wide);
}

void close_battle_photo(LiveBattle& battle) {
    auto& state = *battle.state;
    if (!state.photo)
        return;
    const auto photo = std::move(state.photo);
    auto& game = state.game;
    if (photo->held)
        drop_held_time(state);
    state.camera->take_stand(photo->play);
    game.view_target_x = photo->view_target_x;
    game.view_target_y = photo->view_target_y;
    game.focus_unit = photo->focus_unit;
    game.focus_object = photo->focus_object;
    game.view_hold = photo->view_hold;
}

bool follow_photo_unit(LiveBattle& battle, bool backward) {
    auto& state = *battle.state;
    auto& photo = *state.photo;
    const ui::hud::Desktop desktop{state.game, state.slots, state.hot, state.definitions};
    const auto& seat = state.game.players[state.game.local_seat];
    const auto* start = photo.followed != 0 ? &state.slots[photo.followed] : nullptr;
    const auto* next = ui::hud::next_selected_unit(
        desktop,
        static_cast<uint16_t>(seat.units_begin),
        static_cast<uint16_t>(seat.units_end),
        start,
        backward
    );
    photo.followed = next != nullptr ? next->slot_index : uint16_t{};
    return next != nullptr;
}

void centre_battle_photo(LiveBattle& battle) {
    auto& state = *battle.state;
    const KingdomsUnit* found = nullptr;
    visit_selected(state, [&](const KingdomsUnit& unit) {
        if (found == nullptr)
            found = &unit;
    });
    const auto& seat = state.game.players[state.game.local_seat];
    for (std::size_t slot = seat.units_begin;
         found == nullptr && slot <= seat.units_end && slot < state.slots.size();
         ++slot) {
        const auto& unit = state.slots[slot];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
            unit.type_index < state.definitions.size() &&
            (state.definitions[unit.type_index].capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
            found = &unit;
    }
    if (found == nullptr)
        return;
    state.photo->followed = 0;
    state.camera->centre_on(
        oa::base::geometry::view_pixel(found->pos_x) << 16,
        oa::base::geometry::view_row(found->pos_y, found->pos_z) << 16
    );
}

bool draw_battle_photo(LiveBattle& battle, const PhotoShot& shot, std::vector<uint8_t>& rgb) {
    auto& state = *battle.state;
    if (!state.photo || !battle.ground || shot.width <= 0 || shot.height <= 0)
        return false;
    auto& photo = *state.photo;
    auto& camera = *state.camera;
    const auto before = camera.stand();
    const auto range = photo.zoom_range;
    const auto shown = battle.ground->shown;
    auto* const card = state.picture;
    // The picture's own zoom is outside the range the player moves in.
    photo.zoom_range =
        std::array<float, 2>{std::min(range[0], shot.zoom), std::max(range[1], shot.zoom)};
    CameraStand stand = before;
    stand.area = {0, 0, shot.width - 1, shot.height - 1};
    stand.zoom = stand.zoom_target = shot.zoom;
    if (shot.corner) {
        stand.pose = {};
        stand.corner = std::array<double, 2>{
            static_cast<double>((*shot.corner)[0]), static_cast<double>((*shot.corner)[1])
        };
    }
    camera.take_stand(stand);
    const auto size = world_frame_size(stand.area);
    const auto part = shot.piece.value_or(PhotoPiece{0, 0, shot.width, shot.height, false});
    present::surface::Frame canvas(size.x, size.y);
    present::surface::Frame picture(part.width, part.height);
    photo.piece = shot.piece;
    const int32_t blur = std::exchange(photo.blur, shot.blur);
    bool drawn = false;
    {
        const PhotoFrame standing(state, canvas, {part.width, part.height});
        walk_battlefield(state);
        drawn = draw_battle_picture(
            battle, battle.drawn.value_or(oa::ui::engine_settings::Renderer::software), false
        );
        if (drawn)
            take_part(state.software->frame, picture, part.left, part.top);
    }
    photo.piece.reset();
    photo.blur = blur;
    if (drawn)
        drawn = read_whole_picture(*battle.ground, picture, rgb);
    battle.shown = battle.ground->shown = shown;
    photo.zoom_range = range;
    camera.take_stand(before);
    state.picture = card;
    // The card holds the photo now, not what the player sees.
    photo.seen.reset();
    return drawn;
}

bool read_battle_photo(LiveBattle& battle, std::vector<uint8_t>& rgb) {
    const auto& photo = *battle.state->photo;
    if (photo.pictures == 0 || !photo.shown || !battle.ground)
        return false;
    // A picture shown in its place says nothing of the card's.
    const auto shown = std::exchange(battle.ground->shown, *photo.shown);
    const bool read = read_whole_picture(*battle.ground, *photo.frame, rgb);
    battle.ground->shown = shown;
    return read;
}

void show_battle_photo(
    LiveBattle& battle, const std::vector<uint8_t>& rgb, present::surface::Frame& frame
) {
    constexpr std::size_t channels = 3;
    const auto width = static_cast<std::size_t>(frame.width());
    if (rgb.size() != width * static_cast<std::size_t>(frame.height()) * channels)
        return;
    const auto* from = rgb.data();
    for (int32_t y = 0; y < frame.height(); ++y) {
        auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        for (std::size_t x = 0; x < width; ++x, from += channels)
            row[x] = static_cast<uint16_t>(
                (from[0] >> 3U) << 10U | (from[1] >> 3U) << 5U | (from[2] >> 3U)
            );
    }
    auto shown = battle.shown.value_or(BattleShown{});
    shown.card_width = shown.card_height = 0;
    battle.shown = shown;
    if (battle.ground)
        battle.ground->shown = shown;
}

BattlePhotoFacts read_battle_photo_facts(const LiveBattle& battle) {
    const auto& state = *battle.state;
    const auto& game = state.game;
    const auto& camera = *state.camera;
    const auto stand = camera.stand();
    BattlePhotoFacts facts;
    facts.tick = game.sim_tick;
    facts.speed = state.speed.live;
    facts.map = state.selected.strings[1];
    facts.shared = state.room != nullptr;
    facts.recorded = state.recorded.has_value();
    facts.campaign = state.chapter.has_value();
    facts.paused = (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0;
    facts.on_card = battle.drawn == oa::ui::engine_settings::Renderer::full_3d;
    facts.turned = camera.turned();
    facts.turns = camera.turns();
    facts.width = stand.area.x2 - stand.area.x1 + 1;
    facts.height = stand.area.y2 - stand.area.y1 + 1;
    facts.map_width = static_cast<int32_t>(game.screen_div_x);
    facts.map_height = static_cast<int32_t>(game.screen_div_y);
    facts.view_x = static_cast<int32_t>(std::floor(stand.corner[0]));
    facts.view_z = static_cast<int32_t>(std::floor(stand.corner[1]));
    facts.zoom = stand.zoom;
    facts.zoom_aim = stand.zoom_target;
    if (state.photo)
        facts.zoom_range = state.photo->zoom_range;
    facts.angles = std::array<float, 2>{stand.pose.yaw_degrees, stand.pose.pitch_degrees};
    if (battle.ground) {
        facts.supersample = battle.ground->supersample;
        const auto& drawn = battle.ground->turned;
        if (facts.on_card && facts.turned && drawn.drawn && !drawn.from_above) {
            facts.keeps_depth = drawn.counts.keeps_depth;
            facts.card_blur = drawn.counts.photo_blur;
            facts.card_haze = drawn.counts.photo_haze;
        }
    }
    if (state.photo)
        for (int32_t slot = state.photo->first_message; slot != game.ring_write;
             slot = (slot + 1) % OA_KINGDOMS_MESSAGE_COUNT) {
            const int8_t seat = game.messages[slot].seat;
            if (seat >= 0 && seat < OA_KINGDOMS_PLAYER_COUNT)
                ++facts.chat_lines;
        }
    if (state.recorded)
        for (const auto& seat : state.recorded->watch().seats)
            facts.last_tick = std::max(facts.last_tick, seat.last_tick);
    for (int32_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const auto& player = game.players[seat];
        if (!player.occupied)
            continue;
        PhotoPlayer row;
        row.name.assign(player.name, strnlen(player.name, sizeof player.name));
        if (player.player_info == 0)
            continue;
        const auto& info = state.info[player.player_info - 1];
        if (info.side < OA_KINGDOMS_SIDE_SLOT_COUNT) {
            const auto& side = game.sides[info.side].name;
            row.side.assign(side, strnlen(side, sizeof side));
        }
        row.colour = info.colour;
        for (int32_t other = 0; other < OA_KINGDOMS_PLAYER_COUNT && !row.team; ++other)
            if (other != seat && game.players[other].occupied && player.allied[other] != 0 &&
                game.players[other].allied[seat] != 0)
                row.team = std::min(seat, other) + 1;
        facts.players.push_back(std::move(row));
    }
    return facts;
}

int32_t photo_ground_height(const LiveBattle& battle, int32_t x, int32_t z) {
    constexpr int32_t cell = 16;
    const auto& state = *battle.state;
    if (x < 0 || z < 0 || x >= static_cast<int32_t>(state.game.screen_div_x) ||
        z >= static_cast<int32_t>(state.game.screen_div_y))
        return -1;
    const auto at = [&](int32_t across, int32_t down) {
        return battle_height(state, {x + across, z + down});
    };
    const auto between = [](int32_t from, int32_t to, int32_t part) {
        return from + (to - from) * part / cell;
    };
    const int32_t top = between(at(0, 0), at(cell, 0), x % cell);
    const int32_t bottom = between(at(0, cell), at(cell, cell), x % cell);
    return between(top, bottom, z % cell);
}

bool photo_ground_black(const LiveBattle& battle, int32_t x, int32_t z) {
    constexpr int32_t cell = 32;
    // The shroud begins two of its cells above the map.
    constexpr int32_t rows_above = 2;
    const auto& state = *battle.state;
    const auto across = static_cast<std::size_t>(std::max(0, state.game.map_tiles_x / 2));
    if (x < 0 || z < 0 || static_cast<std::size_t>(x / cell) >= across)
        return false;
    const auto at = static_cast<std::size_t>(z / cell + rows_above) * across +
                    static_cast<std::size_t>(x / cell);
    return at < state.sight_words.size() &&
           (state.sight_words[at] & oa::sim::sight::seat_bit(state.game.periodic_seat)) == 0;
}

void tell_battle_player(LiveBattle& battle, const std::string& line) {
    leader_board_hooks(*battle.state).announce(battle.state.get(), line.c_str());
}

std::string step_battle_photo(
    LiveBattle& battle,
    oa::ui::engine_settings::Renderer drawn,
    bool fixed,
    present::surface::Frame& frame
) {
    namespace tick = sim::core::tick;
    auto& state = *battle.state;
    auto& photo = *state.photo;
    auto& game = state.game;
    // A battle left to run is walked by its own frame, as outside photo mode.
    const bool runs = !photo.held && (!fixed || (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) == 0);
    if (std::exchange(photo.was_held, photo.held) && !photo.held)
        drop_held_time(state);
    follow(state);
    if (photo.pan_x != 0 || photo.pan_z != 0)
        photo.followed = 0;
    state.camera->step_alone(photo.now_ns, photo.pan_x, photo.pan_z);
    if (photo.guard_camera)
        state.camera->take_stand(photo.guard);
    const present::core::PicturePoint size{photo.frame->width(), photo.frame->height()};
    {
        const PhotoFrame standing(state, *photo.canvas, size);
        if (photo.held) {
            play_ticks(state, std::exchange(photo.ticks, 0));
        } else if (runs && fixed) {
            if (advance_match(state, 1, tick::ReplayOutput::desktop) == 0 && plays_on(state))
                return "The battle clock stopped.";
        } else if (runs) {
            const tick::TickRecords records{&state.env, &state.walk, &state.queue, &state.sight};
            tick::InputHold input{};
            tick::sim_pump_frame(game, state.clock, state.speed, input, records, state.hooks);
        }
        if (!state.load_failure.empty())
            return stopped_battle(state);
        // From above, the panel hazes the picture and nothing blurs.
        const bool by_depth = state.camera->turned() && (photo.blur > 0 || photo.haze > 0);
        const PhotoScene::Seen now{
            state.camera->stand(),
            drawn,
            game.sim_tick,
            battle.ground->supersample,
            photo.selection,
            photo.health_bars,
            photo.between,
            photo.blur,
            photo.haze,
            by_depth ? photo.focus : std::nullopt
        };
        const auto& seen = photo.seen;
        const bool still =
            photo.shown && seen && same_place(seen->stand, now.stand) && seen->drawn == now.drawn &&
            seen->tick == now.tick && seen->supersample == now.supersample &&
            seen->selection == now.selection && seen->health_bars == now.health_bars &&
            seen->between == now.between && seen->blur == now.blur && seen->haze == now.haze &&
            seen->focus == now.focus;
        if (!still && !photo.covered) {
            if (!runs)
                walk_battlefield(state);
            if (draw_battle_picture(battle, drawn, battle.drawn != drawn)) {
                take_part(state.software->frame, *photo.frame, 0, 0);
                note_focus(state);
                photo.shown = std::make_unique<BattleShown>(*battle.shown);
                // A view the card could not draw was moved to one it can.
                photo.seen = now;
                photo.seen->stand = state.camera->stand();
                battle.drawn = drawn;
                ++photo.pictures;
            }
        }
    }
    if (!photo.shown)
        return {};
    frame = *photo.frame;
    battle.shown = *photo.shown;
    battle.ground->shown = battle.shown;
    return {};
}

} // namespace oa::kingdoms::app
