// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mutators on the skirmish setup, the campaign launch and the battle room's
// host: one of the room's own on and off buttons, drawn from the room's art
// (brain_seats_room.hpp), with the OA stamp, the word "Mutators" and its
// lamp, as 3.1c's on and off buttons light theirs: green while mutators are
// on, red while none is on, and blinking red while a player in the battle
// room lacks one. Its card names the mutators on, and its text for automation
// counts them. It touches none of the frames the room's picture paints: on
// the setups it is as large as Previous Menu and stands in the strip right of
// the title, left of the Enhanced Mode switch on the skirmish setup and at
// the top of Previous Menu's column on NEWGAME and Any Mission; in the battle
// room it has Select Map's edges and stands over it, between its frame and
// the player table's. Each place is worked out from the 3.1c gadgets on every
// window. In a room or a setup a mod lays out afresh, where that place meets
// a control, it takes the free place nearest. The button joins that screen's Tab
// order, where the room's own focus marker shows on it. Y opens the picker.
// In the battle room a launch that locks the host's options, or that bars
// mutators, draws the button grayed, and the line beside START that names a
// player who lacks a mutator is in the room's label font.

#include "brain_seats_room.hpp"
#include "oa_button_focus.hpp"
#include "oa_layer.hpp"
#include "room_part_screen.hpp"
#include "oa/app/mutators_memory/questions.hpp"
#include "oa/app/runtime.hpp"
#include "oa/app/shell/window_icon.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/present/game_text.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_multiplayer/get_map.hpp"
#include "oa/ui/frontend_multiplayer/mutator_room.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"
#include "oa/ui/frontend_state/oa_button_place.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/mutator_picker/model.hpp"
#include "oa/ui/oa_layer/picker_lists.hpp"
#include "oa/ui/frontend_renderer/room_parts.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/pad_controls.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

/// Reads the runtime fields the button's helpers need. The helpers are not
/// members; the screen and the start path are.
struct MutatorButtonAccess {
    static Screen screen(const Runtime& runtime) noexcept { return runtime.screen_; }

    static bool match_running(const Runtime& runtime) noexcept { return runtime.match_ != nullptr; }

    static const renderer::ScreenResources& resources(const Runtime& runtime) noexcept {
        return runtime.resources_;
    }

    static const oa::ui::kit::Fonts* screen_fonts(Runtime& runtime) {
        return runtime.oa_layer().screen_fonts();
    }

    static bool names_equal(std::string_view left, std::string_view right) {
        return Runtime::tdf_names_equal(left, right);
    }
};

namespace {

namespace picker = oa::ui::mutator_picker;
namespace place = oa::ui::frontend_state;
namespace mp = oa::ui::frontend_multiplayer;
namespace pad = oa::ui::pad_controls;
namespace kit = oa::ui::kit;
namespace gui = oa::ui::gui_layout;

namespace room = oa::ui::frontend_renderer;

constexpr std::string_view screen_name = "mutators-button";
constexpr std::string_view button_name = "mutators";
constexpr std::string_view reason_name = "mutators.waiting";
constexpr std::string_view word_caption = "Mutators";
constexpr std::string_view word_off = "Mutators · off";
constexpr std::string_view word_counted = "Mutators · {count} on";
constexpr kit::ControlId reason_id = 2;
/// The least gap above and below the button where it is centred in a space.
constexpr int32_t least_gap = 2;
/// The frame columns between the button and the Enhanced Mode switch on the
/// skirmish setup.
constexpr int32_t strip_gap = 16;
/// How far the battle room's picture paints its frames past the player rows
/// over the button and past Select Map under it, in frame pixels.
constexpr place::PaintedFrames room_frames{5, 8};
/// The frame rows kept clear between the battle room's button and those frames.
constexpr int32_t room_clear_rows = 4;
/// The fewest frame rows the battle room's button takes there: its word's.
constexpr int32_t room_least_rows = 14;
/// The gap More maps…'s rule leaves, where the button falls back to it.
constexpr int32_t anchor_gap = 4;
/// The waiting line beside START, at its widest, in points.
constexpr int32_t reason_line_width = 400;

/// Returns one of the button's words in the language shown.
///
/// @param english the words, in English
/// @return their translation, or the English
std::string shown(std::string_view english) {
    return std::string(oa::data::languages::interface_text(english));
}

/// Grows a rectangle by the focus ring's margin.
///
/// @param rect the rectangle
/// @param margin the margin, in points
/// @return the grown rectangle
kit::Rect outset(const kit::Rect& rect, int32_t margin) noexcept {
    return {rect.x - margin, rect.y - margin, rect.width + margin * 2, rect.height + margin * 2};
}

/// Tells whether Mutators shows over this screen.
///
/// @param runtime the runtime
/// @return true on the skirmish setup, NEWGAME and Any Mission, with no match and no dialog
bool button_shows(Runtime& runtime) {
    const Screen screen = MutatorButtonAccess::screen(runtime);
    if (screen != Screen::skirmish && screen != Screen::new_campaign &&
        screen != Screen::any_mission)
        return false;
    if (MutatorButtonAccess::match_running(runtime))
        return false;
    if (oa::ui::frontend_dialogs::dialog_count() != 0)
        return false;
    return MutatorButtonAccess::screen_fonts(runtime) != nullptr;
}

mutators_memory::Setup memory_setup(const Runtime& runtime) noexcept {
    const Screen screen = MutatorButtonAccess::screen(runtime);
    if (screen == Screen::new_campaign || screen == Screen::any_mission)
        return mutators_memory::Setup::campaign;
    return mutators_memory::Setup::skirmish;
}

picker::Setup picker_setup(const Runtime& runtime) noexcept {
    const Screen screen = MutatorButtonAccess::screen(runtime);
    if (screen == Screen::new_campaign || screen == Screen::any_mission)
        return picker::Setup::campaign;
    return picker::Setup::skirmish;
}

/// The button's word, "Mutators", in the language shown.
///
/// @return the word
std::string caption() {
    return shown(word_caption);
}

/// The button's text for automation for a set of a count, its word whole:
/// "Mutators · off", or "Mutators · 4 on".
///
/// @param count how many mutators the set holds
/// @return the text, in the language shown
std::string count_text(std::size_t count) {
    if (count == 0)
        return shown(word_off);
    std::string text = shown(word_counted);
    constexpr std::string_view place_holder = "{count}";
    if (const std::size_t at = text.find(place_holder); at != std::string::npos)
        text.replace(at, place_holder.size(), std::to_string(count));
    return text;
}

/// Where the button lies, and which records neighbour it.
struct Geometry : RoomButtonPlace {
    bool battle{};                     ///< the battle room's host block
    std::optional<kit::Rect> reason{}; ///< the waiting line beside START
    std::string reason_text{};         ///< that line's words
    std::string reason_name{};         ///< the mutator it names
};

/// Puts the button's frame pixels on a geometry, grows its bounds by the
/// room's focus marker round them, and finishes it.
///
/// @param laid the geometry, its button and bounds placed
/// @param placed_on what the screen is placed on
/// @param card the open card's look; null while it is closed
/// @param fonts the fonts the card is measured in
void add_frame(
    Geometry& laid,
    const LayerView& placed_on,
    const kit::HoverCardLook* card,
    const kit::Fonts& fonts
) {
    laid.frame = points_rect_frame(placed_on, laid.button);
    laid.bounds = unite(laid.bounds, frame_rect_points(placed_on, focus_marked(laid.frame)));
    laid.finish(card, fonts, placed_on);
}

/// The width a button needs for the OA stamp, its word and its lamps, where
/// it falls back to More maps…'s rule and is not sized by a gadget: the
/// width the room's on and off button needs for the word in the room's
/// caption font (room_switch_width), and at least the width the OA badge
/// and the word take in the layer's font.
///
/// @param fonts the fonts
/// @param art the art the button is drawn with
/// @param placed_on what the screen is placed on
/// @param height the button's height
/// @param words the word it shows
/// @return the width, in points
int32_t natural_width(
    const kit::Fonts& fonts,
    const room::RoomArt& art,
    const LayerView& placed_on,
    int32_t height,
    std::string_view words
) {
    const int32_t pad = std::max(height / 5, int32_t{2});
    const int32_t side = height - 2 * pad;
    const int32_t layer_width =
        pad + side + pad + kit::text_width(fonts, kit::FontRole::small, words) + pad;
    const int32_t frame_width =
        room::room_switch_width(art, room::room_text(words), stamped_look({}).inset_left);
    return std::max(layer_width, frame_to_points(placed_on, {0, 0, frame_width, 1}).width);
}

/// The name a player record shows, within its field.
///
/// @param name the field
/// @param bytes how many bytes the field holds
/// @return the name
std::string name_of(const char* name, std::size_t bytes) {
    if (name == nullptr || bytes == 0)
        return {};
    return std::string(name, ::strnlen(name, bytes));
}

/// Tells whether the host's Mutators shows over the battle room.
///
/// @param runtime the runtime
/// @return true while the host's battle room is the screen in front
bool room_host_shows(Runtime& runtime) {
    if (MutatorButtonAccess::screen_fonts(runtime) == nullptr)
        return false;
    mp::BattleRoomMap map;
    if (!mp::multiplayer_battle_room_map(&map))
        return false;
    return !map.joiner;
}

/// The first seated player who lacks a mutator, while START waits on mutators.
///
/// @param runtime the runtime
/// @return that player and mutator, or nothing
std::optional<mp::PlayerLack> first_room_lack(Runtime& runtime) {
    const auto held = runtime.room_mutators();
    std::vector<std::string> names;
    names.reserve(held.size());
    for (const oa::data::mutators::ResolvedMutator& one : held)
        names.push_back(one.manifest.name.empty() ? one.manifest.id : one.manifest.name);
    if (names.empty())
        return std::nullopt;
    mp::Lobby& lobby = mp::multiplayer_lobby();
    if (lobby.game == nullptr || !mp::lobby_hosts(lobby))
        return std::nullopt;
    if (mp::lobby_mutators_block(lobby).hold == mp::MutatorsHold::none)
        return std::nullopt;
    const std::size_t count = std::min(names.size(), std::size_t{32});
    for (int32_t slot = 0; slot < mp::kSlotCount; ++slot) {
        const Player& player = mp::slot_player(lobby, slot);
        if (!mp::slot_active(player))
            continue;
        for (std::size_t position = 0; position < count; ++position) {
            const auto have = mp::lobby_mutator_have(lobby, slot, static_cast<uint8_t>(position));
            if (have != mp::MutatorHave::missing && have != mp::MutatorHave::other_release)
                continue;
            mp::PlayerLack lack;
            lack.player = name_of(player.name, sizeof player.name);
            lack.name = names[position];
            return lack;
        }
    }
    return std::nullopt;
}

/// Places Mutators in the strip right of a setup's title, over every part
/// the setup's picture frames, as large as a button of the setup: at the
/// head of the button's column on the campaign screens, and left of the
/// Enhanced Mode switch, which heads that column, on the skirmish setup.
///
/// @param model the button it is as large as, in frame pixels
/// @param campaign true on NEWGAME and Any Mission
/// @param gadgets every gadget, in frame pixels
/// @param picture the frame's size
/// @return the button, in frame pixels; nothing where a gadget, as in a
///     setup a mod lays out afresh, stands in the strip
std::optional<kit::Rect> place_in_title_strip(
    const kit::Rect& model,
    bool campaign,
    const std::vector<kit::Rect>& gadgets,
    const oa::ui::display_layout::Point& picture
) {
    const int32_t left = campaign ? model.x : model.x - strip_gap - model.width;
    const kit::Rect strip{
        left - room_focus_margin,
        setup_label_row,
        model.x + model.width + room_focus_margin - (left - room_focus_margin),
        setup_button_row + model.height + room_focus_margin - setup_label_row
    };
    if (strip.x < 0 || strip.x + strip.width > picture.x || strip.y + strip.height > picture.y)
        return std::nullopt;
    const bool taken = std::any_of(gadgets.begin(), gadgets.end(), [&](const kit::Rect& gadget) {
        const kit::Rect shared = kit::intersect(strip, gadget);
        return shared.width > 0 && shared.height > 0;
    });
    if (taken)
        return std::nullopt;
    return kit::Rect{left, setup_button_row, model.width, model.height};
}

/// Places the host's block above Select Map.
///
/// @param runtime the runtime
/// @param placed_on what the screen is placed on
/// @param card the open card's look; null while it is closed
/// @param art the battle room's art, which the button is drawn with
/// @return the place; not ok when the room or MAP is absent
Geometry battle_geometry(
    Runtime& runtime,
    const LayerView& placed_on,
    const kit::HoverCardLook* card,
    const room::RoomArt& art
) {
    Geometry laid;
    laid.battle = true;
    const kit::Fonts* fonts = MutatorButtonAccess::screen_fonts(runtime);
    if (fonts == nullptr || placed_on.picture_size.x <= 0 || !room_host_shows(runtime))
        return laid;
    const std::vector<mp::BattleRoomControl> controls = mp::multiplayer_battle_room_controls();
    std::vector<place::PlaceRect> others;
    std::vector<place::PlaceRect> other_frames;
    std::vector<place::PlaceRect> reason_others;
    place::PlaceRect anchor{};
    place::PlaceRect anchor_frame{};
    place::PlaceRect start_rect{};
    bool found = false;
    bool have_start = false;
    others.reserve(controls.size());
    other_frames.reserve(controls.size());
    for (const mp::BattleRoomControl& control : controls) {
        const kit::Rect frame{control.x, control.y, control.width, control.height};
        const kit::Rect points = frame_to_points(placed_on, frame);
        if (points.width <= 0 || points.height <= 0)
            continue;
        laid.gadgets.push_back(as_place(points));
        const bool map = MutatorButtonAccess::names_equal(control.name, "MAP");
        const bool start = MutatorButtonAccess::names_equal(control.name, "START");
        if (map && !found) {
            anchor = as_place(points);
            anchor_frame = as_place(frame);
            laid.over = control.index;
            found = true;
        } else {
            others.push_back(as_place(points));
            other_frames.push_back(as_place(frame));
        }
        if (start && !have_start) {
            start_rect = as_place(points);
            have_start = true;
        } else {
            reason_others.push_back(as_place(points));
        }
        if (control.focus_place >= 0) {
            FocusRecord record;
            record.index = control.index;
            record.at = as_place(points);
            record.frame_x = control.x;
            record.frame_y = control.y;
            record.focus_place = control.focus_place;
            laid.focusable.push_back(record);
        }
    }
    if (!found)
        return laid;
    const kit::Metrics& metrics = kit::compact_metrics;
    const kit::Rect room_frame{0, 0, placed_on.picture_size.x, placed_on.picture_size.y};
    const kit::Rect room = frame_to_points(placed_on, room_frame);
    // Left of the Enhanced Mode switch, right of the title. In a room a mod
    // lays out afresh, over Select Map, its edges Select Map's, clear of the
    // frames the room's picture paints, and where that strip does not hold
    // it, More maps…'s rule at the button's own size.
    const std::optional<RoomMutatorsPlace> found_place =
        room_mutators_place(anchor_frame, other_frames, as_place(room_frame));
    if (found_place) {
        laid.button = frame_to_points(placed_on, as_kit(found_place->at));
    } else {
        place::BlockSizes sizes{
            natural_width(*fonts, art, placed_on, metrics.button_height, caption()),
            metrics.button_height,
            metrics.small_line,
            0,
            0,
            anchor_gap,
            0,
            0
        };
        laid.button = as_kit(mp::place_over_anchor(anchor, others, as_place(room), sizes).button);
    }
    // Where that place still meets a control, Select Map among them, or
    // leaves the room, as when a mod's room leaves no place round Select Map
    // that holds the button, the free place nearest it. A place that meets
    // nothing is kept as it is.
    std::vector<place::PlaceRect> every_control = others;
    every_control.push_back(anchor);
    if (const std::optional<place::PlaceRect> nearest =
            place::place_nearest_free(as_place(laid.button), every_control, as_place(room), 0))
        laid.button = as_kit(*nearest);
    laid.bounds = outset(laid.button, metrics.focus_inset);
    // The button goes with Select Map, so Tab reads it just after Select
    // Map and before what follows Select Map in the room's order. Where Select
    // Map takes no Tab, the record before the button's place does.
    laid.before = record_before(laid.focusable, as_place(laid.button));
    for (const FocusRecord& record : laid.focusable) {
        if (record.index == laid.over)
            laid.before = record.index;
    }
    const RoomOrder order = battle_room_order(laid.focusable, laid.before);
    laid.after = order.after;
    laid.first = order.first;
    laid.last = order.last;
    // Up from Select Map and Down from the record over it reach the button
    // only where it stands over Select Map.
    if (found_place && found_place->in_strip)
        laid.over = -1;
    else
        laid.under = column_below(laid.focusable, anchor_frame.x, as_place(laid.button));
    if (have_start) {
        if (const std::optional<mp::PlayerLack> lack = first_room_lack(runtime)) {
            const place::PlaceRect box =
                mp::reason_box(start_rect, reason_others, metrics.small_line, reason_line_width);
            if (box.width > 0 && box.height > 0) {
                laid.reason = as_kit(box);
                laid.reason_text = mp::start_reason(*lack);
                laid.reason_name = lack->name;
                laid.bounds = unite(laid.bounds, *laid.reason);
            }
        }
    }
    mp::Lobby& lobby = mp::multiplayer_lobby();
    laid.locked = lobby.game != nullptr &&
                  mp::mutators_bar_locks_picker(
                      mp::lobby_options_locked(lobby), mp::lobby_mutators_barred(lobby) ? 1u : 0u
                  );
    add_frame(laid, placed_on, card, *fonts);
    return laid;
}

/// Places a button at the head of an anchor's column: as large as the
/// gadget under the anchor, its left edge, and over the anchor's label (a
/// rectangle just over the anchor, nearer it than that gadget is tall),
/// centred down the space between the last rectangle over the label and
/// the label.
///
/// @param anchor the gadget whose column it heads
/// @param others every other rectangle, the gadget under the anchor and the label among them
/// @param room the frame the button must stay inside
/// @return the button, or nothing when no gadget is under the anchor, or the
///     space does not hold the button with the gap, or it meets a rectangle
///     or leaves the room
std::optional<place::PlaceRect> place_at_column_head(
    const place::PlaceRect& anchor,
    std::span<const place::PlaceRect> others,
    const place::PlaceRect& room
) {
    const std::optional<place::PlaceRect> model = place::next_below(anchor, others);
    if (!model)
        return std::nullopt;
    int32_t head = anchor.y;
    for (const place::PlaceRect& other : others) {
        const bool shares = other.x < anchor.x + anchor.width && anchor.x < other.x + other.width;
        const int32_t bottom = other.y + other.height;
        if (shares && other.width > 0 && other.height > 0 && bottom <= anchor.y &&
            anchor.y - bottom < model->height)
            head = std::min(head, other.y);
    }
    return place::place_over(
        {model->x, head, model->width, model->height}, others, room, least_gap
    );
}

/// Places the button on the screen in front: the battle room host's block,
/// or the button on the skirmish setup, NEWGAME or Any Mission.
///
/// @param runtime the runtime
/// @param placed_on what the screen is placed on
/// @param art the art the button is drawn with
/// @param card the open card's look; null while it is closed
/// @return the place; not ok when the button does not show
Geometry geometry_of(
    Runtime& runtime,
    const LayerView& placed_on,
    const room::RoomArt& art,
    const kit::HoverCardLook* card = nullptr
) {
    if (room_host_shows(runtime))
        return battle_geometry(runtime, placed_on, card, art);
    Geometry laid;
    const kit::Fonts* fonts = MutatorButtonAccess::screen_fonts(runtime);
    if (fonts == nullptr || !button_shows(runtime))
        return laid;
    const auto& gadgets = MutatorButtonAccess::resources(runtime).layout.gadgets;
    if (gadgets.size() < 2 || placed_on.picture_size.x <= 0)
        return laid;
    const auto origin = runtime.panel_origin();
    std::vector<place::PlaceRect> others;
    std::vector<place::PlaceRect> everything;
    place::PlaceRect anchor{};
    bool found = false;
    int32_t anchor_frame_x = 0;
    std::optional<place::PlaceRect> arm;
    std::optional<place::PlaceRect> core;
    std::vector<kit::Rect> frames;
    std::optional<kit::Rect> previous_menu;
    const Screen screen = MutatorButtonAccess::screen(runtime);
    const bool campaign = screen == Screen::new_campaign || screen == Screen::any_mission;
    others.reserve(gadgets.size());
    everything.reserve(gadgets.size());
    for (std::size_t index = 1; index < gadgets.size(); ++index) {
        const gui::CommonFields& common = gadgets[index].common;
        if (common.width <= 0 || common.height <= 0)
            continue;
        const kit::Rect frame{
            static_cast<int32_t>(origin.x) + common.x,
            static_cast<int32_t>(origin.y) + common.y,
            static_cast<int32_t>(common.width),
            static_cast<int32_t>(common.height)
        };
        const kit::Rect points = frame_to_points(placed_on, frame);
        if (points.width <= 0 || points.height <= 0)
            continue;
        laid.gadgets.push_back(as_place(points));
        everything.push_back(as_place(points));
        frames.push_back(frame);
        if (!previous_menu && MutatorButtonAccess::names_equal(common.name, "PrevMenu"))
            previous_menu = frame;
        if (campaign && !arm && MutatorButtonAccess::names_equal(common.name, "Arm"))
            arm = as_place(points);
        if (campaign && !core && MutatorButtonAccess::names_equal(common.name, "Core"))
            core = as_place(points);
        if (!found && MutatorButtonAccess::names_equal(common.name, "Difficulty")) {
            anchor = as_place(points);
            anchor_frame_x = frame.x;
            laid.over = static_cast<int32_t>(index);
            found = true;
        } else {
            others.push_back(as_place(points));
        }
        if (takes_focus(gadgets[index])) {
            FocusRecord record;
            record.index = static_cast<int32_t>(index);
            record.at = as_place(points);
            record.frame_x = frame.x;
            record.frame_y = frame.y;
            laid.focusable.push_back(record);
        }
    }
    if (!found)
        return laid;
    const kit::Metrics& metrics = kit::compact_metrics;
    const kit::Rect room_frame{0, 0, placed_on.picture_size.x, placed_on.picture_size.y};
    const kit::Rect room = frame_to_points(placed_on, room_frame);
    // As large as Previous Menu in the strip right of the title, clear of
    // every frame the setup's picture paints. Where a mod's setup has a
    // gadget there: on NEWGAME and Any Mission at the head of Difficulty's
    // column, over Set Difficulty; the place between Difficulty and Previous
    // Menu is the campaign's computer player's. Where that meets a gadget, as
    // large as the SELECT SIDE middle of the Arm | Core bar, under it. The
    // skirmish setup, or when neither is clear: as large as the gadget under
    // Difficulty, in Difficulty's column between them. When none is clear,
    // More maps…'s rule at the button's own size.
    std::optional<place::PlaceRect> chosen;
    if (previous_menu) {
        if (const std::optional<kit::Rect> strip =
                place_in_title_strip(*previous_menu, campaign, frames, placed_on.picture_size))
            chosen = as_place(frame_to_points(placed_on, *strip));
    }
    const bool in_strip = chosen.has_value();
    if (!chosen && campaign)
        chosen = place_at_column_head(anchor, others, as_place(room));
    if (!chosen && arm && core) {
        const bool arm_left = arm->x <= core->x;
        chosen = place::place_under_middle(
            arm_left ? *arm : *core, arm_left ? *core : *arm, everything, as_place(room)
        );
    }
    if (!chosen)
        chosen = place::place_in_column(anchor, others, as_place(room), least_gap);
    if (!chosen) {
        place::BlockSizes sizes{
            natural_width(*fonts, art, placed_on, metrics.button_height, caption()),
            metrics.button_height,
            metrics.small_line,
            0,
            0,
            anchor_gap,
            0,
            0
        };
        chosen = place::place_block(anchor, others, as_place(room), sizes).button;
    }
    laid.button = as_kit(*chosen);
    laid.bounds = outset(laid.button, metrics.focus_inset);
    add_frame(laid, placed_on, card, *fonts);
    laid.before = record_before(laid.focusable, *chosen);
    laid.after = record_after(laid.focusable, *chosen);
    // Tab's neighbours are named, so the button is read where the screen is:
    // after Difficulty and before Start on a campaign, and after Select Map
    // and before Start on the skirmish setup. The battle room keeps the
    // geometric neighbours. A missing name keeps the one geometry found.
    const auto named_focus = [&](std::string_view want) -> int32_t {
        for (const FocusRecord& record : laid.focusable) {
            if (record.index <= 0 || static_cast<std::size_t>(record.index) >= gadgets.size())
                continue;
            if (MutatorButtonAccess::names_equal(
                    gadgets[static_cast<std::size_t>(record.index)].common.name, want
                ))
                return record.index;
        }
        return 0;
    };
    if (campaign) {
        if (const int32_t difficulty = named_focus("Difficulty"); difficulty > 0)
            laid.before = difficulty;
        if (const int32_t start = named_focus("Start"); start > 0)
            laid.after = start;
    } else {
        if (const int32_t select_map = named_focus("SelectMap"); select_map > 0)
            laid.before = select_map;
        if (const int32_t start = named_focus("Start"); start > 0)
            laid.after = start;
    }
    laid.first = first_record(laid.focusable);
    laid.last = last_record(laid.focusable);
    // Down from Difficulty and Up from the record under it reach the button
    // only where it stands between them.
    if (in_strip)
        laid.over = -1;
    else
        laid.under = column_below(laid.focusable, anchor_frame_x, *chosen);
    return laid;
}

} // namespace

std::optional<RoomMutatorsPlace> room_mutators_place(
    const place::PlaceRect& select_map,
    std::span<const place::PlaceRect> others,
    const place::PlaceRect& picture
) {
    const auto taken = [&](const room::SourceRect& part) {
        const auto shares = [&](const place::PlaceRect& other) {
            return meets(part, as_kit(other));
        };
        return shares(select_map) || std::any_of(others.begin(), others.end(), shares);
    };
    const room::SourceRect& strip = room_strip_mutators;
    if (!taken(strip) && !taken(room_strip_switch) && !taken(room_strip_label))
        return RoomMutatorsPlace{as_place(strip), true};
    if (const std::optional<place::PlaceRect> over =
            room_over_map_place(select_map, others, picture))
        return RoomMutatorsPlace{*over, false};
    return std::nullopt;
}

std::optional<place::PlaceRect> room_over_map_place(
    const place::PlaceRect& select_map,
    std::span<const place::PlaceRect> others,
    const place::PlaceRect& picture
) {
    return place::place_between_frames(
        select_map, others, picture, room_frames, room_clear_rows, room_least_rows
    );
}

const room::RgbaPicture& room_stamp_icon() {
    static const WindowIcon kept = [] {
        WindowIcon decoded;
        std::string error;
        if (!decode_window_icon(window_icon_png(), decoded, error))
            return WindowIcon{};
        return visible_part(decoded);
    }();
    static const room::RgbaPicture picture{kept.width, kept.height, kept.pixels};
    return picture;
}

int32_t mutators_switch_width(const room::RoomArt& art) {
    return room::room_switch_width(art, room::room_text(caption()), stamped_look({}).inset_left);
}

void draw_mutators_switch(
    room::RoomCanvas& parts,
    const room::RoomArt& art,
    const room::SourceRect& frame,
    room::RoomLamp lamp,
    room::ButtonCondition condition,
    bool focused
) {
    const std::string bytes = room::room_text(caption());
    room::RoomButtonLook look = stamped_look(frame);
    look.caption = bytes;
    look.condition = condition;
    const bool stamped =
        room::keep_room_stamp(art, look, room::room_switch_caption_width(art, look));
    room::draw_room_switch(parts, art, look, lamp);
    if (stamped)
        room::draw_room_stamp(parts, art, room::room_stamp_rect(frame), room_stamp_icon());
    if (focused)
        room::draw_room_focus(parts, art, frame);
}

room::RoomLamp mutators_lamp_seen(
    Runtime& runtime,
    const LayerView& seen,
    const kit::Rect& button,
    bool battle,
    const room::Surface& picture
) {
    const int32_t percent = std::max(seen.scale_percent, int32_t{100});
    const kit::Point first = frame_point(seen, kit::to_points({button.x, button.y}, percent));
    const kit::Point last = frame_point(
        seen, kit::to_points({button.x + button.width - 1, button.y + button.height - 1}, percent)
    );
    const room::SourceRect frame{first.x, first.y, last.x - first.x + 1, last.y - first.y + 1};
    const std::optional<room::ScreenResources> loaded =
        battle ? BrainSeatsAccess::load_art(runtime, battle_room_art_names()) : std::nullopt;
    room::RoomArt art;
    if (!battle)
        art = BrainSeatsAccess::screen_art(runtime);
    else if (loaded)
        art = {&*loaded, room::room_palette(*loaded)};
    const room::RoomLampParts parts = room::room_lamp_parts(art, frame);
    const kit::Rect lamp = kit::to_canvas(frame_rect_points(seen, parts.lamp), percent);
    // The lamps' edges are rounded outward: a pixel in from each is the lamps'.
    return room::room_lamp_seen(
        picture.rgb,
        static_cast<int32_t>(picture.width),
        {lamp.x + 1, lamp.y + 1, lamp.width - 2, lamp.height - 2}
    );
}

namespace {

/// The button's word as draw_mutators_switch draws it, in UTF-8: whole
/// where it fits, else cut and ended with "…".
///
/// @param art the room's art
/// @param frame the button, in frame pixels
/// @return the word
std::string caption_shown(const room::RoomArt& art, const room::SourceRect& frame) {
    const std::string words = caption();
    const std::string bytes = room::room_text(words);
    room::RoomButtonLook look = stamped_look(frame);
    look.caption = bytes;
    std::ignore = room::keep_room_stamp(art, look, room::room_switch_caption_width(art, look));
    const std::string drawn =
        room::room_caption_shown(art, bytes, room::room_switch_caption_width(art, look), true);
    if (drawn.empty() || drawn == bytes)
        return words;
    std::string text = oa::present::decode_game_text(drawn, oa::present::game_text_settings().utf8);
    constexpr std::string_view cut = "...";
    if (text.size() >= cut.size() && text.compare(text.size() - cut.size(), cut.size(), cut) == 0)
        text.replace(text.size() - cut.size(), cut.size(), "\u2026");
    return text;
}

} // namespace

std::string mutators_automation_text(
    const room::RoomArt& art, const room::SourceRect& frame, std::size_t count
) {
    std::string text = count_text(count);
    const std::string word = caption();
    const std::string drawn = caption_shown(art, frame);
    if (drawn != word && text.compare(0, word.size(), word) == 0)
        text.replace(0, word.size(), drawn);
    return text;
}

/// Mutators as a screen of the OA layer (RoomButtonScreen), on the setups and
/// the host's battle room. It takes Y too. Up and Down on NEWGAME and Any
/// Mission go on to the lists.
struct Runtime::MutatorButtonScreen final : RoomButtonScreen {
    /// Makes the button.
    ///
    /// @param runtime the runtime
    explicit MutatorButtonScreen(Runtime& runtime)
        : RoomButtonScreen(runtime, RoomButtonUse::opens_window) {
        runtime_.mutator_button_screen_ = this;
    }

    /// Clears the runtime's pointer when it still names this button.
    ~MutatorButtonScreen() override {
        if (runtime_.mutator_button_screen_ == this)
            runtime_.mutator_button_screen_ = nullptr;
    }

    /// Tells whether the button holds the keyboard focus.
    ///
    /// @return true while it does
    [[nodiscard]] bool holds_focus() const noexcept { return focused_; }

    /// Where the host's button stands in the battle room, in the room's
    /// frame pixels.
    ///
    /// @return the button; nothing while it does not show in the battle room
    [[nodiscard]] std::optional<room::SourceRect> room_frame() const {
        const Geometry laid = laid_out(view_);
        if (!laid.ok || !laid.battle)
            return std::nullopt;
        return laid.frame;
    }

    /// Clears the button's focus and leaves the screen's focus where it is.
    void release_for_tab() {
        if (focused_ || focus_ring_)
            drop_focus();
    }

    /// Puts the keyboard focus on the button and shows its ring.
    void take_for_tab() { std::ignore = take_focus(); }

    /// Returns "mutators-button".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return screen_name; }

    /// Draws the button in the room's art, with the OA stamp, its lamp and,
    /// while it holds the focus, the room's focus marker; and the waiting
    /// line beside START in the room's label font.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override {
        const Geometry laid = laid_out(view_);
        if (!laid.ok)
            return;
        const room::RoomArt art = room_art(laid.battle);
        const room::Surface& frame = BrainSeatsAccess::frame(runtime_);
        room::RoomCanvas parts = room::room_canvas(focus_marked(laid.frame), &frame);
        room::ButtonCondition condition = room::ButtonCondition::normal;
        if (laid.locked)
            condition = room::ButtonCondition::disabled;
        else if (pressed_ && hovered_)
            condition = room::ButtonCondition::pressed;
        draw_mutators_switch(parts, art, laid.frame, lamp_shown(laid), condition, focus_ring_);
        paint_room_parts(canvas, view_, laid.bounds, parts);
        if (laid.reason) {
            const room::SourceRect line = points_rect_frame(view_, *laid.reason);
            const std::string fitted = room::fit_room_name(
                art, room::RoomFont::label, laid.reason_text, laid.reason_name, line.width
            );
            draw_waiting_line(canvas, view_, laid.bounds, art, frame, line, fitted);
        }
        laid.card.draw(canvas, laid.bounds);
    }

    /// Takes Y, and the focus keys, on the same terms as the keyboard.
    ///
    /// @param action the gamepad action
    /// @return none or redraw when the button takes it; pass otherwise
    LayerAnswer pad_action(pad::Action action) override {
        if (action == pad::Action::library_search) {
            const Geometry laid = laid_out(view_);
            if (!laid.ok)
                return LayerAnswer::pass;
            if (!laid.locked)
                open_picker();
            return LayerAnswer::none;
        }
        return RoomPartScreen::pad_action(action);
    }

    /// Returns the button and the waiting line beside START, for
    /// automation and the pointer.
    ///
    /// The button's automation name is mutators, which the endpoint lists as
    /// oa.mutators, and its text counts the set chosen: "Mutators · off", or
    /// "Mutators · 4 on" (mutators_automation_text); it is checked while its
    /// lamp is lit green, not while it is red or blinks. The waiting line is
    /// mutators.waiting, a label. The open card's lines are
    /// battleroom.tip.line.<n>. Tab's order holds the button.
    ///
    /// @return the display list
    [[nodiscard]] kit::DisplayList display_list() const override {
        kit::DisplayList list;
        const Geometry laid = laid_out(view_);
        if (!laid.ok)
            return list;
        kit::Control control;
        control.id = button_id;
        control.rect = local_of(laid.button, laid.bounds);
        control.enabled = !laid.locked;
        control.name = std::string(button_name);
        control.kind = kit::ControlKind::button;
        control.text = mutators_automation_text(room_art(laid.battle), laid.frame, chosen_count());
        control.checked = lamp(laid) == room::RoomLamp::green;
        list.controls.push_back(std::move(control));
        list.tab_order.push_back(button_id);
        if (laid.reason)
            add_words_area(
                list,
                reason_id,
                local_of(*laid.reason, laid.bounds),
                reason_name,
                shown_reason(laid)
            );
        laid.card.add_controls(list, laid.bounds);
        return list;
    }

    /// Follows the button as RoomButtonScreen does. Once it has a place, it is
    /// focused with the marker hidden, unless the screen under it already has
    /// the focus. That focus is not taken, and a later clear stays cleared.
    ///
    /// @return close when it should leave; otherwise none
    LayerAnswer tick() override {
        const LayerAnswer answer = RoomButtonScreen::tick();
        if (answer == LayerAnswer::close || opened_focus_ || !laid_out(view_).ok)
            return answer;
        opened_focus_ = true;
        if (focused_ || room_has_focus())
            return answer;
        focused_ = true;
        focus_ring_ = runtime_.oa_layer().always_show_focus();
        if (focus_ring_)
            ++revision_;
        return answer;
    }

  private:

    /// Opens the picker.
    void press() override { open_picker(); }

    /// Tells whether the setup is gone, a match has started, or a dialog is up.
    [[nodiscard]] bool room_gone() const override {
        return !button_shows(runtime_) && !room_host_shows(runtime_);
    }

    /// Returns the focus of the screen under the button.
    [[nodiscard]] int32_t room_focus() const override {
        return room_host_shows(runtime_) ? mp::multiplayer_battle_room_focus()
                                         : runtime_.frontend_focus();
    }

    /// Tells whether the focus of the screen under the button is on a record.
    [[nodiscard]] bool room_has_focus() const override {
        return room_host_shows(runtime_) ? mp::multiplayer_battle_room_focus() > 0
                                         : runtime_.frontend_focus() >= 0;
    }

    /// Moves the focus of the screen under the button.
    void set_room_focus(int32_t index) override {
        if (room_host_shows(runtime_))
            mp::multiplayer_set_battle_room_focus(index);
        else
            runtime_.set_frontend_focus(index);
    }

    /// Returns a text that changes with the words, the lamp and the place:
    /// each turn of a blinking lamp is a new picture, and a steady lamp asks
    /// for none.
    [[nodiscard]] std::string seal() const override {
        const Geometry laid = laid_out(view_);
        std::string now = count_text(chosen_count()) + '/';
        now += std::to_string(static_cast<int32_t>(lamp_shown(laid)));
        now += laid.locked ? "l" : "-";
        now += laid.reason_text;
        for (const int32_t edge : {laid.frame.x, laid.frame.y, laid.frame.width, laid.frame.height})
            now += std::to_string(edge) + ',';
        return now;
    }

    /// Places the button (laid_out).
    [[nodiscard]] RoomButtonPlace place_on(const LayerView& placed_on) const override {
        return laid_out(placed_on);
    }

    /// Tells whether the campaign's lists take Up and Down.
    ///
    /// @return true on NEWGAME and Any Mission
    [[nodiscard]] bool campaign() const noexcept {
        return runtime_.screen_ == Screen::new_campaign || runtime_.screen_ == Screen::any_mission;
    }

    /// Answers one key as RoomButtonScreen does. On NEWGAME and Any Mission
    /// Up and Down stay with the lists, and Left and Right do nothing on the
    /// button.
    ///
    /// @param pressed the key
    /// @return none or redraw when the button takes it; pass otherwise
    LayerAnswer answer_key(kit::Key pressed) override {
        const bool across = pressed == kit::Key::left || pressed == kit::Key::right;
        if (!campaign() || (!across && pressed != kit::Key::up && pressed != kit::Key::down))
            return RoomButtonScreen::answer_key(pressed);
        return across && focused_ && focus_ring_ && laid_out(view_).ok ? LayerAnswer::none
                                                                       : LayerAnswer::pass;
    }

    /// The set the setup that is showing will start with.
    ///
    /// @return the campaign's set on NEWGAME and Any Mission, otherwise the skirmish's
    [[nodiscard]] const std::vector<picker::Chosen>& chosen_set() const {
        return runtime_.setup_mutators();
    }

    /// Opens the battle room's picker on the room's list, or the remembered
    /// multiplayer set. USE THESE hands the set to the room. CANCEL changes nothing.
    void open_room_picker() {
        mp::Lobby& lobby = mp::multiplayer_lobby();
        if (lobby.game != nullptr &&
            mp::mutators_bar_locks_picker(
                mp::lobby_options_locked(lobby), mp::lobby_mutators_barred(lobby) ? 1u : 0u
            ))
            return;
        open_on(picker::Setup::multiplayer, mutators_memory::Setup::multiplayer);
    }

    /// Opens the picker on the setup's chosen set, or on the set it remembered.
    void open_picker() {
        if (room_host_shows(runtime_)) {
            open_room_picker();
            return;
        }
        open_on(picker_setup(runtime_), memory_setup(runtime_));
    }

    /// Opens the picker on the set the setup that shows will start with, or
    /// on the set that setup remembered while it has none. USE THESE hands
    /// the set to the setup. CANCEL changes nothing.
    ///
    /// @param which the setup the picker is told
    /// @param memory the setup whose remembered set an empty one opens on
    void open_on(picker::Setup which, mutators_memory::Setup memory) {
        std::vector<picker::Chosen> chosen = runtime_.setup_chosen_mutators();
        MutatorPickerRequest request;
        request.setup = which;
        if (!chosen.empty()) {
            request.set = std::move(chosen);
            request.remembered = false;
        } else if (
            const std::optional<oa::data::mutators::Loadout> remembered =
                runtime_.remembered_mutators(memory)
        ) {
            request.set = mutators_memory::chosen_from_loadout(*remembered);
            request.remembered = !request.set.empty();
        }
        Runtime* runtime = &runtime_;
        request.used = [runtime](std::vector<picker::Chosen> set) {
            runtime->set_setup_mutators(std::move(set));
        };
        request.cancelled = [] {};
        runtime_.open_mutator_picker(std::move(request));
    }

    /// How many mutators the button counts: the room's list in the battle
    /// room, otherwise the set the setup that is showing will start with.
    ///
    /// @return the count
    [[nodiscard]] std::size_t chosen_count() const {
        if (room_host_shows(runtime_)) {
            mp::Lobby& lobby = mp::multiplayer_lobby();
            // A locked room still shows the mutators it plays. Only a launch
            // that bars them hides the count.
            if (lobby.game != nullptr && mp::lobby_mutators_barred(lobby))
                return 0;
            return runtime_.room_mutators().size();
        }
        return chosen_set().size();
    }

    /// The geometry for a view, the card placed while it is open.
    ///
    /// @param placed_on what the screen is placed on
    /// @return the geometry
    [[nodiscard]] Geometry laid_out(const LayerView& placed_on) const {
        const room::RoomArt art = room_art(room_host_shows(runtime_));
        if (!card_open())
            return geometry_of(runtime_, placed_on, art);
        const std::vector<MutatorsCardItem> items = card_items();
        const kit::HoverCardLook look = mutators_card(items, true);
        return geometry_of(runtime_, placed_on, art, &look);
    }

    /// The mutators the card names, in the order they apply: the room's list
    /// in the battle room, otherwise the setup's set, each named from its
    /// installed manifest.
    ///
    /// @return the mutators
    [[nodiscard]] std::vector<MutatorsCardItem> card_items() const {
        std::vector<MutatorsCardItem> items;
        if (room_host_shows(runtime_)) {
            mp::Lobby& lobby = mp::multiplayer_lobby();
            // A locked room still names the mutators it plays. Only a launch
            // that bars them leaves the card empty.
            if (lobby.game != nullptr && mp::lobby_mutators_barred(lobby))
                return items;
            for (const oa::data::mutators::ResolvedMutator& one : runtime_.room_mutators())
                items.push_back(
                    {one.manifest.name.empty() ? one.manifest.id : one.manifest.name, false}
                );
            return items;
        }
        const std::vector<picker::Chosen>& chosen = chosen_set();
        std::string key;
        for (const picker::Chosen& one : chosen)
            key += one.id + '\n';
        if (key != names_key_) {
            // The Mutators folder is read once a set, not on every frame.
            names_key_ = key;
            names_.clear();
            const oa::data::mutator_library::Listing listing =
                oa::data::mutator_library::list_installed(
                    runtime_.user_folder_ /
                    std::string(oa::data::mutator_library::mutators_folder_name)
                );
            for (const picker::Chosen& one : chosen) {
                const oa::data::mutator_library::InstalledMutator* installed =
                    oa::data::mutator_library::find(listing, one.id);
                names_.push_back(
                    installed != nullptr && !installed->manifest.name.empty()
                        ? installed->manifest.name
                        : one.id
                );
            }
        }
        for (const std::string& name : names_)
            items.push_back({name, false});
        return items;
    }

    /// The waiting line as the room draws it, in UTF-8: whole where it fits,
    /// else cut as the room cuts it.
    ///
    /// @param laid the geometry, its line placed
    /// @return the line
    [[nodiscard]] std::string shown_reason(const Geometry& laid) const {
        if (!laid.reason)
            return {};
        const room::RoomArt art = room_art(laid.battle);
        const std::string fitted = room::fit_room_name(
            art,
            room::RoomFont::label,
            laid.reason_text,
            laid.reason_name,
            points_rect_frame(view_, *laid.reason).width
        );
        if (fitted == room::room_text(laid.reason_text))
            return laid.reason_text;
        return oa::present::decode_game_text(fitted, oa::present::game_text_settings().utf8);
    }

    /// The button's lamp, as 3.1c's on and off buttons light theirs: red
    /// while no mutator is on; in the battle room, blinking red while a
    /// seated player lacks one; otherwise green.
    ///
    /// @param laid the geometry
    /// @return the lamp
    [[nodiscard]] room::RoomLamp lamp(const Geometry& laid) const {
        if (chosen_count() == 0)
            return room::RoomLamp::red;
        if (laid.battle) {
            mp::Lobby& lobby = mp::multiplayer_lobby();
            if (lobby.game != nullptr &&
                mp::lobby_mutators_block(lobby).hold != mp::MutatorsHold::none)
                return room::RoomLamp::red_blinking;
        }
        return room::RoomLamp::green;
    }

    /// The lamp drawn now: a blinking lamp is red or unlit by the clock.
    ///
    /// @param laid the geometry
    /// @return the lamp
    [[nodiscard]] room::RoomLamp lamp_shown(const Geometry& laid) const {
        return room::room_lamp_shown(lamp(laid), static_cast<uint64_t>(SDL_GetTicks()));
    }

    /// The art the button is drawn with: the setup's own, or the battle
    /// room's, which is read once while the screen lives.
    ///
    /// @param battle true in the battle room
    /// @return the art
    [[nodiscard]] room::RoomArt room_art(bool battle) const {
        return battle ? battle_art() : BrainSeatsAccess::screen_art(runtime_);
    }

    /// The set the card's names were read for, its ids one a line.
    mutable std::string names_key_{};
    mutable std::vector<std::string> names_{}; ///< those names, in the set's order
};

bool Runtime::mutator_button_has_focus() const {
    const MutatorButtonScreen* screen = mutator_button_screen_;
    return screen != nullptr && screen->holds_focus();
}

std::optional<oa::ui::display_layout::Rect> Runtime::room_mutator_button_frame() const {
    const MutatorButtonScreen* screen = mutator_button_screen_;
    if (screen == nullptr)
        return std::nullopt;
    const std::optional<room::SourceRect> frame = screen->room_frame();
    if (!frame)
        return std::nullopt;
    return oa::ui::display_layout::Rect{frame->x, frame->y, frame->width, frame->height};
}

void Runtime::release_mutator_button_focus() {
    MutatorButtonScreen* screen = mutator_button_screen_;
    if (screen != nullptr)
        screen->release_for_tab();
}

void Runtime::give_mutator_button_focus() {
    MutatorButtonScreen* screen = mutator_button_screen_;
    if (screen != nullptr)
        screen->take_for_tab();
}

void Runtime::keep_mutator_button_screen() {
    OaLayer& layer = oa_layer();
    if ((!button_shows(*this) && !room_host_shows(*this)) || layer.find(screen_name) != nullptr)
        return;
    layer.push(std::make_unique<MutatorButtonScreen>(*this));
}

void Runtime::set_frontend_focus(int32_t index) {
    frontend_focus_ = index;
    if (screen_ == Screen::new_campaign || screen_ == Screen::any_mission) {
        if (index > 0 && static_cast<std::size_t>(index) < resources_.layout.gadgets.size())
            campaign_setup_focus_ =
                resources_.layout.gadgets[static_cast<std::size_t>(index)].common.name;
        else
            campaign_setup_focus_.clear();
    }
    rebuild_surface();
}

const std::vector<picker::Chosen>& Runtime::setup_mutators() const noexcept {
    if (screen_ == Screen::new_campaign || screen_ == Screen::any_mission)
        return campaign_mutators_;
    return skirmish_mutators_;
}

bool Runtime::fill_setup_shown(SetupShown& shown) {
    mp::BattleRoomMap map;
    const bool battle = MutatorButtonAccess::screen_fonts(*this) != nullptr &&
                        mp::multiplayer_battle_room_map(&map);
    if (!battle && !button_shows(*this))
        return false;
    shown.kind = battle ? picker::Setup::multiplayer : picker_setup(*this);
    shown.host = !battle || !map.joiner;
    shown.level_names = built_in_level_names();
    if (battle)
        fill_room_seats(shown);
    else
        fill_setup_seats(shown);
    return true;
}

std::vector<picker::Chosen> Runtime::setup_chosen_mutators() {
    if (mp::multiplayer_battle_room_open()) {
        const auto held = room_mutators();
        return oa::ui::oa_layer::chosen_from_resolved(held);
    }
    return setup_mutators();
}

void Runtime::set_setup_mutators(std::vector<picker::Chosen> set) {
    // A dialog that opens over the room while the picker is up, such as the
    // time-out box, leaves the set the room's.
    if (mp::multiplayer_battle_room_open()) {
        apply_room_mutators(std::move(set));
        return;
    }
    replace_setup_mutators(memory_setup(*this), std::move(set));
}

void Runtime::replace_setup_mutators(
    mutators_memory::Setup setup, std::vector<picker::Chosen> set
) {
    if (setup == mutators_memory::Setup::campaign)
        campaign_mutators_ = std::move(set);
    else if (setup == mutators_memory::Setup::skirmish)
        skirmish_mutators_ = std::move(set);
}

void Runtime::hand_chosen_mutators(mutators_memory::Setup setup) {
    cancel_loadout_once();
    const std::vector<picker::Chosen>* chosen = nullptr;
    if (setup == mutators_memory::Setup::skirmish)
        chosen = &skirmish_mutators_;
    else if (setup == mutators_memory::Setup::campaign)
        chosen = &campaign_mutators_;
    if (chosen == nullptr || chosen->empty()) {
        start_with_mutators(setup, {});
        return;
    }
    // One listing of the Mutators folder serves the whole set.
    const oa::data::mutator_library::Listing listing = oa::data::mutator_library::list_installed(
        user_folder_ / std::string(oa::data::mutator_library::mutators_folder_name)
    );
    std::string error;
    auto resolved = oa::ui::oa_layer::resolve_chosen(*chosen, listing, error);
    if (!resolved)
        throw std::runtime_error(error);
    start_with_mutators(setup, std::move(*resolved));
}

} // namespace oa::app
