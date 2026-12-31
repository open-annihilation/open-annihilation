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

#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/screens_mainmenu.hpp"
#include "oa/kingdoms/ui/text/captions.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"

#include <optional>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace oa::kingdoms::ui::gui {
struct WindowMessage;
}

namespace oa::kingdoms::ui::screens_dialogs {
class Screen;
}

namespace oa::kingdoms::platform {
class Options;
}

namespace oa::kingdoms {
struct KingdomsGame;
struct KingdomsWindow;
struct KingdomsListBox;
struct KingdomsSingleEdit;
struct KingdomsMatchSettings;
struct KingdomsPlayer;
struct KingdomsUnitDef;
struct KingdomsUnit;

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

namespace oa::kingdoms::sim::orders {
struct CommandIssue;
}

namespace oa::kingdoms::ui::console {
struct CommandContext;
struct CommandLine;
} // namespace oa::kingdoms::ui::console

namespace oa::kingdoms::ui::gui {
struct DesktopRecords;
struct UnitLinkReader;
} // namespace oa::kingdoms::ui::gui

namespace oa::kingdoms::ui::hud {
struct Desktop;
struct InfoHooks;
struct BuildControls;
struct DispatchHooks;
struct PressedLamps;
struct HudSelection;
struct BattleFrameHooks;
} // namespace oa::kingdoms::ui::hud

namespace oa::kingdoms::app {

struct InterfaceLabels;
struct PictureCache;
class GameSound;

/// Converts menu input to the chooser's desktop coordinates and key codes.
/// @param event event from the window or input script
/// @param[in,out] dragging whether the left button is down
/// @param[out] message desktop event when handled
/// @return true for pointer events and key presses
[[nodiscard]] bool
chooser_message(const MenuEvent& event, bool& dragging, ui::gui::WindowMessage& message);

/// The buttons of the battle menu that only some matches give. The others are greyed.
struct BattleMenuButtons {
    bool save{};      ///< the match accepts Save Game
    bool load{};      ///< the match accepts Load Game
    bool diplomacy{}; ///< a network battle
    bool control{};   ///< the player may put others out of the battle
};

/// The sound files a screen's controls name.
/// @param root the screen
/// @return the files, in the controls' order
[[nodiscard]] std::vector<std::string> sounds_named(const formats::gui::Widget& root);

/// Tells whether a key that closes a box is heard.
///
/// Such a key presses the box's button and lets it go at once. The box drops its
/// sounds as it closes, which cuts the button's off unless a screen that stays
/// open names the same file.
/// @param beneath the files the screens under the box name
/// @param file the button's sound
/// @return whether one of them is that file
[[nodiscard]] bool outlasts_box(std::span<const std::string> beneath, std::string_view file);

/// The key codes the menu reads.
namespace menu_keys {
/// The Enter key.
inline constexpr int32_t enter = 0x0d;
/// The Escape key.
inline constexpr int32_t escape = 0x1b;
/// SDL navigation keys, also taken by the menu without a window.
inline constexpr int32_t tab = 9;
/// The application Settings shortcut, after the platform checks its modifiers.
inline constexpr int32_t settings = ',';
inline constexpr int32_t f1 = 0x4000003a;
/// The F2 key.
inline constexpr int32_t f2 = 0x4000003b;
inline constexpr int32_t left_command = 0x400000e3;
inline constexpr int32_t right_command = 0x400000e7;
inline constexpr int32_t del = 0x7f;
inline constexpr int32_t home = 0x4000004a;
inline constexpr int32_t page_up = 0x4000004b;
inline constexpr int32_t end = 0x4000004d;
inline constexpr int32_t page_down = 0x4000004e;
inline constexpr int32_t right = 0x4000004f;
inline constexpr int32_t left = 0x40000050;
inline constexpr int32_t down = 0x40000051;
inline constexpr int32_t up = 0x40000052;
/// Left and right modifier keys are released independently.
inline constexpr int32_t left_ctrl = 0x400000e0;
inline constexpr int32_t left_shift = 0x400000e1;
inline constexpr int32_t left_alt = 0x400000e2;
inline constexpr int32_t right_ctrl = 0x400000e4;
inline constexpr int32_t right_shift = 0x400000e5;
inline constexpr int32_t right_alt = 0x400000e6;
} // namespace menu_keys

/// The character a key gives with Shift held, on a United States keyboard. A
/// window gives the text itself, in the player's own layout; this is for the
/// lines whose characters come from the keys.
///
/// @param key the key's own character, `/` for example
/// @return the character with Shift, `?` for it, or the key where Shift changes nothing
[[nodiscard]] int32_t shifted_key(int32_t key) noexcept;

/// The menu's key code of a key code as SDL gives it: its character for
/// Enter, Escape, Backspace, comma, the space bar, a letter or a digit, or
/// the code of a navigation key, Control, Command or F2. Other keys produce zero.
///
/// @param keycode the key code
/// @return the menu's key code, or 0
[[nodiscard]] int32_t menu_key(uint32_t keycode) noexcept;

namespace menu = oa::kingdoms::ui::screens_mainmenu;
using menu::HitBox;
using menu::Role;
using menu::movie_hit_box;
using oa::kingdoms::ui::text::cross_platform_caption;

/// Maps a menu navigation key to the code the setup desktop receives.
/// @param key device key accepted by menu_key
/// @return the setup key, with character keys unchanged
[[nodiscard]] int32_t setup_key(int32_t key) noexcept;

/// A screen change requested by a menu control.
enum class MenuAction : uint8_t {
    none,
    story,
    accept,
    choose,
    next_page,
    prior_page,
    setup,
    player_side,
    computer_side,
    player_name,
    player_team,
    player_colour,
    multiplayer,
    host,
    refresh,
    join,
    toggle_ready,
    room_rule,
    play,
    chat,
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
    /// @param demo whether this is the demo's menu, whose Play an Opponent only
    ///     says what the full game adds
    /// @param owner the game's panel and movie services, if attached
    /// @param sound session mixer, null for control inspection
    /// @param adventure whether this is a campaign panel
    /// @param setup true when the setup owner handles child activations
    explicit MenuInput(
        const oa::formats::gui::Widget& root,
        bool demo = false,
        menu::MenuSession* owner = nullptr,
        GameSound* sound = nullptr,
        bool adventure = false,
        bool setup = false
    );

    /// Takes the child index passed to the setup owner by the last event.
    /// @return the activated child, or none when the menu handled the event itself
    [[nodiscard]] std::optional<std::size_t> take_setup_child() noexcept;

    /// Builds a modal desktop for a loaded message screen.
    ///
    /// @param[in,out] screen receives the answer and outlives this desktop
    /// @param requester desktop to suspend and refocus on close, if present
    /// @param sound plays the buttons' sounds; a requester's own playback comes first
    explicit MenuInput(
        ui::screens_dialogs::Screen& screen,
        MenuInput* requester = nullptr,
        GameSound* sound = nullptr
    );
    /// The sound files of this menu's controls and of the screens under it.
    [[nodiscard]] std::vector<std::string> open_sounds() const;

    /// Makes the menu a box over other screens: a key that closes it is heard only
    /// as `outlasts_box` says.
    /// @param sounds the files the screens under it name, besides those already given
    void stand_over(std::vector<std::string> sounds);

    /// Plays the press of the control the screen names for Enter or Escape, for an
    /// owner that acts on the key itself.
    /// @param key the key pressed; any other key is silent
    void sound_key(int32_t key);

    /// Returns whether the active message box has asked to close.
    [[nodiscard]] bool closed() const;
    /// The focused control, in this desktop's own store.
    [[nodiscard]] uint32_t focus() const;
    /// Returns the keyboard to a control, or clears focus for a modal window.
    ///
    /// @param control previous focus on this desktop, zero for none
    void set_focus(uint32_t control);
    /// Lets go of the records.
    ~MenuInput();
    MenuInput(const MenuInput&) = delete;
    MenuInput& operator=(const MenuInput&) = delete;

    /// Installs a decoded panel at the address its constructor allocated.
    void install(const oa::formats::gui::Widget& root, KingdomsWindow& panel);

    /// Returns the desktop's active panel, including the playfield during a battle.
    KingdomsWindow& panel();

    /// Keeps the cursor position when another dialog owns input.
    void move_pointer(int32_t x, int32_t y);

    /// Loads the installed wording for help keys and captions.
    void load_language(const AssetStore& store);

    /// Takes the activation after the desktop has released pointer capture.
    [[nodiscard]] std::optional<ui::gui::WindowNotify> take_activation();

    /// Projects visible controls, including the contents of enabled groups.
    void update(oa::formats::gui::Widget& root, const std::vector<oa::formats::gui::Frame>& images);

    /// Binds the solo setup's start locations, visibility, monarch rule and unit set.
    /// @param[in,out] settings rules kept by the room for the life of the menu
    void bind_skirmish(KingdomsMatchSettings& settings);

    /// Lets the setting boxes of a network room take presses. Each one asks for
    /// MenuAction::room_rule, with the box's name as the choice.
    void bind_room_rules();

    /// Returns whether a control holds the pointer: it was pressed and not let go yet.
    [[nodiscard]] bool pressing() const;

    /// Fits the installed battle panels and their controls to the frame.
    /// @param[in,out] root desktop with the requested dimensions
    void align_battle(formats::gui::Widget& root);

    /// Finds the installed battle desktop or one of its panels.
    /// @param name window name
    /// @param kind toolkit class
    /// @return window in the layout store, or null when absent
    const KingdomsWindow* battle_panel(const char* name, const char* kind) const;

    /// The services that read this menu's windows, for a routine that is given one of them.
    [[nodiscard]] ui::gui::DesktopRecords records() const;

    /// Centers the installed result window in the play area.
    /// @param[in,out] desktop battle desktop with its result child
    /// @param frame full display including the side and bottom bars
    static void
    center_result(oa::formats::gui::Widget& desktop, const present::surface::Frame& frame);

    using UnitInput = std::variant<const MenuEvent*, const ui::console::CommandLine*>;

    /// Routes a pointer or shortcut through the displayed UnitMenu.
    /// @param input pointer message or parsed key binding
    /// @param[in,out] state command table, selection and GUI lock
    /// @param[in,out] issue order services and unit lists
    /// @param[in,out] random_state match draw state
    /// @param hooks selection, sound and weapon services
    /// @return whether a command button took the input
    bool unit_input(
        UnitInput input,
        ui::console::CommandContext& state,
        sim::orders::CommandIssue& issue,
        uint32_t& random_state,
        const ui::hud::DispatchHooks& hooks
    );

    /// The match's packed selection and services used by the command buttons.
    struct Orders {
        const ui::hud::HudSelection& selection;
        std::span<const KingdomsUnit> units;
        std::span<const KingdomsUnit* const> selected;
        std::span<const data::defs_units::LoadedWeapon> weapons;
        const ui::hud::BattleFrameHooks& battle;
        AssetStore& files;
        PictureCache& cache;
        ui::hud::PressedLamps& lamps;
    };

    /// Updates active unit labels and the battle pointer.
    /// @param now sampled desktop clock
    /// @param sequence active cursor name
    void pulse_cards(uint32_t now, std::string_view sequence);
    /// Paints unit gauges above the installed card backgrounds.
    /// @param[in,out] frame battle picture
    void draw_cards(present::surface::Frame& frame);
    /// Paints the bottom bar's background from the side panel to the left edge.
    /// @param[in,out] frame battle picture
    /// @return empty on success or a description of the problem
    [[nodiscard]] std::string draw_bottom_bar(present::surface::Frame& frame);
    /// How far the aligned unit-info group sits from its file position.
    /// @return the shift in pixels, or zero before the cards exist
    [[nodiscard]] int32_t unit_group_shift() const;
    /// Returns the active frame of the named pointer.
    /// @param name cursor sequence
    /// @return zero before the first pulse
    [[nodiscard]] int32_t cursor_frame(std::string_view name) const;

    /// Applies the HUD's selection and resource state to the installed unit panel.
    /// @param[in,out] active desktop that owns capture between frames
    /// @param[in,out] root installed InGameDesktop and panel descriptions
    /// @param game live seats and local resource history
    /// @param inspected hovered or single selected unit
    /// @param show_feature whether the card can name the feature under the pointer
    /// @param info match resource history service
    /// @param orders selected units and their command menu services
    /// @param playback session device for the command buttons
    static void update_unit_menu(
        std::unique_ptr<MenuInput>& active,
        oa::formats::gui::Widget& root,
        const KingdomsGame& game,
        const KingdomsUnit* inspected,
        bool show_feature,
        ui::hud::InfoHooks info,
        const Orders& orders,
        GameSound* playback
    );

    /// Takes the orders off the unit panel this desktop holds, as with no unit chosen.
    /// @param[in,out] menu installed description of the unit panel
    void clear_unit_menu(oa::formats::gui::Widget& menu);

    /// Rebuilds the battle desktop's build menu for a single selected builder.
    /// @param[in,out] root installed interface
    /// @param files mounted game data
    /// @param[in,out] cache menu font and artwork cache
    /// @param[in,out] frame active screen
    /// @param[in,out] animations match archive cache
    /// @param types match definitions
    /// @param labels match language for the build costs
    /// @param products indices in the builder's menu order
    /// @param playback session device for the builder panel
    /// @return the active desktop holding the buttons, empty for an absent menu
    [[nodiscard]] static std::unique_ptr<MenuInput> update_build_menu(
        formats::gui::Widget& root,
        AssetStore& files,
        PictureCache& cache,
        present::surface::Frame& frame,
        data::defs_effects::AnimationCache& animations,
        std::span<const KingdomsUnitDef> types,
        const InterfaceLabels& labels,
        std::span<const uint16_t> products,
        GameSound* playback
    );

    /// Handles a navigation key on a list in the current menu.
    /// @param[in,out] list the room or campaign list
    /// @param event desktop key press
    /// @param dragging whether the left button is held
    /// @return true when the list selection changed
    [[nodiscard]] bool
    navigate_list(KingdomsListBox& list, const MenuEvent& event, bool dragging) const;

    /// Gives the desktop owner access to this window store under the interface lock.
    /// @return the toolkit references for this desktop
    [[nodiscard]] ui::gui::DesktopRecords desktop_records() const;

    /// Checks the live desktop for blocking dialogs and opens the installed battle menu.
    /// @param[in,out] root F2 dialog with its child controls
    /// @param[in,out] game match covered by the dialog
    /// @param[in,out] settings current match rules
    /// @param[in,out] desktop input and display services for the current gesture
    /// @param frame full battle frame
    /// @param buttons the buttons this match gives besides Options, Game Information, Exit and Resume
    /// @return the active dialog, or empty if another screen blocks it
    [[nodiscard]] std::unique_ptr<MenuInput> open_battle_menu(
        formats::gui::Widget& root,
        KingdomsGame& game,
        KingdomsMatchSettings& settings,
        ui::hud::Desktop& desktop,
        const present::surface::Frame& frame,
        const BattleMenuButtons& buttons
    );

    /// Suspends the selection display for the open dialog or restores it on close.
    /// @param[in,out] battle command and cursor owner
    /// @param[in,out] desktop current input gesture
    /// @param mission_kind mode of the running match
    void update_battle_hold(MenuInput& battle, ui::hud::Desktop& desktop, int32_t mission_kind);

    /// Builds the selected exit dialog over the paused desktop.
    /// @param store mounted interface files
    /// @param[out] root loaded controls and their final positions
    /// @param frame current display
    /// @param cursors battle cursor sequences
    /// @param[in,out] cursor currently selected sequence
    /// @return modal child of this menu
    [[nodiscard]] std::unique_ptr<MenuInput> open_exit_menu(
        const AssetStore& store,
        formats::gui::Widget& root,
        const present::surface::Frame& frame,
        std::span<const uint32_t> cursors,
        uint32_t& cursor
    );

    /// Routes an event through the active battle dialog.
    /// @param event pointer or key event
    /// @return the action to take after releasing pointer capture
    BattleAction battle_menu_input(const MenuEvent& event);

    /// Draws a portrait the ground shows through.
    struct PortraitFade {
        void* context{};
        /// Mixes the portrait with what the desktop shows. Null draws the portraits solid.
        void (*draw)(
            void* context, const present::surface::Frame& portrait, int32_t x, int32_t y
        ){};
    };

    /// Paints the builder's portraits and their current queue labels.
    /// @param store mounted files
    /// @param[in,out] cache pictures and fonts used by the panel
    /// @param[in,out] frame destination frame
    /// @param selection active local selection
    /// @param desktop match and local unit array
    /// @param links live order reader
    /// @param fade draws the portraits while a site is being chosen
    /// @return empty on success or the drawing error
    [[nodiscard]] std::string draw_build_menu(
        AssetStore& store,
        PictureCache& cache,
        present::surface::Frame& frame,
        const ui::hud::HudSelection& selection,
        const ui::hud::Desktop& desktop,
        const ui::gui::UnitLinkReader& links,
        const PortraitFade& fade
    );

    /// Sends a pointer event to the selected builder's buttons.
    /// @param event pointer in desktop coordinates
    /// @param[in,out] controls local selection, order and sound services
    /// @return whether the menu took the event
    bool build_input(const MenuEvent& event, ui::hud::BuildControls& controls);

    /// Returns the installed caption for the battle control under the pointer.
    /// @param x horizontal desktop position
    /// @param y vertical desktop position
    /// @return empty when the pointer misses the controls
    [[nodiscard]] std::string battle_help(int32_t x, int32_t y) const;

    /// Copies the current button states to the drawn panel.
    /// @param[in,out] panel build panel or battle menu in the same control order
    void build_states(formats::gui::Widget& panel) const;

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

    /// Finds a live edit for drawing, in the screen file's child order.
    /// @param index child to draw
    /// @return the edit, or null if this child has no edit buffer
    [[nodiscard]] KingdomsSingleEdit* single_edit(std::size_t index);

    /// Keeps the typed line's caret in view, for a screen drawn only when it changes.
    void hold_caret();

    /// Gives the typed line the keys and shows its caret, which blinks as the screen file says,
    /// for a screen drawn on every frame.
    void wake_caret();

    /// Covers the panel as `cover` does, hides the typed line's caret and lets the pressed button
    /// up. The caret returns with `wake_caret`.
    void rest();

    /// Empties the help line of a panel a box is about to cover. A panel covered already stays so.
    void cover();

    /// Gives a covered panel the pointer back once its box is gone. The help line returns at once
    /// under a pointer that has not moved or has left the box, and otherwise when it moves next.
    /// A panel no box covered stays as it is.
    /// @param x the pointer's place across the panel's screen
    /// @param y its place down the screen
    /// @param on_box whether the box that has gone stood under the pointer
    void uncover(int32_t x, int32_t y, bool on_box);

    /// Tells a panel that has just come to the screen where the pointer stands. The control there
    /// takes a press; its help and its film wait until the pointer moves.
    /// @param x the pointer's place across the panel's screen
    /// @param y its place down the screen
    void arrive(int32_t x, int32_t y);

    /// Tells whether this is the battle room, whose keys write a chat line.
    [[nodiscard]] bool chatting() const noexcept;

    /// Replaces the battle room's chat line and shows a notice in the help line.
    /// The notice stays until the pointer moves. Other panels ignore the call.
    /// @param text the line to go on writing, empty once a line has been taken
    /// @param notice what to show, empty for the help of the control under the pointer
    void set_chat(std::string_view text, std::string notice);

    /// Returns the player name, search address or chat line typed into the current dialog.
    /// @return text from the single-line edit, empty on other screens
    [[nodiscard]] std::string edit_text() const;

    /// Puts a host name into the address edit without writing the preferences.
    /// @param text the host name, clipped to the edit's limit
    void set_address_text(std::string_view text);

    /// Exchanges the address edit with the current game options.
    /// @param[in,out] game local network game
    /// @param[in,out] options settings shared by the connection dialogs
    /// @param load fill the edit on open or remember its contents on acceptance
    void exchange_address(KingdomsGame& game, platform::Options& options, bool load);

    /// The index of the help line among the root's children, or the count of
    /// children when the menu has none.
    [[nodiscard]] std::size_t help_line() const noexcept;

    /// The help line's text now: the help caption of the control under the
    /// pointer, through cross_platform_caption; empty when the pointer is
    /// over no control that has one.
    [[nodiscard]] const std::string& help_text() const noexcept;

    /// Updates the panel's active help caption.
    /// @param[in,out] panel displayed controls
    /// @param text current hover help
    void apply_help(formats::gui::Widget& panel, const std::string& text) const;

    /// The name of the window the desktop has marked as hovered, empty for none.
    [[nodiscard]] std::string hover_name() const;

    /// Tells whether the pointer has moved onto this panel since it came to the screen.
    [[nodiscard]] bool reached() const noexcept;

    /// Finds the window under the pointer without starting its help or movie.
    /// @return the window's name, empty for none
    [[nodiscard]] std::string pointed_name() const;

    /// The pointer's column.
    [[nodiscard]] int32_t pointer_x() const noexcept;

    /// The pointer's row.
    [[nodiscard]] int32_t pointer_y() const noexcept;

    /// Takes the most recent choice, leaving no pending action.
    [[nodiscard]] menu::Selection take_selection() noexcept;

    /// Connects the Options button when the dialog is installed.
    void enable_options();
    /// Consumes the request to open Options.
    bool take_options();
    /// Consumes the pause menu's request to show Game Information.
    bool take_information();

    /// Keeps the pointer position current while a dialog owns the mouse.
    void point(int32_t x, int32_t y);

    /// True once Exit was clicked.
    [[nodiscard]] bool quit() const noexcept;

    /// Takes the pending navigation request once.
    ///
    /// @return the requested action or none
    [[nodiscard]] MenuAction take_action() noexcept;

    /// The battle-room row of the last `player_name`, `player_side`,
    /// `computer_side` or `player_team` action.
    ///
    /// @return the row, counted from this machine's player at 0
    [[nodiscard]] uint8_t action_row() const noexcept;

    /// The lines that say what each click did, since the last call: Exit
    /// ends the game and demo selections report what they opened.
    ///
    /// @return the lines, in order; the list is then emptied
    [[nodiscard]] std::vector<std::string> take_reports();

    /// Takes the selected control name after the toolkit has released capture.
    /// @return the command for the owning screen, or an empty string
    [[nodiscard]] std::string take_choice();

    /// The button sounds requested, in order, by file name.
    [[nodiscard]] const std::vector<std::string>& sounds() const noexcept;

  private:

    struct Records;
    std::unique_ptr<Records> records_;
    struct Cards;
    std::unique_ptr<Cards> cards_;
};

} // namespace oa::kingdoms::app
