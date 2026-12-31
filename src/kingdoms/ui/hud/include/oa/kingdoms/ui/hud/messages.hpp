// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The message list, the death line and the chat entry.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/kingdoms/ui/text/startup.hpp"
#include "oa/ui/message_log.hpp"

namespace oa::kingdoms::ui::hud {

/// Message logo resources. Each missing call ends the program when needed.
struct LogoHooks {
    void* context{};
    /// Resolves the seat's player info slot.
    const KingdomsPlayerInfo& (*info)(void*, oa_ref32){};
    /// Looks up the colour in the side's sequence. Returns null outside the frame list.
    const present::core::Picture* (*frame)(void*, oa_ref32 sequence, int32_t colour){};
    /// Reads the first surface handle from the frame's texture binding.
    oa_ref32 (*texture)(void*, oa_ref32 binding){};
    /// Sets the secondary draw mode of the backend.
    void (*mode)(void*, oa_ref32 backend, int32_t mode){};
    present::core::HandlerDrawHooks draw{};
};

/// Draws the sender's side logo at its native size, anchored at the frame hotspot.
/// @param game match supplying the side logo sequences
/// @param seat message sender
/// @param x horizontal anchor in pixels
/// @param y vertical anchor in pixels
/// @param hooks player information, frame lookup and renderer
void ui_hud_draw_message_logo(
    const KingdomsGame& game,
    const KingdomsPlayer& seat,
    int32_t x,
    int32_t y,
    const LogoHooks& hooks
);

/// The interface and its font resources while the display lock is held.
struct MessageDisplay {
    const KingdomsUi& ui;
    KingdomsFontHandler& font;
    text::fonts::FontHostStore& store;
    const text::startup::StartupHooks& glyphs;
    gui::TextHooks& text_hooks;
    /// The installed text service. A missing service leaves the sample unmeasured.
    const KingdomsTextHandler* texts{};
};

/// Display services for the message ring. A missing call ends the program when needed.
struct MessageDrawHooks {
    void* context{};
    /// Returns the text service's lock, creating it on first use.
    oa_ref32 (*text_lock)(void* context){};
    /// Takes ownership of the lock or increases its depth and returns its interface.
    MessageDisplay (*acquire)(void* context, oa_ref32 lock){};
    /// Decreases the depth of the given lock and passes it on at zero.
    void (*release)(void* context, oa_ref32 lock){};
    /// Draws the player's side and colour frame at the given pixel origin.
    void (*logo)(void* context, const KingdomsPlayer& player, int32_t x, int32_t y){};
    /// Returns the current message font slot, or -1 for the selected font.
    int32_t (*font_slot)(void* context){};
};

/// Where Kingdoms draws its messages.
struct MessageLog {
    oa::ui::display_layout::Rect area{};    ///< the battlefield beside the panels
    oa::ui::display_layout::Point corner{}; ///< the first row's logo
    int32_t step{};                         ///< from one row to the next
};

/// Returns where Kingdoms draws its messages.
///
/// @param view_width width of the picture in pixels, its side panel included
/// @param view_height height of the picture in pixels, its bottom bar included
/// @return the battlefield, the first row's place and the step between rows
[[nodiscard]] MessageLog kingdoms_message_log(int32_t view_width, int32_t view_height) noexcept;

/// Draws recent messages from oldest to newest without changing the ring.
///
/// @param game match with valid ring cursors and sender seats
/// @param limit number of recent entries to consider, zero to disable the display
/// @param show_all whether to include messages other than kind eight
/// @param view_width width of the battle view in pixels
/// @param hooks display lock, sender pictures and font selection
/// @param place where a part of the log is drawn (ui.chat-layout), its corner given for the
///     first row's logo; null draws the whole log where Kingdoms does
/// @quirk Hidden entries still count towards the limit. Empty lines take no space.
void ui_hud_draw_messages(
    const KingdomsGame& game,
    int32_t limit,
    bool show_all,
    int32_t view_width,
    const MessageDrawHooks& hooks,
    const oa::ui::message_log::MessageLogPlace* place = nullptr
);

/// Language and console services. A missing call ends the program when needed.
struct DeathTextHooks {
    void* context{};
    /// Returns the zero-terminated label, or the key itself when absent.
    const char* (*lookup)(void* context, const char* key){};
    /// Copies the line into the ring with its kind, code and seat and notifies the display.
    void (*post)(void* context, const char* line, uint8_t kind, uint16_t code, uint8_t seat){};
};

/// Chooses a numbered death notice, inserts the player's name and posts it for that seat.
///
/// @param player seat with a zero-terminated name and the index to post under
/// @param[in,out] random_state state of the runtime random stream, advanced once
/// @param hooks language lookup and console message delivery
/// @quirk The first missing label ends the list. An empty list still selects DEATH1.
void ui_hud_post_death_text(
    const KingdomsPlayer& player, uint32_t& random_state, const DeathTextHooks& hooks
);

} // namespace oa::kingdoms::ui::hud
