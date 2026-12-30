// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What every game's events have in common: their kinds, where they go, the
// watch of the screen shown and of its focused control, and the events that
// need nothing of a game's records. A game's own watch (events.hpp) starts
// from these.
#pragma once

#include "oa/app/shell/automation_control.hpp"
#include "oa/formats/json.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::automation {

// A source can include more than one of these headers, so each name is declared once.
#ifndef OA_APP_AUTOMATION_USING_JSON_WRITER
#define OA_APP_AUTOMATION_USING_JSON_WRITER
using oa::formats::json::JsonWriter;
#endif

/// The kinds of event, as bits of a subscription (Endpoint::subscribe).
namespace event_kind {
inline constexpr uint32_t screen = 0x001;
inline constexpr uint32_t player = 0x002;
inline constexpr uint32_t ready = 0x004;
inline constexpr uint32_t chat = 0x008;
inline constexpr uint32_t loaded = 0x010;
inline constexpr uint32_t match = 0x020;
inline constexpr uint32_t pause = 0x040;
inline constexpr uint32_t speed = 0x080;
inline constexpr uint32_t alliance = 0x100;
inline constexpr uint32_t transfer = 0x200;
inline constexpr uint32_t game_over = 0x400;
inline constexpr uint32_t focus = 0x800;
/// Every kind.
inline constexpr uint32_t all = 0xfff;
} // namespace event_kind

/// A kind of event and the name the protocol gives it.
struct EventKindName {
    uint32_t kind{};       ///< its bit (event_kind)
    std::string_view name; ///< as an event's "event" and subscribe's events name it
};

/// Returns every kind of event, in the order subscribe's answer lists them.
///
/// @return the kinds
[[nodiscard]] std::span<const EventKindName> event_kind_names() noexcept;

/// Finds a kind of event by its name.
///
/// @param name the name
/// @return its bit, or 0 when no kind has that name
[[nodiscard]] uint32_t event_kind_named(std::string_view name) noexcept;

/// Where the event watch sends what it sees.
struct EventHooks {
    void* context{};
    /// Tells whether events of a kind are wanted; null wants none.
    ///
    /// @param context EventHooks::context
    /// @param kind the kind's bit
    /// @return true to have them built and sent
    bool (*wanted)(void* context, uint32_t kind){};
    /// Starts an event: writes its kind, seq, frame and tick into an open object.
    ///
    /// @param context EventHooks::context
    /// @param kind the event's kind, as the protocol names it
    /// @return the event, its object open for the event's members
    JsonWriter (*begin)(void* context, std::string_view kind){};
    /// Sends an event begun with begin, its object still open.
    ///
    /// @param context EventHooks::context
    /// @param[in,out] event the event; its object is closed
    void (*send)(void* context, JsonWriter& event){};
};

/// What a watch reads of the screen shown at one moment.
struct ObservedScreen {
    std::string screen; ///< the screen shown, by the endpoint's name for it
    /// The dialogs over the screen whose controls take the pointer, by
    /// their GUI file's name, as the screen answer gives them; read only
    /// for a screen event.
    std::vector<std::string> dialogs;
    /// The control that holds the keyboard focus, by its name. Empty when none does.
    std::string focus_name;
    std::string focus_label; ///< that control's label
    std::string focus_role;  ///< that control's role, as the protocol names it
    /// This moment read which control is focused. A moment that did not
    /// leaves the watch unread, so the next one that does stores the name
    /// and sends nothing.
    bool focus_read{true};
};

/// The focus a screen reader hears: the first focused control that is not
/// hidden. A hidden one stays in the tree and is passed over. The label is
/// read as the tree reads it.
///
/// @param[in,out] now gains the name, the label and the role; left empty
///        when every focused control is hidden
/// @param controls the controls, in the order the tree lists them
void read_shown_focus(ObservedScreen& now, const std::vector<AutomationControl>& controls);

/// What a watch last saw of the screen, to which it compares what it sees next.
struct ScreenWatch {
    bool seen{};        ///< the watch has seen the game once
    std::string screen; ///< the screen shown
    /// The next screen event names no previous screen: the client has just
    /// subscribed to screen and is told the one shown.
    bool announce_screen{};
    /// The watch has seen which control is focused once. The first sight
    /// stores it and sends nothing.
    bool focus_seen{};
    std::string focus_name; ///< the focused control's name last seen
};

/// Starts an event when the hooks want its kind.
///
/// @param hooks where events go
/// @param kind the kind's bit
/// @return the event, its object open, or nothing when it is not wanted
[[nodiscard]] std::optional<JsonWriter> begin_wanted_event(const EventHooks& hooks, uint32_t kind);

/// Sends a match event.
///
/// @param hooks where events go
/// @param change "started" or "ended"
void send_match_change(const EventHooks& hooks, std::string_view change);

/// Sends a pause event.
///
/// @param hooks where events go
/// @param paused the match is paused now
void send_pause(const EventHooks& hooks, bool paused);

/// Sends a speed event.
///
/// @param hooks where events go
/// @param speed the match's speed now
void send_speed(const EventHooks& hooks, int64_t speed);

/// Compares the screen and its focus with what the watch saw last, sends
/// their events, the screen's first, and keeps what it saw. The first sight
/// sends nothing.
///
/// @param[in,out] watch what the watch saw last
/// @param now what the game shows now
/// @param hooks where events go
void watch_screen(ScreenWatch& watch, const ObservedScreen& now, const EventHooks& hooks);

/// Has the next screen event tell the client the screen shown, as it
/// starts to take screen events.
///
/// @param[in,out] watch what the watch saw last
void announce_screen(ScreenWatch& watch) noexcept;

/// Tells whether watch_screen, given this screen, sends a screen event, so
/// that the dialogs over it need be read only then.
///
/// @param watch what the watch saw last
/// @param screen the screen shown, by the endpoint's name for it
/// @return true when the screen is announced or differs from the last seen
[[nodiscard]] bool screen_event_due(const ScreenWatch& watch, std::string_view screen) noexcept;

} // namespace oa::app::automation
