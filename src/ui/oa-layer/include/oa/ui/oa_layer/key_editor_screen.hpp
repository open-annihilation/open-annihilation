// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The key editor as a screen of the OA layer, and the host every game fills
// for it. The screen opens, draws, takes input, reads the layouts in the
// player's Keys folder and writes a save there. What only a game knows (its
// bindings in use, its own key table, its folders, what it stores of the
// number keys and the pointer scheme) comes through the host's callbacks.
#pragma once

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/key_bindings/legacy_import.hpp"
#include "oa/ui/key_bindings/resolver.hpp"
#include "oa/ui/key_editor/model.hpp"
#include "oa/ui/key_editor/text.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/oa_layer.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::oa_layer {

/// A file the system's dialog named.
struct KeyFilePick {
    bool cancelled{false};        ///< the player closed the dialog
    bool failed{false};           ///< the dialog could not be shown
    std::filesystem::path path{}; ///< the file
    std::string error{};          ///< why it failed
};

/// One key a game stores outside the layouts, which Import can read.
struct StoredKey {
    std::string action{};  ///< the action the key is for
    uint32_t code{};       ///< the key, as the code its position prints on a US keyboard
    std::string setting{}; ///< the name the game stores it under
};

/// What a game does for the key editor, and for USE on a layout in the
/// Library (key_use.hpp). The screen keeps a copy, so every context outlives
/// the screen. A null callback is handled as its comment says.
struct KeyEditorHost {
    void* context{}; ///< passed back to every callback of this record
    /// The layer the editor is pushed on. Null opens nothing.
    OaLayer* layer{};
    /// Where the player is, the game's pause, its sound and its own keys.
    oa::app::GameSurface game{};
    /// The preferences, the settings in effect and the opener of folders.
    oa::app::EngineServices engine{};

    /// Returns the game's resolver, its bindings made current. Null, or a
    /// null return, opens nothing.
    oa::ui::key_bindings::KeyResolver* (*resolver)(void* context){};

    /// True when the command line chose this run's layout. The player's own
    /// changes are then left out of the draft. Null is false.
    bool (*one_run)(void* context){};

    /// True while Developer keys are listed. Null is false.
    bool (*developer_mode)(void* context){};

    /// Returns the played mod's name. Null, or empty, is no mod.
    std::string (*mod_name)(void* context){};

    /// The game's own words for some actions, in English. They outlive the
    /// screen. Empty names every action as the registry does.
    std::span<const oa::ui::key_editor::ActionWords> action_words{};

    /// The category the list opens on. Empty is Common commands.
    std::string_view category{};

    /// Fills the game's own key table, for a game whose table the editor
    /// changes. It stands in place of `own_keys`' table. Returns why the
    /// player's changes of it could not be read, which the editor tells as it
    /// opens. Null has none.
    std::optional<std::string> (*own_table)(void* context, oa::ui::key_editor::GameTable& table){};

    /// Returns the file `write_table` writes. The editor puts its bytes back
    /// when a later part of the save fails. Null leaves the file as written.
    std::filesystem::path (*table_file)(void* context){};

    /// Writes keys of that table a save changed, before anything else is
    /// written. An empty command leaves its key without one. Returns why they
    /// were not written. Null writes none.
    std::optional<std::string> (*write_table)(
        void* context, std::span<const oa::ui::key_editor::TableKey> changed
    ){};

    /// Returns the player's Keys folder. Null opens nothing.
    std::filesystem::path (*keys_folder)(void* context){};

    /// Writes one line on the game's keys log. Null writes none.
    void (*log)(void* context, std::string_view line){};

    /// Returns the keyboard shape the system reports. Null is ANSI.
    oa::ui::kit::KeyboardShape (*keyboard_shape)(
        void* context, const oa::ui::key_bindings::KeyboardMap& map
    ){};

    /// True while the mouse's extra buttons are offered. Null is false.
    bool (*extra_mouse_buttons)(void* context){};

    /// Returns the modifier keys held, as SDL_Keymod bits. Null reads the
    /// system's.
    uint16_t (*modifiers_held)(void* context){};

    /// Stores the preferences. `changed` is true when the editor wrote into
    /// the map `engine.preferences` gives. Null stores nothing.
    void (*save_preferences)(void* context, bool changed){};

    /// Puts the pointer scheme a save chose in effect. Null does nothing.
    void (*set_pointer_scheme)(void* context, oa::ui::key_bindings::PointerScheme scheme){};

    /// Puts in effect, and stores, whether the number keys select groups.
    /// Returns why it was not stored. Null does nothing.
    std::optional<std::string> (*set_number_keys)(void* context, bool select_groups){};

    /// Puts settings in effect, and stores what differs from the ones before.
    /// Returns why they were not stored. Null changes none: a layout's
    /// helpers then turn nothing on.
    std::optional<std::string> (*change_settings)(
        void* context, const oa::ui::engine_settings::EngineSettings& chosen
    ){};

    /// Shows the layout now in use on the key layout card of Settings, where
    /// Settings is open. `for_mod` is the choice stored for the played mod
    /// `mod_id`, "same" where it follows the shared one. Null shows nothing.
    void (*show_layout)(void* context, std::string_view mod_id, std::string_view for_mod){};

    /// Reads the layouts again as `reload_keys` does, with these actions
    /// latching and needing a hold for the run, as `KeyResolver::set_helpers`
    /// reads them. Null is `reload_keys`, for a game with no such action.
    void (*load_keys)(
        void* context,
        const std::vector<std::string>& toggle,
        const std::optional<std::vector<std::string>>& hold_to_confirm
    ){};

    /// Reads the layouts again and makes the bindings current. Null leaves
    /// the bindings as they were until the game next loads them.
    void (*reload_keys)(void* context){};

    /// Tells the game a save was written and the bindings are current. Null
    /// tells nobody.
    void (*keys_saved)(void* context){};

    /// True when this run must not ask the player for a file. Null is false.
    bool (*unattended)(void* context){};

    /// Asks the player for one file with the system's dialog, opening in
    /// `start`. Null is a build without that dialog.
    KeyFilePick (*pick_file)(
        void* context, bool save, const std::filesystem::path& start, const std::string& title
    ){};

    /// Reads a key file of the game's own, which Import takes beside the older tools'
    /// files. Returns nothing for any other file. Null reads none.
    std::optional<oa::ui::key_bindings::LegacyRead> (*read_key_file)(
        void* context, std::span<const uint8_t> bytes
    ){};

    /// Returns the file SAVE FILE… writes without asking. Null, or empty,
    /// asks the player, or writes into Keys/Shared.
    std::filesystem::path (*share_path)(void* context){};

    /// Returns the date Import records in place of today's. Null, or empty,
    /// is today.
    std::string (*import_date)(void* context){};

    /// Returns the one folder Import reads Settings.ini and ddraw.ini from,
    /// in place of the game's. Null, or empty, is the game's folder.
    std::filesystem::path (*import_folder)(void* context){};

    /// Returns the folder of the game being played. Null is no folder.
    std::filesystem::path (*game_folder)(void* context){};

    /// Returns the name of the game's own settings file in that folder,
    /// which Import offers. Null, or empty, offers none.
    std::string (*settings_file)(void* context){};

    /// Lists the keys the game keeps outside the layouts, each with the key
    /// it uses when none is stored. Returns true when one is stored. Null
    /// keeps none.
    bool (*stored_keys)(void* context, std::vector<StoredKey>& stored){};
};

/// The platform a chord is named on in Open Annihilation's own screens and
/// overlays: on a Mac, each modifier led by its symbol (⌘ Cmd) where those
/// screens draw the modern look, whose faces hold the symbols, and the name
/// alone in the classic look's bitmap fonts.
///
/// @param platform the bindings' platform
/// @param fonts the fonts the screens draw in; null names keys in words
/// @return the platform to name keys on
[[nodiscard]] oa::ui::key_bindings::Platform
screen_platform(oa::ui::key_bindings::Platform platform, const oa::ui::kit::Fonts* fonts);

/// Opens the key editor on the host's layer.
///
/// On the menus it is centred at its size class's dialog size. In a match it
/// shows the game's menu first (`GameSurface::pause`), as Settings does, and
/// sits beside the side column. Refused without the layer's fonts, while it
/// is already open, while the game shows a message box, while a modal OA
/// screen other than Settings or the Library is up, and while Settings is up
/// without `over_settings`.
///
/// @param host what the game does for the editor; copied
/// @param over_settings true when Settings is the screen under the editor
/// @param filter the filter the list opens on; unset opens on Clashes when
///        the draft names a clash, and on All otherwise
/// @param select the action the list opens on; empty opens with none chosen
/// @return false when the editor cannot open
bool open_key_editor(
    const KeyEditorHost& host,
    bool over_settings,
    std::optional<oa::ui::key_editor::Filter> filter,
    std::string select
);

/// True while a prompt covers the editor's list: the capture, the clash
/// question, Find by key, or Share, Paste or Import. A game feeds no key to
/// its bindings then.
///
/// @param layer the layer
/// @return true while a prompt is open
[[nodiscard]] bool key_editor_capturing(const OaLayer& layer);

/// Gives a key-up to the editor's capture. The layer does not hand a key-up
/// to a screen, and a held Escape cancels when it is let go.
///
/// @param layer the layer
/// @param sdl_key the key code
/// @param modifiers the SDL modifier bits
/// @param repeat the platform repeated the key
/// @param scancode the key's position; 0 when it is past the map
void key_editor_key_up(
    OaLayer& layer, uint32_t sdl_key, uint16_t modifiers, bool repeat, uint16_t scancode
);

/// Takes the repeats of an Escape pressed while a key editor prompt was open,
/// until that Escape goes up. A held Escape that binds Escape, looks it up or
/// closes the prompt then leaves the prompt's answer standing, and closes
/// nothing under it. A game asks it of each key before anything else reads
/// the key.
///
/// @param layer the layer
/// @param sdl_key the key code
/// @param down the key went down; false when it went up
/// @param repeat the platform repeated the key
/// @param[in,out] held Escape went down while a prompt was open and has not
///        come up. The game keeps it from one key to the next
/// @return true when the key is such a repeat and reaches nothing
[[nodiscard]] bool
take_held_editor_escape(const OaLayer& layer, uint32_t sdl_key, bool down, bool repeat, bool& held);

} // namespace oa::ui::oa_layer
