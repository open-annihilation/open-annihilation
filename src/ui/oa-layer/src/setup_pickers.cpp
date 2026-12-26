// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutator picker, the brain picker and the buttons of a setup
// (setup_pickers.hpp).
//
// The mutator picker hands its set back on USE THESE once every mutator in
// it is installed. Pressed while an On mutator is not installed, USE THESE
// pushes "Get mutators" over the picker and hands the set back when the
// last install finishes. Switching on an uninstalled mutator queues it and
// the prerequisites it still needs, through the feed. A prerequisite that
// other On mutators need asks before it goes off.
//
// The brain picker hands a seat's choice back on USE THIS. CANCEL, the
// header's close mark and the screen underneath going away hand nothing.
//
// Neither lists a folder, reads a manifest or decodes an icon: draw and
// tick read only what the feed last gave.

#include "oa/ui/oa_layer/setup_pickers.hpp"

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/library.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/ui/brain_picker/menu.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/brain_picker/screen.hpp"
#include "oa/ui/brain_picker/text.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/library/prerequisites.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/mutator_picker/prompts.hpp"
#include "oa/ui/mutator_picker/screen.hpp"
#include "oa/ui/mutator_picker/text.hpp"
#include "oa/ui/oa_layer/picker_lists.hpp"
#include "oa/ui/oa_layer/room_packages.hpp"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::ui::oa_layer {

namespace {

namespace content = oa::app::content;
namespace library = oa::ui::library;
namespace picker = oa::ui::mutator_picker;
namespace brains = oa::ui::brain_picker;
namespace seats = oa::data::brain_library;

using oa::app::BrainPickerFeed;
using oa::app::BrainPickerRequest;
using oa::app::EngineServices;
using oa::app::GamePlace;
using oa::app::GameSurface;
using oa::app::MutatorPickerFeed;
using oa::app::MutatorPickerRequest;
using oa::app::ScreenId;
using oa::app::ScreenInputKind;
using oa::app::SetupSeat;
using oa::app::SetupShown;

/// The setting a mutator uses when its manifest names no clash mode.
constexpr std::string_view kClashPreference = "mutators.clash-default";

/// Said when a download was refused and the queue gave no reason.
constexpr std::string_view kCouldNotQueue = "It could not be queued.";

/// The name the setup's buttons have on the layer.
constexpr std::string_view kButtonsScreen = "setup-buttons";
/// The short menu a room opens over a computer seat.
constexpr std::string_view seat_menu_name = "brain-menu";

/// The words of the Mutators button: the Library's name for them.
constexpr std::string_view kMutatorsWords = library::words::tab_mutators;

constexpr std::string_view word_card_off = "No mutators on";
constexpr std::string_view word_card_one = "1 mutator on";
constexpr std::string_view word_card_count = "{count} mutators on";
constexpr std::string_view word_card_more = "and {count} more";
constexpr std::string_view word_card_lacking = "not installed";
constexpr std::string_view word_card_order = "Applied in this order.";
constexpr std::string_view word_card_change = "Click to change.";
constexpr std::string_view word_card_read = "Click to read.";

/// The words of a seat's brain button: the Library's name for them, which
/// fits beside a room's row where the picker's title does not.
constexpr std::string_view kBrainWords = library::words::tab_brains;

/// Tells whether a match is loaded or shown, which closes a picker.
///
/// @param layer the layer
/// @return true when it is
bool match_shown(const OaLayer& layer) {
    const GameSurface& game = layer.game();
    if (game.match_loaded != nullptr && game.match_loaded(game.context))
        return true;
    return game.place != nullptr && game.place(game.context) == GamePlace::match;
}

/// The screen of the game that shows now.
///
/// @param layer the layer
/// @return the screen
GameScreen screen_shown(const OaLayer& layer) {
    const GameSurface& game = layer.game();
    return GameScreen(game.screen != nullptr ? game.screen(game.context) : ScreenId{});
}

/// Tells whether one of the game's message boxes shows.
///
/// @param layer the layer
/// @return true when one does
bool game_modal_shown(const OaLayer& layer) {
    const GameSurface& game = layer.game();
    return game.game_modal_shown != nullptr && game.game_modal_shown(game.context);
}

/// The download queue as it stands.
///
/// @param layer the layer
/// @return its items; none when the engine gives no queue
std::vector<content::DownloadView> downloads_of(const OaLayer& layer) {
    const EngineServices& engine = layer.engine();
    if (engine.downloads == nullptr)
        return {};
    return engine.downloads(engine.context);
}

/// Drops an id from a list.
///
/// @param[in,out] ids the list
/// @param id the id
void erase_id(std::vector<std::string>& ids, std::string_view id) {
    std::erase_if(ids, [&](const std::string& held) { return held == id; });
}

/// Tells whether a list holds an id.
///
/// @param ids the list
/// @param id the id
/// @return true when it does
bool holds_id(const std::vector<std::string>& ids, std::string_view id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

/// One package a GET queues, copied off the plan before anything else runs.
struct StepCopy {
    std::string registry{};
    std::string key{};
    std::string name{};
};

/// Finds a mutator in a list.
///
/// @param mutators the list
/// @param id the mutator's id
/// @return the mutator, or null
picker::Mutator* find_mutator(std::vector<picker::Mutator>& mutators, std::string_view id) {
    for (picker::Mutator& mutator : mutators)
        if (mutator.id == id)
            return &mutator;
    return nullptr;
}

/// Finds a mutator in a list.
///
/// @param mutators the list
/// @param id the mutator's id
/// @return the mutator, or null
const picker::Mutator*
find_mutator(const std::vector<picker::Mutator>& mutators, std::string_view id) {
    for (const picker::Mutator& mutator : mutators)
        if (mutator.id == id)
            return &mutator;
    return nullptr;
}

/// Tells whether two downloads would draw the same question.
///
/// @param left one
/// @param right the other
/// @return true when the line, the bar and the problem are the same
bool same_progress(const picker::GetProgress& left, const picker::GetProgress& right) {
    return left.name == right.name && left.index == right.index && left.total == right.total &&
           left.progress == right.progress && left.problem == right.problem;
}

/// The bar's fill, in thousandths, for one download.
///
/// @param done bytes held
/// @param total the size; 0 when it is not known yet
/// @return 0 to question_progress_whole
int32_t thousandths_of(uint64_t done, uint64_t total) {
    if (total == 0)
        return 0;
    uint64_t scaled = done * 1000 / total;
    if (scaled > static_cast<uint64_t>(kit::question_progress_whole))
        scaled = static_cast<uint64_t>(kit::question_progress_whole);
    return static_cast<int32_t>(scaled);
}

/// Tells whether a value is one an option allows.
///
/// A number must be one of the values `number_values` lists. The list is
/// kept in a local, so nothing points into the temporary it returns.
///
/// @param spec the option
/// @param value the value, as written
/// @return true when the option allows it
bool value_allowed(const picker::OptionSpec& spec, std::string_view value) {
    if (spec.type == picker::OptionSpec::Type::number) {
        const std::vector<std::string> offered = picker::number_values(spec);
        return std::find(offered.begin(), offered.end(), value) != offered.end();
    }
    return std::find(spec.values.begin(), spec.values.end(), value) != spec.values.end();
}

/// Lays a picker out again when placing the opening focus moved it: the
/// ring is drawn from the state the layout reads.
///
/// @param layer the layer, for Always show focus
/// @param[in,out] interaction the picker's hover, press and focus
/// @param[in,out] list the display list just laid out
/// @param layout lays the picker out from its state
template <typename Layout>
void place_opening_focus(
    const OaLayer& layer, kit::Interaction& interaction, kit::DisplayList& list, Layout layout
) {
    const kit::ControlId was_focused = interaction.focused;
    const bool was_shown = interaction.focus_shown;
    kit::focus_opened(interaction, list, layer.always_show_focus());
    if (interaction.focused != was_focused || interaction.focus_shown != was_shown)
        list = layout();
}

/// Tells whether a view's frame differs from the one a picker was laid out for.
///
/// @param placed_on the view
/// @param frame the frame laid out for
/// @return true when the picker must be laid out again
bool frame_moved(const LayerView& placed_on, const kit::Frame& frame) {
    return placed_on.frame.area.width != frame.area.width ||
           placed_on.frame.area.height != frame.area.height ||
           placed_on.frame.size_class != frame.size_class ||
           placed_on.frame.scale_percent != frame.scale_percent;
}

/// What the two picker screens share: the screen each opened over, the frame
/// each was laid out for, and a modal window's place over the screen that asked.
class PickerScreen : public LayerScreen {
  public:

    [[nodiscard]] bool button_sounds() const override { return true; }

    [[nodiscard]] LayerPlacement placement(const LayerView& placed_on) const override {
        if (placed_on.match || gone())
            return {};
        const kit::Point size = window_size(placed_on.frame);
        return centred_placement(placed_on, size.x, size.y);
    }

    [[nodiscard]] bool modal() const override { return true; }

    [[nodiscard]] bool backdrop() const override { return true; }

    void lay_out(const LayerView& placed_on) override {
        if (laid_out_ && !frame_moved(placed_on, frame_))
            return;
        lay_out_on(placed_on.frame);
    }

    [[nodiscard]] kit::DisplayList display_list() const override { return list_; }

  protected:

    /// Makes the shared part.
    ///
    /// @param layer the layer the picker shows on
    explicit PickerScreen(OaLayer& layer) : layer_(layer) {}

    /// Tells whether the screen the picker opened over went, or a match began.
    ///
    /// @return true when the picker closes as Cancel
    [[nodiscard]] bool gone() const {
        return screen_shown(layer_) != opened_over_ || match_shown(layer_);
    }

    /// Lays the picker out for a frame and remembers the frame.
    ///
    /// @param frame the frame
    void lay_out_on(const kit::Frame& frame) {
        frame_ = frame;
        laid_out_ = true;
        relayout();
    }

    /// The picker's window on a frame.
    ///
    /// @param frame the frame
    /// @return its width and height, in points
    [[nodiscard]] virtual kit::Point window_size(const kit::Frame& frame) const = 0;

    /// Lays the picker out and counts the change.
    virtual void relayout() = 0;

    OaLayer& layer_;           ///< the layer the picker shows on
    GameScreen opened_over_{}; ///< the screen it opened over
    kit::DisplayList list_{};  ///< what it draws
    kit::Frame frame_{};       ///< the frame it was laid out for
    bool laid_out_{false};     ///< it was laid out once
};

/// The mutator picker screen.
class MutatorPickerScreen final : public PickerScreen {
  public:

    /// Makes the screen. start fills it and is called before the layer shows it.
    ///
    /// @param layer the layer it shows on
    /// @param request the setup, the set and what it hands back
    MutatorPickerScreen(OaLayer& layer, MutatorPickerRequest request)
        : PickerScreen(layer), request_(std::move(request)) {}

    /// The mutator picker a layer shows.
    ///
    /// @param layer the layer
    /// @return the picker; null when the layer shows none
    [[nodiscard]] static MutatorPickerScreen* shown_on(OaLayer& layer) {
        return static_cast<MutatorPickerScreen*>(layer.find(picker::screen_name));
    }

    /// Fills the picker from the feed and asks for a check of each On mutator
    /// that has not been checked. False when the feed gives no list.
    ///
    /// @return false when the picker cannot be filled
    bool start();

    /// Switches off the prerequisite the question names, and what needs it.
    void confirm_asked();

    /// Leaves the On list as it was.
    void cancel_asked();

    /// Drops badge pointers the rows hold, before the pictures are freed.
    void drop_badges();

    /// Empties what the picker and the list builder share.
    void empty_hold() { hold() = MutatorListHold{}; }

    [[nodiscard]] std::string_view name() const override { return picker::screen_name; }

    [[nodiscard]] kit::Point window_size(const kit::Frame& frame) const override {
        return picker::window_size(frame);
    }

    void draw(const kit::Canvas& canvas) const override {
        picker::draw_picker(canvas, list_, picker::window_size(frame_));
    }

    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        picker::PointerKind moved = picker::PointerKind::move;
        if (kind == ScreenInputKind::pointer_down)
            moved = picker::PointerKind::down;
        else if (kind == ScreenInputKind::pointer_up)
            moved = picker::PointerKind::up;
        else if (kind != ScreenInputKind::pointer_move)
            return LayerAnswer::none;
        return take(
            picker::picker_pointer(picker_, state_, list_, moved, button, at, finger_reach)
        );
    }

    LayerAnswer key(kit::Key pressed, uint32_t /*sdl_key*/) override {
        return take(picker::picker_key(picker_, state_, list_, pressed));
    }

    LayerAnswer shortcut(uint32_t /*sdl_key*/, uint16_t /*modifiers*/) override {
        const EngineServices& engine = layer_.engine();
        if (engine.action_events == nullptr)
            return LayerAnswer::pass;
        const auto* find = oa::ui::key_bindings::fired_action(
            engine.action_events(engine.context), "ui.screen-find"
        );
        if (find == nullptr)
            return LayerAnswer::pass;
        const bool typed_slash = find->chord.kind == oa::ui::key_bindings::TriggerKind::character &&
                                 find->chord.character == U'/' && find->chord.modifiers == 0;
        if (typed_slash && picker::focused_field(state_, list_))
            return LayerAnswer::pass;
        return take(picker::picker_command(picker_, state_, list_, picker::ScreenCommand::find));
    }

    LayerAnswer pad_action(oa::ui::pad_controls::Action action) override {
        using oa::ui::pad_controls::Action;
        std::optional<picker::ScreenCommand> command;
        if (action == Action::library_search)
            command = picker::ScreenCommand::find;
        else if (action == Action::back)
            command = picker::ScreenCommand::back;
        else if (action == Action::library_action)
            command = picker::ScreenCommand::flip;
        else if (action == Action::default_button)
            command = picker::ScreenCommand::use;
        else
            return LayerAnswer::pass;
        return take(picker::picker_command(picker_, state_, list_, *command));
    }

    LayerAnswer pad_stick(float notches) override {
        return take(picker::picker_stick(picker_, state_, list_, notches));
    }

    LayerAnswer wheel(kit::Point at, float notches) override {
        return take(picker::picker_wheel(picker_, state_, list_, at, notches));
    }

    LayerAnswer text(std::string_view utf8) override {
        return take(picker::picker_text(picker_, state_, list_, utf8));
    }

    [[nodiscard]] std::optional<kit::Rect> text_field() const override {
        return picker::focused_field(state_, list_);
    }

    [[nodiscard]] kit::Interaction interaction() const override { return state_.interaction; }

    LayerAnswer tick() override {
        if (gone())
            return LayerAnswer::close;
        const MutatorPickerFeed& feed = this->feed();
        std::vector<std::string> just_installed;
        bool changed = follow_downloads(just_installed);
        uint64_t generation = seen_generation_;
        if (feed.generation != nullptr)
            generation = feed.generation(feed.context);
        if (generation != seen_generation_) {
            seen_generation_ = generation;
            reload();
            changed = true;
        }
        for (const std::string& id : just_installed) {
            bool still_tracked = false;
            for (const MutatorListHold::Tracked& track : hold().tracked)
                if (track.id == id)
                    still_tracked = true;
            if (still_tracked)
                check_installed(id);
        }
        if (update_waiting())
            changed = true;
        if (!changed)
            return LayerAnswer::none;
        relayout();
        return LayerAnswer::redraw;
    }

    [[nodiscard]] uint64_t revision() const override { return revision_; }

    void close(bool /*by_key*/) override;

    /// Pushes "Get mutators" over the picker, or leaves the one already up.
    void push_get_question();

  private:

    /// How the picker is leaving. A close that is not a hand cancels.
    enum class Ending : uint8_t { cancel, hand };

    /// The feed the engine has installed now.
    ///
    /// @return the feed; one that lists nothing when the engine gives none
    [[nodiscard]] const MutatorPickerFeed& feed() const {
        static const MutatorPickerFeed none;
        const MutatorPickerFeed* installed = layer_.engine().mutator_picker_feed;
        return installed != nullptr ? *installed : none;
    }

    /// What the picker and the list builder share: the engine's, or the
    /// picker's own when the engine keeps none.
    ///
    /// @return the hold
    [[nodiscard]] MutatorListHold& hold() const {
        const EngineServices& engine = layer_.engine();
        if (engine.mutator_list_hold != nullptr) {
            if (MutatorListHold* kept = engine.mutator_list_hold(engine.context))
                return *kept;
        }
        return own_hold_;
    }

    /// Reads the feed and opens or refreshes the model.
    ///
    /// @param opening true the first time, which opens rather than refreshes
    /// @return false when the feed gives no list
    bool load_inputs(bool opening);

    /// Reads the feed again, keeping the On list.
    void reload();

    /// Asks once for each On mutator whose verdict is still unchecked.
    void ask_open_checks();

    /// Asks again for a mutator whose download has just installed.
    ///
    /// @param id the mutator's id
    void check_installed(const std::string& id);

    /// Updates tracked rows from the queue. Names a download that just installed.
    ///
    /// @param[out] installed those mutators
    /// @return true when a tracked row's download changed
    bool follow_downloads(std::vector<std::string>& installed);

    /// Asks the feed to check one On mutator again.
    ///
    /// @param id the mutator's id
    /// @return true when a check was started
    bool force_check(std::string id);

    /// Puts a checking verdict back while the feed's has not arrived.
    ///
    /// @param[in,out] inputs the inputs about to be opened or refreshed
    void reapply_checking(picker::Inputs& inputs);

    /// Shows a refused mutator's reason as a failed download.
    ///
    /// @param[in,out] inputs the inputs about to be opened or refreshed
    void apply_notes(picker::Inputs& inputs);

    /// Shows a download queued before the feed's generation moved.
    ///
    /// @param[in,out] inputs the inputs about to be opened or refreshed
    void apply_synthetics(picker::Inputs& inputs);

    /// Drops notes and tracked downloads for mutators that are now installed.
    void forget_installed();

    /// Forgets refusal notes. A new action can refuse again.
    void clear_notes();

    /// Queues the mutators a switch-on asked for.
    ///
    /// @param ids the mutators, prerequisites first
    void enqueue_ids(const std::vector<std::string>& ids);

    /// Queues one mutator and the prerequisites it still needs.
    ///
    /// @param id the mutator's id
    /// @param[in,out] seen registry and key pairs already queued for this action
    /// @return false when it was refused
    bool enqueue_one(std::string_view id, std::set<std::pair<std::string, std::string>>& seen);

    /// Switches a mutator off and shows why it was not queued.
    ///
    /// @param id the mutator's id
    /// @param reason the reason
    void refuse(std::string_view id, std::string reason);

    /// Remembers a queued package and shows it on the row at once.
    ///
    /// @param step the package
    /// @param queue_id the queue item
    void remember_queue(const StepCopy& step, uint64_t queue_id);

    /// Cancels waiting downloads for mutators that left the On list.
    void settle_left();

    /// Writes the footer's waiting line from the On mutators' downloads.
    ///
    /// @return true when the line changed
    bool update_waiting();

    /// The waiting line, or empty when nothing On is still downloading or failed.
    ///
    /// @return the line
    [[nodiscard]] std::string waiting_text() const;

    /// USE THESE: hands the set when every On mutator is installed, else asks
    /// "Get mutators" over the picker.
    ///
    /// @return close when the set was handed; redraw when the question is up
    LayerAnswer handle_use();

    /// The download "Get mutators" shows: the one arriving, else the one that stopped.
    ///
    /// @return that download
    [[nodiscard]] picker::GetProgress get_progress() const;

    /// Retries the download the question is showing.
    void retry_get();

    /// Hands the On set. The question then closes the picker.
    void hand_from_get();

    /// Tells whether every On mutator is installed.
    ///
    /// @return true when the set can be handed
    [[nodiscard]] bool ready_to_hand() const;

    /// Asks, over the picker, before a prerequisite is switched off.
    void ask_question();

    /// Carries out what one input asked, then lays the picker out again.
    ///
    /// @param result what the input asked
    /// @return what the layer should do
    LayerAnswer take(picker::ScreenResult result);

    /// Lays the picker out and counts the change.
    void relayout() override;

    /// Tells whether an id is on.
    ///
    /// @param id the mutator's id
    /// @return true when it is
    [[nodiscard]] bool is_on(std::string_view id) const;

    /// The On mutator's chosen values.
    ///
    /// @param id the mutator's id
    /// @return the values; null when it is off
    [[nodiscard]] const picker::Chosen* chosen_of(std::string_view id) const;

    /// The clash mode a mutator uses when its manifest names none.
    ///
    /// @return the mode
    [[nodiscard]] picker::Clash clash_default() const;

    MutatorPickerRequest request_;
    picker::Picker picker_{};
    picker::ScreenState state_{};
    uint64_t revision_{};
    uint64_t seen_generation_{};
    bool answered_{false};
    Ending ending_{Ending::cancel};
    std::vector<picker::Chosen> handed_set_{};
    /// On mutators asked as the picker opened, while the verdict is still unchecked.
    std::vector<std::string> pending_{};
    /// An option change asked again, until a later list brings a resolved verdict.
    std::vector<std::string> forced_{};
    /// Mutators already asked again because their download installed.
    std::vector<std::string> install_checked_{};
    /// The download the question last drew, so a tick redraws only when it moves.
    std::optional<picker::GetProgress> get_shown_{};
    /// The hold while the engine keeps none.
    mutable MutatorListHold own_hold_{};
};

bool MutatorPickerScreen::start() {
    opened_over_ = screen_shown(layer_);
    if (!load_inputs(true))
        return false;
    ask_open_checks();
    const MutatorPickerFeed& feed = this->feed();
    if (feed.generation != nullptr)
        seen_generation_ = feed.generation(feed.context);
    lay_out_on(layer_.view().frame);
    return true;
}

void MutatorPickerScreen::confirm_asked() {
    picker::confirm_turn_off(picker_);
    settle_left();
    update_waiting();
    relayout();
}

void MutatorPickerScreen::cancel_asked() {
    picker::cancel_turn_off(picker_);
    relayout();
}

void MutatorPickerScreen::drop_badges() {
    for (picker::Mutator& mutator : picker_.inputs.mutators)
        mutator.badge = nullptr;
    MutatorListHold& held = hold();
    held.badges.clear();
    held.badge_index.clear();
    held.badge_failed.clear();
}

void MutatorPickerScreen::close(bool /*by_key*/) {
    if (answered_)
        return;
    answered_ = true;
    drop_badges();
    std::function<void(std::vector<picker::Chosen>)> used = std::move(request_.used);
    std::function<void()> cancelled = std::move(request_.cancelled);
    std::vector<picker::Chosen> handed = std::move(handed_set_);
    const bool hand = ending_ == Ending::hand;
    empty_hold();
    if (hand) {
        if (used)
            used(std::move(handed));
    } else if (cancelled) {
        cancelled();
    }
}

bool MutatorPickerScreen::load_inputs(bool opening) {
    const MutatorPickerFeed& feed = this->feed();
    if (feed.inputs == nullptr)
        return false;
    if (opening)
        hold().shown_on = request_.set;
    else
        hold().shown_on = picker_.on;
    picker::Inputs inputs = feed.inputs(feed.context, request_.setup);
    inputs.setup = request_.setup;
    inputs.read_only = request_.read_only;
    inputs.last_set = request_.set;
    inputs.remembered = request_.remembered;
    inputs.text = picker_text_hooks();
    inputs.mod_name = request_.mod_name.empty()
                          ? std::string(oa::data::languages::interface_text(picker::words::no_mod))
                          : request_.mod_name;
    inputs.clash_default = clash_default();
    apply_notes(inputs);
    apply_synthetics(inputs);
    reapply_checking(inputs);
    if (opening)
        picker::open(picker_, std::move(inputs));
    else
        picker::refresh(picker_, std::move(inputs));
    forget_installed();
    return true;
}

void MutatorPickerScreen::reload() {
    load_inputs(false);
    ask_open_checks();
}

void MutatorPickerScreen::ask_open_checks() {
    const MutatorPickerFeed& feed = this->feed();
    if (feed.check == nullptr)
        return;
    hold().shown_on = picker_.on;
    const std::vector<picker::Chosen> on = picker_.on;
    for (const picker::Chosen& chosen : on) {
        picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, chosen.id);
        if (mutator == nullptr || mutator->verdict.state != library::Verdict::State::unchecked)
            continue;
        if (holds_id(pending_, chosen.id))
            continue;
        if (!feed.check(feed.context, chosen.id, chosen))
            continue;
        mutator->verdict.state = library::Verdict::State::checking;
        pending_.push_back(chosen.id);
    }
}

void MutatorPickerScreen::check_installed(const std::string& id) {
    if (holds_id(install_checked_, id))
        return;
    if (force_check(id))
        install_checked_.push_back(id);
}

bool MutatorPickerScreen::follow_downloads(std::vector<std::string>& installed) {
    MutatorListHold& held = hold();
    if (held.tracked.empty())
        return false;
    const std::vector<content::DownloadView> downloads = downloads_of(layer_);
    bool changed = false;
    for (MutatorListHold::Tracked& track : held.tracked) {
        const content::DownloadView* found = nullptr;
        for (const content::DownloadView& item : downloads)
            if (item.item == track.queue_id)
                found = &item;
        if (found == nullptr)
            continue;
        const std::optional<library::QueueItem::Phase> phase = content::phase_of(found->state);
        picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, track.id);
        if (!phase) {
            if (mutator != nullptr && mutator->queued &&
                mutator->queued->phase == library::QueueItem::Phase::waiting) {
                mutator->queued.reset();
                changed = true;
            }
            continue;
        }
        const bool became_installed = *phase == library::QueueItem::Phase::installed &&
                                      track.phase != library::QueueItem::Phase::installed;
        if (track.phase != *phase) {
            track.phase = *phase;
            changed = true;
        }
        track.synthetic = false;
        if (became_installed)
            installed.push_back(track.id);
        if (mutator == nullptr)
            continue;
        if (*phase == library::QueueItem::Phase::installed) {
            if (mutator->queued) {
                mutator->queued.reset();
                changed = true;
            }
            continue;
        }
        if (!mutator->queued) {
            library::QueueItem made;
            made.registry = found->target.registry;
            made.kind = library::Kind::mutator;
            made.key = found->target.key;
            made.name = mutator->name.empty() ? mutator->id : mutator->name;
            made.phase = *phase;
            made.done_bytes = found->done;
            made.total_bytes = found->target.size;
            mutator->queued = std::move(made);
            changed = true;
            continue;
        }
        library::QueueItem& queued = *mutator->queued;
        if (queued.phase == *phase && queued.done_bytes == found->done &&
            queued.total_bytes == found->target.size)
            continue;
        queued.phase = *phase;
        queued.done_bytes = found->done;
        queued.total_bytes = found->target.size;
        queued.registry = found->target.registry;
        if (*phase == library::QueueItem::Phase::failed) {
            if (!found->detail.empty())
                queued.problem = found->detail;
            else
                queued.problem = content::failure_text(found->failure);
        }
        changed = true;
    }
    return changed;
}

bool MutatorPickerScreen::force_check(std::string id) {
    const MutatorPickerFeed& feed = this->feed();
    if (feed.check == nullptr)
        return false;
    const picker::Chosen* chosen = chosen_of(id);
    if (chosen == nullptr)
        return false;
    const picker::Chosen copy = *chosen;
    hold().shown_on = picker_.on;
    if (!feed.check(feed.context, copy.id, copy))
        return false;
    if (!holds_id(forced_, id))
        forced_.push_back(std::move(id));
    if (picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, copy.id))
        mutator->verdict.state = library::Verdict::State::checking;
    return true;
}

void MutatorPickerScreen::reapply_checking(picker::Inputs& inputs) {
    if (feed().check == nullptr) {
        pending_.clear();
        forced_.clear();
        install_checked_.clear();
        return;
    }
    for (picker::Mutator& mutator : inputs.mutators) {
        const bool forced = holds_id(forced_, mutator.id);
        const bool pending = holds_id(pending_, mutator.id);
        if (mutator.verdict.state != library::Verdict::State::unchecked) {
            if (forced)
                erase_id(forced_, mutator.id);
            if (pending)
                erase_id(pending_, mutator.id);
            continue;
        }
        if (forced || pending)
            mutator.verdict.state = library::Verdict::State::checking;
    }
}

void MutatorPickerScreen::apply_notes(picker::Inputs& inputs) {
    MutatorListHold& held = hold();
    for (picker::Mutator& mutator : inputs.mutators) {
        const auto found = held.notes.find(mutator.id);
        if (found == held.notes.end())
            continue;
        if (mutator.installed || mutator.queued) {
            held.notes.erase(found);
            continue;
        }
        library::QueueItem failed;
        failed.registry = mutator.listing.registry;
        failed.kind = library::Kind::mutator;
        failed.key = mutator.id;
        failed.name = mutator.name.empty() ? mutator.id : mutator.name;
        failed.phase = library::QueueItem::Phase::failed;
        failed.problem = found->second;
        mutator.queued = std::move(failed);
    }
}

void MutatorPickerScreen::apply_synthetics(picker::Inputs& inputs) {
    for (MutatorListHold::Tracked& track : hold().tracked) {
        if (!track.synthetic)
            continue;
        picker::Mutator* mutator = find_mutator(inputs.mutators, track.id);
        if (mutator == nullptr)
            continue;
        if (mutator->installed || mutator->queued) {
            track.synthetic = false;
            continue;
        }
        library::QueueItem waiting;
        waiting.registry = track.registry;
        waiting.kind = library::Kind::mutator;
        waiting.key = track.key;
        waiting.name = mutator->name.empty() ? mutator->id : mutator->name;
        waiting.phase = library::QueueItem::Phase::waiting;
        mutator->queued = std::move(waiting);
    }
}

void MutatorPickerScreen::forget_installed() {
    MutatorListHold& held = hold();
    std::erase_if(held.notes, [&](const std::pair<const std::string, std::string>& note) {
        const picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, note.first);
        return mutator != nullptr && mutator->installed;
    });
    std::vector<std::string> installed_ids;
    std::erase_if(held.tracked, [&](const MutatorListHold::Tracked& track) {
        const picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, track.id);
        if (mutator == nullptr || !mutator->installed)
            return false;
        installed_ids.push_back(track.id);
        return true;
    });
    for (const std::string& id : installed_ids)
        check_installed(id);
}

void MutatorPickerScreen::clear_notes() {
    MutatorListHold& held = hold();
    for (picker::Mutator& mutator : picker_.inputs.mutators) {
        if (!held.notes.contains(mutator.id))
            continue;
        if (mutator.queued && mutator.queued->phase == library::QueueItem::Phase::failed)
            mutator.queued.reset();
    }
    held.notes.clear();
}

void MutatorPickerScreen::enqueue_ids(const std::vector<std::string>& ids) {
    std::set<std::pair<std::string, std::string>> seen;
    for (const MutatorListHold::Tracked& track : hold().tracked)
        if (track.phase != library::QueueItem::Phase::failed &&
            track.phase != library::QueueItem::Phase::installed)
            seen.emplace(track.registry, track.key);
    for (const std::string& id : ids) {
        if (!is_on(id))
            continue;
        enqueue_one(id, seen);
    }
    settle_left();
}

bool MutatorPickerScreen::enqueue_one(
    std::string_view id, std::set<std::pair<std::string, std::string>>& seen
) {
    const picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, id);
    if (mutator == nullptr || mutator->installed)
        return true;
    const std::string listing_registry = mutator->listing.registry;
    const std::string listing_key = mutator->listing.key;
    const std::string listing_name = mutator->name.empty() ? std::string(id) : mutator->name;
    const library::EntryId listing = mutator->listing;

    std::vector<StepCopy> steps;
    std::string blocked;
    if (const MutatorListHold& held = hold(); held.library) {
        const library::Library& catalogue = *held.library;
        const library::Entry* entry = nullptr;
        if (!listing.key.empty())
            entry = library::find_entry(catalogue, listing);
        if (entry == nullptr) {
            for (const library::Entry& candidate : catalogue.entries)
                if (candidate.id.kind == library::Kind::mutator && candidate.id.key == id &&
                    candidate.listing != nullptr) {
                    entry = &candidate;
                    break;
                }
        }
        if (entry != nullptr) {
            const library::GetPlan plan = library::get_plan(catalogue, *entry);
            blocked = plan.blocked;
            if (blocked.empty()) {
                steps.reserve(plan.steps.size());
                for (const library::GetStep& step : plan.steps)
                    steps.push_back(StepCopy{step.id.registry, step.id.key, step.name});
            }
        }
    }
    if (!blocked.empty()) {
        refuse(id, blocked);
        return false;
    }
    if (steps.empty() && !listing_registry.empty() && !listing_key.empty())
        steps.push_back(StepCopy{listing_registry, listing_key, listing_name});
    if (steps.empty()) {
        refuse(id, std::string(kCouldNotQueue));
        return false;
    }
    for (const StepCopy& step : steps) {
        if (!is_on(id))
            return false;
        if (seen.contains(std::pair<std::string, std::string>{step.registry, step.key}))
            continue;
        if (const picker::Mutator* row = find_mutator(picker_.inputs.mutators, step.key);
            row != nullptr && row->installed)
            continue;
        std::string why;
        const MutatorPickerFeed& feed = this->feed();
        std::optional<uint64_t> queued;
        if (feed.enqueue != nullptr)
            queued = feed.enqueue(feed.context, step.registry, step.key, &why);
        if (!queued) {
            // The queue refuses a package it is already fetching, such as one
            // the Library queued. A row that shows that download is on its way.
            if (const picker::Mutator* row = find_mutator(picker_.inputs.mutators, step.key);
                row != nullptr && row->queued &&
                row->queued->phase != library::QueueItem::Phase::failed &&
                row->queued->phase != library::QueueItem::Phase::installed)
                continue;
            if (why.empty())
                why = std::string(kCouldNotQueue);
            refuse(id, std::move(why));
            return false;
        }
        seen.emplace(step.registry, step.key);
        remember_queue(step, *queued);
    }
    return true;
}

void MutatorPickerScreen::refuse(std::string_view id, std::string reason) {
    hold().notes[std::string(id)] = reason;
    const std::optional<picker::TurnOff> asked = picker::switch_off(picker_, id);
    if (asked)
        picker::confirm_turn_off(picker_);
    if (picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, id)) {
        if (!mutator->installed) {
            library::QueueItem failed;
            failed.kind = library::Kind::mutator;
            failed.key = std::string(id);
            failed.name = mutator->name.empty() ? std::string(id) : mutator->name;
            failed.phase = library::QueueItem::Phase::failed;
            failed.problem = std::move(reason);
            mutator->queued = std::move(failed);
        }
    }
}

void MutatorPickerScreen::remember_queue(const StepCopy& step, uint64_t queue_id) {
    MutatorListHold::Tracked track;
    track.id = step.key;
    track.registry = step.registry;
    track.key = step.key;
    track.queue_id = queue_id;
    track.synthetic = true;
    track.phase = library::QueueItem::Phase::waiting;
    hold().tracked.push_back(std::move(track));
    if (picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, step.key)) {
        if (mutator->installed || mutator->queued)
            return;
        library::QueueItem waiting;
        waiting.registry = step.registry;
        waiting.kind = library::Kind::mutator;
        waiting.key = step.key;
        waiting.name = !step.name.empty() ? step.name : mutator->name;
        waiting.phase = library::QueueItem::Phase::waiting;
        mutator->queued = std::move(waiting);
    }
}

void MutatorPickerScreen::settle_left() {
    MutatorListHold& held = hold();
    const MutatorPickerFeed& feed = this->feed();
    std::vector<MutatorListHold::Tracked> kept;
    kept.reserve(held.tracked.size());
    for (MutatorListHold::Tracked& track : held.tracked) {
        if (is_on(track.id)) {
            kept.push_back(std::move(track));
            continue;
        }
        const bool waiting = track.phase == library::QueueItem::Phase::waiting || track.synthetic;
        if (waiting && feed.cancel != nullptr)
            feed.cancel(feed.context, track.registry, track.key);
        if (waiting) {
            if (picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, track.id);
                mutator != nullptr && track.synthetic)
                mutator->queued.reset();
            continue;
        }
        kept.push_back(std::move(track));
    }
    held.tracked = std::move(kept);
}

bool MutatorPickerScreen::update_waiting() {
    std::string next = waiting_text();
    if (next == state_.waiting)
        return false;
    state_.waiting = std::move(next);
    return true;
}

std::string MutatorPickerScreen::waiting_text() const {
    const library::TextHooks text = picker_text_hooks();
    const picker::Mutator* failed = nullptr;
    for (const picker::Chosen& chosen : picker_.on) {
        const picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, chosen.id);
        if (mutator == nullptr || mutator->installed || !mutator->queued)
            continue;
        const library::QueueItem& item = *mutator->queued;
        if (item.phase == library::QueueItem::Phase::failed) {
            if (failed == nullptr)
                failed = mutator;
            continue;
        }
        if (item.phase == library::QueueItem::Phase::installed)
            continue;
        const std::string name = mutator->name.empty() ? mutator->id : mutator->name;
        uint64_t percent = 0;
        if (item.total_bytes != 0) {
            percent = (item.done_bytes / item.total_bytes) * 100;
            percent += (item.done_bytes % item.total_bytes) * 100 / item.total_bytes;
        }
        if (percent > 100)
            percent = 100;
        const std::string number = std::to_string(percent);
        return library::filled(
            text, picker::words::waiting_getting, {{"name", name}, {"percent", number}}
        );
    }
    if (failed == nullptr)
        return {};
    const std::string name = failed->name.empty() ? failed->id : failed->name;
    const std::string problem = failed->queued ? failed->queued->problem : std::string{};
    return library::filled(
        text, picker::words::waiting_failed, {{"name", name}, {"problem", problem}}
    );
}

LayerAnswer MutatorPickerScreen::handle_use() {
    if (!picker::use_these_enabled(picker_))
        return LayerAnswer::none;
    std::vector<std::string> missing;
    for (const picker::Chosen& chosen : picker_.on) {
        const picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, chosen.id);
        if (mutator != nullptr && mutator->installed)
            continue;
        if (mutator == nullptr || !mutator->queued)
            missing.push_back(chosen.id);
    }
    bool any_missing = false;
    for (const picker::Chosen& chosen : picker_.on) {
        const picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, chosen.id);
        if (mutator == nullptr || !mutator->installed)
            any_missing = true;
    }
    if (any_missing) {
        if (!missing.empty())
            enqueue_ids(missing);
        ask_open_checks();
        update_waiting();
        push_get_question();
        relayout();
        return LayerAnswer::redraw;
    }
    handed_set_ = picker::result(picker_);
    ending_ = Ending::hand;
    return LayerAnswer::close;
}

picker::GetProgress MutatorPickerScreen::get_progress() const {
    const std::vector<content::DownloadView> downloads = downloads_of(layer_);

    struct Pending {
        std::string name{};
        int32_t progress{};
        std::string problem{};
        bool failed{};
        bool active{};
    };

    std::vector<Pending> pending;
    for (const picker::Chosen& chosen : picker_.on) {
        const picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, chosen.id);
        if (mutator != nullptr && mutator->installed)
            continue;
        Pending item;
        item.name = mutator == nullptr || mutator->name.empty() ? chosen.id : mutator->name;
        if (mutator != nullptr && mutator->queued) {
            const library::QueueItem& queued = *mutator->queued;
            if (queued.phase == library::QueueItem::Phase::failed) {
                item.failed = true;
                item.problem = queued.problem;
                for (const MutatorListHold::Tracked& track : hold().tracked) {
                    if (track.id != chosen.id)
                        continue;
                    for (const content::DownloadView& view : downloads) {
                        if (view.item != track.queue_id)
                            continue;
                        const std::string told =
                            content::failure_message(view, oa::data::languages::interface_text);
                        if (!told.empty())
                            item.problem = told;
                    }
                }
            } else if (queued.phase != library::QueueItem::Phase::installed) {
                item.active = true;
                item.progress = thousandths_of(queued.done_bytes, queued.total_bytes);
            }
        } else {
            item.active = true;
        }
        pending.push_back(std::move(item));
    }
    picker::GetProgress progress;
    progress.total = pending.size();
    std::size_t shown = 0;
    bool found = false;
    for (std::size_t index = 0; index < pending.size(); ++index) {
        if (pending[index].active && !pending[index].failed) {
            shown = index;
            found = true;
            break;
        }
    }
    if (!found) {
        for (std::size_t index = 0; index < pending.size(); ++index) {
            if (pending[index].failed) {
                shown = index;
                found = true;
                break;
            }
        }
    }
    if (!pending.empty()) {
        progress.index = shown + 1;
        progress.name = pending[shown].name;
        progress.progress = pending[shown].progress;
        progress.problem = pending[shown].problem;
    }
    return progress;
}

bool MutatorPickerScreen::ready_to_hand() const {
    if (picker_.on.empty())
        return false;
    for (const picker::Chosen& chosen : picker_.on) {
        const picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, chosen.id);
        if (mutator == nullptr || !mutator->installed)
            return false;
    }
    return true;
}

void MutatorPickerScreen::hand_from_get() {
    handed_set_ = picker::result(picker_);
    ending_ = Ending::hand;
}

void MutatorPickerScreen::retry_get() {
    const MutatorPickerFeed& feed = this->feed();
    for (const picker::Chosen& chosen : picker_.on) {
        const picker::Mutator* mutator = find_mutator(picker_.inputs.mutators, chosen.id);
        if (mutator == nullptr || !mutator->queued)
            continue;
        if (mutator->queued->phase != library::QueueItem::Phase::failed)
            continue;
        const std::string registry = mutator->queued->registry;
        const std::string key = mutator->queued->key.empty() ? mutator->id : mutator->queued->key;
        if (feed.retry != nullptr)
            feed.retry(feed.context, registry, key);
        return;
    }
}

void MutatorPickerScreen::push_get_question() {
    if (layer_.find(kit::question_word) != nullptr)
        return;
    const GameScreen over = opened_over_;
    OaLayer* layer = &layer_;
    QuestionScreen::Host host;
    host.answer = [layer](int32_t button) {
        MutatorPickerScreen* screen = shown_on(*layer);
        if (screen == nullptr)
            return true;
        if (button == 1) {
            screen->retry_get();
            return false;
        }
        return true;
    };
    host.tick = [layer, over]() {
        if (match_shown(*layer))
            return true;
        if (screen_shown(*layer) != over)
            return true;
        MutatorPickerScreen* screen = shown_on(*layer);
        if (screen == nullptr)
            return true;
        if (screen->ready_to_hand()) {
            screen->hand_from_get();
            layer->close(screen);
            return true;
        }
        if (LayerScreen* asked = layer->find(kit::question_word)) {
            const picker::GetProgress progress = screen->get_progress();
            if (screen->get_shown_ && same_progress(*screen->get_shown_, progress))
                return false;
            screen->get_shown_ = progress;
            auto* question = static_cast<QuestionScreen*>(asked);
            question->question() = picker::get_mutators_question(progress, picker_text_hooks());
            question->changed();
        }
        return false;
    };
    get_shown_ = get_progress();
    layer_.push(
        std::make_unique<QuestionScreen>(
            layer_,
            over,
            picker::get_mutators_question(*get_shown_, picker_text_hooks()),
            std::move(host)
        )
    );
}

void MutatorPickerScreen::ask_question() {
    const kit::Question question = picker::turn_off_question(picker_);
    if (question.buttons.empty())
        return;
    const GameScreen over = opened_over_;
    OaLayer* layer = &layer_;
    QuestionScreen::Host host;
    host.answer = [layer](int32_t button) {
        MutatorPickerScreen* screen = shown_on(*layer);
        if (screen == nullptr)
            return true;
        if (button == 1)
            screen->confirm_asked();
        else
            screen->cancel_asked();
        return true;
    };
    host.tick = [layer, over]() {
        if (shown_on(*layer) == nullptr)
            return true;
        return screen_shown(*layer) != over || match_shown(*layer);
    };
    layer_.push(std::make_unique<QuestionScreen>(layer_, over, question, std::move(host)));
}

LayerAnswer MutatorPickerScreen::take(picker::ScreenResult result) {
    if (result.action != picker::PickerAction::none)
        clear_notes();
    switch (result.action) {
    case picker::PickerAction::cancel:
        layer_.play_sound(oa::app::LayerSound::cancel);
        ending_ = Ending::cancel;
        return LayerAnswer::close;
    case picker::PickerAction::use:
        layer_.play_sound(oa::app::LayerSound::accept);
        return handle_use();
    case picker::PickerAction::ask_turn_off:
        ask_question();
        break;
    case picker::PickerAction::get:
        enqueue_ids(result.ids);
        break;
    case picker::PickerAction::check:
        if (!result.ids.empty())
            force_check(result.ids.front());
        break;
    case picker::PickerAction::none:
        break;
    }
    if (result.action != picker::PickerAction::none || result.redraw) {
        settle_left();
        ask_open_checks();
        update_waiting();
        relayout();
        return LayerAnswer::redraw;
    }
    return LayerAnswer::none;
}

void MutatorPickerScreen::relayout() {
    ++revision_;
    const kit::Fonts* fonts = layer_.screen_fonts();
    if (fonts == nullptr) {
        list_ = {};
        return;
    }
    const auto layout = [&] { return picker::picker_layout(picker_, state_, frame_, *fonts); };
    list_ = layout();
    place_opening_focus(layer_, state_.interaction, list_, layout);
}

bool MutatorPickerScreen::is_on(std::string_view id) const {
    return chosen_of(id) != nullptr;
}

const picker::Chosen* MutatorPickerScreen::chosen_of(std::string_view id) const {
    for (const picker::Chosen& chosen : picker_.on)
        if (chosen.id == id)
            return &chosen;
    return nullptr;
}

picker::Clash MutatorPickerScreen::clash_default() const {
    const EngineServices& engine = layer_.engine();
    const std::map<std::string, std::string>* preferences =
        engine.preferences != nullptr ? engine.preferences(engine.context) : nullptr;
    if (preferences == nullptr)
        return picker::Clash::replace;
    const auto found = preferences->find(std::string(kClashPreference));
    if (found == preferences->end())
        return picker::Clash::replace;
    const std::optional<oa::formats::oamut::ClashMode> mode =
        oa::formats::oamut::parse_clash_mode(found->second);
    if (mode == oa::formats::oamut::ClashMode::add)
        return picker::Clash::add;
    return picker::Clash::replace;
}

/// The brain picker screen.
class BrainPickerScreen final : public PickerScreen {
  public:

    /// Makes the screen. start fills it and is called before the layer shows it.
    ///
    /// @param layer the layer it shows on
    /// @param request the seat, the choice and what it hands back
    BrainPickerScreen(OaLayer& layer, BrainPickerRequest request)
        : PickerScreen(layer), request_(std::move(request)) {}

    /// Fills the picker from the feed. False when the feed gives no list.
    ///
    /// @return false when the picker cannot be filled
    bool start();

    /// Drops badge pointers the rows hold, before the pictures are freed.
    void drop_badges();

    /// Empties the pictures the engine's list builder kept for the rows.
    void empty_hold() {
        const EngineServices& engine = layer_.engine();
        if (engine.brain_list_hold == nullptr)
            return;
        if (BrainListHold* kept = engine.brain_list_hold(engine.context))
            kept->badges.clear();
    }

    [[nodiscard]] std::string_view name() const override {
        return menu_ ? seat_menu_name : brains::screen_name;
    }

    [[nodiscard]] bool backdrop() const override { return !menu_; }

    [[nodiscard]] LayerPlacement placement(const LayerView& view) const override {
        auto placed = PickerScreen::placement(view);
        if (!menu_ || !placed.shown.width)
            return placed;
        const auto button =
            kit::to_canvas(frame_to_points(view, request_.menu_button), view.scale_percent);
        const auto& room = view.room;
        auto& box = placed.shown;
        const int32_t bottom = room.y + room.height;
        box.x = std::max(room.x, std::min(button.x, room.x + room.width - box.width));
        box.y = button.y + button.height;
        if (box.y + box.height > bottom)
            box.y = std::max(room.y, button.y - box.height);
        return placed;
    }

    [[nodiscard]] kit::Point window_size(const kit::Frame& frame) const override {
        if (menu_) {
            constexpr int32_t width = 340;
            const int32_t height = kit::metrics_in(frame).control_height;
            const auto rows = static_cast<int32_t>(menu_->rows.size());
            return {
                std::min(width, frame.area.width),
                std::min(rows, frame.area.height / height) * height
            };
        }
        return brains::window_size(frame);
    }

    void draw(const kit::Canvas& canvas) const override {
        if (menu_) {
            const auto size = window_size(frame_);
            kit::fill_rect(canvas, {0, 0, size.x, size.y}, kit::colour::list);
            kit::paint(canvas, list_);
        } else {
            brains::draw_picker(canvas, list_, brains::window_size(frame_));
        }
    }

    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        if (menu_)
            return menu_pointer(kind, button, at, finger_reach);
        brains::PointerKind moved = brains::PointerKind::move;
        if (kind == ScreenInputKind::pointer_down)
            moved = brains::PointerKind::down;
        else if (kind == ScreenInputKind::pointer_up)
            moved = brains::PointerKind::up;
        else if (kind != ScreenInputKind::pointer_move)
            return LayerAnswer::none;
        return take(
            brains::picker_pointer(picker_, state_, list_, moved, button, at, finger_reach)
        );
    }

    LayerAnswer key(kit::Key pressed, uint32_t /*sdl_key*/) override {
        if (menu_) {
            if (pressed == kit::Key::tab || pressed == kit::Key::back_tab)
                pressed = pressed == kit::Key::tab ? kit::Key::down : kit::Key::up;
            return apply_menu(brains::brain_menu_key(*menu_, pressed));
        }
        return take(brains::picker_key(picker_, state_, list_, pressed));
    }

    LayerAnswer shortcut(uint32_t /*sdl_key*/, uint16_t /*modifiers*/) override {
        return LayerAnswer::pass;
    }

    LayerAnswer pad_action(oa::ui::pad_controls::Action action) override {
        using oa::ui::pad_controls::Action;
        if (menu_) {
            if (action == Action::back)
                return key(kit::Key::escape, 0);
            if (action == Action::default_button)
                return key(kit::Key::enter, 0);
            if (const auto pressed = focus_key(action))
                return key(*pressed, 0);
            return LayerAnswer::none;
        }
        if (action == Action::back)
            return take(
                brains::picker_command(picker_, state_, list_, brains::ScreenCommand::back)
            );
        if (action == Action::default_button)
            return take(brains::picker_command(picker_, state_, list_, brains::ScreenCommand::use));
        if (const std::optional<kit::Key> pressed = focus_key(action))
            return take(brains::picker_key(picker_, state_, list_, *pressed));
        return LayerAnswer::pass;
    }

    LayerAnswer pad_stick(float notches) override {
        if (menu_)
            return wheel({}, notches);
        return take(brains::picker_stick(picker_, state_, list_, notches));
    }

    LayerAnswer wheel(kit::Point at, float notches) override {
        if (menu_ && notches == 0)
            return LayerAnswer::none;
        if (menu_)
            return key(notches > 0 ? kit::Key::up : kit::Key::down, 0);
        return take(brains::picker_wheel(picker_, state_, list_, at, notches));
    }

    [[nodiscard]] kit::Interaction interaction() const override { return state_.interaction; }

    LayerAnswer tick() override {
        // A match, or the screen underneath going away, closes as Cancel.
        if (gone())
            return LayerAnswer::close;
        const BrainPickerFeed& feed = this->feed();
        uint64_t generation = seen_generation_;
        if (feed.generation != nullptr)
            generation = feed.generation(feed.context);
        if (generation == seen_generation_)
            return LayerAnswer::none;
        seen_generation_ = generation;
        if (!load(false)) {
            ending_ = Ending::cancel;
            return LayerAnswer::close;
        }
        relayout();
        return LayerAnswer::redraw;
    }

    [[nodiscard]] uint64_t revision() const override { return revision_; }

    void close(bool by_key) override;

  private:

    /// How the picker is leaving. A close that is not a hand cancels.
    enum class Ending : uint8_t { cancel, hand, library };

    /// Places the short list and its level buttons in the visible rows.
    void lay_out_menu(const kit::Fonts& fonts);

    /// Gives a press to a row or to a level arrow.
    LayerAnswer menu_pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t reach);

    /// Applies a menu answer to this seat, or opens its options or the Library.
    LayerAnswer apply_menu(const brains::BrainMenuAnswer& answer);

    std::optional<brains::BrainMenu> menu_{};
    int32_t first_row_{}; ///< first row visible on a long list

    /// The feed the engine has installed now.
    ///
    /// @return the feed; one that lists nothing when the engine gives none
    [[nodiscard]] const BrainPickerFeed& feed() const {
        static const BrainPickerFeed none;
        const BrainPickerFeed* installed = layer_.engine().brain_picker_feed;
        return installed != nullptr ? *installed : none;
    }

    /// Reads the feed and opens the model on the choice to keep.
    ///
    /// @param opening true the first time, which opens on the request's choice
    /// @return false when the feed gives no list
    bool load(bool opening);

    /// Tells whether a choice may be handed to the caller.
    ///
    /// Refuses an unfit brain, a brain that is not listed, a level it lacks
    /// and an option value it refuses. The built-in player takes easy,
    /// medium or hard and no options.
    ///
    /// @param choice the choice
    /// @return true when USE THIS may hand it
    [[nodiscard]] bool choice_allowed(const brains::Choice& choice) const;

    /// USE THIS. An unfit choice closes as Cancel and is not handed.
    ///
    /// @return close
    LayerAnswer hand();

    /// Carries out what one input asked, then lays the picker out again.
    ///
    /// @param result what the input asked
    /// @return what the layer should do
    LayerAnswer take(brains::ScreenResult result);

    /// Lays the picker out and counts the change.
    void relayout() override;

    BrainPickerRequest request_;
    brains::Picker picker_{};
    brains::ScreenState state_{};
    uint64_t revision_{};
    uint64_t seen_generation_{};
    bool answered_{false};
    Ending ending_{Ending::cancel};
    brains::Choice handed_{};
    bool handed_every_{false};
};

bool BrainPickerScreen::start() {
    opened_over_ = screen_shown(layer_);
    if (feed().brains == nullptr)
        return false;
    if (!load(true))
        return false;
    const BrainPickerFeed& feed = this->feed();
    if (feed.generation != nullptr)
        seen_generation_ = feed.generation(feed.context);
    lay_out_on(layer_.view().frame);
    return true;
}

void BrainPickerScreen::drop_badges() {
    for (brains::Brain& brain : picker_.inputs.brains)
        brain.badge = nullptr;
}

void BrainPickerScreen::close(bool /*by_key*/) {
    if (answered_)
        return;
    answered_ = true;
    drop_badges();
    empty_hold();
    std::function<void(brains::Choice, bool)> used = std::move(request_.used);
    std::function<void()> cancelled = std::move(request_.cancelled);
    brains::Choice handed = std::move(handed_);
    const bool every = handed_every_;
    const bool hand = ending_ == Ending::hand;
    if (ending_ == Ending::library && feed().get_brains) {
        feed().get_brains(feed().context);
        const auto& engine = layer_.engine();
        if (engine.open_library)
            engine.open_library(engine.library_host, library::Tab::brains);
        return;
    }
    if (hand) {
        if (used)
            used(std::move(handed), every);
    } else if (cancelled) {
        cancelled();
    }
}

bool BrainPickerScreen::load(bool opening) {
    const BrainPickerFeed& feed = this->feed();
    if (feed.brains == nullptr)
        return false;
    // open clears every seat. A refresh keeps the player's choice of it.
    brains::Choice kept;
    bool every = false;
    if (!opening) {
        kept = brains::result(picker_);
        every = picker_.every_seat;
    }
    drop_badges();
    brains::Inputs inputs;
    inputs.brains = feed.brains(feed.context);
    inputs.setup = request_.setup;
    inputs.seat_name = request_.seat_name;
    inputs.mod_name = request_.mod_name;
    inputs.current = opening ? request_.current : std::move(kept);
    inputs.setup_difficulty = request_.setup_difficulty;
    inputs.built_in_level_fixed = request_.built_in_level_fixed;
    inputs.built_in_level_names = request_.built_in_level_names;
    inputs.offer_every_seat = request_.offer_every_seat;
    inputs.text = picker_text_hooks();
    brains::open(picker_, std::move(inputs));
    if (!opening)
        std::ignore = brains::set_every_seat(picker_, every);
    if (request_.menu_button.width > 0)
        menu_ =
            brains::seat_menu(picker_, feed.get_brains && request_.setup == seats::Setup::skirmish);
    return true;
}

bool BrainPickerScreen::choice_allowed(const brains::Choice& choice) const {
    if (choice.brain.empty()) {
        if (!choice.options.empty())
            return false;
        return choice.level == "easy" || choice.level == "medium" || choice.level == "hard";
    }
    const brains::Brain* brain = nullptr;
    for (const brains::Brain& one : picker_.inputs.brains) {
        if (!one.id.empty() && one.id == choice.brain)
            brain = &one;
    }
    if (brain == nullptr || !brain->unfit.empty())
        return false;
    bool level_ok = false;
    for (const brains::Level& one_level : brain->levels) {
        if (one_level.id == choice.level)
            level_ok = true;
    }
    if (!level_ok)
        return false;
    if (choice.options.size() != brain->options.size())
        return false;
    for (const picker::OptionSpec& spec : brain->options) {
        const std::string* found = nullptr;
        for (const auto& pair : choice.options) {
            if (pair.first != spec.id)
                continue;
            if (found != nullptr)
                return false;
            found = &pair.second;
        }
        if (found == nullptr || !value_allowed(spec, *found))
            return false;
    }
    return true;
}

LayerAnswer BrainPickerScreen::hand() {
    const brains::Choice choice = brains::result(picker_);
    if (!choice_allowed(choice)) {
        ending_ = Ending::cancel;
        return LayerAnswer::close;
    }
    handed_ = choice;
    handed_every_ = picker_.every_seat;
    ending_ = Ending::hand;
    return LayerAnswer::close;
}

LayerAnswer BrainPickerScreen::take(brains::ScreenResult result) {
    switch (result.action) {
    case brains::PickerAction::cancel:
        layer_.play_sound(oa::app::LayerSound::cancel);
        ending_ = Ending::cancel;
        return LayerAnswer::close;
    case brains::PickerAction::use:
        layer_.play_sound(oa::app::LayerSound::accept);
        return hand();
    case brains::PickerAction::none:
        break;
    }
    if (result.redraw) {
        relayout();
        return LayerAnswer::redraw;
    }
    return LayerAnswer::none;
}

void BrainPickerScreen::lay_out_menu(const kit::Fonts& fonts) {
    list_ = {};
    const auto size = window_size(frame_);
    const int32_t height = kit::metrics_in(frame_).control_height;
    const int32_t visible = size.y / height;
    const auto count = static_cast<int32_t>(menu_->rows.size());
    if (!visible)
        return;
    const auto selected = std::max(0, menu_->selected);
    first_row_ = std::clamp(
        first_row_, std::max(0, selected - visible + 1), std::min(selected, count - visible)
    );
    auto& state = state_.interaction;
    state.focused = selected + 1;
    const auto add = [&](kit::Rect rect, kit::ControlId id, kit::Control control) {
        kit::ButtonLook look;
        look.enabled = control.enabled;
        look.font = kit::FontRole::regular;
        look.caption = kit::cut_to_width(fonts, look.font, control.text, rect.width - 8);
        look.hovered = state.hovered == id || state.focused == id;
        look.held = state.pressed == id && state.hovered == id;
        if (control.checked)
            look.style = kit::ButtonStyle::accent;
        if (control.name.empty())
            look.style = kit::ButtonStyle::inset;
        kit::add_button(list_, rect, look, id, control.name);
        control.id = id;
        control.rect = rect;
        list_.controls.back() = std::move(control);
    };
    for (int32_t line = 0; line < visible; ++line) {
        const auto index = first_row_ + line;
        const auto& row = menu_->rows[static_cast<std::size_t>(index)];
        kit::Rect rect{0, line * height, size.x, height};
        if (row.current && row.level_ids.size() > 1) {
            rect.width -= 2 * height;
            kit::Control arrow;
            arrow.kind = kit::ControlKind::button;
            arrow.name = "brain-menu.level.previous";
            arrow.text = "<";
            add({rect.width, rect.y, height, height}, count + 1, arrow);
            arrow.name = "brain-menu.level.next";
            arrow.text = ">";
            add({rect.width + height, rect.y, height, height}, count + 2, arrow);
        }
        add(rect, index + 1, brains::menu_control(*menu_, row));
    }
}

LayerAnswer BrainPickerScreen::menu_pointer(
    ScreenInputKind kind, uint8_t button, kit::Point at, int32_t reach
) {
    auto& state = state_.interaction;
    kit::PointerOutcome outcome;
    if (kind == ScreenInputKind::pointer_move)
        outcome = kit::pointer_move(state, list_, at);
    else if (kind == ScreenInputKind::pointer_down && button == 1) {
        outcome = reach > 0 ? kit::finger_down(state, list_, at, reach)
                            : kit::pointer_down(state, list_, at);
        const auto size = window_size(frame_);
        if (outcome.control == kit::no_control && !kit::contains({0, 0, size.x, size.y}, at))
            return apply_menu({.kind = brains::BrainMenuAnswer::Kind::close});
    } else if (kind == ScreenInputKind::pointer_up && button == 1)
        outcome = kit::pointer_up(state, list_, at);
    if (outcome.result == kit::PointerResult::none)
        return LayerAnswer::none;
    if (outcome.result == kit::PointerResult::activated) {
        const auto count = static_cast<int32_t>(menu_->rows.size());
        if (outcome.control <= count)
            return apply_menu(brains::press_row(*menu_, outcome.control - 1));
        for (const auto& row : menu_->rows)
            if (row.current)
                return apply_menu(brains::step_level(*menu_, row, outcome.control == count + 2));
    }
    relayout();
    return LayerAnswer::redraw;
}

LayerAnswer BrainPickerScreen::apply_menu(const brains::BrainMenuAnswer& answer) {
    using Kind = brains::BrainMenuAnswer::Kind;
    std::ignore = brains::set_every_seat(picker_, menu_->every);
    switch (answer.kind) {
    case Kind::close:
        layer_.play_sound(oa::app::LayerSound::cancel);
        return LayerAnswer::close;
    case Kind::get_brains:
        layer_.play_sound(oa::app::LayerSound::accept);
        ending_ = Ending::library;
        return LayerAnswer::close;
    case Kind::options:
        menu_.reset();
        layer_.play_sound(oa::app::LayerSound::open);
        request_.menu_button = {};
        state_ = {};
        break;
    case Kind::choose:
        std::ignore = brains::select(picker_, answer.choice.brain);
        layer_.play_sound(oa::app::LayerSound::accept);
        return hand();
    case Kind::level:
        std::ignore = brains::set_level(picker_, answer.choice.level);
        menu_ = brains::seat_menu(
            picker_, feed().get_brains && request_.setup == seats::Setup::skirmish
        );
        [[fallthrough]];
    case Kind::every: {
        const auto choice = brains::result(picker_);
        if (request_.used && choice_allowed(choice))
            request_.used(choice, answer.every);
        break;
    }
    case Kind::none:
        break;
    }
    relayout();
    return LayerAnswer::redraw;
}

void BrainPickerScreen::relayout() {
    ++revision_;
    const kit::Fonts* fonts = layer_.screen_fonts();
    if (fonts == nullptr) {
        list_ = {};
        return;
    }
    if (menu_) {
        lay_out_menu(*fonts);
        return;
    }
    const auto layout = [&] { return brains::picker_layout(picker_, state_, frame_, *fonts); };
    list_ = layout();
    place_opening_focus(layer_, state_.interaction, list_, layout);
}

/// One button of the setup shown.
struct SetupButton {
    kit::Rect place{};     ///< where it stands, in the front end's picture's pixels
    std::string control{}; ///< the control's name, for automation
    std::string caption{}; ///< its words
    bool offer{};          ///< the setup's download or status
    bool label{};
    std::optional<int32_t> progress{};
    bool brain{};     ///< a seat's brain button; otherwise the Mutators button
    bool drawn{};     ///< the game draws it
    SetupSeat seat{}; ///< the seat a brain button is for

    /// Tells whether two buttons draw and answer alike.
    ///
    /// @param other the other button
    /// @return true when they do
    [[nodiscard]] bool same_as(const SetupButton& other) const {
        return place.x == other.place.x && place.y == other.place.y &&
               place.width == other.place.width && place.height == other.place.height &&
               control == other.control && caption == other.caption && brain == other.brain &&
               drawn == other.drawn && seat.slot == other.seat.slot && offer == other.offer &&
               label == other.label && progress == other.progress;
    }
};

/// The brain setup a mutator setup is.
///
/// @param kind the setup, as the mutator picker names it
/// @return the setup, as a seat record names it
seats::Setup brain_setup(picker::Setup kind) {
    switch (kind) {
    case picker::Setup::multiplayer:
        return seats::Setup::multiplayer;
    case picker::Setup::campaign:
        return seats::Setup::campaign;
    case picker::Setup::skirmish:
        break;
    }
    return seats::Setup::skirmish;
}

/// The mod being played, as the facts the game gives the Library name it.
///
/// @param layer the layer
/// @return the name; empty when the game plays none or tells none
std::string played_mod_name(const OaLayer& layer) {
    const GameSurface& game = layer.game();
    if (game.library_facts == nullptr)
        return {};
    oa::app::LibraryFacts facts;
    game.library_facts(game.context, facts);
    return facts.played.name;
}

/// The buttons of the setup the game shows, drawn in the kit's look over the
/// game's picture. It is not modal and covers only its buttons.
class SetupButtonsScreen final : public LayerScreen {
  public:

    /// Makes the screen with no button.
    ///
    /// @param layer the layer it shows on
    explicit SetupButtonsScreen(OaLayer& layer) : layer_(layer), view_(layer.view()) {}

    /// Takes the setup shown now and the buttons it has.
    ///
    /// @param shown the setup
    /// @param buttons its buttons, those with a place only
    void set(SetupShown shown, std::vector<SetupButton> buttons) {
        bool same = buttons.size() == buttons_.size();
        for (std::size_t index = 0; same && index < buttons.size(); ++index)
            same = buttons[index].same_as(buttons_[index]);
        if (tip_ && (shown.card_items != shown_.card_items || shown.waiting != shown_.waiting ||
                     shown.host != shown_.host))
            ++revision_;
        if (shown.focused_button != shown_.focused_button)
            ++revision_;
        shown_ = std::move(shown);
        if (same) {
            for (std::size_t index = 0; index < buttons.size(); ++index)
                buttons_[index].seat = std::move(buttons[index].seat);
            return;
        }
        buttons_ = std::move(buttons);
        interaction_ = {};
        timer_ = {};
        tip_.reset();
        ++revision_;
    }

    /// Tells which button the pointer is on (setup_button_pointed).
    ///
    /// @return the button; no name when it is on none
    [[nodiscard]] SetupPointed pointed() const {
        const auto id = interaction_.hovered;
        if (id <= kit::no_control || static_cast<std::size_t>(id) > buttons_.size())
            return {};
        return {buttons_[static_cast<std::size_t>(id) - 1].control, interaction_.pressed == id};
    }

    [[nodiscard]] std::string_view name() const override { return kButtonsScreen; }

    [[nodiscard]] LayerPlacement placement(const LayerView& placed_on) const override {
        if (placed_on.match || buttons_.empty())
            return {};
        const kit::Rect bounds = bounds_of(placed_on);
        if (bounds.width <= 0 || bounds.height <= 0)
            return {};
        const int32_t percent = std::max(placed_on.scale_percent, int32_t{100});
        const kit::Rect shown_at = kit::to_canvas(bounds, percent);
        return {
            {shown_at.x, shown_at.y, shown_at.width, shown_at.height},
            bounds.width,
            bounds.height,
            percent
        };
    }

    [[nodiscard]] bool modal() const override { return false; }

    [[nodiscard]] bool backdrop() const override { return false; }

    [[nodiscard]] bool opaque() const override { return false; }

    [[nodiscard]] bool covers_point(kit::Point at) const override {
        for (const kit::Control& control : display_list().controls)
            if (control.enabled && kit::contains(control.rect, at))
                return true;
        return false;
    }

    void lay_out(const LayerView& placed_on) override { view_ = placed_on; }

    void draw(const kit::Canvas& canvas) const override {
        if (!kit::can_draw(canvas) || canvas.fonts == nullptr)
            return;
        kit::paint(canvas, display_list());
    }

    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        const kit::DisplayList list = display_list();
        kit::PointerOutcome outcome;
        switch (kind) {
        case ScreenInputKind::pointer_move:
            outcome = kit::pointer_move(interaction_, list, at);
            break;
        case ScreenInputKind::pointer_down:
            if (button != 1)
                return LayerAnswer::pass;
            outcome = finger_reach > 0 ? kit::finger_down(interaction_, list, at, finger_reach)
                                       : kit::pointer_down(interaction_, list, at);
            if (outcome.control == kit::no_control)
                return LayerAnswer::pass;
            break;
        case ScreenInputKind::pointer_up:
            if (button != 1 || interaction_.pressed == kit::no_control)
                return LayerAnswer::pass;
            outcome = kit::pointer_up(interaction_, list, at);
            break;
        default:
            return LayerAnswer::pass;
        }
        if (outcome.result == kit::PointerResult::activated)
            open(outcome.control);
        if (outcome.result == kit::PointerResult::none)
            return kind == ScreenInputKind::pointer_move ? LayerAnswer::pass : LayerAnswer::none;
        ++revision_;
        return kind == ScreenInputKind::pointer_move ? LayerAnswer::pass : LayerAnswer::redraw;
    }

    LayerAnswer key(kit::Key /*pressed*/, uint32_t /*sdl_key*/) override {
        return LayerAnswer::pass;
    }

    LayerAnswer wheel(kit::Point /*at*/, float /*notches*/) override { return LayerAnswer::pass; }

    [[nodiscard]] kit::DisplayList display_list() const override {
        kit::DisplayList list;
        const kit::Rect bounds = bounds_of(view_);
        for (std::size_t index = 0; index < buttons_.size(); ++index) {
            const SetupButton& button = buttons_[index];
            const kit::ControlId id = static_cast<kit::ControlId>(index + 1);
            const kit::Rect at = frame_to_points(view_, button.place);
            const kit::Rect place{at.x - bounds.x, at.y - bounds.y, at.width, at.height};
            if (button.label) {
                if (button.progress) {
                    room::add_progress(list, place, *button.progress, id, button.control);
                } else if (const auto* fonts = layer_.screen_fonts()) {
                    kit::Item ground;
                    ground.role = kit::Role::fill;
                    ground.rect = place;
                    ground.colour = kit::colour::panel;
                    list.items.push_back(std::move(ground));
                    room::add_line(
                        list,
                        place,
                        button.caption,
                        kit::cut_to_width(
                            *fonts, kit::FontRole::small, button.caption, place.width
                        ),
                        kit::colour::text,
                        id,
                        button.control
                    );
                }
                continue;
            }
            kit::ButtonLook look;
            look.caption = button.caption;
            // The room's Mutators button stands on the panel's own picture.
            if (button.offer) {
                look.style = kit::ButtonStyle::accent;
            } else if (!button.brain) {
                look.style = kit::ButtonStyle::filled;
                look.font = kit::FontRole::regular;
                look.oa_mark = true;
            }
            look.hovered = interaction_.hovered == id;
            look.held = interaction_.pressed == id && interaction_.hovered == id;
            kit::add_button(list, place, look, id, button.control);
            // The game's own picture of it stands there; the layer keeps the control.
            if (button.drawn)
                list.items.pop_back();
            else if (button.offer && shown_.focused_button == button.control)
                kit::add_focus_ring(list, place, false);
        }
        if (tip_) {
            auto rect = tip_rect_;
            rect.x -= bounds.x;
            rect.y -= bounds.y;
            kit::add_hover_card(list, rect, *tip_);
            kit::add_hover_card_lines(
                list,
                rect,
                *tip_,
                "battleroom.tip.line.",
                static_cast<kit::ControlId>(buttons_.size() + 1)
            );
        }
        return list;
    }

    [[nodiscard]] kit::Interaction interaction() const override {
        // The game walks its own controls and these buttons as one Tab order.
        auto current = interaction_;
        if (shown_.buttons_drawn) {
            current.focused = kit::no_control;
            for (std::size_t index = 0; index < buttons_.size(); ++index)
                if (buttons_[index].control == shown_.focused_button)
                    current.focused = static_cast<kit::ControlId>(index + 1);
            current.focus_shown = current.focused != kit::no_control;
            current.pointer_hid_ring = false;
        }
        return current;
    }

    LayerAnswer tick() override {
        const bool open = tip_.has_value();
        if (layer_.modal_shown(false))
            interaction_.hovered = kit::no_control;
        const auto hovered = interaction_.hovered;
        const bool over = hovered > 0 && static_cast<std::size_t>(hovered) <= buttons_.size() &&
                          buttons_[hovered - 1].control == setup_mutators_control;
        if (kit::hover_card_due(timer_, over ? hovered : kit::no_control, SDL_GetTicks())) {
            if (const auto* fonts = layer_.screen_fonts()) {
                tip_ = mutators_card(shown_.card_items, shown_.host);
                if (!shown_.waiting.empty())
                    tip_->block.push_back(shown_.waiting);
                const auto anchor = frame_to_points(view_, shown_.mutators_button);
                const auto size = kit::hover_card_size(*fonts, *tip_);
                tip_rect_ = kit::hover_card_rect(anchor, view_.frame.area, size);
                tip_->arrow = tip_rect_.y > anchor.y ? kit::Side::top : kit::Side::bottom;
                tip_->arrow_at = anchor.x + anchor.width / 2 - tip_rect_.x;
            }
        } else {
            tip_.reset();
        }
        if (open == tip_.has_value())
            return LayerAnswer::none;
        ++revision_;
        return LayerAnswer::redraw;
    }

    [[nodiscard]] uint64_t revision() const override { return revision_; }

    void close(bool /*by_key*/) override {}

  private:

    /// The rectangle that holds every button, in the layer's points.
    ///
    /// @param placed_on the view the buttons are placed on
    /// @return the rectangle; empty without a button
    [[nodiscard]] kit::Rect bounds_of(const LayerView& placed_on) const {
        kit::Rect bounds = tip_ ? tip_rect_ : kit::Rect{};
        bool any = tip_.has_value();
        for (const SetupButton& button : buttons_) {
            const kit::Rect at = frame_to_points(placed_on, button.place);
            if (at.width <= 0 || at.height <= 0)
                continue;
            if (!any) {
                bounds = at;
                any = true;
                continue;
            }
            const int32_t right = std::max(bounds.x + bounds.width, at.x + at.width);
            const int32_t bottom = std::max(bounds.y + bounds.height, at.y + at.height);
            bounds.x = std::min(bounds.x, at.x);
            bounds.y = std::min(bounds.y, at.y);
            bounds.width = right - bounds.x;
            bounds.height = bottom - bounds.y;
        }
        return bounds;
    }

    /// Opens the picker a button is for.
    ///
    /// @param id the button's control
    void open(kit::ControlId id) {
        if (id == kit::no_control || static_cast<std::size_t>(id) > buttons_.size())
            return;
        const SetupButton button = buttons_[static_cast<std::size_t>(id) - 1];
        if (button.control == setup_maps_control) {
            const auto& engine = layer_.engine();
            if (engine.open_library)
                engine.open_library(engine.library_host, library::Tab::maps);
            return;
        }
        const GameSurface game = layer_.game();
        if (button.offer) {
            if (!button.label && game.get_room_package)
                game.get_room_package(game.context, button.control);
            return;
        }
        if (button.brain) {
            BrainPickerRequest request;
            request.setup = brain_setup(shown_.kind);
            request.seat_name = button.seat.name;
            request.current = button.seat.choice;
            request.setup_difficulty = shown_.difficulty;
            request.built_in_level_fixed = shown_.level_fixed;
            request.offer_every_seat = shown_.kind != picker::Setup::campaign;
            request.mod_name = played_mod_name(layer_);
            request.built_in_level_names = shown_.level_names;
            const int32_t slot = button.seat.slot;
            request.used = [game, slot](brains::Choice choice, bool every_seat) {
                if (game.set_brain != nullptr)
                    game.set_brain(game.context, slot, choice, every_seat);
            };
            request.cancelled = [] {};
            const auto* feed = layer_.engine().brain_picker_feed;
            if (feed && feed->seat_menus)
                request.menu_button = button.place;
            open_brain_picker(layer_, std::move(request));
            return;
        }
        MutatorPickerRequest request;
        request.setup = shown_.kind;
        if (game.chosen_mutators != nullptr)
            request.set = game.chosen_mutators(game.context);
        request.read_only = !shown_.host || game.set_mutators == nullptr;
        request.mod_name = played_mod_name(layer_);
        request.used = [game](std::vector<picker::Chosen> set) {
            if (game.set_mutators != nullptr)
                game.set_mutators(game.context, std::move(set));
        };
        request.cancelled = [] {};
        open_mutator_picker(layer_, std::move(request));
    }

    OaLayer& layer_;                     ///< the layer it shows on
    LayerView view_;                     ///< the view it was last laid out for
    SetupShown shown_{};                 ///< the setup the buttons are of
    std::vector<SetupButton> buttons_{}; ///< the buttons, in the order the game gave them
    kit::Interaction interaction_{};     ///< the pointer's hover and press
    kit::HoverTimer timer_{};            ///< how long the pointer has rested on Mutators
    std::optional<kit::HoverCardLook> tip_{};
    kit::Rect tip_rect_{};
    uint64_t revision_{}; ///< counts what changes the drawing
};

} // namespace

kit::HoverCardLook mutators_card(std::span<const oa::app::MutatorsCardItem> items, bool host) {
    const auto shown = [](std::string_view english) {
        return std::string(oa::data::languages::interface_text(english));
    };
    kit::HoverCardLook look;
    look.arrow = kit::Side::none;
    if (items.empty()) {
        look.title = shown(word_card_off);
    } else {
        look.title = shown(items.size() == 1 ? word_card_one : word_card_count);
        constexpr std::string_view count_holder = "{count}";
        if (const std::size_t at = look.title.find(count_holder); at != std::string::npos)
            look.title.replace(at, count_holder.size(), std::to_string(items.size()));
    }
    const std::size_t named = std::min(items.size(), mutators_card_rows);
    for (std::size_t at = 0; at < named; ++at) {
        kit::HoverCardRow row;
        row.label = std::to_string(at + 1);
        row.value = items[at].name;
        if (items[at].lacking) {
            row.value += ": " + shown(word_card_lacking);
            row.value_colour = kit::colour::lock;
        }
        look.rows.push_back(std::move(row));
    }
    if (items.size() > named) {
        kit::HoverCardRow more;
        more.value = shown(word_card_more);
        constexpr std::string_view count_holder = "{count}";
        if (const std::size_t at = more.value.find(count_holder); at != std::string::npos)
            more.value.replace(at, count_holder.size(), std::to_string(items.size() - named));
        look.rows.push_back(std::move(more));
    }
    if (!items.empty())
        look.block.push_back(shown(word_card_order));
    look.block.push_back(shown(host ? word_card_change : word_card_read));
    return look;
}

bool open_mutator_picker(OaLayer& layer, MutatorPickerRequest request) {
    if (match_shown(layer))
        return false;
    if (game_modal_shown(layer))
        return false;
    if (layer.modal_shown(false))
        return false;
    if (layer.screen_fonts() == nullptr)
        return false;
    if (layer.find(picker::screen_name) != nullptr)
        return false;
    const MutatorPickerFeed* feed = layer.engine().mutator_picker_feed;
    if (feed == nullptr || feed->inputs == nullptr)
        return false;
    auto screen = std::make_unique<MutatorPickerScreen>(layer, std::move(request));
    if (!screen->start()) {
        screen->empty_hold();
        return false;
    }
    layer.push(std::move(screen));
    return true;
}

bool open_brain_picker(OaLayer& layer, BrainPickerRequest request) {
    if (match_shown(layer))
        return false;
    if (game_modal_shown(layer))
        return false;
    // The screen that asks may itself be modal, and the picker opens over it.
    if (layer.modal_shown(false) && (request.over_modal.empty() || layer.top() == nullptr ||
                                     layer.top()->name() != request.over_modal))
        return false;
    if (layer.screen_fonts() == nullptr)
        return false;
    if (layer.find(brains::screen_name) || layer.find(seat_menu_name))
        return false;
    const BrainPickerFeed* feed = layer.engine().brain_picker_feed;
    if (feed == nullptr || feed->brains == nullptr)
        return false;
    auto screen = std::make_unique<BrainPickerScreen>(layer, std::move(request));
    if (!screen->start()) {
        screen->empty_hold();
        return false;
    }
    layer.push(std::move(screen));
    return true;
}

std::string seat_button_words(
    std::string_view words, int32_t width, const std::function<int32_t(std::string_view)>& measure
) {
    const auto with_stops = [](std::string_view text) {
        if (!text.ends_with(kit::ellipsis))
            return std::string(text);
        return std::string(text.substr(0, text.size() - kit::ellipsis.size())) + "...";
    };
    return with_stops(kit::fit(words, width, [&](std::string_view text) {
        return measure(with_stops(text));
    }));
}

void keep_setup_pickers(OaLayer& layer) {
    const GameSurface& game = layer.game();
    SetupShown shown;
    std::vector<SetupButton> buttons;
    if (game.setup_shown != nullptr && !match_shown(layer) &&
        game.setup_shown(game.context, shown)) {
        if (shown.maps_button.width > 0 && shown.maps_button.height > 0) {
            SetupButton button;
            button.place = shown.maps_button;
            button.drawn = shown.buttons_drawn;
            button.control = std::string(setup_maps_control);
            button.caption =
                std::string(oa::data::languages::interface_text(library::words::more_maps));
            buttons.push_back(std::move(button));
        }
        if (shown.mutators_button.width > 0 && shown.mutators_button.height > 0) {
            SetupButton button;
            button.place = shown.mutators_button;
            button.drawn = shown.buttons_drawn;
            button.control = std::string(setup_mutators_control);
            button.caption = std::string(oa::data::languages::interface_text(kMutatorsWords));
            buttons.push_back(std::move(button));
        }
        for (const SetupSeat& seat : shown.seats) {
            if (seat.button.width <= 0 || seat.button.height <= 0)
                continue;
            SetupButton button;
            button.place = seat.button;
            button.drawn = shown.buttons_drawn;
            const auto* feed = layer.engine().brain_picker_feed;
            const auto prefix = feed && feed->seat_menus ? setup_seat_control : setup_brain_control;
            button.control = std::string(prefix) + std::to_string(seat.slot);
            button.caption = std::string(oa::data::languages::interface_text(kBrainWords));
            button.brain = true;
            button.seat = seat;
            buttons.push_back(std::move(button));
        }
        for (const auto& offer : shown.offers) {
            SetupButton button;
            button.place = offer.place;
            button.caption = offer.caption;
            button.control = offer.control;
            button.offer = true;
            button.label = !offer.button;
            button.progress = offer.progress;
            buttons.push_back(std::move(button));
        }
    }
    LayerScreen* kept = layer.find(kButtonsScreen);
    if (buttons.empty()) {
        if (kept != nullptr)
            layer.close(kept);
        return;
    }
    if (kept == nullptr) {
        auto screen = std::make_unique<SetupButtonsScreen>(layer);
        screen->set(std::move(shown), std::move(buttons));
        layer.push(std::move(screen));
        return;
    }
    static_cast<SetupButtonsScreen*>(kept)->set(std::move(shown), std::move(buttons));
}

SetupPointed setup_button_pointed(const OaLayer& layer) {
    const LayerScreen* shown = layer.modal_shown(false) ? nullptr : layer.find(kButtonsScreen);
    return shown == nullptr ? SetupPointed{}
                            : static_cast<const SetupButtonsScreen*>(shown)->pointed();
}

void forget_mutator_picker_pictures(OaLayer& layer) {
    if (MutatorPickerScreen* screen = MutatorPickerScreen::shown_on(layer))
        screen->drop_badges();
}

void forget_brain_picker_pictures(OaLayer& layer) {
    for (const auto name : {brains::screen_name, seat_menu_name})
        if (LayerScreen* screen = layer.find(name))
            static_cast<BrainPickerScreen*>(screen)->drop_badges();
}

} // namespace oa::ui::oa_layer
