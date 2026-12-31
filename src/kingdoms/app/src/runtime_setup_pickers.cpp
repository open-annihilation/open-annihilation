// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutators and the brains of a battle room: which room shows and where
// its OA buttons stand, what the OA layer's two pickers list, and what a
// choice made in them changes. The pickers are screens of the layer
// (oa/ui/oa_layer/setup_pickers.hpp), which reaches this file through the
// game surface and the engine services the run fills.

#include "runtime_calls.hpp"
#include "package_checks.hpp"

#include "oa/app/content/library.hpp"
#include "oa/app/content/updates.hpp"
#include "oa/app/mutators_memory/questions.hpp"
#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/picker_feeds.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/ui/brain_picker/text.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/oa_layer/family_ring.hpp"
#include "oa/ui/oa_layer/picker_lists.hpp"
#include "oa/ui/oa_layer/setup_pickers.hpp"

#include <algorithm>

namespace oa::kingdoms::app {

namespace layer = oa::ui::oa_layer;
namespace picker = oa::ui::mutator_picker;
namespace brains = oa::ui::brain_picker;

/// What the two pickers list and keep while a room shows.
struct SetupPickers {
    layer::MutatorListHold mutator_hold{};        ///< the mutator list's catalogue and pictures
    layer::BrainListHold brain_hold{};            ///< the brain list's pictures
    oa::data::brain_library::Listing installed{}; ///< the player's Brains folder, listed
    std::vector<brains::Brain> listed{}; ///< names from the same catalogue as the seat menu
    uint64_t language{};
    std::array<std::optional<oa::netgame::PresenceBrain>, OA_KINGDOMS_PLAYER_COUNT> labels{};
    std::optional<uint8_t> pointed{};      ///< the row whose brain the pointer is on
    std::string default_brain{};           ///< chosen when the room opened
    bool shown{};                          ///< a room showed when it was last asked
    oa::app::BrainPickerFeed brain_feed{}; ///< where the brain picker reads
    std::optional<Frame> plate{};          ///< the room's own help plate, cut from its picture
};

namespace {

/// More maps, centred beneath the frame of Play the Machine's map list, in the room's
/// pixels.
constexpr oa::ui::kit::Rect kMapsButton{325, 395, 138, 16};
/// More maps in a network room, whose own Map button opens the list: centred over the
/// map's name, beneath the talk.
constexpr oa::ui::kit::Rect kNetworkMapsButton{251, 395, 138, 16};
/// The Mutators button of a battle room, centred beneath the frame of its settings.
constexpr oa::ui::kit::Rect kMutatorsButton{425, 247, 138, 16};
/// The room's own plate for its help line, in the room's picture: the carved end on
/// its left, the dark ground, and the carved end on its right.
constexpr oa::ui::kit::Rect kPlate{195, 461, 250, 16};
/// The width of each carved end.
constexpr int32_t kPlateEnd = 15;
/// The brain button of the first player row, between the frame of the rows and the frame
/// of the room's settings.
constexpr oa::ui::kit::Rect kBrainButton{383, 63, 17, 17};
/// From one player row to the next.
constexpr int32_t kRowHeight = 22;
/// The player rows a battle room has.
constexpr int32_t kRows = 8;

/// Tells whether this machine's player hosts the network room.
///
/// @param lan the room
/// @return false for a guest
bool hosts(const LanRoom& lan) {
    return lan.info(lan.game().local_seat).host != 0;
}

/// Returns what the pickers keep, making it at the first use.
///
/// @param runtime the running session
/// @return what they keep
SetupPickers& pickers_of(Runtime& runtime) {
    if (!runtime.setup_pickers)
        runtime.setup_pickers = std::make_shared<SetupPickers>();
    return *runtime.setup_pickers;
}

/// A seat occupies the same spot whether it takes a press or only shows a name.
pad_menus::Stop seat_button(int32_t slot) {
    return {
        "oa." + std::string(layer::setup_seat_control) + std::to_string(slot),
        kBrainButton.x,
        kBrainButton.y + kRowHeight * slot,
        kBrainButton.width,
        kBrainButton.height
    };
}

/// Tells whether a brain has a single level, on a machine that knows the brain.
bool one_level(const SetupPickers& pickers, std::string_view id) {
    const auto found = std::ranges::find(pickers.listed, id, &brains::Brain::id);
    return found != pickers.listed.end() && found->levels.size() == 1;
}

/// Names a local choice in the picker's language. With no explicit level
/// the match starts the first level in the package.
oa::netgame::PresenceBrain seat_brain(const SetupPickers& pickers, const brains::Choice& choice) {
    if (choice.brain.empty())
        return {};
    const auto& list = pickers.listed;
    const auto found = std::ranges::find(list, choice.brain, &brains::Brain::id);
    if (found == list.end() || !found->unfit.empty() || found->levels.empty())
        return {};
    const auto& level = choice.level.empty() ? found->levels.front().id : choice.level;
    const auto face = brains::brain_shown(*found, level);
    return {0, found->id, face.name, face.version, level, face.level, face.full_awareness};
}

/// Lists the computer players run on this machine.
///
/// @param[in,out] runtime the session
/// @param network the connection, null for a skirmish
/// @param[in,out] pickers the installed brains, default and seat labels
/// @param[out] seats the computer players that have a row
void fill_seats(
    Runtime& runtime,
    LanRoom* network,
    SetupPickers& pickers,
    std::vector<oa::app::SetupSeat>& seats
) {
    const auto& fallback = pickers.default_brain;
    for (uint8_t slot = 0; slot < kRows; ++slot) {
        auto& label = pickers.labels[slot];
        label.reset();
        if (network) {
            if (const auto* remote = network->remote_brain(slot)) {
                // A remote label has no button in the input or focus lists.
                label = *remote;
                continue;
            }
        }
        if (pickers.installed.brains.empty())
            continue;
        oa::app::SetupSeat seat;
        if (network) {
            if (!network->computer(slot) || !network->own_seat(slot))
                continue;
            seat.name = network->player_name(slot);
            auto& choice = network->brain_choices[slot];
            // A deliberate choice of the built-in player has a level. A new seat has none.
            if (choice.brain.empty() && choice.level.empty())
                choice.brain = fallback;
            seat.choice = choice;
        } else {
            auto& battle = *runtime.setup_battle;
            if (!setup::computer_seat(battle, slot))
                continue;
            // Even a deliberate choice of the built-in player has a spec.
            if (!fallback.empty() && battle.brains[slot].empty())
                setup::name_brain(battle, slot, fallback);
            const auto& name = battle.game.players[slot].name;
            seat.name.assign(std::begin(name), std::ranges::find(name, '\0'));
            seat.choice = battle.brain_choices[slot];
        }
        label = seat_brain(pickers, seat.choice);
        if (network)
            network->publish_brain(slot, *label);
        seat.slot = slot;
        const auto place = seat_button(slot);
        seat.button = {place.x, place.y, place.width, place.height};
        seats.push_back(std::move(seat));
    }
}

/// Brightens a sample by a half, as the game's own lit buttons are brighter ones.
///
/// @param sample the sample
/// @return the brighter sample, still drawn
uint16_t lit(uint16_t sample) {
    constexpr int32_t channel_bits = 5, channels = 15, full = 31;
    int32_t made = sample & ~0x7fff;
    for (int32_t shift = 0; shift < channels; shift += channel_bits) {
        const int32_t level = (sample >> shift) & full;
        made |= std::min(level + (level + 1) / 2, full) << shift;
    }
    return static_cast<uint16_t>(made);
}

/// Fills a button's picture with the plate under the room's help line, whose ends stay
/// whole while its ground is as long as the button leaves.
///
/// @param[in,out] runtime the session, whose room shows
/// @param[in,out] button the picture, as high as the plate and wider than its two ends
/// @param bright the pointer is on the button
/// @return empty, or why the room's picture could not be read
std::string draw_plate(Runtime& runtime, Frame& button, bool bright) {
    auto& plate = pickers_of(runtime).plate;
    if (!plate) {
        const auto& room = runtime.skirmish ? runtime.skirmish->panel() : runtime.panel_root;
        formats::gui::Widget picture;
        picture.x = -kPlate.x;
        picture.y = -kPlate.y;
        picture.state = room.state;
        picture.frames = room.frames;
        Frame cut(kPlate.width, kPlate.height);
        if (auto problem = draw_panel(*runtime.store, picture, cut, runtime.pictures);
            !problem.empty())
            return problem;
        plate = std::move(cut);
    }
    for (int32_t y = 0; y < button.height(); ++y) {
        const auto* from = plate->pixels() + y * plate->stride();
        auto* to = button.pixels() + y * button.stride();
        for (int32_t x = 0; x < button.width(); ++x) {
            const int32_t left = button.width() - x;
            const uint16_t sample = from[left <= kPlateEnd ? kPlate.width - left : x];
            to[x] = bright ? lit(sample) : sample;
        }
    }
    return {};
}

/// Draws a computer player's brain button: a stone key with an arrow that points down, as a
/// closed list has.
///
/// @param[in,out] frame the room's picture
/// @param place where the button stands
/// @param own this machine chooses the player's brain; another machine's arrow is dim
/// @param bright the pointer is on the button
/// @param held the button is held down
void draw_arrow(Frame& frame, const pad_menus::Stop& place, bool own, bool bright, bool held) {
    const auto fill = [&](int32_t x,
                          int32_t y,
                          int32_t width,
                          int32_t height,
                          int32_t red,
                          int32_t green,
                          int32_t blue) {
        fill_brush(frame, place.x + x, place.y + y, width, height, {red, green, blue, 255});
    };
    const int32_t right = place.width - 1, bottom = place.height - 1;
    // A dark edge, then the key's lit and shaded sides, which change places while it is held.
    fill(0, 0, place.width, place.height, 16, 16, 12);
    fill(1, 1, right - 1, bottom - 1, bright ? 72 : 48, bright ? 68 : 44, bright ? 56 : 36);
    const int32_t top_light = held ? 28 : 120, bottom_light = held ? 120 : 28;
    fill(1, 1, right - 1, 1, top_light, top_light, top_light * 5 / 6);
    fill(1, 1, 1, bottom - 1, top_light, top_light, top_light * 5 / 6);
    fill(1, bottom - 1, right - 1, 1, bottom_light, bottom_light, bottom_light * 5 / 6);
    fill(right - 1, 1, 1, bottom - 1, bottom_light, bottom_light, bottom_light * 5 / 6);
    // The arrow, nine pixels wide, with a dark line under it.
    constexpr int32_t half = 4;
    const int32_t middle = place.width / 2;
    const int32_t top = (place.height - half) / 2 + (held ? 1 : 0);
    for (int32_t row = 0; row <= half; ++row) {
        const int32_t reach = half - row;
        fill(middle - reach, top + row + 1, 2 * reach + 1, 1, 12, 12, 8);
        if (!own)
            fill(middle - reach, top + row, 2 * reach + 1, 1, 104, 100, 84);
        else if (bright)
            fill(middle - reach, top + row, 2 * reach + 1, 1, 255, 236, 148);
        else
            fill(middle - reach, top + row, 2 * reach + 1, 1, 220, 188, 92);
    }
}

/// Lists a room's buttons for the pad and Tab, by the names automation gives
/// them: More maps, Mutators, then the computer players' in row order.
///
/// @param shown the room's setup
/// @param[out] stops the buttons
void list_stops(const oa::app::SetupShown& shown, std::vector<pad_menus::Stop>& stops) {
    const auto add = [&stops](std::string_view name, const oa::ui::kit::Rect& place) {
        stops.push_back({"oa." + std::string(name), place.x, place.y, place.width, place.height});
    };
    add(layer::setup_maps_control, shown.maps_button);
    add(layer::setup_mutators_control, shown.mutators_button);
    for (const auto& seat : shown.seats)
        stops.push_back(seat_button(seat.slot));
}

/// Lists the brains for the picker (BrainPickerFeed::brains).
///
/// @param context the running session
/// @return the built-in player, then the installed brains
std::vector<brains::Brain> kingdoms_brain_list(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    auto& pickers = pickers_of(runtime);
    layer::BrainListSources sources;
    sources.installed = &pickers.installed;
    sources.base_game = oa::data::mod_profile::kingdoms_base_game_id;
    if (!runtime.demo && runtime_calls::iron_plague_installed(runtime))
        sources.expansions.emplace_back(oa::platform::kingdoms().expansions.front().id);
    sources.played = listed_mod(runtime);
    return layer::list_picker_brains(pickers.brain_hold, sources);
}

} // namespace

namespace runtime_calls {

oa::ui::library::PlayedMod listed_mod(const Runtime& runtime) {
    if (!runtime.profile)
        return {};
    return {
        .id = runtime.profile->id,
        .version = runtime.profile->version,
        .name = runtime.profile->name.empty()
                    ? oa::platform::path_to_utf8(runtime.mod_folder.filename())
                    : runtime.profile->name
    };
}

void list_brains_again(Runtime& runtime) {
    pickers_of(runtime).installed = seat_brains(packages_folder(runtime));
}

bool room_setup_shown(Runtime& runtime, oa::app::SetupShown& shown) {
    auto& pickers = pickers_of(runtime);
    const BattleRoom room = shown_room(runtime);
    const bool opened = !std::exchange(pickers.shown, room != BattleRoom::none);
    // A box over the room leaves its buttons in the picture.
    if (drawn_room(runtime) == BattleRoom::none || room != BattleRoom::none)
        runtime.setup_stops.clear();
    if (room == BattleRoom::none)
        return false;
    if (opened) {
        pickers.plate.reset();
        pickers.installed = seat_brains(packages_folder(runtime));
        pickers.default_brain.clear();
        if (runtime.preferences_file) {
            const auto values = oa::platform::preferences::load(*runtime.preferences_file);
            if (const auto* brain =
                    oa::app::content::installed_default_brain(values, pickers.installed)) {
                oa::ui::library::Inputs inputs;
                inputs.base_game = oa::data::mod_profile::kingdoms_base_game_id;
                inputs.engine = oa::app::content::this_engine_rules().engine;
                inputs.played = listed_mod(runtime);
                if (!runtime.demo && iron_plague_installed(runtime))
                    inputs.content.enabled.emplace_back(
                        oa::platform::kingdoms().expansions.front().id
                    );
                const auto facts =
                    oa::app::content::brain_facts_of(brain->manifest, brain->network_bytes);
                if (oa::ui::library::brain_unfit_reason(inputs, facts).empty())
                    pickers.default_brain = brain->manifest.id;
            }
        }
    }
    shown.kind = room == BattleRoom::network ? picker::Setup::multiplayer : picker::Setup::skirmish;
    shown.host = room != BattleRoom::network || hosts(*runtime.lan);
    if (runtime.pad_focus && runtime.pad_focus->name.starts_with("oa."))
        shown.focused_button = runtime.pad_focus->name.substr(std::string_view("oa.").size());
    const auto chosen =
        room == BattleRoom::network
            ? runtime.lan->match_mutators()
            : std::span<const oa::data::mutators::ResolvedMutator>(runtime.mutators);
    if (room == BattleRoom::network || !runtime.no_mutators)
        for (const auto& item : chosen)
            shown.card_items.push_back(
                {item.manifest.name.empty() ? item.manifest.id : item.manifest.name, false}
            );
    shown.maps_button = room == BattleRoom::network ? kNetworkMapsButton : kMapsButton;
    shown.mutators_button = kMutatorsButton;
    shown.buttons_drawn = true;
    // Kingdoms has no difficulty: with no level names, the picker offers no
    // level for the game's own computer player.
    if (opened || pickers.language != oa::data::languages::interface_generation()) {
        pickers.language = oa::data::languages::interface_generation();
        pickers.listed = kingdoms_brain_list(&runtime);
    }
    fill_seats(
        runtime, room == BattleRoom::network ? runtime.lan.get() : nullptr, pickers, shown.seats
    );
    list_stops(shown, runtime.setup_stops);
    return true;
}

std::string draw_room_buttons(Runtime& runtime, Frame& frame) {
    using formats::gui::Kind;
    using formats::gui::Widget;
    namespace face = ui::gui::toolkit_ops::face;
    namespace words = oa::ui::library::words;
    constexpr int32_t centred = 0, left = 1; // half-way down
    constexpr int32_t gap = 3;
    constexpr int32_t lamp_size = 13;
    if (drawn_room(runtime) == BattleRoom::none || runtime.setup_stops.empty())
        return {};
    const auto pointed = shown_room(runtime) == BattleRoom::none
                             ? layer::SetupPointed{}
                             : runtime.oa_screens->pointed_setup_button();
    const auto ring = [&](const pad_menus::Stop& place) {
        if (!runtime.pad_focus || runtime.pad_focus->name != place.name ||
            shown_room(runtime) == BattleRoom::none || runtime.oa_screens->modal())
            return;
        const oa::ui::kit::Tones& tones = oa::ui::kit::parchment_tones;
        const oa::ui::paint::Rgba ink = oa::ui::kit::colour::focus.in(tones);
        for (const auto& pixel :
             layer::family_ring_pixels(place.x, place.y, place.width, place.height, 100, tones)) {
            const int32_t opacity = std::min<int32_t>(pixel.coverage, 255);
            fill_brush(frame, pixel.x, pixel.y, 1, 1, {ink.r, ink.g, ink.b, opacity});
        }
    };
    const auto draw = [&](const pad_menus::Stop& place) {
        Widget buttons;
        const bool maps = place.name == "oa." + std::string(layer::setup_maps_control);
        ring(place);
        Widget label;
        label.kind = Kind::static_widget;
        label.state_count = 1;
        label.font.name.text = "times new roman (100).gaf";
        const bool over = place.name == "oa." + pointed.control;
        // The plate leaves the frame's upper edge and the two lines along its lower one.
        Frame button(place.width, kPlate.height);
        if (auto problem = draw_plate(runtime, button, over); !problem.empty())
            return problem;
        // A held button's words and lamp move as the room's own captions do.
        const int32_t sunk = over && pointed.held ? 1 : 0;
        // The letters stand low in their line, and some reach below it.
        constexpr int32_t raised = 1;
        label.x = kPlateEnd + sunk;
        label.y = sunk - raised;
        label.width = place.width - 2 * kPlateEnd;
        label.height = kPlate.height;
        if (!maps) {
            label.x += gap;
            label.width -= 2 * gap + lamp_size;
        }
        ui::gui::panel::caption(
            label,
            oa::data::languages::interface_text(maps ? words::more_maps : words::tab_mutators),
            maps ? centred : left
        );
        const int32_t lamp_x = label.x + label.width;
        buttons.children.push_back(std::move(label));
        if (!maps) {
            // Lit while the room has a mutator, as a setting's lamp is.
            Widget lamp;
            lamp.kind = Kind::check_box;
            lamp.x = lamp_x;
            lamp.y = (kPlate.height - lamp_size) / 2 + sunk;
            lamp.width = lamp.height = lamp_size;
            lamp.state = room_mutators(runtime).empty() ? face::unchecked_up : face::checked_up;
            lamp.state_count = face::check_count;
            for (int32_t shown = 0; shown < face::check_count; ++shown) {
                auto& picture = lamp.frames.emplace_back();
                picture.gaf.text = "scrollbars.gaf";
                picture.sequence.text = "CheckBox";
                picture.frame = shown;
            }
            buttons.children.push_back(std::move(lamp));
        }
        auto drawn =
            draw_controls(*runtime.store, buttons, button, runtime.pictures, runtime.version);
        present::output::draw_picture(frame, button, place.x, place.y);
        return drawn.problem;
    };
    // More maps and Mutators come first in the list. The seats' buttons follow.
    for (const auto& place : std::span(runtime.setup_stops).first(2))
        if (auto problem = draw(place); !problem.empty())
            return problem;
    const auto& labels = pickers_of(runtime).labels;
    for (uint8_t slot = 0; slot < kRows; ++slot) {
        if (!labels[slot])
            continue;
        const auto place = seat_button(slot);
        const bool own =
            std::ranges::find(runtime.setup_stops, place.name, &pad_menus::Stop::name) !=
            runtime.setup_stops.end();
        const bool over = place.name == "oa." + pointed.control;
        ring(place);
        draw_arrow(frame, place, own, over, over && pointed.held);
    }
    return {};
}

std::string room_brain_help(Runtime& runtime) {
    if (shown_room(runtime) == BattleRoom::none || runtime.setup_stops.empty())
        return {};
    const auto pointed = "oa." + runtime.oa_screens->pointed_setup_button().control;
    const auto& pickers = pickers_of(runtime);
    const oa::netgame::PresenceBrain* shown = nullptr;
    for (uint8_t slot = 0; slot < kRows; ++slot) {
        if (!pickers.labels[slot])
            continue;
        const auto place = seat_button(slot);
        if (place.name == pointed || pickers.pointed == slot) {
            shown = &*pickers.labels[slot];
            break;
        }
        if (runtime.pad_focus && runtime.pad_focus->name == place.name)
            shown = &*pickers.labels[slot];
    }
    if (shown == nullptr)
        return {};
    using oa::data::languages::interface_text;
    std::string words(interface_text(brains::words::title_player));
    words += ": ";
    // Kingdoms has no difficulty, so its own computer player has no level to show. A brain's
    // only level says nothing either.
    if (shown->id.empty())
        return words.append(interface_text(brains::words::built_in));
    words += shown->name;
    if (!shown->level.empty() && !one_level(pickers, shown->id))
        words += " (" + shown->level + ")";
    return words;
}

bool point_at_room_brain(Runtime& runtime, int32_t x, int32_t y) {
    auto& pickers = pickers_of(runtime);
    std::optional<uint8_t> over;
    if (shown_room(runtime) != BattleRoom::none)
        for (uint8_t slot = 0; slot < kRows; ++slot) {
            const auto place = seat_button(slot);
            if (pickers.labels[slot] && x >= place.x && x < place.x + place.width && y >= place.y &&
                y < place.y + place.height)
                over = slot;
        }
    return std::exchange(pickers.pointed, over) != over;
}

std::vector<picker::Chosen> room_mutators(const Runtime& runtime) {
    if (drawn_room(runtime) == BattleRoom::network) {
        if (runtime.lan->missing_mutators()) {
            // The guest may read the list before the packages are installed.
            std::vector<picker::Chosen> list;
            const auto* host = runtime.lan->host_loadout();
            if (host && host->mutators) {
                for (const auto& item : host->mutators->mutators) {
                    auto& choice = list.emplace_back();
                    choice.id = item.id;
                    for (const auto& option : item.options)
                        choice.options.emplace_back(option.key, option.value);
                }
            }
            return list;
        }
        return layer::chosen_from_resolved(runtime.lan->match_mutators());
    }
    if (runtime.no_mutators)
        return {};
    return layer::chosen_from_resolved(runtime.mutators);
}

std::vector<picker::Chosen> picker_mutators(const Runtime& runtime) {
    auto chosen = room_mutators(runtime);
    if (!chosen.empty() || runtime.launch_mutators || runtime.no_mutators ||
        !runtime.preferences_file || runtime.in_room)
        return chosen;
    namespace memory = oa::app::mutators_memory;
    try {
        const auto values = prefs::load(*runtime.preferences_file);
        const auto key = std::string(skirmish_mutators_key);
        if (const auto it = values.find(key); it != values.end())
            if (const auto last = oa::data::mutators::parse_loadout(it->second, nullptr))
                return memory::chosen_from_loadout(*last);
    } catch (const std::exception& error) {
        write_problem(error.what());
    }
    return chosen;
}

void set_room_mutators(Runtime& runtime, const std::vector<picker::Chosen>& set) {
    const bool network = runtime.in_room && runtime.lan;
    if (network && !hosts(*runtime.lan))
        return;
    std::string error;
    auto resolved = layer::resolve_chosen(
        set, oa::data::mutator_library::list_installed(runtime.mutators_folder), error
    );
    if (!resolved) {
        runtime.pending.push_back("The mutators were not changed: " + error);
        return;
    }
    if (!runtime.launch_mutators)
        runtime.launch_mutators = {runtime.mutators, runtime.no_mutators};
    runtime.mutators = std::move(*resolved);
    runtime.no_mutators = false;
    std::string line = "Room mutators";
    for (const auto& one : runtime.mutators)
        line += ' ' + one.manifest.id;
    runtime.pending.push_back(runtime.mutators.empty() ? line + " none" : line);
    if (!network)
        return;
    runtime.lan->set_loadout(
        runtime.played_profile.get(), runtime.mutators, runtime.mutators_folder
    );
    if (auto problem = runtime.lan->resend_loadout(); !problem.empty())
        (void)connection_error(runtime, std::move(problem));
}

void set_room_brain(Runtime& runtime, int32_t slot, const brains::Choice& choice, bool every_seat) {
    if (runtime.in_room && runtime.lan) {
        auto& room = *runtime.lan;
        for (uint8_t seat = 0; seat < kRows; ++seat)
            if ((every_seat || seat == slot) && room.own_seat(seat) && room.computer(seat))
                room.brain_choices[seat] = choice;
    } else if (runtime.in_setup && runtime.setup_battle) {
        setup::choose_brain(*runtime.setup_battle, slot, choice, every_seat);
    } else {
        return;
    }
    runtime.pending.push_back(
        "Room brain " + (every_seat ? std::string("every seat") : std::to_string(slot + 1)) + ' ' +
        (choice.brain.empty() ? "builtin" : choice.brain)
    );
}

void fill_brain_feed(Runtime& runtime, oa::app::EngineServices& engine) {
    auto& pickers = pickers_of(runtime);
    pickers.brain_feed.context = &runtime;
    pickers.brain_feed.brains = kingdoms_brain_list;
    pickers.brain_feed.seat_menus = true;
    pickers.brain_feed.get_brains = [](void* context) {
        main_menu(*static_cast<Runtime*>(context));
    };
    engine.brain_picker_feed = &pickers.brain_feed;
}

layer::MutatorListHold& mutator_list_hold(Runtime& runtime) {
    return pickers_of(runtime).mutator_hold;
}

layer::BrainListHold& brain_list_hold(Runtime& runtime) {
    return pickers_of(runtime).brain_hold;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
