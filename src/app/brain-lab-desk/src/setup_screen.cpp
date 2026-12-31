// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Brain Lab setup on the OA layer: the map, 2 to 10 seats, and each
// seat's player, side and team. Library › Brains › Open in Brain Lab opens it
// over the Library. The map is chosen in the map browser, which Choose map,
// a press on the preview, the find key or the controller's Y opens over the
// setup; the setup shows the chosen map's preview with its start positions,
// and the pointed seat's own. A seat's player is chosen in the brain picker.
// START closes the setup and the Library and starts the match once the main
// menu is free (start_when_free).

#include "oa/app/brain_lab_desk.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab/setup.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/pad_controls.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

using oa::ui::oa_layer::centred_placement;
using oa::ui::oa_layer::LayerAnswer;
using oa::ui::oa_layer::LayerPlacement;
using oa::ui::oa_layer::LayerScreen;
using oa::ui::oa_layer::LayerView;
namespace kit = oa::ui::kit;
namespace library = oa::ui::library;
namespace brains = oa::ui::brain_picker;
namespace setup_window = oa::app::brain_lab_setup;

/// The screen's name on the OA layer, and the first word of its controls' names.
constexpr std::string_view kScreenName = setup_window::screen_name;

/// The bytes a pixel of the map's picture takes.
constexpr std::size_t kPixelBytes = 4;

// The words the setup shows, in English; each passes through shown_word.

/// The window's title.
constexpr std::string_view kTitle = "Brain Lab";
/// The header's line beside the title.
constexpr std::string_view kContext = "Every seat is a computer player";
/// The seat count row's label.
constexpr std::string_view kSeatsLabel = "Seats";
/// A seat row's label. `{number}` counts from 1.
constexpr std::string_view kSeatNumber = "Seat {number}";
/// A seat that plays alone.
constexpr std::string_view kNoTeam = "No team";
/// A seat's team. `{number}` is 1 to 5.
constexpr std::string_view kTeamNumber = "Team {number}";
/// The built-in player, in a game that gives it no levels.
constexpr std::string_view kBuiltIn = "Built-in";
/// The built-in player's levels, easy to hard.
constexpr std::string_view kEasy = "Easy";
constexpr std::string_view kMedium = "Medium";
constexpr std::string_view kHard = "Hard";
/// The buttons' words, read by automation for the marks.
constexpr std::string_view kFewerSeats = "Fewer seats";
constexpr std::string_view kMoreSeats = "More seats";
constexpr std::string_view kChooseMap = "Choose map…";
constexpr std::string_view kCancel = "Cancel";
constexpr std::string_view kStart = "Start";
constexpr std::string_view kClose = "Close";
/// The most players the map takes and its size, under its name.
constexpr std::string_view kPlayersAndSize = "{players} players · {size}";
/// The most players the map takes, when its size is not known.
constexpr std::string_view kPlayersOnly = "{count} players";
/// The start positions' line while no seat is pointed at: fixed starts.
constexpr std::string_view kFixedStarts =
    "{count} start positions. Point at a seat to see where it starts.";
/// The start positions' line while no seat is pointed at: random starts.
constexpr std::string_view kRandomStarts =
    "Random start positions: each seat starts at one of these {count}.";
/// A pointed seat's start position, with fixed starts.
constexpr std::string_view kSeatStarts = "Seat {number} starts at position {position}.";
/// A pointed seat the map has no start position for.
constexpr std::string_view kSeatUnplaced = "Seat {number} has no start position on this map.";
/// A pointed seat past the most players the map takes.
constexpr std::string_view kSeatPast =
    "This map takes {players} players at most, so seat {number} cannot play.";
/// A pointed seat, with random starts.
constexpr std::string_view kSeatRandom = "Seat {number} starts at one of these {count}, at random.";
/// The start positions' line when the map's settings could not be read.
constexpr std::string_view kStartsUnread = "This map's start positions could not be read.";
/// The preview's words when the map has no picture.
constexpr std::string_view kNoPreview = "No preview";
/// Why START is off: more seats than the map has start positions.
constexpr std::string_view kTooManySeats = "This map has start positions for {players} players.";
/// Why START is off: nobody plays against anybody.
constexpr std::string_view kOneTeam = "Every seat is on one team. Put them on two teams or more.";
/// Why START is off: no map can be played.
constexpr std::string_view kNoMaps = "No skirmish map is installed.";
/// The line that tells the watcher's keys.
constexpr std::string_view kViewKeys =
    "In the match, Tab and Shift+Tab show each seat's view, and Q the whole map.";

/// Returns one of the interface's words in the language shown.
///
/// @param context unused
/// @param english the word, in English
/// @return its translation, or the English
std::string_view shown_word(void* /*context*/, std::string_view english) {
    return oa::data::languages::interface_text(english);
}

/// The hooks the setup looks words up through.
///
/// @return the hooks
library::TextHooks text_hooks() {
    return library::TextHooks{nullptr, shown_word};
}

/// The setup screen. It keeps the setup in Brain Lab's state as it changes,
/// so the next open of this run starts from it.
struct BrainLabScreen final : LayerScreen {
    /// Makes the screen. start fills it and is called before the layer shows it.
    ///
    /// @param desk the desk
    explicit BrainLabScreen(BrainLabDesk& desk) : desk_(desk) {}

    /// Fills the setup: the last one of this run, else two built-in players
    /// on the skirmish's map, with a brain named in the first seat.
    ///
    /// @param first_brain the first seat's brain; empty for the built-in player
    /// @return false when the setup cannot be shown
    bool start(std::string_view first_brain);

    [[nodiscard]] std::string_view name() const override { return kScreenName; }

    [[nodiscard]] LayerPlacement placement(const LayerView& placed_on) const override {
        if (placed_on.match || !game().menu_shown(game().context))
            return {};
        const kit::Point size = setup_window::window_size(placed_on.frame, setup().seats.size());
        return centred_placement(placed_on, size.x, size.y);
    }

    [[nodiscard]] bool modal() const override { return true; }

    [[nodiscard]] bool backdrop() const override { return true; }

    void lay_out(const LayerView& placed_on) override {
        if (laid_out_ && placed_on.frame.area.width == frame_.area.width &&
            placed_on.frame.area.height == frame_.area.height &&
            placed_on.frame.size_class == frame_.size_class &&
            placed_on.frame.scale_percent == frame_.scale_percent)
            return;
        frame_ = placed_on.frame;
        laid_out_ = true;
        relayout();
    }

    void draw(const kit::Canvas& canvas) const override {
        const kit::Point size = setup_window::window_size(frame_, setup().seats.size());
        const kit::Rect whole{0, 0, size.x, size.y};
        kit::DisplayList shown = list_;
        kit::mark_states(shown, interaction_);
        if (kit::focus_ring_visible(interaction_))
            if (const kit::Control* control = kit::control_of(shown, interaction_.focused))
                kit::add_focus_ring(shown, control->rect, true);
        kit::draw_window_face(canvas, whole);
        kit::paint(canvas, shown);
        kit::draw_window_edge(canvas, whole);
    }

    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        kit::PointerOutcome outcome{};
        switch (kind) {
        case ScreenInputKind::pointer_move:
            outcome = kit::pointer_move(interaction_, list_, at);
            break;
        case ScreenInputKind::pointer_down:
            if (button != 1)
                return LayerAnswer::none;
            outcome = finger_reach > 0 ? kit::finger_down(interaction_, list_, at, finger_reach)
                                       : kit::pointer_down(interaction_, list_, at);
            break;
        case ScreenInputKind::pointer_up:
            if (button != 1)
                return LayerAnswer::none;
            outcome = kit::pointer_up(interaction_, list_, at);
            break;
        default:
            return LayerAnswer::none;
        }
        if (outcome.result == kit::PointerResult::activated)
            return press(outcome.control);
        if (outcome.result == kit::PointerResult::redraw) {
            relayout();
            return LayerAnswer::redraw;
        }
        return LayerAnswer::none;
    }

    LayerAnswer key(kit::Key pressed, uint32_t /*sdl_key*/) override {
        const kit::KeyOutcome outcome = kit::key(interaction_, list_, pressed);
        switch (outcome.result) {
        case kit::KeyResult::redraw:
            relayout();
            return LayerAnswer::redraw;
        case kit::KeyResult::to_control:
            if (outcome.key == kit::Key::enter || outcome.key == kit::Key::space)
                return press(outcome.control);
            return LayerAnswer::none;
        case kit::KeyResult::cancel:
            return LayerAnswer::close;
        case kit::KeyResult::accept:
            return press(setup_window::start_button);
        default:
            break;
        }
        if (pressed == kit::Key::escape)
            return LayerAnswer::close;
        return LayerAnswer::none;
    }

    /// Takes the find key, as on the skirmish's map list, as Choose map.
    ///
    /// @return none for the find key; pass otherwise
    LayerAnswer shortcut(uint32_t /*sdl_key*/, uint16_t /*modifiers*/) override {
        if (!game().key_fired(game().context, "ui.screen-find"))
            return LayerAnswer::pass;
        return press(setup_window::choose_map);
    }

    LayerAnswer pad_action(oa::ui::pad_controls::Action action) override {
        if (action == oa::ui::pad_controls::Action::back)
            return LayerAnswer::close;
        // Y opens the map browser, as on the skirmish's map list.
        if (action == oa::ui::pad_controls::Action::library_search)
            return press(setup_window::choose_map);
        if (const std::optional<kit::Key> pressed = oa::ui::oa_layer::focus_key(action))
            return key(*pressed, 0);
        return LayerAnswer::pass;
    }

    LayerAnswer wheel(kit::Point /*at*/, float /*notches*/) override { return LayerAnswer::none; }

    [[nodiscard]] kit::DisplayList display_list() const override { return list_; }

    [[nodiscard]] kit::Interaction interaction() const override { return interaction_; }

    LayerAnswer tick() override {
        if (!game().menu_shown(game().context))
            return LayerAnswer::close;
        BrainLabState& state = desk_.state();
        if (!state.picked && !state.picked_map)
            return LayerAnswer::none;
        if (state.picked) {
            const BrainLabPicked picked = std::move(*state.picked);
            state.picked.reset();
            take_pick(picked);
        }
        if (state.picked_map) {
            setup().map = std::move(*state.picked_map);
            state.picked_map.reset();
        }
        relayout();
        return LayerAnswer::redraw;
    }

    [[nodiscard]] uint64_t revision() const override { return revision_; }

    [[nodiscard]] bool revision_covers_drawing() const override { return true; }

    void close(bool /*by_key*/) override {}

  private:

    /// Returns the game's answers.
    ///
    /// @return the hooks
    [[nodiscard]] const BrainLabHooks& game() const { return desk_.hooks(); }

    /// Returns the layer the screen is on.
    ///
    /// @return the layer
    [[nodiscard]] oa::ui::oa_layer::OaLayer& layer() const { return game().layer(game().context); }

    /// Returns the setup the screen shows, which Brain Lab's state keeps.
    ///
    /// @return the setup
    [[nodiscard]] const BrainLabSetup& setup() const { return desk_.state().setup; }

    /// Returns the setup the screen changes.
    ///
    /// @return the setup
    BrainLabSetup& setup() { return desk_.state().setup; }

    /// Carries out a press of one of the setup's controls.
    ///
    /// @param control the control
    /// @return what the layer should do
    LayerAnswer press(kit::ControlId control);

    /// Puts what the brain picker handed back on its seat, or on every seat.
    ///
    /// @param picked the choice and its seat
    void take_pick(const BrainLabPicked& picked);

    /// Opens the brain picker for a seat.
    ///
    /// @param seat the seat, from 0
    void pick_player(std::size_t seat);

    /// Writes a seat's player and level as its button shows them.
    ///
    /// @param seat the seat
    /// @return the words
    [[nodiscard]] std::string player_words(const BrainLabSeat& seat) const;

    /// Reads the setup's map from the game, unless it was read last.
    void read_map();

    /// Tells whether the map's start positions could be read.
    ///
    /// @return true when they were
    [[nodiscard]] bool starts_known() const;

    /// Returns the map's start positions for the setup's seat count.
    ///
    /// @return the positions; empty when they were not read
    [[nodiscard]] std::vector<setup_window::Start> starts() const;

    /// Returns how many seats the map takes: the fewer of its players and
    /// its start positions for the seat count, of those that are known.
    ///
    /// @return the seats; 0 when neither is known
    [[nodiscard]] int32_t map_room() const;

    /// Returns a seat's colour in the match.
    ///
    /// @param seat the seat, from 0
    /// @return the colour; the secondary text colour when the game cannot tell
    [[nodiscard]] kit::Colour seat_colour(std::size_t seat) const;

    /// Builds the view and lays the setup out, counting the change.
    void relayout();

    BrainLabDesk& desk_;
    kit::DisplayList list_{};
    kit::Interaction interaction_{};
    kit::Frame frame_{};
    bool laid_out_{false};
    uint64_t revision_{};
    std::optional<std::string> read_for_{}; ///< the map `read_` was read for; none before the first
    BrainLabMap read_{};                    ///< what the game knows of the map
};

bool BrainLabScreen::start(std::string_view first_brain) {
    BrainLabState& state = desk_.state();
    if (!state.has_setup) {
        state.setup = brain_lab_first_setup(game().first_map(game().context));
        state.has_setup = true;
    }
    BrainLabSeat& first = state.setup.seats.front();
    first.brain = first_brain.empty() ? std::string(brain_lab_builtin) : std::string(first_brain);
    first.level.clear();
    first.options.clear();
    state.picked.reset();
    state.picked_map.reset();
    frame_ = layer().view().frame;
    laid_out_ = true;
    relayout();
    kit::focus_opened(interaction_, list_, layer().always_show_focus());
    return layer().screen_fonts() != nullptr;
}

void BrainLabScreen::read_map() {
    const std::string& map = setup().map;
    if (read_for_ == map)
        return;
    read_for_ = map;
    read_ = map.empty() ? BrainLabMap{} : game().read_map(game().context, map);
    if (read_.title.empty())
        read_.title = map;
}

bool BrainLabScreen::starts_known() const {
    const std::size_t seats = setup().seats.size();
    return seats < read_.starts.size() && read_.starts[seats].has_value();
}

std::vector<setup_window::Start> BrainLabScreen::starts() const {
    return starts_known() ? *read_.starts[setup().seats.size()]
                          : std::vector<setup_window::Start>{};
}

int32_t BrainLabScreen::map_room() const {
    int32_t room = read_.players;
    if (starts_known()) {
        const auto positions = static_cast<int32_t>(starts().size());
        room = room > 0 ? std::min(room, positions) : positions;
    }
    return room;
}

kit::Colour BrainLabScreen::seat_colour(std::size_t seat) const {
    return game().seat_colour(game().context, seat).value_or(kit::colour::text_secondary);
}

std::string BrainLabScreen::player_words(const BrainLabSeat& seat) const {
    const library::TextHooks hooks = text_hooks();
    brains::SeatShown shown;
    if (brain_lab_seat_builtin(seat.brain)) {
        // A game whose built-in player has no levels names it alone.
        if (!game().game.built_in_levels)
            return std::string(library::shown(hooks, kBuiltIn));
        const std::string_view level =
            seat.level.empty() ? brain_lab_builtin_default_level : std::string_view(seat.level);
        shown.level = std::string(
            library::shown(
                hooks,
                level == "easy"     ? kEasy
                : level == "medium" ? kMedium
                                    : kHard
            )
        );
        return brains::seat_label(shown, false, hooks);
    }
    // A folder's brain is named by the folder, as a seat seats it: the
    // installed brain of that id gives its name and levels.
    std::string id = seat.brain;
    if (brain_lab_seat_folder(seat.brain)) {
        const std::size_t slash = seat.brain.find_last_of("/\\");
        id = slash == std::string::npos ? seat.brain : seat.brain.substr(slash + 1);
    }
    shown.name = id;
    shown.level = seat.level;
    if (const std::optional<BrainLabBrainName> known =
            game().brain_name(game().context, id, seat.level)) {
        shown.name = known->name;
        if (!known->level.empty())
            shown.level = known->level;
    }
    if (shown.level.empty())
        return shown.name;
    return brains::seat_label(shown, false, hooks);
}

void BrainLabScreen::relayout() {
    ++revision_;
    const kit::Fonts* fonts = layer().screen_fonts();
    if (fonts == nullptr) {
        list_ = {};
        return;
    }
    read_map();
    const library::TextHooks hooks = text_hooks();
    const BrainLabSetup& shown = setup();
    setup_window::Words words;
    words.title = std::string(library::shown(hooks, kTitle));
    words.context = std::string(library::shown(hooks, kContext));
    words.seats = std::string(library::shown(hooks, kSeatsLabel));
    words.fewer = std::string(library::shown(hooks, kFewerSeats));
    words.more = std::string(library::shown(hooks, kMoreSeats));
    words.choose_map = std::string(library::shown(hooks, kChooseMap));
    words.cancel = std::string(library::shown(hooks, kCancel));
    words.start = std::string(library::shown(hooks, kStart));
    words.close = std::string(library::shown(hooks, kClose));
    words.view_keys = std::string(library::shown(hooks, kViewKeys));
    words.least_team = std::string(library::shown(hooks, kNoTeam));

    setup_window::View view;
    setup_window::MapView& map = view.map;
    map.title = read_.title;
    if (read_.players > 0)
        map.facts =
            read_.size.empty()
                ? library::filled(hooks, kPlayersOnly, {{"count", std::to_string(read_.players)}})
                : library::filled(
                      hooks,
                      kPlayersAndSize,
                      {{"players", std::to_string(read_.players)}, {"size", read_.size}}
                  );
    else
        map.facts = read_.size;
    if (read_.picture.size() ==
        std::size_t{brain_lab_preview_pixels} * brain_lab_preview_pixels * kPixelBytes)
        map.picture = {
            static_cast<uint32_t>(brain_lab_preview_pixels),
            static_cast<uint32_t>(brain_lab_preview_pixels),
            std::span<const uint8_t>(read_.picture)
        };
    map.placeholder = std::string(library::shown(hooks, kNoPreview));
    map.squares_wide = read_.squares_wide;
    map.squares_high = read_.squares_high;
    map.starts = starts();
    // The skirmish's Location setting: fixed starts each seat at the start
    // position of its number, random deals them out at the match's start.
    map.random = game().random_starts(game().context);
    const std::string count = std::to_string(map.starts.size());
    if (!starts_known())
        map.start_line = std::string(library::shown(hooks, kStartsUnread));
    else
        map.start_line =
            library::filled(hooks, map.random ? kRandomStarts : kFixedStarts, {{"count", count}});

    view.seat_count = std::to_string(shown.seats.size());
    view.fewer = shown.seats.size() > brain_lab_least_seats;
    view.more = shown.seats.size() < game().game.most_seats;
    const std::vector<std::string> sides = game().sides(game().context);
    const int32_t room = map_room();
    for (std::size_t index = 0; index < shown.seats.size(); ++index) {
        const BrainLabSeat& seat = shown.seats[index];
        const std::string number = std::to_string(index + 1);
        setup_window::SeatView& row = view.seats.emplace_back();
        row.label = library::filled(hooks, kSeatNumber, {{"number", number}});
        row.player = player_words(seat);
        std::string side_name;
        if (seat.side >= 0 && static_cast<std::size_t>(seat.side) < sides.size())
            side_name = sides[static_cast<std::size_t>(seat.side)];
        row.side = side_name.empty() ? std::to_string(seat.side) : side_name;
        row.team =
            seat.team == brain_lab_no_team
                ? std::string(library::shown(hooks, kNoTeam))
                : library::filled(hooks, kTeamNumber, {{"number", std::to_string(seat.team)}});
        row.colour = seat_colour(index);
        if (!starts_known()) {
            row.start_line = map.start_line;
            continue;
        }
        // A seat with no start position, or past the players the map takes,
        // cannot play there; the setup's START stays off.
        const std::optional<std::size_t> own =
            map.random
                ? (index < map.starts.size() ? std::optional<std::size_t>(index) : std::nullopt)
                : setup_window::seat_start(map.starts, index);
        const bool past = room > 0 && index >= static_cast<std::size_t>(room);
        row.placed = own.has_value() && !past;
        if (!own)
            row.start_line = library::filled(hooks, kSeatUnplaced, {{"number", number}});
        else if (past)
            row.start_line = library::filled(
                hooks, kSeatPast, {{"players", std::to_string(room)}, {"number", number}}
            );
        else if (map.random)
            row.start_line =
                library::filled(hooks, kSeatRandom, {{"number", number}, {"count", count}});
        else
            row.start_line = library::filled(
                hooks,
                kSeatStarts,
                {{"number", number}, {"position", std::to_string(map.starts[*own].index + 1)}}
            );
    }
    std::string error;
    if (shown.map.empty())
        view.problem = std::string(library::shown(hooks, kNoMaps));
    else if (room > 0 && static_cast<std::size_t>(room) < shown.seats.size())
        view.problem = library::filled(hooks, kTooManySeats, {{"players", std::to_string(room)}});
    else if (!check_brain_lab_setup(shown, error))
        view.problem = std::string(library::shown(hooks, kOneTeam));
    list_ = setup_window::lay_out(view, words, interaction_, frame_, *fonts);
}

LayerAnswer BrainLabScreen::press(kit::ControlId control) {
    BrainLabSetup& changed = setup();
    switch (control) {
    case setup_window::close_mark:
    case setup_window::cancel_button:
        return LayerAnswer::close;
    case setup_window::choose_map:
    case setup_window::map_preview:
        // The browser opens over the setup and hands its choice back
        // through choose_map.
        game().browse_maps(game().context, changed.map);
        return LayerAnswer::none;
    case setup_window::seats_fewer:
        brain_lab_set_seat_count(changed, changed.seats.size() - 1);
        break;
    case setup_window::seats_more:
        if (changed.seats.size() < game().game.most_seats)
            brain_lab_set_seat_count(changed, changed.seats.size() + 1);
        break;
    case setup_window::start_button: {
        std::string error;
        const int32_t room = map_room();
        if (!check_brain_lab_setup(changed, error) ||
            (room > 0 && static_cast<std::size_t>(room) < changed.seats.size()))
            return LayerAnswer::none;
        // The setup and the Library close; the match starts once the main
        // menu is free of them.
        desk_.start_when_free(changed);
        if (LayerScreen* shelf = layer().find("library"))
            layer().close(shelf);
        return LayerAnswer::close;
    }
    default: {
        const std::optional<setup_window::SeatControl> pressed = setup_window::seat_of(control);
        if (!pressed || pressed->seat >= changed.seats.size())
            return LayerAnswer::none;
        BrainLabSeat& one = changed.seats[pressed->seat];
        switch (pressed->part) {
        case setup_window::SeatPart::label:
            return LayerAnswer::none;
        case setup_window::SeatPart::player:
            pick_player(pressed->seat);
            return LayerAnswer::none;
        case setup_window::SeatPart::side: {
            const std::size_t sides = std::max(game().sides(game().context).size(), std::size_t{2});
            one.side = static_cast<int32_t>((static_cast<std::size_t>(one.side) + 1) % sides);
            break;
        }
        case setup_window::SeatPart::team:
            one.team = static_cast<uint8_t>((one.team + 1) % (game().game.teams + 1));
            break;
        }
        break;
    }
    }
    relayout();
    return LayerAnswer::redraw;
}

void BrainLabScreen::pick_player(std::size_t seat) {
    const BrainLabSeat& one = setup().seats[seat];
    BrainPickerRequest request;
    request.setup = oa::data::brain_library::Setup::skirmish;
    request.seat_name =
        library::filled(text_hooks(), kSeatNumber, {{"number", std::to_string(seat + 1)}});
    if (!brain_lab_seat_builtin(one.brain) && !brain_lab_seat_folder(one.brain))
        request.current.brain = one.brain;
    request.current.level = one.level.empty() && brain_lab_seat_builtin(one.brain)
                                ? std::string(brain_lab_builtin_default_level)
                                : one.level;
    request.current.options = one.options;
    request.setup_difficulty = oa::data::brain_library::Difficulty::hard;
    request.built_in_level_fixed = !game().game.built_in_levels;
    request.offer_every_seat = true;
    BrainLabDesk& desk = desk_;
    request.used = [&desk, seat](brains::Choice choice, bool every_seat) {
        BrainLabPicked picked;
        picked.seat = seat;
        picked.choice = std::move(choice);
        picked.every_seat = every_seat;
        desk.state().picked = std::move(picked);
    };
    game().pick_brain(game().context, std::move(request));
}

void BrainLabScreen::take_pick(const BrainLabPicked& picked) {
    BrainLabSetup& changed = setup();
    for (std::size_t seat = 0; seat < changed.seats.size(); ++seat) {
        if (seat != picked.seat && !picked.every_seat)
            continue;
        BrainLabSeat& one = changed.seats[seat];
        one.brain =
            picked.choice.brain.empty() ? std::string(brain_lab_builtin) : picked.choice.brain;
        one.level = picked.choice.level;
        one.options = picked.choice.options;
    }
}

} // namespace

bool BrainLabDesk::open_setup(std::string_view first_brain) {
    if (!hooks_.menu_shown(hooks_.context))
        return false;
    oa::ui::oa_layer::OaLayer& layer = hooks_.layer(hooks_.context);
    if (layer.screen_fonts() == nullptr || layer.find(kScreenName) != nullptr)
        return false;
    auto screen = std::make_unique<BrainLabScreen>(*this);
    if (!screen->start(first_brain))
        return false;
    layer.push(std::move(screen));
    return true;
}

void BrainLabDesk::choose_map(std::string map) {
    state_.picked_map = std::move(map);
}

} // namespace oa::app
