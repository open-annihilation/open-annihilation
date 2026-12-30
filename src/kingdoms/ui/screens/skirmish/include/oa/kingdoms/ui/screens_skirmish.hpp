// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Installed battle room, map and player screens.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::data::limits {
struct MapSide;
}

namespace oa::kingdoms::data::languages {
struct TranslationTable;
}

namespace oa::kingdoms::ui::screens_skirmish {

struct Battle;
struct PlayerProfiles;

/// A map of an installed map pack, as the lists show it.
struct PackMap {
    std::string name{};    ///< the name the room sends, `<stem>@<pack id>`
    std::string caption{}; ///< what its row reads
    bool blocked{};        ///< it cannot be played now, so its row is grey
};

/// Lists the available maps by internal name.
///
/// A ground file whose header names a side past the one this game plays is
/// left out. A missing, short or unrecognised header stays listed. The packages
/// the game shipped with, whose file names start with a space, follow the other maps.
///
/// @param store mounted game files
/// @param local true for the maps of a battle on this machine, with packages listed by the
///        name of the map inside; false for a network game, with packages listed by the name
///        of their file
/// @param map_side the played profile's side, or null for the side the original game ships
/// @param downloads folder that keeps the maps other players sent, or empty; read for a
///        network game only
/// @param packs the installed packs' maps
/// @return map names in list order
[[nodiscard]] std::vector<std::string> map_names(
    const AssetStore& store,
    bool local,
    const oa::data::limits::MapSide* map_side = nullptr,
    const std::filesystem::path& downloads = {},
    const std::vector<PackMap>& packs = {}
);

/// Lists the map packages as a network game names them: by the package's file name.
///
/// The players of a network game send that name to each other, and a player without the map
/// asks for the package of that name. A shipped package's name starts with a space.
///
/// @param store mounted game files
/// @param downloads folder that keeps the maps other players sent, or empty
/// @return package names with each word capitalised, in no particular order
[[nodiscard]] std::vector<std::string>
network_packages(const AssetStore& store, const std::filesystem::path& downloads = {});

/// Orders a network game's maps: names that start with a space follow all others.
/// @param[in,out] names names to sort by letter, dropping repeats
void sort_network_maps(std::vector<std::string>& names);

/// @param name a map name as a network game sends it
/// @return the name as the screens show it, without the leading space of a package
[[nodiscard]] std::string_view shown_map_name(std::string_view name);

/// @param name a map name, which can be in small letters
/// @return the name with a capital at the start of each word but "and", as the map lists show it
[[nodiscard]] std::string titled_map_name(std::string_view name);

/// Returns the name a language pack gives a map.
///
/// @param name the map's name, in letters of any case
/// @return the pack's name of it; nothing without one
[[nodiscard]] std::optional<std::string> packed_map_name(std::string_view name);

/// Writes a map's name as a network game's screens show it.
///
/// @param name a map name as a network game sends it
/// @return a language pack's name of the map, else the name sent with a capital at the start of
///         each word but "and"
[[nodiscard]] std::string map_title(std::string_view name);

/// Writes a map's name as the map lists show it.
///
/// @param store mounted game files
/// @param words the interface language's words, which can name a map of the game's archives
/// @param name a map name from map_names
/// @return the name the words give the map, else its file's name with a capital at the start of
///         each word, which is also how a package's map is shown unless a language pack names it
[[nodiscard]] std::string map_caption(
    const AssetStore& store, const data::languages::TranslationTable& words, std::string_view name
);

/// @param store mounted game files
/// @param name a map name as a network game sends it
/// @param downloads folder that keeps the maps other players sent, or empty
/// @return true when this machine has the map's package or its description
[[nodiscard]] bool network_map_present(
    const AssetStore& store, std::string_view name, const std::filesystem::path& downloads = {}
);

/// True when a loose ground file fits the side this game plays.
///
/// A missing, short or unrecognised header stays listed. Callers: app.cpp
/// list_maps and setup.cpp map_names.
///
/// @param store mounted game files
/// @param stem map name without an extension
/// @param side the played profile's side, or null for the side the original game ships
/// @return false when the header's width or height is past the played side
[[nodiscard]] bool map_within_played_side(
    const AssetStore& store, std::string_view stem, const oa::data::limits::MapSide* side
);

/// True when a package ground entry fits the side this game plays.
///
/// An entry larger than a header stays listed, so a shipped package map is
/// not decoded. Callers: app.cpp list_maps and setup.cpp map_names.
///
/// @param archive the package
/// @param path the ground file inside the package
/// @param size the entry's decoded size
/// @param side the played profile's side, or null for the side the original game ships
/// @return false when a header-sized entry is past the played side
[[nodiscard]] bool package_map_within_played_side(
    const HpiArchive& archive,
    std::string_view path,
    uint32_t size,
    const oa::data::limits::MapSide* side
);

/// Reads a map package without mounting its other files.
/// @param store installed game roots
/// @param base internal path without the extension
/// @param[out] description map settings when found
/// @param[out] terrain matching ground data when found
/// @return an error for an unreadable map, empty on success or no match
[[nodiscard]] std::string read_map_package(
    const AssetStore& store,
    const std::string& base,
    std::optional<AssetData>& description,
    std::optional<AssetData>& terrain
);

/// Reads the first map in the package with a given file name.
/// @param store installed game roots
/// @param name package file name without its extension
/// @param downloads folder that keeps the maps other players sent, or empty
/// @param[out] base path inside the package, without an extension, when found
/// @param[out] description map settings when found
/// @param[out] terrain matching ground data when found
/// @return an error for an unreadable map, empty on success or no match
[[nodiscard]] std::string read_map_package_file(
    const AssetStore& store,
    std::string_view name,
    const std::filesystem::path& downloads,
    std::string& base,
    std::optional<AssetData>& description,
    std::optional<AssetData>& terrain
);

/// Reads one complete panel or dialog from the installed screen files.
/// @param store mounted game files
/// @param name screen file stem
/// @param[out] root the single root and all of its children on success
/// @return false if the file is absent, malformed or ambiguous
[[nodiscard]] bool
load_screen(const AssetStore& store, std::string_view name, formats::gui::Widget& root);

/// The active panel or dialog. Closing a dialog leaves its caller in charge.
enum class Page { room, choose_map, view_map, players, options };

/// Actions that leave the setup screens. A refused start leaves the room open, and its reason
/// belongs in a message box.
enum class Outcome { stay, back, play, refused, accepted, cancelled, load, applied, failed };

/// Owns the open screen and the map selection shared with its dialogs.
class Setup {
  public:

    /// Wraps a caption with the desktop's installed font and line width.
    using Wrap = std::function<void(const formats::gui::Widget&, std::string&)>;

    /// Keeps the game files available while this screen is open.
    /// @param store mounted files, which outlive the setup
    /// @param[in,out] battle startup records retained between visits
    /// @param[in,out] profiles the campaign's named users
    /// @param[in,out] options application settings, updated only on OK
    /// @param wrap desktop font service, empty for text with explicit breaks
    /// @param map_side the played profile's side, or null for the side the original game ships
    /// @param downloads folder that keeps the maps other players sent, or empty; read by the
    ///        map dialogs of a network game only
    Setup(
        const AssetStore& store,
        Battle& battle,
        PlayerProfiles& profiles,
        platform::Options& options,
        Wrap wrap = {},
        const oa::data::limits::MapSide* map_side = nullptr,
        std::filesystem::path downloads = {}
    );
    /// Releases the open screen and its pictures.
    ~Setup();

    /// Supplies the installed pack maps before opening a map list.
    /// @param entries the packs' maps
    /// @param select mounts the named map for its preview, or releases it for an empty name;
    ///        it returns why a map cannot be played, which keeps the map from being taken
    void set_pack_maps(
        std::vector<PackMap> entries, std::function<std::string(std::string_view)> select
    );

    /// Opens the requested screen with the current map or player selected.
    /// @param page screen to load
    /// @param current map or player name, empty for the default
    /// @return true if the controls were loaded and bound
    [[nodiscard]] bool open(Page page, std::string_view current = {});

    /// Refreshes an open View Map dialog even when the new map is missing.
    /// @param name map selected by the host
    void update_viewed_map(std::string_view name);

    /// Notes that a battle starts from this room, so that the next room opened over the
    /// same startup records looks as this one does now.
    void start_battle();

    /// Remembers a library spec for a room seat and returns that seat's status.
    ///
    /// @param seat seat index, starting at 0
    /// @param id installed brain id, brain folder, or `builtin`
    /// @return the seat's status byte, or -1 when the room is closed
    [[nodiscard]] int assign_brain(int seat, std::string_view id);

    /// Returns the screen taking input.
    /// @return current page
    [[nodiscard]] Page page() const;

    /// Returns the panel with its visible children in drawing order.
    /// @return panel valid until the next change
    [[nodiscard]] const formats::gui::Widget& panel() const;

    /// Returns the chosen map or player name.
    /// @return current selection
    [[nodiscard]] std::string selection() const;

    /// Returns why the room refused to start the battle or to take the chosen map.
    /// @return the sentence in the player's language, valid until the next click
    [[nodiscard]] std::string_view refusal() const;

    /// Finds the list row under the pointer.
    /// @param index child in drawing order
    /// @param x pointer column
    /// @param y pointer row
    /// @return item index, or -1 outside a visible list row
    [[nodiscard]] int32_t list_row(std::size_t index, int32_t x, int32_t y) const;

    /// Activates a control by its index in the panel.
    /// @param index child in drawing order
    /// @param x pointer column
    /// @param y pointer row
    /// @param twice true on a list double click
    /// @return action for the enclosing menu
    [[nodiscard]] Outcome click(std::size_t index, int32_t x, int32_t y, bool twice = false);

    /// Offers a pointer press to the active sliders.
    /// @param index child under the pointer
    /// @param x pointer column
    /// @param y pointer row
    /// @return true when a slider took the press
    bool press(std::size_t index, int32_t x, int32_t y);
    /// Moves a captured slider.
    /// @param x pointer column
    /// @param y pointer row
    /// @return true if the slider handled the move
    bool move(int32_t x, int32_t y);
    /// Releases slider capture.
    /// @return true if a slider held capture
    bool release();

    /// Moves the map selection of the room or its map box unless a slider has keyboard focus.
    /// @param navigate desktop key handler for the map list
    /// @return true when the selected map changed
    [[nodiscard]] bool navigate_maps(const std::function<bool(KingdomsListBox&)>& navigate);

    /// Scrolls the list under the pointer. What is chosen in it stays chosen.
    /// @param x pointer column
    /// @param y pointer row
    /// @param turn returns the first row to show, given the one shown now and the greatest there
    /// is; not called with no list under the pointer
    /// @return true when the list moved
    [[nodiscard]] bool
    scroll(int32_t x, int32_t y, const std::function<int32_t(int32_t first, int32_t last)>& turn);

    /// Handles a key in the current dialog.
    /// @param code character or navigation key
    /// @param held the modifier keys held with it
    /// @return action for the enclosing menu
    [[nodiscard]] Outcome key(int32_t code, gui::LineModifiers held = {});

    /// Draws the selected map and the list highlight over the panel background.
    /// @param[in,out] frame menu canvas
    void draw(present::surface::Frame& frame) const;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::kingdoms::ui::screens_skirmish
