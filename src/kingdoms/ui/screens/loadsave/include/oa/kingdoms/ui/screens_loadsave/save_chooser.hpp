// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved-game dialog above the paused menu.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::screens_loadsave {

/// The mission kinds used by the pause menu and the saved game reader.
enum class SaveMode { campaign = 1, skirmish = 2, multiplayer = 3 };

/// A validated selection for the match owner. A load can also set a unit limit.
struct SaveRequest {
    bool loading{};
    SaveMode mode{SaveMode::skirmish};
    std::filesystem::path path{};
    std::optional<int32_t> max_units{};
    std::string campaign{};
};

/// The active player's save directory and the receiver of accepted requests.
struct SaveSession {
    std::filesystem::path folder{};
    SaveMode mode{SaveMode::skirmish};
    std::string player{};
    std::function<void(const SaveRequest&)> accept{};
    /// Resolves a saved mission title against the active campaign book.
    std::function<bool(std::string_view book, std::string_view mission)> chapter{};
    /// The size of the battle's picture the dialog opens over, in the middle of
    /// its battlefield; zero by zero opens it in the middle of the menus' screen.
    int32_t battle_width{};
    int32_t battle_height{};
    /// The installed game's folder of saves like those in `folder`, empty for none. Load lists its
    /// saves too, but for one whose name `folder` also has. They are only read, never deleted or
    /// replaced.
    std::filesystem::path installed{};
    /// Measures a text in pixels in the font of the name's control. Without it the name is
    /// held to its length alone.
    std::function<int32_t(const formats::gui::Widget& control, const std::string& text)>
        text_width{};
    /// Plays a sound the dialog's controls name. Without it the dialog is silent.
    /// `closing` tells that a key pressed the control and closes the dialog with it.
    std::function<void(const std::string& file, bool closing)> sound{};
};

/// One installed dialog. A match owner consumes the requested path on acceptance.
class Chooser {
  public:

    /// A save or restore request still needs the match that owns it.
    enum class Action { none, cancel, save, load, corrupt };

    /// Opens from a LoadGame or SaveGame button.
    /// @param assets current game's mounted archives
    /// @param session current profile, mode and match owner
    /// @param button name of the activated control
    Chooser(const AssetStore& assets, SaveSession session, std::string_view button);

    /// Releases the panel, file list and any open preview.
    ~Chooser();

    /// Routes pointer and keyboard messages to the active dialog.
    /// @param event desktop message in screen coordinates
    /// @param held the modifier keys held with a key press
    void input(const gui::WindowMessage& event, gui::LineModifiers held = {});

    /// Tells whether the dialog stands at a place.
    /// @param x the place's column on the screen
    /// @param y its row
    [[nodiscard]] bool covers(int32_t x, int32_t y) const;

    /// Goes on with a button held on the list's bar: beside the knob the list moves until the
    /// knob is under the pointer, and on an arrow until the end of the list.
    /// @param count the pulses due since the last call, thirty a second (see gui::panel::HeldPulses)
    /// @return whether the list has moved
    bool pulse(uint32_t count);

    /// Returns the panel with the visible rows and captions for drawing.
    [[nodiscard]] formats::gui::Widget panel() const;

    /// Returns the action, or none while the dialog is open.
    [[nodiscard]] Action action() const;
    /// Takes what the last input or the opening has to tell the player in a message box. The
    /// dialog may still be open: a name it refuses can be typed anew once the box is answered.
    /// @return the text or its label in the game's text file, empty without one
    [[nodiscard]] std::string take_notice();
    /// Returns the current 16-bit radar preview, empty between missions.
    [[nodiscard]] std::span<const uint16_t> radar() const;
    /// Returns the row length in samples for the preview.
    [[nodiscard]] int32_t radar_width() const;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::kingdoms::ui::screens_loadsave
