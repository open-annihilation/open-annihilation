// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/platform/display_modes.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::text::modern {
struct Hooks;
}

namespace oa::kingdoms::ui::screens_options {

using Size = oa::platform::display_modes::Size;

/// What the Visual page's size slider shows. The host keeps the size.
struct ScreenSizes {
    std::vector<Size> offered{}; ///< the sizes after Desktop, narrower first
    Size shown{};                ///< the size the game shows at; zero by zero for Desktop
};

/// Device code of F1. The next eleven function keys follow it.
inline constexpr int32_t function_key_1 = 0x4000003a;

/// The number of a device key in the game's key table, which a battle searches it by.
///
/// Letters, digits and the first twelve function keys fold in Shift, Control
/// and Alt. Pause uses its own binding. Every other key is unchanged.
/// A digit with both Control and Alt has no binding, which is code 0.
[[nodiscard]] int32_t battle_binding_code(int32_t key, bool shift, bool control, bool alt) noexcept;

/// The Visual page's choices a battle plays by.
struct BattleVisuals {
    uint8_t show_blood{};    ///< one to spray and draw blood, zero for none
    uint8_t anti_alias{1};   ///< one to draw finished structures smoothed, zero for not
    uint8_t damage_bars{};   ///< one to draw the health of the player's units under them
    uint8_t draw_shadows{1}; ///< one to draw the shadows of units and scenery
    uint8_t shading{1};      ///< one to shade the faces of models by the light
};

/// Reads the Visual page's choices as a battle plays them: the saved ones, or
/// the language's defaults, which show no blood in German.
/// @param preferences the player's saved options and interface language
/// @return the choices
[[nodiscard]] BattleVisuals battle_visuals(const platform::Options& preferences);

/// Reads the saved choices of the Interface page as a battle plays them, and the two it
/// has no control for: the default Alt setting and the clock on the screen. The button for
/// orders is left at its default. The start of a network match puts Game Speed back to 10.
/// @param preferences the player's saved options
/// @return the choices, each at its default when it is not saved
[[nodiscard]] frontend::messages::InterfaceSettings
battle_interface(const platform::Options& preferences);

/// Two columns of a read-only information list, in display order.
struct Row {
    std::string left;
    std::string right;
};

/// The options dialog or an information panel. The installed controls keep
/// their own pictures, fonts, help and names. Coordinates are menu pixels.
class Screen {
  public:

    /// Loads Options on Interface, keeping edits private until OK.
    /// The store and preferences must outlive the screen.
    /// The Visual page opens at the size in `sizes`, and reads Custom for one
    /// it does not offer.
    Screen(const AssetStore& store, platform::Options& preferences, ScreenSizes sizes = {});

    /// Opens Game Information. The installed shell determines which pages the
    /// player can select. With a briefing it opens on that page. Without one it
    /// opens on Game Settings, and its Briefing button is dark and only shows its help.
    /// `modern_fonts` measure the rows the installed fonts cannot spell, and outlive the screen.
    Screen(
        AssetStore& store,
        std::span<const Row> rows,
        const std::string& language = {},
        std::string briefing = {},
        const text::modern::Hooks* modern_fonts = nullptr
    );

    /// Releases the screen and any edits still pending.
    ~Screen();

    /// Gives the screen the host's player for the sounds its controls name.
    /// Without one the screen is silent.
    /// @param play called with the sound's name as the installed screen spells it, and with
    /// whether a key pressed the control and closes the screen with it
    void on_sound(std::function<void(const std::string& name, bool closing)> play);

    /// Puts Game Speed at the speed of the battle the options stand on, and tells the
    /// battle of each step the player takes. Called once, on a new screen of Options.
    /// @param speed the battle's speed, 0 to 20
    /// @param step called with the old and the new speed; returns the speed to keep
    void follow_speed(int32_t speed, std::function<int32_t(int32_t from, int32_t to)> step);

    /// The speed for the battle once the player has accepted the edits.
    /// @return the speed; empty when no battle is followed
    [[nodiscard]] std::optional<int32_t> followed_speed() const;

    /// Tells whether the player left Game Speed somewhere else than where it opened.
    /// @return true when a battle is followed and its speed is to change
    [[nodiscard]] bool changed_speed() const;

    /// The resource taking input, without its directory or extension.
    [[nodiscard]] std::string_view page() const;
    /// The installed controls in drawing order, including the dialog picture.
    [[nodiscard]] oa::formats::gui::Widget drawing() const;
    /// Highlights help and drags a captured thumb.
    /// @param x the pointer's column
    /// @param y its row
    void move(int32_t x, int32_t y);
    /// Tells whether the screen stands at a place.
    /// @param x the place's column
    /// @param y its row
    [[nodiscard]] bool covers(int32_t x, int32_t y) const;
    /// Captures a control under the pointer.
    void press(int32_t x, int32_t y);
    /// Activates the pressed control if still over it, or ends a drag.
    void release(int32_t x, int32_t y);
    /// Repeats a held track or arrow once its delay has passed.
    /// @return true if the screen needs repainting
    [[nodiscard]] bool pulse();
    /// Steps the focused slider.
    /// @param increase true for right and up, false for left and down
    void arrow(bool increase);
    /// Routes a key to the active dialog, including localized confirmation shortcuts.
    void key(int32_t code);
    /// Sends Enter or Escape. The cursor confirmation inhibits Enter.
    void finish(bool escape);
    /// True once the owner should uncover the previous screen.
    [[nodiscard]] bool closed() const;
    /// True if the player saved the edits.
    [[nodiscard]] bool accepted() const;
    /// The size the player chose on the Visual page, by the slider or its
    /// Defaults button: the one the page shows. Zero by zero means Desktop.
    ///
    /// @return the size; empty when the player chose none
    [[nodiscard]] std::optional<Size> chosen_size() const;
    /// Whether the system should draw the game's cursor.
    [[nodiscard]] bool hardware_cursor() const;

  private:

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace oa::kingdoms::ui::screens_options
