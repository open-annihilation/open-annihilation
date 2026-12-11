// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Brain Lab setup on the OA layer: the map, 2 to 10 seats, and each
// seat's player, side and team. Library › Brains › Open in Brain Lab opens it
// over the Library. The map is chosen in the map browser, which Choose map,
// a press on the preview, the find key or the controller's Y opens over the
// setup; the setup shows the chosen map's preview with its start positions,
// and the pointed seat's own. A seat's player is chosen in the brain picker.
// START closes the setup and the Library and starts the match once the main
// menu is free (start_brain_lab_when_free).

#include "oa/app/runtime.hpp"

#include "map_packs.hpp"
#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_setup.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/map_fit/map_fit.hpp"
#include "oa/data/map_pack/manifest.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/hud/shared_views.hpp"
#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/map_previews/map_previews.hpp"
#include "oa/ui/pad_controls.hpp"
#include "brain_lab_state.hpp"
#include "oa_layer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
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
namespace setup_window = oa::app::brain_lab_setup;
namespace previews = oa::ui::map_previews;

/// The screen's name on the OA layer, and the first word of its controls' names.
constexpr std::string_view kScreenName = setup_window::screen_name;

/// The preview's side in pixels: a terrain file's minimap is at most 252 on
/// a side, so this keeps every pixel of it.
constexpr int32_t kPreviewPixels = 256;
/// The bytes a palette entry takes: red, green, blue and one unused.
constexpr std::size_t kPaletteStride = 4;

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

/// What the setup read of its map: its name, players and size, its
/// settings' schemas, its size in squares and its preview.
struct MapRead {
    std::string name{};  ///< the map it was read for
    bool done{};         ///< it was read for that map
    std::string title{}; ///< the name players see
    std::string size{};  ///< its width and height, as its settings or its pack write them
    int32_t players{};   ///< the most players it takes; 0 when not known
    /// Its settings, for their schemas' start positions; none when they
    /// could not be read.
    std::optional<oa::formats::ota::MapMetadata> settings{};
    int32_t squares_wide{};         ///< its width in map squares; 0 when not known
    int32_t squares_high{};         ///< its height in map squares; 0 when not known
    std::vector<uint8_t> picture{}; ///< the preview, kPreviewPixels square, four bytes a pixel
};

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
        if (runtime_.fired_action("ui.screen-find") == nullptr)
            return LayerAnswer::pass;
        return press(setup_window::choose_map);
    }

    LayerAnswer pad_action(oa::ui::pad_controls::Action action) override {
        if (action == oa::ui::pad_controls::Action::back)
            return LayerAnswer::close;
        // Y opens the map browser, as on the skirmish's map list.
        if (action == oa::ui::pad_controls::Action::library_search)
            return press(setup_window::choose_map);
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

    /// Reads the setup's map, unless it was read last: its name, players and
    /// size, its settings, its size in squares and its preview. A base map's
    /// files are read from the game's files; an installed pack map's from
    /// its folder, without mounting it, its settings the played mod's own
    /// when the mod has them, as a match would show them.
    void read_map();

    /// Returns the start positions of the map's schema for the setup's seat
    /// count, as the match chooses that schema.
    ///
    /// @return the positions; empty when the map's settings were not read
    [[nodiscard]] std::vector<setup_window::Start> starts() const;

    /// Returns how many seats the map takes: the fewer of its players and
    /// its start positions for the seat count, of those that are known.
    ///
    /// @return the seats; 0 when neither is known
    [[nodiscard]] int32_t map_room() const;

    /// Returns a seat's colour in the match, from the game palette.
    ///
    /// @param seat the seat, from 0
    /// @return the colour; the secondary text colour without a palette
    [[nodiscard]] kit::Colour seat_colour(std::size_t seat) const;

    /// Builds the view and lays the setup out, counting the change.
    void relayout();

    /// The preview host's terrain reader: a range of the map's terrain
    /// file, from the pack map's bytes when they were read, else from the
    /// game's files.
    ///
    /// @param context the screen
    /// @param path the file
    /// @param offset where the range starts, in bytes
    /// @param out where it is copied
    /// @param size its bytes
    /// @return false when fewer are there
    static bool
    read_terrain(void* context, const char* path, uint32_t offset, void* out, uint32_t size);

    Runtime& runtime_;
    kit::DisplayList list_{};
    kit::Interaction interaction_{};
    kit::Frame frame_{};
    bool laid_out_{false};
    uint64_t revision_{};
    MapRead read_{};                            ///< what was read of the map
    std::vector<uint8_t> terrain_{};            ///< a pack map's terrain file, read whole
    std::optional<oa::PaletteBytes> palette_{}; ///< the game palette: previews and seat colours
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
    state.picked_map.reset();
    try {
        palette_ = load_active_palette(runtime_.assets_);
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: brain lab: map previews: " << error.what() << '\n';
    }
    frame_ = runtime_.oa_layer().view().frame;
    laid_out_ = true;
    relayout();
    kit::focus_opened(interaction_, list_, runtime_.oa_layer().always_show_focus());
    return runtime_.oa_layer().screen_fonts() != nullptr;
}

bool Runtime::BrainLabScreen::read_terrain(
    void* context, const char* path, uint32_t offset, void* out, uint32_t size
) {
    const auto& self = *static_cast<const BrainLabScreen*>(context);
    if (out == nullptr)
        return false;
    if (!self.terrain_.empty()) {
        if (offset > self.terrain_.size() || size > self.terrain_.size() - offset)
            return false;
        std::memcpy(out, self.terrain_.data() + offset, size);
        return true;
    }
    if (path == nullptr)
        return false;
    try {
        return self.runtime_.assets_.read_chunk(
            path, offset, std::span<uint8_t>(static_cast<uint8_t*>(out), size)
        );
    } catch (const std::exception&) {
        return false;
    }
}

void Runtime::BrainLabScreen::read_map() {
    const std::string& map_name = setup().map;
    if (read_.done && read_.name == map_name)
        return;
    read_ = MapRead{};
    read_.done = true;
    read_.name = map_name;
    terrain_.clear();
    if (map_name.empty())
        return;
    namespace fit = oa::data::map_fit;
    std::unique_ptr<fit::MapFiles> files;
    std::shared_ptr<const std::vector<uint8_t>> mod_settings;
    oa::data::map_pack::MapEntry entry;
    const PackMap* pack = runtime_.pack_map(map_name);
    if (pack != nullptr) {
        const std::string_view title = runtime_.pack_map_title(*pack);
        read_.title = title.empty() ? pack->name : std::string(title);
        if (const BaseMapSummary* kept = runtime_.pack_map_mod_summary(*pack)) {
            read_.size = kept->size;
            read_.players = kept->players;
        } else {
            read_.size = pack->size;
            read_.players = pack->players;
        }
        entry.stem = pack->stem;
        entry.title = pack->title;
        entry.description = pack->description;
        entry.size = pack->size;
        entry.players = pack->players;
        entry.files = pack->files;
        mod_settings = runtime_.mod_map_settings(pack->stem);
    } else {
        for (const BaseMapSummary& summary : runtime_.base_map_summaries_) {
            if (summary.name != map_name)
                continue;
            read_.title = summary.title;
            read_.size = summary.size;
            read_.players = summary.players;
        }
    }
    if (read_.title.empty())
        read_.title = map_name;
    const std::string base = "maps/" + map_name;
    try {
        if (pack != nullptr)
            files = fit::folder_map_files(pack->folder, entry, pack->id);
        std::optional<std::vector<uint8_t>> settings;
        if (mod_settings)
            settings = *mod_settings;
        else if (files)
            settings = files->read(base + ".ota");
        else if (
            std::optional<oa::AssetData> found = runtime_.assets_.read_if_present(base + ".ota")
        )
            settings = std::move(found->bytes);
        if (settings) {
            oa::formats::ota::ParseResult parsed = oa::formats::ota::parse(
                std::string_view(reinterpret_cast<const char*>(settings->data()), settings->size())
            );
            if (parsed.ok())
                read_.settings = std::move(parsed.metadata);
        }
        if (files)
            if (std::optional<std::vector<uint8_t>> terrain = files->read(base + ".tnt"))
                terrain_ = std::move(*terrain);
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: brain lab: map " << map_name << ": " << error.what()
                  << '\n';
    }

    // The size in squares, from the terrain file's header, and the preview,
    // drawn as the map browser draws a base map's card.
    const std::string terrain_path = base + ".tnt";

    struct Reader {
        BrainLabScreen* screen{}; ///< the screen whose terrain is read
        const char* path{};       ///< the terrain file's path
    } reader{this, terrain_path.c_str()};

    const oa::formats::tnt::MapFileReader file{
        &reader, [](void* context, uint32_t offset, void* out, uint32_t size) {
            const auto& open = *static_cast<const Reader*>(context);
            return read_terrain(open.screen, open.path, offset, out, size);
        }
    };
    oa::formats::tnt::RadarPicture radar;
    const bool sized =
        oa::formats::tnt::load_radar_picture(file, radar, &read_.squares_wide, &read_.squares_high);
    if (!sized || read_.squares_wide <= 0 || read_.squares_high <= 0) {
        read_.squares_wide = 0;
        read_.squares_high = 0;
    } else if (palette_) {
        previews::PreviewHost host;
        host.context = this;
        host.read_map = read_terrain;
        host.palette = &*palette_;
        previews::PreviewCache cache(1, kPreviewPixels);
        previews::PreviewRequest request;
        request.key = map_name;
        request.source = previews::PreviewSource::base;
        request.map = map_name;
        std::ignore = cache.ask(request);
        cache.pump(host, 1);
        if (const previews::Thumbnail* thumbnail = cache.ask(request);
            thumbnail != nullptr && thumbnail->width == kPreviewPixels &&
            thumbnail->height == kPreviewPixels)
            read_.picture = thumbnail->rgba;
    }
    // The pack map's terrain is needed no longer.
    terrain_ = {};
}

std::vector<setup_window::Start> Runtime::BrainLabScreen::starts() const {
    std::vector<setup_window::Start> found;
    if (!read_.settings)
        return found;
    const oa::formats::ota::Schema* schema = oa::formats::ota::select_multiplayer_schema(
        *read_.settings, static_cast<int32_t>(setup().seats.size())
    );
    if (schema == nullptr)
        return found;
    for (const oa::formats::ota::StartPosition& position : schema->start_positions)
        found.push_back({position.index, position.x, position.z});
    return found;
}

int32_t Runtime::BrainLabScreen::map_room() const {
    int32_t room = read_.players;
    if (read_.settings) {
        const auto positions = static_cast<int32_t>(starts().size());
        room = room > 0 ? std::min(room, positions) : positions;
    }
    return room;
}

kit::Colour Runtime::BrainLabScreen::seat_colour(std::size_t seat) const {
    if (!palette_ || seat >= OA_PLAYER_COUNT)
        return kit::colour::text_secondary;
    // A seat plays the colour of its number (build_brain_lab).
    const std::size_t entry =
        std::size_t{oa::ui::hud::colour_dot_index(static_cast<uint8_t>(seat))} * kPaletteStride;
    const oa::PaletteBytes& palette = *palette_;
    if (entry + 2 >= palette.size())
        return kit::colour::text_secondary;
    return {palette[entry], palette[entry + 1], palette[entry + 2]};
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
    if (read_.picture.size() == std::size_t{kPreviewPixels} * kPreviewPixels * kPaletteStride)
        map.picture = {
            static_cast<uint32_t>(kPreviewPixels),
            static_cast<uint32_t>(kPreviewPixels),
            std::span<const uint8_t>(read_.picture)
        };
    map.placeholder = std::string(library::shown(hooks, kNoPreview));
    map.squares_wide = read_.squares_wide;
    map.squares_high = read_.squares_high;
    map.starts = starts();
    // The skirmish's Location setting: fixed starts each seat at the start
    // position of its number, random deals them out at the match's start.
    map.random = runtime_.preferences_.skirmish_location == 0;
    const std::string count = std::to_string(map.starts.size());
    if (!read_.settings)
        map.start_line = std::string(library::shown(hooks, kStartsUnread));
    else
        map.start_line =
            library::filled(hooks, map.random ? kRandomStarts : kFixedStarts, {{"count", count}});

    view.seat_count = std::to_string(shown.seats.size());
    view.fewer = shown.seats.size() > brain_lab_least_seats;
    view.more = shown.seats.size() < brain_lab_most_seats;
    const uint32_t side_count = runtime_.side_table_.count;
    const int32_t room = map_room();
    for (std::size_t index = 0; index < shown.seats.size(); ++index) {
        const BrainLabSeat& seat = shown.seats[index];
        const std::string number = std::to_string(index + 1);
        setup_window::SeatView& row = view.seats.emplace_back();
        row.label = library::filled(hooks, kSeatNumber, {{"number", number}});
        row.player = player_words(seat);
        std::string side_name;
        if (seat.side >= 0 && static_cast<uint32_t>(seat.side) < side_count)
            side_name = runtime_.side_table_.sides[seat.side].name;
        row.side = side_name.empty() ? std::to_string(seat.side) : side_name;
        row.team =
            seat.team == brain_lab_no_team
                ? std::string(library::shown(hooks, kNoTeam))
                : library::filled(hooks, kTeamNumber, {{"number", std::to_string(seat.team)}});
        row.colour = seat_colour(index);
        if (!read_.settings) {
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

LayerAnswer Runtime::BrainLabScreen::press(kit::ControlId control) {
    BrainLabSetup& changed = setup();
    switch (control) {
    case setup_window::close_mark:
    case setup_window::cancel_button:
        return LayerAnswer::close;
    case setup_window::choose_map:
    case setup_window::map_preview:
        // The browser opens over the setup and hands its choice back
        // through choose_brain_lab_map.
        std::ignore = runtime_.open_brain_lab_map_browser(changed.map);
        return LayerAnswer::none;
    case setup_window::seats_fewer:
        brain_lab_set_seat_count(changed, changed.seats.size() - 1);
        break;
    case setup_window::seats_more:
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
        runtime_.start_brain_lab_when_free(changed);
        if (LayerScreen* shelf = runtime_.oa_layer().find("library"))
            runtime_.oa_layer().close(shelf);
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
            const uint32_t sides = std::max(runtime_.side_table_.count, uint32_t{2});
            one.side = static_cast<int32_t>((static_cast<uint32_t>(one.side) + 1) % sides);
            break;
        }
        case setup_window::SeatPart::team:
            one.team = static_cast<uint8_t>((one.team + 1) % (brain_lab_team_count + 1));
            break;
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

void Runtime::choose_brain_lab_map(std::string map) {
    brain_lab_state().picked_map = std::move(map);
}

} // namespace oa::app
