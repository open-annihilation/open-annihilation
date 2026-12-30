// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What every game's events have in common (event_feed.hpp).
#include "oa/app/automation/event_feed.hpp"

namespace oa::app::automation {
namespace {

// Every kind of event, in the order subscribe's answer lists them.
constexpr EventKindName kEventKinds[] = {
    {event_kind::screen, "screen"},
    {event_kind::player, "player"},
    {event_kind::ready, "ready"},
    {event_kind::chat, "chat"},
    {event_kind::loaded, "loaded"},
    {event_kind::match, "match"},
    {event_kind::pause, "pause"},
    {event_kind::speed, "speed"},
    {event_kind::alliance, "alliance"},
    {event_kind::transfer, "transfer"},
    {event_kind::game_over, "game_over"},
    {event_kind::focus, "focus"},
};

/// Sends a screen event.
///
/// @param hooks where events go
/// @param name the screen shown
/// @param previous the screen shown before; null when none is named
/// @param dialogs the dialogs over the screen, in their order
void send_screen(
    const EventHooks& hooks,
    std::string_view name,
    const std::string* previous,
    std::span<const std::string> dialogs
) {
    auto event = begin_wanted_event(hooks, event_kind::screen);
    if (!event)
        return;
    event->key("name");
    event->string(name);
    event->key("previous");
    if (previous != nullptr)
        event->string(*previous);
    else
        event->null();
    event->key("dialogs");
    event->begin_array();
    for (const std::string& dialog : dialogs)
        event->string(dialog);
    event->end_array();
    hooks.send(hooks.context, *event);
}

/// Sends one focus event when the focused control's name changes.
///
/// The first sight stores the name and sends nothing. A later sight with the
/// same name sends nothing. The stored name moves on even when the event is
/// not wanted. An empty name is a real change and is written null. A moment
/// that did not read the focus clears the first sight, and the next one that
/// does stores the name and sends nothing. The name is already the first
/// focused control that is shown: a hidden one is left out before it arrives.
///
/// @param[in,out] watch what the watch saw last
/// @param now what the game holds now
/// @param hooks where events go
void watch_focus(ScreenWatch& watch, const ObservedScreen& now, const EventHooks& hooks) {
    if (!now.focus_read) {
        watch.focus_seen = false;
        return;
    }
    if (!watch.focus_seen) {
        watch.focus_seen = true;
        watch.focus_name = now.focus_name;
        return;
    }
    if (now.focus_name == watch.focus_name)
        return;
    watch.focus_name = now.focus_name;
    auto event = begin_wanted_event(hooks, event_kind::focus);
    if (!event)
        return;
    event->key("name");
    if (now.focus_name.empty())
        event->null();
    else
        event->string(now.focus_name);
    event->key("label");
    event->string(now.focus_label);
    event->key("role");
    event->string(now.focus_role);
    hooks.send(hooks.context, *event);
}

} // namespace

std::span<const EventKindName> event_kind_names() noexcept {
    return kEventKinds;
}

uint32_t event_kind_named(std::string_view name) noexcept {
    for (const EventKindName& named : kEventKinds)
        if (named.name == name)
            return named.kind;
    return 0;
}

std::optional<JsonWriter> begin_wanted_event(const EventHooks& hooks, uint32_t kind) {
    if (hooks.wanted == nullptr || hooks.begin == nullptr || hooks.send == nullptr ||
        !hooks.wanted(hooks.context, kind))
        return std::nullopt;
    for (const EventKindName& named : kEventKinds)
        if (named.kind == kind)
            return hooks.begin(hooks.context, named.name);
    return std::nullopt;
}

void send_match_change(const EventHooks& hooks, std::string_view change) {
    auto event = begin_wanted_event(hooks, event_kind::match);
    if (!event)
        return;
    event->key("change");
    event->string(change);
    hooks.send(hooks.context, *event);
}

void send_pause(const EventHooks& hooks, bool paused) {
    auto event = begin_wanted_event(hooks, event_kind::pause);
    if (!event)
        return;
    event->key("paused");
    event->boolean(paused);
    hooks.send(hooks.context, *event);
}

void send_speed(const EventHooks& hooks, int64_t speed) {
    auto event = begin_wanted_event(hooks, event_kind::speed);
    if (!event)
        return;
    event->key("speed");
    event->integer(speed);
    hooks.send(hooks.context, *event);
}

void watch_screen(ScreenWatch& watch, const ObservedScreen& now, const EventHooks& hooks) {
    if (!watch.seen) {
        watch.seen = true;
        watch.screen = now.screen;
    }
    if (watch.announce_screen) {
        watch.announce_screen = false;
        watch.screen = now.screen;
        send_screen(hooks, now.screen, nullptr, now.dialogs);
    } else if (now.screen != watch.screen) {
        send_screen(hooks, now.screen, &watch.screen, now.dialogs);
        watch.screen = now.screen;
    }
    // The screen is heard before the focus on it, so a change of screen
    // announces the screen and then the control that opened focused.
    watch_focus(watch, now, hooks);
}

void announce_screen(ScreenWatch& watch) noexcept {
    watch.announce_screen = true;
}

bool screen_event_due(const ScreenWatch& watch, std::string_view screen) noexcept {
    return watch.announce_screen || (watch.seen && watch.screen != screen);
}

} // namespace oa::app::automation
