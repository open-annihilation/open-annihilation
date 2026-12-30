// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library as a screen of the OA layer, and the host every game shares.
// The screen opens, draws and takes input. What an action does, and where
// the rows' facts come from, is the game's, through the host's callbacks.
// A null callback leaves that part out: an action does nothing, a mark is
// the count, and close stores nothing.
#pragma once

#include "oa/ui/library/screen.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/oa_layer/library_actions.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace oa::ui::replay_shelf {

/// The Replays section's index, its marks and the worker that reads the
/// folder. Defined in oa/ui/replay_shelf/replay_shelf.hpp, which also makes it.
struct Shelf;

} // namespace oa::ui::replay_shelf

namespace oa::ui::oa_layer {

/// The name the Library has on the layer.
inline constexpr std::string_view library_screen_name = "library";

class LibraryScreen;

/// Returns the logo the game ships, for a built-in registry that names it.
///
/// It is the visible part of the window's icon, so the plates fill the
/// card, decoded once. Nothing is fetched.
///
/// @return the logo, which lasts as long as the program; null when it could
///         not be decoded, and then the letters stay
[[nodiscard]] const oa::ui::library::Badge* shipped_logo();

/// The Library's model, the screen's state, and what the game does for it.
/// One host serves whichever game is running. The four EngineServices
/// members are called with this, not with the game's context.
struct LibraryHost {
    /// The game the callbacks are called with. Separate from the host
    /// pointer the four members receive.
    void* context{};
    oa::ui::library::Library model{};     ///< the Library's model
    oa::ui::library::ScreenState state{}; ///< hover, focus, scroll and search
    /// The model was built once. A host whose rebuild is null starts true,
    /// so the mark is a count. A game that binds rebuild starts it false.
    bool refreshed{true};
    /// The game's library_facts_generation when the model was last built.
    /// None until note_library_facts reads it, and for a game without one.
    std::optional<uint64_t> facts_generation{};
    uint64_t model_revision{};  ///< counts the model's rebuilds
    std::size_t update_count{}; ///< updates that can be installed
    /// The front end's tick, which the mark's spinner divides. The game
    /// copies it on before the mark is read.
    uint32_t tick{};
    /// The Library opens at every tab over a match's own menu, with the
    /// package sections it has on the main menu. False opens Games alone
    /// there, and no other tab.
    bool match_tabs{};
    /// The layer the screen is pushed on. Null until that layer exists.
    OaLayer* layer{};
    /// The replays of the game that is running: one shelf, whichever game
    /// fills it. Null until replay_shelf::shelf makes it, with the function
    /// that stops its worker and frees it.
    std::unique_ptr<oa::ui::replay_shelf::Shelf, void (*)(oa::ui::replay_shelf::Shelf*) noexcept>
        replays{nullptr, nullptr};

    /// True when the Library must not open. Null means those gates are absent.
    /// An open over a match's menu does not ask.
    bool (*blocked)(void* context){};

    /// Runs before every open, whoever asked for it. On the main menu it
    /// refreshes, rebuilds and reads replays. `paused` is an open over a
    /// match's menu, where a host without match_tabs reads nothing. Null
    /// leaves the model as it was filled.
    void (*prepare)(void* context, LibraryHost& host, bool paused){};

    /// Writes model, state, update_count, refreshed and model_revision.
    /// The mark calls it only while refreshed is false, which the mark also
    /// makes it when the game's facts moved. Null does not rebuild.
    void (*rebuild)(void* context, LibraryHost& host){};

    /// Carries out what an input asked for. A null result is close: store a
    /// pending choice and drop pictures. A null function does nothing, and
    /// close then skips the store and the picture drop.
    LayerAnswer (*perform)(
        void* context, LibraryHost& host, const oa::ui::library::ScreenResult* result
    ){};

    /// What the game does for the actions every game shares (act_on_library),
    /// which its perform hands on.
    LibraryHooks hooks{};

    /// Asks for the pictures of the rows just laid out. Null asks for none.
    void (*show_rows)(void* context, const oa::ui::kit::DisplayList& list){};
};

/// Returns the rows of the games as the engine gives them
/// (oa::app::EngineServices::games), or the two games without it.
///
/// @param engine the layer's engine services
/// @return the rows
[[nodiscard]] oa::ui::library::Games shown_games(const oa::app::EngineServices& engine);

/// Returns the Library's Games section for the game that is running: the
/// rows shown_games gives, and, for a game that has none of
/// them (LibraryFacts::unlisted_name), that game as the one being played.
/// A game's rebuild and every open fill the model's games with this.
///
/// @param host the Library's host
/// @return the section
[[nodiscard]] oa::ui::library::Games library_games(const LibraryHost& host);

/// Opens the Library on the host's layer, at a tab or on Games.
///
/// Opens on the main menu, where the game's library_allowed_here says so, or
/// in a match when that menu shows and the tab is Games or the host opens
/// every tab there (LibraryHost::match_tabs). Refuses when a message box
/// shows, the layer has no fonts, or blocked says so. A null host opens
/// nothing.
///
/// @param host the Library's host
/// @param tab the tab; none opens Games
void open_library(void* host, std::optional<oa::ui::library::Tab> tab);

/// Keeps the count of the facts a model is about to be built from, so the
/// mark does not build it again for them. A game that rebuilds its model by
/// itself calls this first.
///
/// @param[in,out] host the Library's host
void note_library_facts(LibraryHost& host);

/// Returns what the OA button wears.
///
/// The count of added packages, a dot while updates wait, and a spinner
/// while the model has not been built or a list has not arrived. A host with
/// a rebuild has its model built again when the game's
/// library_facts_generation moved since. A null host wears nothing.
///
/// @param host the Library's host
/// @return the mark
[[nodiscard]] oa::ui::kit::OaButtonMark library_mark(void* host);

/// Returns how many updates wait.
///
/// @param host the Library's host
/// @return the host's count; 0 when the host is null
[[nodiscard]] std::size_t library_update_count(void* host);

/// Fills the Library members of an EngineServices from the host the layer's
/// Library is kept in. Every game binds them this way.
///
/// @param[in,out] engine the record
/// @param host the host; null until the game has built one, which it then
///     gives the layer (OaLayer::bind_library_host)
void bind_library_services(oa::app::EngineServices& engine, LibraryHost* host) noexcept;

/// The Library's screen. The layer lays it out, gives it input, ticks it
/// and draws it. It holds no second list of rows: the display list is the
/// one oa::ui::library::library_layout builds.
class LibraryScreen final : public LayerScreen {
  public:

    /// Makes the screen.
    ///
    /// @param host the host it shows; outlives the screen
    explicit LibraryScreen(LibraryHost& host) noexcept : host_(&host) {}

    /// Returns "library".
    [[nodiscard]] std::string_view name() const override { return library_screen_name; }

    /// Returns where the Library shows, centred, at its size class's window
    /// size. In a match whose host opens every tab (LibraryHost::match_tabs)
    /// it takes the place, class and scale Settings has there. Empty off a
    /// match, unless on the main menu or where the game's library_allowed_here
    /// says so.
    [[nodiscard]] LayerPlacement placement(const LayerView& view) const override;

    /// Tells that the Library takes every input.
    [[nodiscard]] bool modal() const override { return true; }

    /// Tells that what lies under the Library darkens.
    [[nodiscard]] bool backdrop() const override { return true; }

    /// Lays the Library out when the view's frame changed.
    void lay_out(const LayerView& view) override;

    /// Returns the fonts of the class it was laid out at where it stands as
    /// Settings does; otherwise null, for the layer's own.
    [[nodiscard]] const oa::ui::kit::Fonts* drawing_fonts() const override;

    /// Draws the Library. The header draws the mods icon.
    void draw(const oa::ui::kit::Canvas& canvas) const override;

    /// Takes a pointer, with no modifier keys held.
    LayerAnswer pointer(
        oa::app::ScreenInputKind kind, uint8_t button, oa::ui::kit::Point at, int32_t finger_reach
    ) override;

    /// Takes a pointer. Shift extends a replay run, Ctrl or the system key
    /// toggles one, and no modifier selects only the row under the pointer.
    LayerAnswer pointer_with_clicks(
        oa::app::ScreenInputKind kind,
        uint8_t button,
        oa::ui::kit::Point at,
        int32_t finger_reach,
        uint8_t clicks,
        uint16_t modifiers
    ) override;

    /// Takes a key, as the kit names it.
    LayerAnswer key(oa::ui::kit::Key pressed, uint32_t sdl_key) override;

    /// Takes find, refresh, the tab actions and settings before the kit's keys.
    LayerAnswer shortcut(uint32_t sdl_key, uint16_t modifiers) override;

    /// Takes the controller's Library buttons.
    LayerAnswer pad_action(oa::ui::pad_controls::Action action) override;

    /// Scrolls the focused pane from the controller's right stick.
    LayerAnswer pad_stick(float notches) override;

    /// Scrolls the pane under the pointer.
    LayerAnswer wheel(oa::ui::kit::Point at, float notches) override;

    /// Takes text typed into the search.
    LayerAnswer text(std::string_view utf8) override;

    /// Returns the search field while it has the focus.
    [[nodiscard]] std::optional<oa::ui::kit::Rect> text_field() const override;

    /// Returns what the Library draws and where its controls are.
    [[nodiscard]] oa::ui::kit::DisplayList display_list() const override { return list_; }

    /// Returns the Library's hover, press and focus.
    [[nodiscard]] oa::ui::kit::Interaction interaction() const override;

    /// Turns the refresh marks, and closes once the Library may no longer stand
    /// where the game is, or in a match whose menu is not the one it opened over.
    LayerAnswer tick() override;

    /// Returns the revision, which counts layouts.
    [[nodiscard]] uint64_t revision() const override;

    /// Tells that the Library draws its last layout alone.
    [[nodiscard]] bool revision_covers_drawing() const override { return true; }

    /// Forgets a drag or an open menu, then asks the game to store a pending
    /// choice and drop pictures.
    void close(bool by_key) override;

  private:

    /// Lays the rows out and asks for the pictures of the ones shown.
    void relay_out();

    /// Gives a result to the game, and lays the Library out when it changed.
    LayerAnswer apply(const oa::ui::library::ScreenResult& result);

    LibraryHost* host_{};             ///< the host it shows
    oa::ui::kit::DisplayList list_{}; ///< what it draws and where its controls are
    /// Tells whether the Library stands where a match's Settings does.
    [[nodiscard]] bool stands_as_settings(const LayerView& view) const;
    /// Returns where a match's Settings stands.
    [[nodiscard]] static MatchDialogPlace match_place(const LayerView& view);
    /// Returns the frame it is laid out for on a view.
    [[nodiscard]] oa::ui::kit::Frame frame_for(const LayerView& view) const;

    oa::ui::kit::Frame frame_{};   ///< the frame it was laid out for
    bool as_settings_{};           ///< laid out where a match's Settings stands
    bool laid_out_{};              ///< frame_ was set by lay_out
    uint64_t seen_model_{};        ///< the model revision the list was laid out from
    uint64_t revision_{};          ///< counts its layouts
    uint32_t refresh_clock_ms_{};  ///< the previous tick's time, in milliseconds
    bool refresh_clock_started_{}; ///< refresh_clock_ms_ has been set
};

} // namespace oa::ui::oa_layer
