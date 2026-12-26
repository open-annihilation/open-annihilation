// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One dialogue out of two, for the game's single War Room dialogue.
#pragma once

#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_warroom {

/// Screens and the dialogues that can open over them.
///
/// The dialogue over the screens takes the player's input until it closes.
/// The screens under it keep their window and their lists.
class FrontDialogue final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    using Dialogue = oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue;

    /// Which pictures are drawn while a dialogue is open over the screens.
    enum class Pictures : uint8_t {
        front, ///< those of the dialogue in front
        both   ///< those of the screens too, whose controls have other names
    };

    /// @param over the dialogue in front while it has a screen
    /// @param under the screens it opens over
    /// @param pictures whose pictures are drawn while it is open
    FrontDialogue(Dialogue& over, Dialogue& under, Pictures pictures = Pictures::front)
        : over_(over), under_(under), drawn_(pictures) {}

    /// Returns the installed screen in front; empty when none is open.
    [[nodiscard]] std::string_view screen() const override { return front().screen(); }

    /// Returns the panel of the screen in front; empty when the game installs it.
    [[nodiscard]] std::string_view layout() const override { return front().layout(); }

    /// Fills a newly loaded panel.
    ///
    /// @param[in,out] panel the panel, its controls in file order
    /// @param files the installed game files
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override {
        front().opened(panel, files);
    }

    /// Shows what changed since the last call.
    ///
    /// @param[in,out] panel the panel showing
    /// @param files the installed game files
    /// @return true when something on the screen changed
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override {
        return front().refresh(panel, files);
    }

    /// Takes a press of a button.
    ///
    /// @param[in,out] panel the panel showing
    /// @param control the control's name
    void press(oa::formats::gui::Widget& panel, std::string_view control) override {
        front().press(panel, control);
    }

    /// Closes the dialogue in front without sending anything.
    void dismiss() override { front().dismiss(); }

    /// Returns what the player is to read in a message box, once.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override {
        for (Dialogue* from : {&over_, &under_})
            if (auto notice = from->take_notice(); !notice.text.empty()) {
                told_ = from;
                return notice;
            }
        return {};
    }

    /// Goes on after the player accepts the question shown last, in the dialogue that asked.
    void agree() override {
        Dialogue* asked = std::exchange(told_, nullptr);
        (asked != nullptr ? *asked : front()).agree();
    }

    /// Returns the most characters an entry holds.
    ///
    /// @param control the entry's name
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override {
        return front().text_limit(control);
    }

    /// Tells whether an entry shows asterisks.
    ///
    /// @param control the entry's name
    [[nodiscard]] bool masked(std::string_view control) const override {
        return front().masked(control);
    }

    /// Returns the pictures over the panels, until the next call.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override {
        if (drawn_ == Pictures::front || over_.screen().empty())
            return front().pictures();
        together_.clear();
        for (const Dialogue* from : {&under_, &over_}) {
            const auto shown = from->pictures();
            together_.insert(together_.end(), shown.begin(), shown.end());
        }
        return together_;
    }

    /// Returns the range and place of the page in front.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override {
        return front().scroll();
    }

    /// Moves the page.
    ///
    /// @param position steps below the first place
    void scroll_to(int32_t position) override { front().scroll_to(position); }

    /// Takes the player's move of a slider that is not the page's.
    ///
    /// @param[in,out] panel the panel showing
    /// @param slider the slider's name
    /// @param value its new value
    void slid(oa::formats::gui::Widget& panel, std::string_view slider, int32_t value) override {
        front().slid(panel, slider, value);
    }

    /// The console under the dialogues owns the gathering throughout a battle.
    void set_public_chat(bool enabled) override { under_.set_public_chat(enabled); }

    /// Lets the console handle directed commands from the battle room.
    /// @param text the trimmed input line
    /// @return true when the command consumed the line
    [[nodiscard]] bool battle_command(std::string_view text) override {
        return under_.battle_command(text);
    }

    /// Sends a public line from the battle room.
    void say_in_gathering(std::string_view text) override { under_.say_in_gathering(text); }

    /// Takes the gathering's lines for the battle room.
    [[nodiscard]] std::vector<oa::kingdoms::ui::screens_multiplayer::DialogueRow>
    take_gathering_chat() override {
        return under_.take_gathering_chat();
    }

    /// Returns the lists showing: those of the screens, or the front
    /// dialogue's while the screens show none.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialogueList>
    lists() const override {
        const auto below = under_.lists();
        return below.empty() && !over_.screen().empty() ? over_.lists() : below;
    }

    /// Takes the player's choice of a row.
    ///
    /// @param[in,out] panel the panel showing
    /// @param list the list box's name
    /// @param row the row, from 0
    void choose(oa::formats::gui::Widget& panel, std::string_view list, int32_t row) override {
        front().choose(panel, list, row);
    }

    /// Takes a press on a row.
    ///
    /// @param[in,out] panel the panel showing
    /// @param list the list box's name
    /// @param pressed the row, the place and the button
    void press_row(
        oa::formats::gui::Widget& panel,
        std::string_view list,
        const oa::kingdoms::ui::screens_multiplayer::DialogueRowPress& pressed
    ) override {
        front().press_row(panel, list, pressed);
    }

    /// Takes a press that landed on none of the panel's controls.
    ///
    /// @param[in,out] panel the panel showing
    /// @param x the pointer's column on the screen
    /// @param y the pointer's row on the screen
    /// @param secondary true for the secondary button
    void
    pressed_away(oa::formats::gui::Widget& panel, int32_t x, int32_t y, bool secondary) override {
        front().pressed_away(panel, x, y, secondary);
    }

    /// Takes the second press of a double click on none of the panel's controls.
    ///
    /// @param[in,out] panel the panel showing
    /// @param x the pointer's column on the screen
    /// @param y the pointer's row on the screen
    void pressed_twice(oa::formats::gui::Widget& panel, int32_t x, int32_t y) override {
        front().pressed_twice(panel, x, y);
    }

    /// Takes the pointer's place each time it moves.
    ///
    /// @param[in,out] panel the panel showing
    /// @param x the pointer's column on the screen
    /// @param y the pointer's row on the screen
    void moved(oa::formats::gui::Widget& panel, int32_t x, int32_t y) override {
        front().moved(panel, x, y);
    }

    /// Takes a key before the panel's entries and lists.
    ///
    /// @param[in,out] panel the panel showing
    /// @param code the character, or the toolkit's code of an arrow or editing key
    /// @return false to let the entries and lists have it
    bool key(oa::formats::gui::Widget& panel, int32_t code) override {
        return front().key(panel, code);
    }

    /// Takes the pointer's move to another control.
    ///
    /// @param[in,out] panel the panel showing
    /// @param control the name of the button under the pointer; empty for none
    void pointed(oa::formats::gui::Widget& panel, std::string_view control) override {
        front().pointed(panel, control);
    }

    /// Takes Enter before the panel's own button for it.
    ///
    /// @param[in,out] panel the panel showing
    /// @return false to press that button
    bool entered(oa::formats::gui::Widget& panel) override { return front().entered(panel); }

    /// Tells whether a screen under the one showing is still open.
    ///
    /// @param screen a screen one of the dialogues showed before
    [[nodiscard]] bool holds(std::string_view screen) const override {
        return over_.holds(screen) && under_.holds(screen);
    }

    /// Shows what changed on a screen that stands under the one in front.
    ///
    /// @param screen the screen
    /// @param[in,out] panel its panel
    /// @return true when the panel changed
    bool refresh_under(std::string_view screen, oa::formats::gui::Widget& panel) override {
        const bool over = over_.refresh_under(screen, panel);
        return under_.refresh_under(screen, panel) || over;
    }

    /// Returns the window that stands on the war console.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueWindow window() const override {
        return under_.window();
    }

    /// Returns the picture that covers the screens behind the dialogue in front.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueIcon backdrop() const override {
        return front().backdrop();
    }

    /// Tells whether the dialogue in front hides the pointer.
    [[nodiscard]] bool pointer_hidden() const override { return front().pointer_hidden(); }

    /// Tells, once, that the player leaves the War Room from either dialogue.
    [[nodiscard]] bool leaves() override {
        const bool over = over_.leaves();
        return under_.leaves() || over;
    }

  private:

    /// Returns the dialogue that takes the player's input.
    [[nodiscard]] Dialogue& front() const { return over_.screen().empty() ? under_ : over_; }

    Dialogue& over_;
    Dialogue& under_;
    Pictures drawn_{};
    Dialogue* told_{}; ///< the one whose notice was taken last
    /// The pictures of both, as the last call of pictures() gave them.
    mutable std::vector<oa::kingdoms::ui::screens_multiplayer::DialoguePicture> together_{};
};

} // namespace oa::boneyards::kingdoms_warroom
