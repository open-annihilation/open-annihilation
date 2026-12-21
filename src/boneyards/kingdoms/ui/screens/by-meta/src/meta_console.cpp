// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Darien Crusades' meta console over the territory map the Crusades
// module holds, and its leave box. Its war room is the War Room console,
// which the owner opens on the Crusades' panels when asked.
#include "oa/boneyards/kingdoms_ui_screens_by_meta.hpp"

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include "map_view.hpp"

#include <cstddef>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_meta {
namespace {

using formats::gui::Widget;
namespace shown = oa::kingdoms::ui::screens_multiplayer;
namespace panels = oa::kingdoms::ui::gui::panel;

constexpr std::string_view kMetaScreen = "bymetaconsole";
constexpr std::string_view kLeaveScreen = "bymetaleave";
constexpr std::string_view kMapControl = "LargeMap0";
constexpr std::string_view kSmallMapControl = "MiniMap0";
constexpr std::string_view kFrameControl = "MapBorder";
constexpr int32_t kTicked = 4;
/// Pixels the small map's frame stands outside it.
constexpr int32_t kFrameEdge = 2;
/// The colour of the frame's art that shows what is under it.
constexpr uint8_t kClearIndex = 9;

constexpr const char* kBegunAnew = "The Darien Crusades has begun anew since your last visit. "
                                   "Click this button to see what you missed.";
constexpr const char* kChecking = "Checking Crusade Status...";
constexpr const char* kContestedHelp =
    "This is a contested territory. This is the only place where battles may be fought. Your "
    "victories and defeats will count for control of this land. Right click on the territory to "
    "battle here. The ~ key will cycle through additional information about the territories.";
constexpr const char* kHeldHelp =
    "This is an uncontested territory. You may not fight here this day. Green and blue "
    "territories are controlled by the Order of Honor. Brown and beige lands are controlled by "
    "the Council of Terror.";
constexpr const char* kUnavailable = "The Crusades service is not available in this build.";

} // namespace

enum class View : uint8_t { meta, leave };

/// What the console's pictures were last made from.
struct Painted {
    MapPlace view{};
    int32_t selected{-1};
    std::vector<kingdoms_crusades::Owner> owners{};
    const uint16_t* pixels{};
    bool operator==(const Painted&) const = default;
};

struct MetaConsole::State {
    bool open{};
    View view{View::meta};
    bool war_room_wanted{};
    bool war_console_wanted{};
    bool leaving{}; ///< Back was pressed: the player leaves the Boneyards
    const kingdoms_crusades::CrusadesData* data{};
    MetaActions actions{};
    std::deque<std::string> notices{};
    std::string notice{};
    MapPlace view_at{};            ///< the map's place at the window's corner
    bool placed{};                 ///< the window was put over the selected territory
    MapPlace frame{};              ///< columns and rows of the window's frame
    std::optional<Painted> made{}; ///< what the pictures show; nothing without pictures
    kingdoms_crusades::ColourPicture window{}, small{}, frame_art{};
    std::vector<shown::DialoguePicture> pictures{};

    /// Returns the selected territory's place in the map; the first for one past its end.
    [[nodiscard]] std::size_t selected() const {
        const int at = actions.selected != nullptr ? actions.selected(actions.user) : 0;
        return at >= 0 && static_cast<std::size_t>(at) < data->map.territories.size()
                   ? static_cast<std::size_t>(at)
                   : 0;
    }

    [[nodiscard]] const kingdoms_crusades::Territory* territory() const {
        if (data == nullptr || data->map.territories.empty())
            return nullptr;
        return &data->map.territories[selected()];
    }

    void tell(std::string text) { notices.push_back(std::move(text)); }

    bool show_meta(Widget& panel) {
        bool enabled = false;
        for (const char* button :
             {"Back",
              "WarRoom",
              "News",
              "Help",
              "House",
              "Details",
              "MetaWarConsole",
              "Overview",
              "Movie"})
            if (Widget* w = panels::find(panel, button); w != nullptr && w->state == 0) {
                w->state = 2;
                enabled = true;
            }
        if (enabled)
            return true;
        const auto* t = territory();
        bool differs = false;
        if (t != nullptr) {
            differs |= panels::recaption(panel, "TName", t->name);
            differs |= panels::recaption(panel, "PChat", std::to_string(t->players_chatting));
            differs |= panels::recaption(panel, "GForm", std::to_string(t->games_forming));
            differs |=
                panels::recaption(panel, "GProgress", std::to_string(t->battles_in_progress));
            differs |= panels::recaption(panel, "MapN", t->map_name);
            differs |= panels::recaption(panel, "MapT", t->map_type);
            differs |= panels::recaption(panel, "TimeC", t->contest_line);
        }
        const std::string_view status = !notice.empty() ? std::string_view(notice)
                                        : (data != nullptr && data->map.entered)
                                            ? std::string_view(data->map.event_line)
                                            : std::string_view(kChecking);
        differs |= panels::recaption(panel, "Static0", status);
        differs |= show_map(panel);
        return differs;
    }

    /// Puts the map window over the selected territory.
    void centre() {
        const auto* t = territory();
        if (t == nullptr)
            return;
        const auto& map = data->painted;
        if (const auto at = aim_view(map, frame, on_small_map(map, {t->fire_x, t->fire_y})))
            view_at = *at;
    }

    /// Makes the map's pictures again when what they show has changed, and
    /// puts the window's frame on the small map; true when it did. The map
    /// is shown once the Crusades are entered.
    bool show_map(Widget& panel) {
        const auto* t = territory();
        if (t == nullptr || !data->map.entered || data->painted.pixels.empty() ||
            data->painted.width <= 0) {
            pictures.clear();
            return std::exchange(made, std::nullopt).has_value();
        }
        const auto& map = data->painted;
        Widget* border = panels::find(panel, kFrameControl);
        if (border != nullptr)
            frame = {border->width, border->height};
        if (!std::exchange(placed, true))
            centre();
        Painted now{view_at, static_cast<int32_t>(selected()), {}, map.pixels.data()};
        for (const auto& each : data->map.territories)
            now.owners.push_back(each.owner);
        const Widget* corner = panels::find(panel, kSmallMapControl);
        if (border != nullptr && corner != nullptr) {
            const MapPlace at = on_small_map(map, view_at);
            border->x = corner->x - kFrameEdge + at.x;
            border->y = corner->y - kFrameEdge + at.y;
        }
        if (made == now)
            return false;
        window = map_window(map, view_at);
        small = small_map(map, now.selected, kSmallMapWidth, kSmallMapHeight);
        pictures = {{kMapControl, window.width, window.height, window.pixels}};
        if (!small.pixels.empty())
            pictures.push_back({kSmallMapControl, small.width, small.height, small.pixels});
        make_frame_art();
        if (!frame_art.pixels.empty())
            pictures.push_back(
                {kFrameControl, frame_art.width, frame_art.height, frame_art.pixels}
            );
        made = std::move(now);
        return true;
    }

    /// Makes the window's frame from its art; it is drawn over the small map.
    void make_frame_art() {
        const auto& art = data->map_frame;
        if (!frame_art.pixels.empty() || art.frames.empty())
            return;
        const auto& from = art.frames.front();
        frame_art.width = from.width;
        frame_art.height = from.height;
        for (const uint8_t index : from.pixels) {
            const auto& colour = art.palette[index];
            frame_art.pixels.push_back(
                index == kClearIndex
                    ? shown::dialogue_clear_sample
                    : kingdoms_crusades::picture_colour16(colour[0], colour[1], colour[2])
            );
        }
    }

    /// Takes a press on the map: a contested territory is chosen. The first
    /// press on each kind of territory tells what it is.
    void press_map(MapPlace at) {
        const auto found = territory_at(data->painted, view_at, at);
        if (!found || *found >= data->map.territories.size())
            return;
        const bool contested =
            data->map.territories[*found].owner == kingdoms_crusades::Owner::contested;
        if (actions.first_help != nullptr &&
            actions.first_help(actions.user, contested ? MapHelp::contested : MapHelp::held))
            tell(contested ? kContestedHelp : kHeldHelp);
        if (contested && actions.select != nullptr)
            (void)actions.select(actions.user, *found);
    }

    /// Leaves for the public War Room, remembering the leave box's tick.
    void leave_now(Widget& panel) {
        if (Widget* tick = panels::find(panel, "DontShow");
            tick != nullptr && tick->state == kTicked && actions.remember_dont_show != nullptr)
            actions.remember_dont_show(actions.user);
        if (actions.leave != nullptr)
            (void)actions.leave(actions.user);
        view = View::meta;
        war_room_wanted = true;
    }
};

MetaConsole::MetaConsole() : state_(std::make_unique<State>()) {
}

MetaConsole::~MetaConsole() = default;

void MetaConsole::open(const kingdoms_crusades::CrusadesData& data, const MetaActions& actions) {
    state_ = std::make_unique<State>();
    State& s = *state_;
    s.data = &data;
    s.actions = actions;
    s.open = true;
    if (actions.enter != nullptr && actions.enter(actions.user) == ServiceResult::not_connected)
        s.tell(s.notice = kUnavailable);
}

void MetaConsole::close() {
    state_ = std::make_unique<State>();
}

bool MetaConsole::is_open() const noexcept {
    return state_->open;
}

void MetaConsole::set_notice(std::string_view notice, bool anew) {
    State& s = *state_;
    if (anew)
        s.tell(kBegunAnew);
    s.notice = notice;
}

bool MetaConsole::war_room_wanted() {
    return std::exchange(state_->war_room_wanted, false);
}

bool MetaConsole::war_console_wanted() {
    return std::exchange(state_->war_console_wanted, false);
}

std::string_view MetaConsole::screen() const {
    const State& s = *state_;
    if (!s.open)
        return {};
    return s.view == View::leave ? kLeaveScreen : kMetaScreen;
}

void MetaConsole::opened(Widget& panel, const oa::AssetStore& /*files*/) {
    State& s = *state_;
    if (s.open && s.view == View::meta)
        (void)s.show_meta(panel);
}

bool MetaConsole::refresh(Widget& panel, const oa::AssetStore& /*files*/) {
    State& s = *state_;
    if (s.view == View::leave) {
        bool enabled = false;
        for (const char* button : {"Ok", "Cancel"})
            if (Widget* w = panels::find(panel, button); w != nullptr && w->state == 0) {
                w->state = 2;
                enabled = true;
            }
        return enabled;
    }
    return s.show_meta(panel);
}

bool MetaConsole::refresh_under(std::string_view scr, Widget& panel) {
    State& s = *state_;
    return s.open && scr == kMetaScreen && s.show_meta(panel);
}

void MetaConsole::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    if (s.view == View::leave) {
        if (control == "Ok")
            s.leave_now(panel);
        else if (control == "Cancel")
            s.view = View::meta;
        return;
    }
    const auto* t = s.territory();
    if (control == "MetaWarConsole")
        s.war_console_wanted = true;
    else if (control == "Back")
        s.leaving = true;
    else if (control == "WarRoom") {
        // The public War Room is reached through the leave box, unless the
        // player's settings remember it away.
        if (s.actions.dont_show != nullptr && s.actions.dont_show(s.actions.user))
            s.leave_now(panel);
        else
            s.view = View::leave;
    } else if (control == "Overview") {
        if (t != nullptr && s.actions.request != nullptr)
            (void)s.actions.request(s.actions.user, t->terr_id, "overview");
    } else if (control == "Details") {
        // The details are the territory's history, status and map, and its
        // reconnaissance while no side holds it.
        s.centre();
        if (t != nullptr && s.actions.request != nullptr) {
            for (const char* kind : {"history", "status", "mapinfo"})
                (void)s.actions.request(s.actions.user, t->terr_id, kind);
            if (t->owner == kingdoms_crusades::Owner::contested)
                (void)s.actions.request(s.actions.user, t->terr_id, "recon");
        }
    } else if (control == "Movie")
        s.tell("The Darien History download is not in this build.");
    else if (control == "News")
        s.tell("The news is not in this build.");
    else if (control == "Help")
        s.tell("The online help is not in this build.");
    else if (control == "House")
        s.tell("House information is not in this build.");
}

void MetaConsole::pressed_away(Widget& panel, int32_t x, int32_t y, bool secondary) {
    State& s = *state_;
    if (secondary || s.view == View::leave || !s.made)
        return;
    if (const Widget* corner = panels::find(panel, kSmallMapControl); corner != nullptr)
        if (const auto at = aim_view(
                s.data->painted, s.frame, {x - corner->x + kFrameEdge, y - corner->y + kFrameEdge}
            )) {
            s.view_at = *at;
            return;
        }
    if (const Widget* corner = panels::find(panel, kMapControl); corner != nullptr)
        s.press_map({x - corner->x, y - corner->y});
}

bool MetaConsole::holds(std::string_view scr) const {
    const State& s = *state_;
    return s.open && (scr == kMetaScreen || scr == kLeaveScreen);
}

void MetaConsole::dismiss() {
    State& s = *state_;
    if (s.view == View::leave)
        s.view = View::meta;
    else
        s.open = false;
}

shown::DialogueNotice MetaConsole::take_notice() {
    State& s = *state_;
    if (s.notices.empty())
        return {};
    shown::DialogueNotice notice;
    notice.text = s.notices.front();
    s.notices.pop_front();
    return notice;
}

void MetaConsole::agree() {
}

std::size_t MetaConsole::text_limit(std::string_view /*control*/) const {
    return 255;
}

bool MetaConsole::masked(std::string_view /*control*/) const {
    return false;
}

std::span<const shown::DialoguePicture> MetaConsole::pictures() const {
    return state_->pictures;
}

shown::DialogueScroll MetaConsole::scroll() const {
    return {};
}

void MetaConsole::scroll_to(int32_t /*position*/) {
}

bool MetaConsole::leaves() {
    return std::exchange(state_->leaving, false);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_meta
