// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "enhanced_switch_screen.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/frontend_multiplayer/room_enhanced.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <string_view>
#include <tuple>
#include <utility>

namespace oa::app {

namespace mp = oa::ui::frontend_multiplayer;
namespace kit = oa::ui::kit;
namespace room = oa::ui::frontend_renderer;

namespace {

constexpr std::string_view switch_name = "enhanced-mode";
constexpr std::string_view label_name = "enhanced-mode.label";
constexpr std::string_view word_label = "Enhanced Mode";
constexpr std::string_view word_automation_on = "Enhanced Mode · Revision {n}";
constexpr std::string_view word_automation_off = "Enhanced Mode · off";
constexpr std::string_view word_card_change = "Click to change.";
constexpr kit::ControlId label_id = 2;

/// Returns one of the switch's words in the language shown.
///
/// @param english the words, in English
/// @return their translation, or the English
std::string shown(std::string_view english) {
    return std::string(oa::data::languages::interface_text(english));
}

/// The switch's text for automation: "Enhanced Mode · Revision 1", or
/// "Enhanced Mode · off".
///
/// @param revision the revision played; 0 is Off
/// @return the text, in the language shown
std::string automation_text(uint32_t revision) {
    if (revision == 0)
        return shown(word_automation_off);
    std::string text = shown(word_automation_on);
    constexpr std::string_view holder = "{n}";
    if (const std::size_t at = text.find(holder); at != std::string::npos)
        text.replace(at, holder.size(), std::to_string(revision));
    return text;
}

/// The lamp drawn now, as the room's on and off buttons light theirs: green
/// while a revision plays, red while the switch is Off or locked, and
/// blinking red, by the clock, while it is on and a machine keeps the room
/// Off.
///
/// @param laid the place
/// @return the lamp
room::RoomLamp lamp_shown(const EnhancedSwitchPlace& laid) {
    room::RoomLamp lamp = room::RoomLamp::red;
    if (laid.revision != 0)
        lamp = room::RoomLamp::green;
    else if (laid.on && !laid.locked)
        lamp = room::RoomLamp::red_blinking;
    return room::room_lamp_shown(lamp, static_cast<uint64_t>(SDL_GetTicks()));
}

} // namespace

void EnhancedSwitchScreen::place_parts(EnhancedSwitchPlace& laid, const LayerView& seen) {
    laid.button = frame_rect_points(seen, laid.frame);
    laid.label = frame_rect_points(seen, laid.label_frame);
    laid.bounds = unite(frame_rect_points(seen, focus_marked(laid.frame)), laid.label);
}

void EnhancedSwitchScreen::place_open_card(EnhancedSwitchPlace& laid, const LayerView& seen) const {
    const auto& fonts = *BrainSeatsAccess::layer(runtime_).screen_fonts();
    if (!card_open()) {
        laid.finish(nullptr, fonts, seen);
        return;
    }
    kit::HoverCardLook look;
    look.arrow = kit::Side::none;
    look.title = shown(word_label);
    kit::HoverCardRow row;
    row.value = mp::enhanced_revision_word(laid.revision);
    look.rows.push_back(std::move(row));
    if (!laid.reason.empty())
        look.block.push_back(laid.reason);
    look.block.push_back(laid.locked ? laid.lock : shown(word_card_change));
    laid.finish(&look, fonts, seen);
}

void EnhancedSwitchScreen::draw_switch(
    const kit::Canvas& canvas, const EnhancedSwitchPlace& laid, const room::RoomArt& art
) const {
    const room::Surface& frame = BrainSeatsAccess::frame(runtime_);
    room::RoomCanvas parts = room::room_canvas(focus_marked(laid.frame), &frame);
    const std::string value = room::room_text(mp::enhanced_revision_word(laid.revision));
    room::RoomButtonLook look = stamped_look(laid.frame);
    look.caption = value;
    look.condition = room::ButtonCondition::normal;
    if (laid.locked)
        look.condition = room::ButtonCondition::disabled;
    else if (pressed_ && hovered_)
        look.condition = room::ButtonCondition::pressed;
    room::draw_room_switch(parts, art, look, lamp_shown(laid));
    room::draw_room_stamp(parts, art, room::room_stamp_rect(laid.frame), room_stamp_icon());
    if (focus_ring_)
        room::draw_room_focus(parts, art, laid.frame);
    paint_room_parts(canvas, view_, laid.bounds, parts);

    const room::SourceRect& place = laid.label_frame;
    const std::string text = room::fit_room_text(
        art, room::RoomFont::label, room::room_text(shown(word_label)), place.width
    );
    room::RoomCanvas label =
        room::room_line_canvas(place, &frame, art, room::RoomFont::label, text);
    const int32_t height = room::room_line_height(art, room::RoomFont::label);
    std::ignore = room::draw_room_text(
        label,
        art,
        room::RoomFont::label,
        text,
        place.x,
        place.y + (place.height - height) / 2,
        place.width
    );
    paint_room_parts(canvas, view_, laid.bounds, label);
}

kit::DisplayList EnhancedSwitchScreen::switch_list(const EnhancedSwitchPlace& laid) {
    kit::DisplayList list;
    if (!laid.ok)
        return list;
    kit::Control control;
    control.id = button_id;
    control.rect = local_of(laid.button, laid.bounds);
    control.enabled = !laid.locked;
    control.name = std::string(switch_name);
    control.kind = kit::ControlKind::toggle;
    control.label = shown(word_label);
    control.text = automation_text(laid.revision);
    control.checked = laid.on;
    control.description = laid.reason;
    if (!laid.reason.empty() && !laid.lock.empty())
        control.description += ' ';
    control.description += laid.lock;
    list.controls.push_back(std::move(control));
    list.tab_order.push_back(button_id);
    add_words_area(
        list, label_id, local_of(laid.label, laid.bounds), label_name, shown(word_label)
    );
    return list;
}

std::string EnhancedSwitchScreen::switch_seal(const EnhancedSwitchPlace& laid) {
    std::string text = automation_text(laid.revision) + '/' +
                       std::to_string(static_cast<int32_t>(lamp_shown(laid)));
    text += laid.locked ? "l" : "-";
    text += laid.on ? "1" : "0";
    text += laid.reason + '/' + laid.lock + '/';
    for (const int32_t edge : {laid.frame.x, laid.frame.y, laid.frame.width, laid.frame.height})
        text += std::to_string(edge) + ',';
    return text;
}

} // namespace oa::app
