// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A dialogue the online session shows over the War Room. The multiplayer
// screens load its installed panel, route the player's input to it and draw
// it. The session keeps what it shows and what its buttons do. Extensions
// include this header alone, so it names nothing of the online client.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::screens_multiplayer {

/// The sample a dialogue's picture leaves see-through.
inline constexpr uint16_t dialogue_clear_sample = 0x7c1f;

/// A picture drawn over one of the panel's controls, its corner at the control's.
struct DialoguePicture {
    /// The control the picture covers.
    std::string_view control{};
    /// Columns and rows of `samples`.
    int32_t width{}, height{};
    /// Frame samples, top row first. dialogue_clear_sample is not drawn.
    std::span<const uint16_t> samples{};
};

/// A sentence the player reads over the dialogue.
struct DialogueNotice {
    std::string text{};
    bool asks{}; ///< the box has Ok and Cancel, and Ok calls WarRoomDialogue::agree()
};

/// A page's place under its slider.
struct DialogueScroll {
    /// The slider that moves the page. Empty when the dialogue has none.
    std::string_view slider{};
    /// Steps between the first and last places; 0 when the page fits.
    int32_t last{};
    /// Steps below the first place.
    int32_t position{};
};

/// The dialogue shown over the War Room, or the last of several.
class WarRoomDialogue {
  public:

    virtual ~WarRoomDialogue() = default;

    /// Returns the installed screen to show; empty when no dialogue is open.
    [[nodiscard]] virtual std::string_view screen() const = 0;

    /// Fills a newly loaded panel.
    /// @param[in,out] panel the panel, its controls in file order
    /// @param files the installed game files
    virtual void opened(formats::gui::Widget& panel, const AssetStore& files) = 0;

    /// Shows what the session learned since the last call.
    /// @param[in,out] panel the panel showing
    /// @param files the installed game files
    /// @return true when the panel, a picture or the scroll range changed
    virtual bool refresh(formats::gui::Widget& panel, const AssetStore& files) = 0;

    /// Takes a press of a button, after a check box has changed its face.
    /// @param[in,out] panel the panel showing, with the text the player typed
    /// @param control the control's name
    virtual void press(formats::gui::Widget& panel, std::string_view control) = 0;

    /// Closes the dialogue showing without sending anything.
    virtual void dismiss() = 0;

    /// Takes the next sentence for the player.
    /// @return the sentence; its text is empty when none is waiting
    [[nodiscard]] virtual DialogueNotice take_notice() = 0;

    /// Takes the player's Ok to the question taken last.
    virtual void agree() = 0;

    /// Returns the most characters an entry holds.
    /// @param control the entry's name
    [[nodiscard]] virtual std::size_t text_limit(std::string_view control) const = 0;

    /// Tells whether an entry shows asterisks for what is typed.
    /// @param control the entry's name
    [[nodiscard]] virtual bool masked(std::string_view control) const = 0;

    /// Returns the pictures over the panel, kept until the next call that changes them.
    [[nodiscard]] virtual std::span<const DialoguePicture> pictures() const = 0;

    /// Returns the page's range and place.
    [[nodiscard]] virtual DialogueScroll scroll() const = 0;

    /// Moves the page.
    /// @param position steps below the first place
    virtual void scroll_to(int32_t position) = 0;
};

} // namespace oa::kingdoms::ui::screens_multiplayer
