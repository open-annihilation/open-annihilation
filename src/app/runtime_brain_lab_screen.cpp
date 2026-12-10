// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Brain Lab setup on the OA layer: the map, 2 to 10 seats, and each
// seat's player, side and team. Library › Brains › Open in Brain Lab opens it
// over the Library. A seat's player is chosen in the brain picker. START
// closes the setup and the Library and starts the match once the main menu is
// free (start_brain_lab_when_free).

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/pad_controls.hpp"
#include "brain_lab_state.hpp"
#include "oa_layer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace kit = oa::ui::kit;
namespace library = oa::ui::library;
namespace brains = oa::ui::brain_picker;

/// The screen's name on the OA layer, and the first word of its controls' names.
constexpr std::string_view kScreenName = "brain-lab";

// The words the setup shows, in English; each passes through shown_word.

/// The window's title.
constexpr std::string_view kTitle = "Brain Lab";
/// The header's line beside the title.
constexpr std::string_view kContext = "Every seat is a computer player";
/// The map row's label.
constexpr std::string_view kMapLabel = "Map";
/// The map row's text: the map and how many players it has room for.
constexpr std::string_view kMapPlayers = "{map} · up to {players} players";
/// The seat count row's label.
constexpr std::string_view kSeatsLabel = "Seats";
/// A seat row's label. `{number}` counts from 1.
constexpr std::string_view kSeatNumber = "Seat {number}";
/// A seat that plays alone.
constexpr std::string_view kNoTeam = "No team";
/// A seat's team. `{number}` is 1 to 5.
constexpr std::string_view kTeamNumber = "Team {number}";
/// The built-in player's levels, easy to hard.
constexpr std::string_view kEasy = "Easy";
constexpr std::string_view kMedium = "Medium";
constexpr std::string_view kHard = "Hard";
/// The buttons' words, read by automation for the marks.
constexpr std::string_view kPreviousMap = "Previous map";
constexpr std::string_view kNextMap = "Next map";
constexpr std::string_view kFewerSeats = "Fewer seats";
constexpr std::string_view kMoreSeats = "More seats";
constexpr std::string_view kCancel = "Cancel";
constexpr std::string_view kStart = "Start";
constexpr std::string_view kClose = "Close";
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

/// The setup's controls. A seat's three come at seat_controls, three a seat.
enum Control : kit::ControlId {
    close_mark = 1,
    map_previous,
    map_next,
    seats_fewer,
    seats_more,
    cancel_button,
    start_button,
    map_text,
    seats_text,
    problem_text,
    seat_controls = 32,
};

/// The first seat control's number for a seat: its player, then its side,
/// then its team.
///
/// @param seat the seat, from 0
/// @return the player button's number
constexpr kit::ControlId seat_control(std::size_t seat) noexcept {
    return static_cast<kit::ControlId>(seat_controls + static_cast<int32_t>(seat) * 3);
}

/// What the layout shows, already in words.
struct SetupView {
    std::string map_line{};             ///< the map and its players
    std::string seat_count{};           ///< how many seats, as digits
    std::vector<std::string> players{}; ///< each seat's player and level
    std::vector<std::string> sides{};   ///< each seat's side
    std::vector<std::string> teams{};   ///< each seat's team
    std::string problem{};              ///< why START is off; empty when it is on
    bool maps{};                        ///< more than one map to step through
    bool fewer{};                       ///< a seat can be taken away
    bool more{};                        ///< a seat can be added
};

/// Returns the size the setup takes in a frame: the class's dialog width,
/// and as tall as its rows, both held to the frame.
///
/// @param frame the frame
/// @param seats the seats shown
/// @return the size, in points
kit::Point window_size(const kit::Frame& frame, std::size_t seats) noexcept {
    const kit::Metrics& compact = kit::compact_metrics;
    const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
    const int32_t row = metrics.button_height + metrics.button_gap;
    const int32_t rows = 2 + static_cast<int32_t>(seats);
    const int32_t height = compact.edge + compact.header_height + 1 + metrics.padding + rows * row +
                           metrics.padding + 2 * metrics.regular_line + compact.footer_height +
                           compact.edge;
    kit::Point size{metrics.dialog_width, height};
    if (frame.area.width > 0)
        size.x = std::min(size.x, frame.area.width);
    if (frame.area.height > 0)
        size.y = std::min(size.y, frame.area.height);
    return size;
}

/// Lays the setup out.
///
/// From the top: the header with its close mark; the map row, its previous
/// and next arrows round the map; the seat count, fewer and more round it;
/// one row a seat, its number, its player, its side and its team; the line
/// that says why START is off, or the watcher's keys; and the footer with
/// CANCEL and START.
///
/// @param view what is shown
/// @param interaction the pointer and the focus, for each button's look
/// @param frame the frame
/// @param fonts the fonts the texts are measured in
/// @return the display list
kit::DisplayList lay_out_setup(
    const SetupView& view,
    const kit::Interaction& interaction,
    const kit::Frame& frame,
    const kit::Fonts& fonts
) {
    const kit::Metrics& compact = kit::compact_metrics;
    const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
    const library::TextHooks hooks = text_hooks();
    const kit::Point size = window_size(frame, view.players.size());
    kit::DisplayList list;
    std::vector<kit::ControlId> order;

    const auto text = [&](kit::FontRole role,
                          std::string_view words,
                          const kit::Rect& box,
                          kit::Align align,
                          kit::Colour ink) {
        if (words.empty() || box.width <= 0 || box.height <= 0)
            return;
        const auto measure = [&](std::string_view part) {
            return kit::text_width(fonts, role, part);
        };
        kit::Item& item = list.items.emplace_back();
        item.role = kit::Role::text;
        item.rect = box;
        item.text = kit::fit(words, box.width, measure);
        item.font = role;
        item.align = align;
        item.colour = ink;
    };
    const auto label =
        [&](kit::ControlId id, const kit::Rect& rect, std::string name, std::string read) {
            kit::Control control;
            control.id = id;
            control.rect = rect;
            control.enabled = false;
            control.focusable = false;
            control.name = std::move(name);
            control.kind = kit::ControlKind::area;
            control.text = std::move(read);
            list.controls.push_back(std::move(control));
        };
    const auto button = [&](kit::ControlId id,
                            const kit::Rect& rect,
                            std::string caption,
                            kit::ButtonStyle style,
                            kit::ButtonMark mark,
                            bool enabled,
                            std::string name,
                            std::string read) {
        kit::ButtonLook look;
        look.caption = std::move(caption);
        look.style = style;
        look.mark = mark;
        look.enabled = enabled;
        look.hovered = enabled && interaction.hovered == id;
        look.held = look.hovered && interaction.pressed == id;
        kit::add_button(list, rect, look, id, std::move(name));
        list.controls.back().enabled = enabled;
        if (!read.empty())
            list.controls.back().text = std::move(read);
        if (enabled)
            order.push_back(id);
    };
    const auto caption_width = [&](std::string_view caption) {
        return std::max(
            kit::text_width(fonts, kit::FontRole::small, caption) + 2 * metrics.padding,
            metrics.button_width
        );
    };
    const std::string name_prefix(kScreenName);

    // The header and its close mark.
    const int32_t right_inset = compact.button_height + compact.header_gap;
    kit::HeaderLook header;
    header.width = size.x;
    header.tracking = compact.heading_tracking;
    header.right_inset = right_inset;
    header.mark = true;
    header.title = std::string(library::shown(hooks, kTitle));
    header.title_width =
        kit::tracked_width(fonts, kit::FontRole::regular, header.title, header.tracking);
    header.version = std::string(library::shown(hooks, kContext));
    header.version_width = kit::text_width(fonts, kit::FontRole::small, header.version);
    const int32_t header_rule = compact.edge + compact.header_height;
    kit::Item& band = list.items.emplace_back();
    band.role = kit::Role::header;
    band.rect = {0, 0, size.x, header_rule + 1};
    band.look = std::move(header);

    const int32_t left = metrics.padding;
    const int32_t right = size.x - metrics.padding;
    const int32_t row_height = metrics.button_height;
    const int32_t row_step = row_height + metrics.button_gap;
    int32_t label_width = 0;
    for (std::string_view word : {kMapLabel, kSeatsLabel}) {
        label_width = std::max(
            label_width, kit::text_width(fonts, kit::FontRole::regular, library::shown(hooks, word))
        );
    }
    label_width = std::max(
        label_width,
        kit::text_width(
            fonts, kit::FontRole::regular, library::filled(hooks, kSeatNumber, {{"number", "10"}})
        )
    );
    const int32_t field = left + label_width + metrics.padding;
    int32_t top = header_rule + 1 + metrics.padding;

    // The map: previous, the map, next.
    text(
        kit::FontRole::regular,
        library::shown(hooks, kMapLabel),
        {left, top, label_width, row_height},
        kit::Align::left,
        kit::colour::text_secondary
    );
    button(
        map_previous,
        {field, top, row_height, row_height},
        "<",
        kit::ButtonStyle::plain,
        kit::ButtonMark::none,
        view.maps,
        name_prefix + ".map.previous",
        std::string(library::shown(hooks, kPreviousMap))
    );
    const kit::Rect map_box{
        field + row_height + metrics.button_gap,
        top,
        std::max(
            right - row_height - metrics.button_gap - (field + row_height + metrics.button_gap), 1
        ),
        row_height
    };
    text(kit::FontRole::regular, view.map_line, map_box, kit::Align::centre, kit::colour::text);
    label(map_text, map_box, name_prefix + ".map", view.map_line);
    button(
        map_next,
        {right - row_height, top, row_height, row_height},
        ">",
        kit::ButtonStyle::plain,
        kit::ButtonMark::none,
        view.maps,
        name_prefix + ".map.next",
        std::string(library::shown(hooks, kNextMap))
    );
    top += row_step;

    // The seat count: fewer, the count, more.
    text(
        kit::FontRole::regular,
        library::shown(hooks, kSeatsLabel),
        {left, top, label_width, row_height},
        kit::Align::left,
        kit::colour::text_secondary
    );
    button(
        seats_fewer,
        {field, top, row_height, row_height},
        "-",
        kit::ButtonStyle::plain,
        kit::ButtonMark::none,
        view.fewer,
        name_prefix + ".seats.fewer",
        std::string(library::shown(hooks, kFewerSeats))
    );
    const int32_t count_width = 2 * row_height;
    const kit::Rect count_box{
        field + row_height + metrics.button_gap, top, count_width, row_height
    };
    text(kit::FontRole::regular, view.seat_count, count_box, kit::Align::centre, kit::colour::text);
    label(seats_text, count_box, name_prefix + ".seats", view.seat_count);
    button(
        seats_more,
        {count_box.x + count_width + metrics.button_gap, top, row_height, row_height},
        "+",
        kit::ButtonStyle::plain,
        kit::ButtonMark::none,
        view.more,
        name_prefix + ".seats.more",
        std::string(library::shown(hooks, kMoreSeats))
    );
    top += row_step;

    // One row a seat: its number, its player, its side and its team.
    int32_t side_width = caption_width(library::shown(hooks, kNoTeam));
    int32_t team_width = side_width;
    for (const std::string& side : view.sides)
        side_width = std::max(side_width, caption_width(side));
    for (const std::string& team : view.teams)
        team_width = std::max(team_width, caption_width(team));
    const int32_t player_width =
        std::max(right - field - side_width - team_width - 2 * metrics.button_gap, 1);
    for (std::size_t seat = 0; seat < view.players.size(); ++seat) {
        const std::string number = std::to_string(seat + 1);
        const std::string seat_name = name_prefix + ".seat." + number;
        text(
            kit::FontRole::regular,
            library::filled(hooks, kSeatNumber, {{"number", number}}),
            {left, top, label_width, row_height},
            kit::Align::left,
            kit::colour::text_secondary
        );
        const kit::ControlId first = seat_control(seat);
        button(
            first,
            {field, top, player_width, row_height},
            view.players[seat],
            kit::ButtonStyle::plain,
            kit::ButtonMark::none,
            true,
            seat_name + ".player",
            {}
        );
        button(
            first + 1,
            {field + player_width + metrics.button_gap, top, side_width, row_height},
            seat < view.sides.size() ? view.sides[seat] : std::string(),
            kit::ButtonStyle::plain,
            kit::ButtonMark::none,
            true,
            seat_name + ".side",
            {}
        );
        button(
            first + 2,
            {right - team_width, top, team_width, row_height},
            seat < view.teams.size() ? view.teams[seat] : std::string(),
            kit::ButtonStyle::plain,
            kit::ButtonMark::none,
            true,
            seat_name + ".team",
            {}
        );
        top += row_step;
    }

    // Why START is off, or what the watcher's keys are.
    top += metrics.button_gap;
    const kit::Rect line_box{left, top, right - left, 2 * metrics.regular_line};
    const std::string line =
        view.problem.empty() ? std::string(library::shown(hooks, kViewKeys)) : view.problem;
    text(
        kit::FontRole::small,
        line,
        line_box,
        kit::Align::left,
        view.problem.empty() ? kit::colour::hint : kit::colour::lock
    );
    if (!view.problem.empty())
        label(problem_text, line_box, name_prefix + ".problem", view.problem);

    // The footer: a rule, then CANCEL and START at the right.
    const int32_t footer_top = size.y - compact.edge - compact.footer_height;
    kit::Item& rule = list.items.emplace_back();
    rule.role = kit::Role::rule;
    rule.rect = {0, footer_top, size.x, 1};
    rule.colour = kit::colour::rule;
    const int32_t button_top = footer_top + (compact.footer_height - row_height) / 2;
    const std::string start_caption(library::shown(hooks, kStart));
    const std::string cancel_caption(library::shown(hooks, kCancel));
    const int32_t start_width = caption_width(start_caption);
    const int32_t cancel_width = caption_width(cancel_caption);
    button(
        cancel_button,
        {right - start_width - metrics.button_gap - cancel_width,
         button_top,
         cancel_width,
         row_height},
        cancel_caption,
        kit::ButtonStyle::plain,
        kit::ButtonMark::none,
        true,
        name_prefix + ".cancel",
        {}
    );
    button(
        start_button,
        {right - start_width, button_top, start_width, row_height},
        start_caption,
        kit::ButtonStyle::accent,
        kit::ButtonMark::none,
        view.problem.empty(),
        name_prefix + ".start",
        {}
    );
    const int32_t side = compact.button_height;
    button(
        close_mark,
        {size.x - compact.edge - compact.padding - side,
         compact.edge + (compact.header_height - side) / 2,
         side,
         side},
        {},
        kit::ButtonStyle::quiet,
        kit::ButtonMark::close,
        true,
        name_prefix + ".close",
        std::string(library::shown(hooks, kClose))
    );
    list.tab_order = std::move(order);
    return list;
}

/// The key a gamepad's menu action hands the setup. Empty when the action
/// is not one.
///
/// @param action the gamepad action
/// @return the key; nothing when the setup does not take it as a key
std::optional<kit::Key> key_of(oa::ui::pad_controls::Action action) {
    using oa::ui::pad_controls::Action;
    switch (action) {
    case Action::press:
        return kit::Key::enter;
    case Action::focus_next:
        return kit::Key::tab;
    case Action::focus_previous:
        return kit::Key::back_tab;
    case Action::focus_up:
        return kit::Key::up;
    case Action::focus_down:
        return kit::Key::down;
    case Action::focus_left:
        return kit::Key::left;
    case Action::focus_right:
        return kit::Key::right;
    default:
        return std::nullopt;
    }
}

} // namespace

/// The setup screen. It keeps the setup in Brain Lab's state as it changes,
/// so the next open of this run starts from it.
struct Runtime::BrainLabScreen final : LayerScreen {
    /// Makes the screen. start fills it and is called before the layer shows it.
    ///
    /// @param runtime the runtime
    explicit BrainLabScreen(Runtime& runtime) : runtime_(runtime) {}

    /// Fills the setup: the last one of this run, else two built-in players
    /// on the skirmish's map, with a brain named in the first seat.
    ///
    /// @param first_brain the first seat's brain; empty for the built-in player
    /// @return false when the setup cannot be shown
    bool start(std::string_view first_brain);

    [[nodiscard]] std::string_view name() const override { return kScreenName; }

    [[nodiscard]] LayerPlacement placement(const LayerView& placed_on) const override {
        if (placed_on.match || runtime_.match_ != nullptr || runtime_.screen_ != Screen::main_menu)
            return {};
        const kit::Point size = window_size(placed_on.frame, setup().seats.size());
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
        const kit::Point size = window_size(frame_, setup().seats.size());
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
            return press(start_button);
        default:
            break;
        }
        if (pressed == kit::Key::escape)
            return LayerAnswer::close;
        return LayerAnswer::none;
    }

    LayerAnswer pad_action(oa::ui::pad_controls::Action action) override {
        if (action == oa::ui::pad_controls::Action::back)
            return LayerAnswer::close;
        if (const std::optional<kit::Key> pressed = key_of(action))
            return key(*pressed, 0);
        return LayerAnswer::pass;
    }

    LayerAnswer wheel(kit::Point /*at*/, float /*notches*/) override { return LayerAnswer::none; }

    [[nodiscard]] kit::DisplayList display_list() const override { return list_; }

    [[nodiscard]] kit::Interaction interaction() const override { return interaction_; }

    LayerAnswer tick() override {
        if (runtime_.screen_ != Screen::main_menu || runtime_.match_ != nullptr)
            return LayerAnswer::close;
        BrainLabState& state = runtime_.brain_lab_state();
        if (!state.picked)
            return LayerAnswer::none;
        const BrainLabPicked picked = std::move(*state.picked);
        state.picked.reset();
        take_pick(picked);
        relayout();
        return LayerAnswer::redraw;
    }

    [[nodiscard]] uint64_t revision() const override { return revision_; }

    [[nodiscard]] bool revision_covers_drawing() const override { return true; }

    void close(bool /*by_key*/) override {}

  private:

    /// Returns the setup the screen shows, which Brain Lab's state keeps.
    ///
    /// @return the setup
    [[nodiscard]] const BrainLabSetup& setup() const { return runtime_.brain_lab_->setup; }

    /// Returns the setup the screen changes.
    ///
    /// @return the setup
    BrainLabSetup& setup() { return runtime_.brain_lab_state().setup; }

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

    /// Returns how many players the map has room for, or 0 when it is not
    /// among the maps the skirmish lists.
    ///
    /// @return the players
    [[nodiscard]] int32_t map_players() const;

    /// Builds the view and lays the setup out, counting the change.
    void relayout();

    Runtime& runtime_;
    kit::DisplayList list_{};
    kit::Interaction interaction_{};
    kit::Frame frame_{};
    bool laid_out_{false};
    uint64_t revision_{};
};

bool Runtime::BrainLabScreen::start(std::string_view first_brain) {
    BrainLabState& state = runtime_.brain_lab_state();
    if (runtime_.eligible_map_names_.empty())
        runtime_.discover_first_map();
    if (!state.has_setup) {
        std::string map = runtime_.skirmish_settings_.map_name;
        const auto& maps = runtime_.eligible_map_names_;
        if (std::find(maps.begin(), maps.end(), map) == maps.end())
            map = maps.empty() ? std::string() : maps.front();
        state.setup = brain_lab_first_setup(map);
        state.has_setup = true;
    }
    BrainLabSeat& first = state.setup.seats.front();
    first.brain = first_brain.empty() ? std::string(brain_lab_builtin) : std::string(first_brain);
    first.level.clear();
    first.options.clear();
    state.picked.reset();
    frame_ = runtime_.oa_layer().view().frame;
    laid_out_ = true;
    relayout();
    kit::focus_opened(interaction_, list_, runtime_.oa_layer().always_show_focus());
    return runtime_.oa_layer().screen_fonts() != nullptr;
}

int32_t Runtime::BrainLabScreen::map_players() const {
    for (const BaseMapSummary& summary : runtime_.base_map_summaries_)
        if (summary.name == setup().map)
            return summary.players;
    return 0;
}

std::string Runtime::BrainLabScreen::player_words(const BrainLabSeat& seat) const {
    const library::TextHooks hooks = text_hooks();
    brains::SeatShown shown;
    if (brain_lab_seat_builtin(seat.brain)) {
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
    for (const auto& installed : runtime_.installed_brains().brains) {
        if (installed.manifest.id != id)
            continue;
        shown.name = installed.manifest.name;
        for (const auto& level : installed.manifest.levels) {
            if (seat.level.empty() || level.id == seat.level) {
                shown.level = level.name;
                break;
            }
        }
    }
    if (shown.level.empty())
        return shown.name;
    return brains::seat_label(shown, false, hooks);
}

void Runtime::BrainLabScreen::relayout() {
    ++revision_;
    const kit::Fonts* fonts = runtime_.oa_layer().screen_fonts();
    if (fonts == nullptr) {
        list_ = {};
        return;
    }
    const library::TextHooks hooks = text_hooks();
    const BrainLabSetup& shown = setup();
    SetupView view;
    const int32_t players = map_players();
    view.map_line =
        players > 0
            ? library::filled(
                  hooks, kMapPlayers, {{"map", shown.map}, {"players", std::to_string(players)}}
              )
            : shown.map;
    view.seat_count = std::to_string(shown.seats.size());
    view.maps = runtime_.eligible_map_names_.size() > 1;
    view.fewer = shown.seats.size() > brain_lab_least_seats;
    view.more = shown.seats.size() < brain_lab_most_seats;
    const uint32_t side_count = runtime_.side_table_.count;
    for (const BrainLabSeat& seat : shown.seats) {
        view.players.push_back(player_words(seat));
        std::string side_name;
        if (seat.side >= 0 && static_cast<uint32_t>(seat.side) < side_count)
            side_name = runtime_.side_table_.sides[seat.side].name;
        view.sides.push_back(side_name.empty() ? std::to_string(seat.side) : side_name);
        view.teams.push_back(
            seat.team == brain_lab_no_team
                ? std::string(library::shown(hooks, kNoTeam))
                : library::filled(hooks, kTeamNumber, {{"number", std::to_string(seat.team)}})
        );
    }
    std::string error;
    if (shown.map.empty())
        view.problem = std::string(library::shown(hooks, kNoMaps));
    else if (players > 0 && static_cast<std::size_t>(players) < shown.seats.size())
        view.problem =
            library::filled(hooks, kTooManySeats, {{"players", std::to_string(players)}});
    else if (!check_brain_lab_setup(shown, error))
        view.problem = std::string(library::shown(hooks, kOneTeam));
    list_ = lay_out_setup(view, interaction_, frame_, *fonts);
}

LayerAnswer Runtime::BrainLabScreen::press(kit::ControlId control) {
    BrainLabSetup& changed = setup();
    switch (control) {
    case close_mark:
    case cancel_button:
        return LayerAnswer::close;
    case map_previous:
    case map_next: {
        const auto& maps = runtime_.eligible_map_names_;
        if (maps.empty())
            break;
        auto at = std::find(maps.begin(), maps.end(), changed.map);
        std::size_t index = at == maps.end() ? 0 : static_cast<std::size_t>(at - maps.begin());
        index = control == map_next ? (index + 1) % maps.size()
                                    : (index + maps.size() - 1) % maps.size();
        changed.map = maps[index];
        break;
    }
    case seats_fewer:
        brain_lab_set_seat_count(changed, changed.seats.size() - 1);
        break;
    case seats_more:
        brain_lab_set_seat_count(changed, changed.seats.size() + 1);
        break;
    case start_button: {
        std::string error;
        const int32_t players = map_players();
        if (!check_brain_lab_setup(changed, error) ||
            (players > 0 && static_cast<std::size_t>(players) < changed.seats.size()))
            return LayerAnswer::none;
        // The setup and the Library close; the match starts once the main
        // menu is free of them.
        runtime_.start_brain_lab_when_free(changed);
        if (LayerScreen* shelf = runtime_.oa_layer().find("library"))
            runtime_.oa_layer().close(shelf);
        return LayerAnswer::close;
    }
    default: {
        if (control < seat_controls)
            return LayerAnswer::none;
        const auto offset = static_cast<std::size_t>(control - seat_controls);
        const std::size_t seat = offset / 3;
        if (seat >= changed.seats.size())
            return LayerAnswer::none;
        BrainLabSeat& one = changed.seats[seat];
        if (offset % 3 == 0) {
            pick_player(seat);
            return LayerAnswer::none;
        }
        if (offset % 3 == 1) {
            const uint32_t sides = std::max(runtime_.side_table_.count, uint32_t{2});
            one.side = static_cast<int32_t>((static_cast<uint32_t>(one.side) + 1) % sides);
        } else {
            one.team = static_cast<uint8_t>((one.team + 1) % (brain_lab_team_count + 1));
        }
        break;
    }
    }
    relayout();
    return LayerAnswer::redraw;
}

void Runtime::BrainLabScreen::pick_player(std::size_t seat) {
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
    request.built_in_level_fixed = false;
    request.offer_every_seat = true;
    Runtime& runtime = runtime_;
    request.used = [&runtime, seat](brains::Choice choice, bool every_seat) {
        BrainLabPicked picked;
        picked.seat = seat;
        picked.choice = std::move(choice);
        picked.every_seat = every_seat;
        runtime.brain_lab_state().picked = std::move(picked);
    };
    std::ignore = runtime_.open_brain_picker(std::move(request));
}

void Runtime::BrainLabScreen::take_pick(const BrainLabPicked& picked) {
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

bool Runtime::open_brain_lab_setup(std::string_view first_brain) {
    if (match_ != nullptr || screen_ != Screen::main_menu)
        return false;
    if (oa::ui::frontend_dialogs::dialog_count() != 0)
        return false;
    if (oa_layer().screen_fonts() == nullptr || oa_layer().find(kScreenName) != nullptr)
        return false;
    auto screen = std::make_unique<BrainLabScreen>(*this);
    if (!screen->start(first_brain))
        return false;
    oa_layer().push(std::move(screen));
    return true;
}

} // namespace oa::app
