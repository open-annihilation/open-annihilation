// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's pointer and keys. The menu's controls are built as the
// core's window records (a desktop, the menu's panel and one window per
// control) and every pointer move, press, release and key is routed through
// the interface toolkit's shared desktop route over the gui module's toolkit
// access, as the game routes them: the window under the pointer becomes the
// hover, a press goes to the control under it, a pressed button holds the
// capture until it is released. Options and Exit show their pressed state
// while held over them and act only when released over them; the four movie
// buttons act when pressed inside their own hit boxes. The help line shows
// the help caption of the control under the pointer.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms {
struct KingdomsGame;
struct KingdomsUnit;
struct KingdomsUnitDef;

namespace present::surface {
class Frame;
}

namespace data::defs_units {
struct LoadedWeapon;
}

namespace data::defs_effects {
class AnimationCache;
}
} // namespace oa::kingdoms

namespace oa::kingdoms::ui::hud {
struct InfoHooks;
struct BattleFrameHooks;
struct HudSelection;
} // namespace oa::kingdoms::ui::hud

namespace oa::kingdoms::app {
struct PictureCache;

/// One pointer or key event, in the menu's 640x480 coordinates.
struct MenuEvent {
    /// What happened.
    enum class Kind : uint8_t {
        move,    ///< the pointer moved to (x, y)
        press,   ///< the left button went down at (x, y)
        release, ///< the left button came up at (x, y)
        key,     ///< a key went down
        key_up,  ///< a key came up
        pad,     ///< a gamepad button went down
    };
    Kind kind{};
    int32_t x{}; ///< the pointer's column
    int32_t y{}; ///< the pointer's row
    /// A key's SDL code or a gamepad button's SDL number.
    int32_t key{};
    bool system{}; ///< system key chord during a movie
};

/// The key codes the menu reads.
namespace menu_keys {
/// The Enter key.
inline constexpr int32_t enter = 0x0d;
/// The Escape key.
inline constexpr int32_t escape = 0x1b;
/// SDL navigation keys, also taken by the menu without a window.
inline constexpr int32_t tab = 9;
inline constexpr int32_t f2 = 0x4000003b;
inline constexpr int32_t right = 0x4000004f;
inline constexpr int32_t left = 0x40000050;
inline constexpr int32_t down = 0x40000051;
inline constexpr int32_t up = 0x40000052;
/// Left and right modifier keys are released independently.
inline constexpr int32_t left_ctrl = 0x400000e0;
inline constexpr int32_t left_shift = 0x400000e1;
inline constexpr int32_t right_ctrl = 0x400000e4;
inline constexpr int32_t right_shift = 0x400000e5;
} // namespace menu_keys

/// The menu's key code of a key code as SDL gives it: its character for
/// Enter, Escape, the space bar, a letter or a digit, or the code of a navigation key or F2; 0 for any other key,
/// which the menu does not take.
///
/// @param keycode the key code
/// @return the menu's key code, or 0
[[nodiscard]] int32_t menu_key(uint32_t keycode) noexcept;

/// The box inside a movie button that takes the pointer.
struct HitBox {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
};

/// The hit box the main menu gives a movie button, if the name is one of its
/// four: PlayStory 289,217 62x168; PlayPlayer 487,216 63x157; PlayComputer
/// 71,219 101x158; Credits 124,42 71x130.
///
/// @param name the control's name
/// @param[out] box the box, when it is one
/// @return true for a movie button
[[nodiscard]] bool movie_hit_box(std::string_view name, HitBox& box) noexcept;

/// Rewrites a caption's "to Windows" as "to the system": the engine runs on
/// more than one system. Other text is kept as it is.
///
/// @param caption the game's caption
/// @return the caption as the engine shows it
[[nodiscard]] std::string cross_platform_caption(std::string_view caption);

/// A screen change requested by a menu control.
enum class MenuAction : uint8_t {
    none,
    story,
    accept,
    choose,
    next_page,
    prior_page,
    setup,
    multiplayer,
    host,
    refresh,
    join,
    play,
    previous,
};

/// The main menu's controls as window records, and what the pointer and keys
/// do to them.
class MenuInput {
  public:

    /// Builds the records from the screen's first control and its children:
    /// each control's rectangle, flags, name, state, state count, sounds and
    /// help caption. Options and Exit are plain buttons; PlayStory,
    /// PlayPlayer, PlayComputer and Credits are movie buttons with their hit
    /// boxes; HelpText is the help line.
    ///
    /// @param root the screen's first control
    /// @param demo the demo's files for the life of this menu, null for the full game
    explicit MenuInput(const oa::formats::gui::Widget& root, const oa::AssetStore* demo = nullptr);
    /// Lets go of the records.
    ~MenuInput();
    MenuInput(const MenuInput&) = delete;
    MenuInput& operator=(const MenuInput&) = delete;

    /// Centers the installed result window in the play area.
    /// @param[in,out] desktop battle desktop with its result child
    /// @param frame full display including the side and bottom bars
    static void
    center_result(oa::formats::gui::Widget& desktop, const present::surface::Frame& frame);

    /// The match's packed selection and services used by the command buttons.
    struct Orders {
        const ui::hud::HudSelection& selection;
        std::span<const KingdomsUnit> units;
        std::span<const KingdomsUnit* const> selected;
        std::span<const data::defs_units::LoadedWeapon> weapons;
        const ui::hud::BattleFrameHooks& battle;
        AssetStore& files;
    };

    /// Applies the HUD's selection and resource state to the installed unit panel.
    /// @param[in,out] root installed InGameDesktop and panel descriptions
    /// @param game live seats and local resource history
    /// @param inspected hovered or single selected unit
    /// @param playfield whether the pointer is over the battle view
    /// @param info match resource history service
    /// @param orders selected units and their command menu services
    static void update_unit_menu(
        oa::formats::gui::Widget& root,
        const KingdomsGame& game,
        const KingdomsUnit* inspected,
        bool playfield,
        ui::hud::InfoHooks info,
        const Orders& orders
    );

    /// Rebuilds the battle desktop's build menu for a single selected builder.
    /// @param[in,out] root installed interface
    /// @param files mounted game data
    /// @param[in,out] cache menu font and artwork cache
    /// @param[in,out] frame active screen
    /// @param[in,out] animations match archive cache
    /// @param types match definitions
    /// @param products indices in the builder's menu order
    /// @return the desktop retaining the displayed buttons for input, or null if absent
    static std::unique_ptr<MenuInput> update_build_menu(
        formats::gui::Widget& root,
        AssetStore& files,
        PictureCache& cache,
        present::surface::Frame& frame,
        data::defs_effects::AnimationCache& animations,
        std::span<const KingdomsUnitDef> types,
        std::span<const uint16_t> products
    );

    /// Returns the installed unit name when a press and release hit the same build button.
    /// @param event pointer input on the displayed desktop
    /// @param[in,out] pressed button that took the press, cleared on release
    /// @return the chosen product or an empty string
    std::string choose_build(const MenuEvent& event, std::string& pressed);

    /// Routes one event through the desktop.
    ///
    /// @param event the event
    /// @return true when a control's state or the help line changed
    bool handle(const MenuEvent& event);

    /// The state a child of the root is in now.
    ///
    /// @param index the child's index, in the screen file's order
    /// @return its state index
    [[nodiscard]] int32_t state(std::size_t index) const;

    /// Returns the player name typed into the current dialog.
    /// @return name from the single-line edit, empty on other screens
    [[nodiscard]] std::string player_name() const;

    /// The index of the help line among the root's children, or the count of
    /// children when the menu has none.
    [[nodiscard]] std::size_t help_line() const noexcept;

    /// The help line's text now: the help caption of the control under the
    /// pointer, through cross_platform_caption; empty when the pointer is
    /// over no control that has one.
    [[nodiscard]] const std::string& help_text() const noexcept;

    /// The name of the window under the pointer, empty for none.
    [[nodiscard]] std::string hover_name() const;

    /// The pointer's column.
    [[nodiscard]] int32_t pointer_x() const noexcept;

    /// The pointer's row.
    [[nodiscard]] int32_t pointer_y() const noexcept;

    /// True once Exit was clicked.
    [[nodiscard]] bool quit() const noexcept;

    /// Takes the pending navigation request once.
    ///
    /// @return the requested action or none
    [[nodiscard]] MenuAction take_action() noexcept;

    /// The lines that say what each click did, since the last call: Exit
    /// ends the game and demo selections report what they opened.
    ///
    /// @return the lines, in order; the list is then emptied
    [[nodiscard]] std::vector<std::string> take_reports();

    /// Takes the selected control name after the toolkit has released capture.
    /// @return the command for the owning screen, or an empty string
    [[nodiscard]] std::string take_choice();

    /// The sounds the menu would have played, in order, by file name: the
    /// start opens no audio device.
    [[nodiscard]] const std::vector<std::string>& sounds() const noexcept;

  private:

    struct Records;
    std::unique_ptr<Records> records_;
};

} // namespace oa::kingdoms::app
