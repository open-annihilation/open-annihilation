// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runtime glue for the campaign package: binds the campaign object, the
// NEWGAME lists and the MSNBRIEF panel to the frontend runtime.
#include "oa/app/mutators_memory.hpp"
#include "oa/app/runtime.hpp"
#include "engine_settings_state.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/defs/unit_catalog.hpp"
#include "oa/base/text/line_break.hpp"
#include "oa/data/languages/translation.hpp"
#include "oa/ui/decoded.hpp"
#include "oa/data/defs/asset_files.hpp"

#include "oa/platform/files.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/data/campaign/campaign_assets.hpp"
#include "oa/data/campaign/campaign_file.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/core/player_setup.h"
#include "oa/netgame/match/launch.hpp"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/mission_unit_binding.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/present/world_renderer/world_camera.hpp"
#include "oa/ui/campaign/campaign.hpp"
#include "oa/ui/campaign/single_player.hpp"
#include "oa/ui/frontend/resource_palette.hpp"
#include "oa/ui/frontend/single_player_menu.hpp"
#include "oa/ui/frontend_renderer/game_text.hpp"
#include "oa/ui/frontend_renderer/main_menu_art.hpp"
#include "oa/ui/gui_input/gadget_panel.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"
#include "oa/ui/hud/player_records.hpp"
#include "map_packs.hpp"
#include "match_fault.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <iostream>
#include <system_error>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace oa::app {

/// The name an installed pack gives a map, or null when the index has no entry.
///
/// @param context the runtime
/// @param map_name the map's name, `<stem>@<id>`
/// @return the index's name; the text stays valid through the call that asks
const char* pack_index_title(void* context, const char* map_name) {
    if (context == nullptr || map_name == nullptr)
        return nullptr;
    const PackMap* found = static_cast<Runtime*>(context)->map_packs().find(map_name);
    if (found == nullptr || found->title.empty())
        return nullptr;
    return found->title.c_str();
}

namespace {

namespace campaign = oa::ui::campaign;
namespace missions = oa::data::campaign;

// Palette indices of a briefing's text by side, ARM then CORE (the sides
// after CORE take CORE's): the rows, then by HighlightColor slot the green
// highlights, which the MOREBAR caption shares, the yellow and the red.
constexpr std::array<std::array<uint8_t, 4>, 2> kBriefingTextColours{
    {{53, 51, 64, 208}, {117, 86, 82, 212}}
};
// The mission briefing's Enter and Escape keys click these, whatever the
// panel's crdefault and escdefault name.
constexpr std::string_view kBriefingEnterDefault = "Start";
// A streamed sound's delay is counted on the engine clock.
constexpr uint32_t kSoundClockTicksPerSecond = 30;
constexpr uint32_t kMillisecondsPerSecond = 1000;
constexpr std::string_view kBriefingEscapeDefault = "PrevMenu";
constexpr std::size_t kBriefingRowColour = 0;
constexpr std::size_t kBriefingMoreColour = 1;
// The briefing art's window frames: one 640 by 480 frame for each side, ARM
// first, drawn from the screen's corner over the panorama and the planet.
constexpr std::string_view kBriefingFrames = "PanMask";
// The wind and gravity lines in the SOLARSYSTEM gadget: their pens' column
// from the gadget's left, the wind line's pen row from its top, and the
// rows from one line to the next. A line loses its last characters where it
// would pass the gadget's width less its pen column and kSolarLabelRightGap.
constexpr int32_t kSolarLabelColumn = 80;
constexpr int32_t kSolarLabelFirstRow = 20;
constexpr int32_t kSolarLabelRowStep = 20;
constexpr int32_t kSolarLabelRightGap = 1;
// The widest a briefing text may be when nothing trims it.
constexpr int32_t kBriefingTextUnbounded = -1;

/// Decodes a frame of the briefing's planet art as the game draws it.
///
/// @param frame the frame
/// @return the frame's pixels and coverage; where it does not decode, its
///         size with nothing covered
oa::formats::gaf::RenderedFrame decoded_briefing_frame(const oa::formats::gaf::Frame& frame) {
    auto rendered = oa::formats::gaf::render_normal(frame);
    if (rendered.ok())
        return std::move(*rendered.frame);
    oa::formats::gaf::RenderedFrame blank;
    blank.width = frame.width;
    blank.height = frame.height;
    return blank;
}

/// Decodes every frame of a sequence of the briefing's planet art.
///
/// @param sequence the frames
/// @return the frames decoded, in the sequence's order
std::vector<oa::formats::gaf::RenderedFrame>
decoded_briefing_frames(const oa::formats::gaf::Sequence& sequence) {
    std::vector<oa::formats::gaf::RenderedFrame> frames;
    frames.reserve(sequence.frames.size());
    for (const auto& frame : sequence.frames)
        frames.push_back(decoded_briefing_frame(frame));
    return frames;
}

// A highlighted word shows in its colour for kHighlightShownMs, then in
// kHighlightFlashColour for kHighlightFlashMs, over and over from when its
// page is laid out.
constexpr uint8_t kHighlightFlashColour = 94;
constexpr uint32_t kHighlightShownMs = 1000;
constexpr uint32_t kHighlightFlashMs = 250;
// A briefing's TextRegion is drawn in its side's font: the panel's font
// records hold the small font first, then the side fonts, ARM first.
constexpr int32_t kFirstSideFontRecord = 1;
// BRIEFING.GUI opens at its authored position, over the panel below without
// darkening it.
constexpr uint32_t kInGameBriefingFlags = 0;
constexpr const char* kDefaultAiProfile = "default.txt";
// Width of the message box the mission loader's messages open in.
constexpr int32_t kMissionMessageWidth = 480;

// Messages and actions raised by package callbacks, applied by the runtime
// after the package call returns.
struct PackageEvents {
    std::vector<std::string> sounds;
    std::string message;
    std::string narration;
    uint32_t narration_delay = 0; // engine clock ticks
    uint8_t signal = campaign::signal::none;
    bool stop_narration = false;
};

struct CampaignRuntime {
    missions::CampaignFile file{};
    // The map context of a skirmish or multiplayer match.
    missions::CampaignFile map{};
    campaign::BriefingPanel panel{};
    missions::CampaignFiles files{};
    // `files` with the mission loader's messages shown in message boxes
    // (Runtime::campaign_dialog_env), and the runtime that shows them.
    missions::CampaignFiles dialog_files{};
    Runtime* dialog_owner = nullptr;
    // `files` with the campaign list's reports also written to the log
    // (campaign_list_env).
    missions::CampaignFiles list_files{};
    PackageEvents events;
    const oa::formats::fnt::Font* font = nullptr;
};

CampaignRuntime& campaign_runtime() {
    static auto* state = [] {
        auto* created = new CampaignRuntime;
        // The single-player map list's campaign object and the match's map
        // context; nothing is loaded yet, so no file services are needed.
        const missions::CampaignEnv unloaded{};
        missions::campaign_file_construct(
            &created->file, missions::SessionKind::campaign, &unloaded
        );
        missions::campaign_file_construct(
            &created->map, missions::SessionKind::skirmish, &unloaded
        );
        return created;
    }();
    return *state;
}

int32_t asset_size(void* context, const char* path) {
    // The size comes from the open resource, without reading its bytes: a
    // map's file is tens of megabytes at the largest side.
    try {
        const std::unique_ptr<oa::ResourceFile, void (*)(oa::ResourceFile*) noexcept> file(
            static_cast<oa::AssetStore*>(context)->open(path), oa::AssetStore::close
        );
        if (!file)
            return -1;
        return static_cast<int32_t>(oa::AssetStore::length(file.get()));
    } catch (const std::exception&) {
        return -1;
    }
}

int32_t asset_read(void* context, const char* path, char* buffer, uint32_t capacity) {
    try {
        const auto data = static_cast<oa::AssetStore*>(context)->read(path);
        const auto count = std::min<std::size_t>(capacity, data.bytes.size());
        // An empty file, such as one laid over a campaign to hide it, has no
        // bytes. Copying none from a null source is undefined, so copy only
        // when the file has bytes.
        if (count != 0)
            std::memcpy(buffer, data.bytes.data(), count);
        return static_cast<int32_t>(count);
    } catch (const std::exception&) {
        return -1;
    }
}

void asset_list(
    void* context,
    const char* directory,
    const char* extension,
    void (*visit)(void*, const char*),
    void* visit_context
) {
    std::vector<std::string> paths;
    try {
        paths = static_cast<oa::AssetStore*>(context)->list_effective(
            directory, std::string(".") + extension
        );
    } catch (const std::exception&) {
        return;
    }
    for (const auto& path : paths) {
        const auto slash = path.find_last_of("/\\");
        const auto name = slash == std::string::npos ? path : path.substr(slash + 1);
        visit(visit_context, name.c_str());
    }
}

int32_t asset_count(void* context, const char* pattern) {
    try {
        return static_cast<oa::AssetStore*>(context)->count_entries(pattern, false);
    } catch (const std::exception&) {
        return 0;
    }
}

void asset_find(
    void* context,
    const char* pattern,
    void (*visit)(void*, const missions::FindRecord&),
    void* user
) {
    std::vector<oa::FoundEntry> found;
    try {
        found = static_cast<oa::AssetStore*>(context)->find(pattern);
    } catch (const std::exception&) {
        return;
    }
    for (const auto& entry : found)
        visit(
            user,
            {entry.directory ? missions::kFindDirectory : 0U, 0, entry.size, entry.name.c_str()}
        );
}

void package_message(void*, const char* text) {
    campaign_runtime().events.message = text;
}

// The campaign-list reports already written this run. The list is built again
// for each side and each visit, and a report is written once.
std::set<std::string>& logged_campaign_list_messages() {
    static std::set<std::string> logged;
    return logged;
}

void write_campaign_list_message(const char* text) {
    if (text != nullptr && logged_campaign_list_messages().insert(text).second)
        std::cerr << "open-annihilation: " << text << '\n';
}

// package_message, with each text also written to the log the first time the
// run sees it: the campaign list reports every file it leaves out each time
// it is built, once per side and per visit to the panel.
void list_message(void* context, const char* text) {
    package_message(context, text);
    write_campaign_list_message(text);
}

// The same log line, without the campaign screens' message. Asking whether a
// side has a campaign must not build those screens.
void presence_message(void*, const char* text) {
    write_campaign_list_message(text);
}

// Measures a briefing's text as draw_briefing_overlays draws it: in its FNT
// font, and in the modern fonts what the Language settings give them.
int32_t measure_font(void* context, const char* text) {
    return oa::ui::frontend_renderer::measure_fnt_game_text(
        *static_cast<const oa::formats::fnt::Font*>(context), text, true
    );
}

// Loads the FNT font of a panel's font record: the font-resource record
// `ordinal` places among those after the root, whose file names a font in
// fonts/. Empty when the panel holds no such record or the font does not load.
std::optional<oa::formats::fnt::Font> load_panel_font(
    const oa::ui::gui_layout::Layout& layout,
    int32_t ordinal,
    oa::AssetStore& assets,
    const char* language
) {
    int32_t seen = 0;
    for (std::size_t index = 1; index < layout.gadgets.size(); ++index) {
        const auto& gadget = layout.gadgets[index];
        if (gadget.common.type != oa::ui::gui_layout::GadgetType::font_resource ||
            seen++ != ordinal)
            continue;
        const auto* file = std::get_if<oa::ui::gui_layout::FileResourceFields>(&gadget.fields);
        if (file == nullptr || file->filename.empty())
            return std::nullopt;
        try {
            return oa::ui::decoded::require(
                oa::formats::fnt::load_named_fnt(
                    assets, file->filename, language != nullptr ? language : ""
                ),
                file->filename
            );
        } catch (const std::exception& error) {
            std::cerr << "briefing font " << file->filename << ": " << error.what() << '\n';
            return std::nullopt;
        }
    }
    return std::nullopt;
}

int32_t lcg_random(void*) {
    return std::rand() & 0x7fff;
}

campaign::FrontendHost event_host() {
    campaign::FrontendHost host{};
    // The briefing's words in the game's language, as gamedata\translate.tdf
    // gives them.
    host.translate = [](void*, const char* text) -> const char* {
        const auto& hooks = oa::data::languages::translation_hooks();
        return hooks.translate != nullptr ? hooks.translate(hooks.context, text) : nullptr;
    };
    host.play_sound = [](void*, const char* name) {
        campaign_runtime().events.sounds.emplace_back(name);
    };
    host.message_box = [](void*, const char* text, int32_t) {
        campaign_runtime().events.message = text;
    };
    host.signal = [](void*, uint8_t value) { campaign_runtime().events.signal = value; };
    host.stop_narration = [](void*) { campaign_runtime().events.stop_narration = true; };
    host.play_narration = [](void*, const char* path, uint32_t delay) {
        campaign_runtime().events.narration = path;
        campaign_runtime().events.narration_delay = delay;
    };
    return host;
}

bool names_equal(std::string_view left, std::string_view right) {
    return left.size() == right.size() &&
           std::equal(
               left.begin(), left.end(), right.begin(), [](unsigned char a, unsigned char b) {
                   return std::tolower(a) == std::tolower(b);
               }
           );
}

// A skirmish reloads the session object for its map at Start as kind 2; the
// schema match picks the schema on the highest occupied roster slot. A
// multiplayer session's object loads the same way.
bool load_skirmish_session(
    missions::CampaignFile* session,
    oa::AssetStore& assets,
    Runtime& runtime,
    uint32_t difficulty,
    const entry::SkirmishSettings& settings,
    const std::string& map
) {
    int32_t roster = 0;
    for (std::size_t slot = 0; slot < settings.slots.size(); ++slot)
        if (settings.slots[slot].controller != entry::controller::disabled)
            roster = static_cast<int32_t>(slot) + 1;
    const missions::CampaignFiles files{
        &assets,
        asset_size,
        asset_read,
        asset_list,
        oa::data::languages::installed_translation,
        nullptr,
        oa::data::languages::installed_word(),
        nullptr,
        nullptr
    };
    missions::CampaignEnv env{&files, nullptr, static_cast<int32_t>(difficulty), roster};
    env.pack_index_name = pack_index_title;
    env.pack_index_context = &runtime;
    session->kind = missions::SessionKind::skirmish;
    return missions::campaign_load_mission_info(session, &env, map.c_str());
}

} // namespace

bool Runtime::tdf_names_equal(std::string_view left, std::string_view right) {
    return names_equal(left, right);
}

// Binds the package's file services to this runtime's asset store.
static missions::CampaignEnv campaign_env(
    oa::AssetStore& assets,
    uint32_t difficulty,
    const oa::data::match_rules::AiDifficultyNames& names
) {
    auto& state = campaign_runtime();
    // The campaign's texts in the game's language, and its language folders.
    state.files = {
        &assets,
        asset_size,
        asset_read,
        asset_list,
        oa::data::languages::installed_translation,
        package_message,
        oa::data::languages::installed_word(),
        asset_count,
        asset_find
    };
    return {&state.files, nullptr, static_cast<int32_t>(difficulty), 0, names};
}

void Runtime::clear_campaign_map_cache() {
    campaign_runtime().map.mission_name[0] = '\0';
}

void Runtime::rebind_campaign_mission() {
    auto& state = campaign_runtime();
    const auto env = campaign_env(assets_, preferences_.difficulty, difficulty_names());
    if (!missions::campaign_bind_mission(
            &state.file, &env, static_cast<int32_t>(selected_mission_index_)
        )) {
        std::string message = "the campaign mission could not be bound again";
        if (!state.events.message.empty()) {
            message.append(": ");
            message.append(state.events.message);
        }
        throw std::runtime_error(std::move(message));
    }
}

// campaign_env for the calls that list the campaigns, whose reports of the
// files the list leaves out reach the log (list_message).
static missions::CampaignEnv campaign_list_env(
    oa::AssetStore& assets,
    uint32_t difficulty,
    const oa::data::match_rules::AiDifficultyNames& names
) {
    missions::CampaignEnv env = campaign_env(assets, difficulty, names);
    auto& state = campaign_runtime();
    state.list_files = state.files;
    state.list_files.message = list_message;
    env.files = &state.list_files;
    return env;
}

namespace {

// SINGLE.GUI keeps the side and the all-missions unlock the panel reads.
campaign::CampaignSetup& single_player_setup() {
    static auto* setup = [] {
        auto* created = new campaign::CampaignSetup;
        campaign::campaign_setup_init(created);
        return created;
    }();
    return *setup;
}

// NEWGAME.GUI's setup state: the side, difficulty and list selections.
campaign::CampaignSetup& new_game_setup() {
    static auto* setup = [] {
        auto* created = new campaign::CampaignSetup;
        campaign::campaign_setup_init(created);
        return created;
    }();
    return *setup;
}

} // namespace

campaign::FrontendHost Runtime::single_player_host() {
    campaign::FrontendHost host{};
    host.context = this;
    host.play_sound = [](void* context, const char* name) {
        static_cast<Runtime*>(context)->play_ui_sound(name, 0);
    };
    host.translate = translation_hook;
    // A button's keyboard shortcut, which Spanish moves to the letter its
    // caption has (single_player_enter).
    host.set_quick_key = [](void* context, const char* name, char key) {
        if (auto* gadget = static_cast<Runtime*>(context)->widget(name))
            if (auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget->fields))
                button->quick_key = static_cast<int8_t>(key);
    };
    host.set_control_value = [](void* context, const char* name, int32_t value) {
        if (auto* gadget = static_cast<Runtime*>(context)->widget(name))
            gadget->common.active = static_cast<int8_t>(value != 0 ? 1 : 0);
    };
    host.select_cursor_animation = [](void* context, int32_t index) {
        static_cast<Runtime*>(context)->select_cursor_animation(static_cast<uint32_t>(index));
    };
    host.write_all_missions = [](void* context, bool unlocked) {
        static_cast<Runtime*>(context)->store_all_missions(unlocked);
    };
    return host;
}

void Runtime::set_widget_y(void* context, const char* name, uint8_t type, int16_t y) {
    if (auto* gadget = static_cast<Runtime*>(context)->widget(name);
        gadget != nullptr && static_cast<uint8_t>(gadget->common.type) == type)
        gadget->common.y = y;
}

void Runtime::store_all_missions(bool unlocked) {
    if (unlocked)
        preferences_.campaign_unlock_flags |= init::preference_flags::all_missions;
    else
        preferences_.campaign_unlock_flags &=
            static_cast<uint16_t>(~init::preference_flags::all_missions);
    init::write_all_missions(preferences_, *this);
}

void Runtime::enter_single_player_panel() {
    // Any Mission's picture, the bone, is a square of the base game's
    // SINGLEBG with the bone painted on it. Only the bone is drawn, so no
    // box shows round it wherever it stands, over a mod's own background
    // too. It is found at the layout's place, before the place may move.
    if (const auto* desc = screen_find(&screens_, screen_id(Screen::single_player));
        desc != nullptr && desc->assets.background != nullptr) {
        const auto files = missions::campaign_asset_files(assets_);
        std::array<char, 260> shown{};
        missions::build_variant_path(
            &files,
            shown.data(),
            shown.size(),
            oa::ui::frontend::kResourceBitmapDirectory,
            desc->assets.background,
            oa::ui::frontend::kResourceBitmapExtension
        );
        std::array<char, 260> plain{};
        missions::build_variant_path(
            nullptr,
            plain.data(),
            plain.size(),
            oa::ui::frontend::kResourceBitmapDirectory,
            desc->assets.background,
            oa::ui::frontend::kResourceBitmapExtension
        );
        std::vector<oa::Image> copies =
            oa::ui::frontend_renderer::archived_pictures(assets_, shown.data());
        if (std::string_view(plain.data()) != std::string_view(shown.data())) {
            for (auto& copy : oa::ui::frontend_renderer::archived_pictures(assets_, plain.data()))
                copies.push_back(std::move(copy));
        }
        std::vector<const oa::Image*> pictures{&resources_.background};
        for (const auto& copy : copies)
            pictures.push_back(&copy);
        static_cast<void>(oa::ui::frontend_renderer::leave_out_cut_backdrop(
            resources_,
            oa::ui::frontend::kAnyMissionControl,
            pictures,
            oa::ui::frontend_renderer::cut_backdrop_reach
        ));
    }
    auto& setup = single_player_setup();
    setup.side = static_cast<int32_t>(preferences_.side);
    setup.unlock_flags = preferences_.campaign_unlock_flags;
    setup.play_any_game = engine_settings_state().current.play_any_game;
    const auto host = single_player_host();
    campaign::single_player_enter(&setup, &host, game_language());
    typed_key_hook_ = TypedKeyHook::single_player_code;
    // Load Game, Any Mission, Skirmish and New Campaign follow what this
    // base game or mod can open, and Any Mission stands clear of the others.
    oa::ui::frontend::Panel offers_panel;
    oa::ui::frontend::panel_load_layout(offers_panel, resources_.layout);
    oa::ui::frontend::SinglePlayerOffers offers;
    offers.saved_games = offers_saved_games();
    offers.any_mission = offers_any_mission();
    offers.skirmish = offers_skirmish();
    offers.campaigns = side_has_campaign(0) || side_has_campaign(1);
    oa::ui::frontend::apply_single_player_offers(offers_panel, offers);
    for (const std::string_view entry_name : {"LoadGame", "AnyMsn", "Skirmish", "NewCamp"}) {
        const auto found = oa::ui::frontend::panel_find(offers_panel, entry_name);
        if (found < 0 || static_cast<std::size_t>(found) >= resources_.layout.gadgets.size())
            continue;
        const auto& control = offers_panel.controls[static_cast<std::size_t>(found)];
        auto& gadget = resources_.layout.gadgets[static_cast<std::size_t>(found)];
        gadget.common.active = static_cast<int8_t>(control.active);
        gadget.common.x = control.x;
        gadget.common.y = control.y;
        if (auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields))
            button->grayed_out = control.grayed != 0;
    }
}

bool Runtime::offers_saved_games() const {
    return assets_.file_size(oa::data::defs::gui_path("loadgame.gui")) != 0;
}

bool Runtime::offers_skirmish() const {
    // A game folder chosen directly keeps skirmish. Only the demo chosen as
    // the base game has no skirmish to offer.
    if (!managed_content_mounted())
        return true;
    const oa::data::content_bundles::ContentChoice choice = content_choice();
    if (!choice.error.empty())
        return true;
    return choice.base_game != "totala-demo";
}

bool Runtime::offers_any_mission() const {
    return assets_.file_size(oa::data::defs::gui_path("newgame.gui")) != 0 &&
           assets_.file_size("bitmaps/playanygame4.pcx") != 0;
}

Screen Runtime::new_campaign_screen() const {
    return offers_any_mission() ? Screen::any_mission : Screen::new_campaign;
}

// The mounted folders and archives, the language and its packs: a change of
// any of them is a different set of campaign files, and the remembered
// answers no longer apply. A mod switch builds a new runtime, whose answers
// start unread.
std::string Runtime::side_campaign_mount_key() const {
    std::string key;
    const auto append = [&key](const auto& paths) {
        for (const auto& path : paths) {
            key.push_back('\n');
            key.append(oa::platform::path_to_utf8(path));
        }
    };
    append(assets_.loose_roots());
    key.push_back('|');
    append(assets_.mount_paths());
    key.push_back('|');
    if (const char* word = game_language())
        key.append(word);
    key.push_back('|');
    append(language_pack_folders());
    for (const PackCampaign& campaign : campaign_packs_.campaigns()) {
        key.push_back('|');
        key.append(campaign.manifest.id);
    }
    return key;
}

bool Runtime::side_has_campaign(uint32_t side) {
    const std::string key = side_campaign_mount_key();
    if (!side_campaign_known_ || key != side_campaign_key_) {
        missions::CampaignFiles files{
            &assets_,
            asset_size,
            asset_read,
            asset_list,
            oa::data::languages::installed_translation,
            presence_message,
            oa::data::languages::installed_word(),
            asset_count,
            asset_find
        };
        missions::campaign_sides_present(&files, &side_campaign_arm_, &side_campaign_core_);
        side_campaign_key_ = key;
        side_campaign_known_ = true;
    }
    return side == 0 ? side_campaign_arm_ : side_campaign_core_;
}

void Runtime::enter_new_game_panel(bool any_mission) {
    // A side the game data has no campaign for, such as Core in the Total
    // Annihilation demo (1997), is grayed out, and the panel opens on the
    // other side when the preferred one has none.
    refresh_campaign_packs();
    const bool side_campaigns[2]{side_has_campaign(0), side_has_campaign(1)};
    const uint32_t other_side = preferences_.side == 0 ? 1U : 0U;
    if (!side_campaigns[preferences_.side != 0 ? 1 : 0] && side_campaigns[other_side])
        preferences_.side = other_side;
    auto& setup = new_game_setup();
    setup.side = static_cast<int32_t>(preferences_.side);
    setup.difficulty = static_cast<int32_t>(preferences_.difficulty);
    setup.unlock_flags = preferences_.campaign_unlock_flags;
    // The list matches the names in the game's side data. The base game's are
    // ARM and CORE. A profile's side names do not move them.
    campaign::copy_campaign_side_key(
        setup.side_names[0], sizeof setup.side_names[0], side_table_, 0
    );
    campaign::copy_campaign_side_key(
        setup.side_names[1], sizeof setup.side_names[1], side_table_, 1
    );
    setup.side_count = 2;
    setup.env = campaign_list_env(assets_, preferences_.difficulty, difficulty_names());
    setup.campaign = &campaign_runtime().file;
    setup.campaign_selected = 0;
    setup.mission_selected = 0;
    campaign_files_.clear();
    campaign_labels_.clear();
    campaign_shown_labels_.clear();
    campaign_mission_labels_.clear();
    campaign_mission_files_.clear();
    selected_campaign_index_ = 0;
    selected_mission_index_ = 0;
    campaign_first_visible_ = 0;
    campaign_mission_first_visible_ = 0;
    auto host = single_player_host();
    host.load_background = [](void* context, const char* name) {
        // A bitmap that cannot be read throws; whether the backdrop changed
        // is not needed.
        std::ignore =
            static_cast<Runtime*>(context)->load_named_background(name, false, false, false);
    };
    host.set_control_y = set_widget_y;
    host.set_control_height = [](void* context, const char* name, uint8_t type, int16_t height) {
        if (auto* gadget = static_cast<Runtime*>(context)->widget(name);
            gadget != nullptr && static_cast<uint8_t>(gadget->common.type) == type)
            gadget->common.height = height;
    };
    host.first_draw = [](void* context) {
        auto& runtime = *static_cast<Runtime*>(context);
        if (const auto* desc = screen_find(&runtime.screens_, screen_id(runtime.screen_));
            desc != nullptr && desc->assets.layout != nullptr)
            runtime.bind_frontend_scrolls(desc->assets.layout, desc->assets.sprites);
    };
    host.select_group = [](void* context, const char* name) {
        static_cast<Runtime*>(context)->set_button_status(name, 1);
    };
    host.focus_control = [](void* context, const char* name) {
        static_cast<Runtime*>(context)->campaign_setup_focus_ = name != nullptr ? name : "";
    };
    host.zero_sequence_origins = [](void* context, const char* name) {
        for (auto& sequence : static_cast<Runtime*>(context)->resources_.sprites.sequences)
            if (names_equal(sequence.name, name))
                for (auto& frame : sequence.frames) {
                    frame.origin_x = 0;
                    frame.origin_y = 0;
                }
    };
    host.set_list = [](void* context, const char* name, const char* entries, int32_t count) {
        auto& runtime = *static_cast<Runtime*>(context);
        std::vector<std::string> rows;
        for (int32_t row = 0; row < count; ++row, entries += std::strlen(entries) + 1)
            rows.emplace_back(entries);
        if (names_equal(name, "Campaign")) {
            runtime.campaign_labels_ = rows;
            runtime.campaign_files_.clear();
            for (const auto& label : rows)
                runtime.campaign_files_.push_back("camps/" + label + ".tdf");
            runtime.name_campaigns();
            return;
        }
        auto& file = campaign_runtime().file;
        runtime.campaign_mission_labels_ = rows;
        runtime.campaign_mission_files_.clear();
        for (int32_t row = 0; row < count; ++row) {
            char mission[missions::kCampaignNameBytes];
            if (missions::campaign_mission_file(&file, row, mission, sizeof mission))
                runtime.campaign_mission_files_.emplace_back(mission);
        }
    };
    campaign::new_game_enter(&setup, &host, any_mission);
    if (campaign_labels_.empty())
        discover_campaigns();
    else if (campaign_mission_files_.empty())
        load_campaign_missions(selected_campaign_index_);
    const char* const side_buttons[2][2]{
        {"Side0", oa::data::defs::side_name(0)}, {"Side1", oa::data::defs::side_name(1)}
    };
    for (std::size_t side = 0; side < 2; ++side)
        if (!side_campaigns[side])
            for (const char* name : side_buttons[side])
                if (auto* gadget = widget(name))
                    if (auto* button =
                            std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget->fields))
                        button->grayed_out = true;
}

void Runtime::check_single_player_code() {
    if (!offers_any_mission())
        return;
    constexpr std::size_t code_offset = 8; // the last seven of the fifteen keys the history holds
    char recent[campaign::kCheatCodeLength + 1]{};
    std::copy_n(typed_keys_.begin() + code_offset, campaign::kCheatCodeLength, recent);
    auto& setup = single_player_setup();
    setup.unlock_flags = preferences_.campaign_unlock_flags;
    const auto host = single_player_host();
    campaign::check_cheat_code(&setup, &host, recent);
}

missions::CampaignFile& Runtime::campaign_object() {
    return campaign_runtime().file;
}

missions::CampaignEnv Runtime::campaign_object_env() {
    return campaign_env(assets_, preferences_.difficulty, difficulty_names());
}

missions::CampaignEnv Runtime::campaign_dialog_env() {
    missions::CampaignEnv env = campaign_env(assets_, preferences_.difficulty, difficulty_names());
    auto& state = campaign_runtime();
    state.dialog_files = state.files;
    state.dialog_owner = this;
    state.dialog_files.message = [](void*, const char* text) {
        auto& campaign = campaign_runtime();
        campaign.events.message = text;
        std::cerr << "open-annihilation: " << text << '\n';
        if (campaign.dialog_owner != nullptr)
            campaign.dialog_owner->show_frontend_message(
                campaign.dialog_owner->translate_ui(text),
                kMissionMessageWidth,
                entry::message_show_ok,
                entry::message_fit_width
            );
    };
    env.files = &state.dialog_files;
    return env;
}

const missions::CampaignFile* Runtime::match_map_context() {
    auto& state = campaign_runtime();
    if (campaign_mission_)
        return &state.file;
    if (selected_map_name_runtime_.empty())
        return nullptr;
    const char* name = selected_map_name_runtime_.c_str();
    if (oa::formats::tdf::compare_nocase(state.map.mission_name, name) != 0) {
        const auto files = missions::campaign_asset_files(assets_);
        missions::CampaignEnv env{
            &files, nullptr, static_cast<int32_t>(preferences_.difficulty), 0
        };
        env.pack_index_name = pack_index_title;
        env.pack_index_context = this;
        if (!missions::campaign_select_mission(&state.map, &env, name)) {
            state.map.mission_name[0] = '\0';
            return nullptr;
        }
    }
    return &state.map;
}

bool Runtime::load_campaign_map(std::string_view mission_file) {
    auto stem = std::string(mission_file);
    const auto dot = stem.find_last_of('.');
    if (dot != std::string::npos)
        stem.resize(dot);
    if (stem.empty())
        return false;
    const auto tnt_data = read("maps/" + stem + ".tnt");
    const auto ota_data = read("maps/" + stem + ".ota");
    if (!tnt_data || !ota_data)
        return false;
    const std::string_view ota_text(
        reinterpret_cast<const char*>(ota_data->data()), ota_data->size()
    );
    auto parsed = oa::formats::ota::parse(ota_text);
    if (!parsed.ok())
        throw std::runtime_error(
            "cannot parse campaign mission metadata: " + parsed.error->message
        );
    auto terrain = oa::formats::tnt::parse(
        *tnt_data, oa::formats::tnt::Accepted::total_annihilation, played_map_side()
    );
    if (!terrain.ok()) {
        if (terrain.error && terrain.error->code == oa::formats::tnt::ErrorCode::dimension_limit) {
            oversized_map_name_ = stem;
            return false;
        }
        throw std::runtime_error(
            "cannot parse campaign mission terrain: " + terrain.error->message
        );
    }
    oa::formats::tdf::OwnedDocument scenario_document;
    oa::formats::tdf::ParseError scenario_error{};
    if (!scenario_document.parse(ota_text, &scenario_error))
        throw std::runtime_error(
            "cannot parse campaign scenario definitions: " +
            oa::formats::tdf::describe(scenario_error)
        );
    selected_map_metadata_ = std::move(*parsed.metadata);
    selected_ota_document_ = std::move(scenario_document);
    selected_tnt_ = std::move(*terrain.map);
    selected_tnt_revision_ = oa::present::scene::new_terrain_revision();
    selected_map_name_runtime_ = stem;
    if (unloadable_map_name_ == stem)
        unloadable_map_name_.clear();
    if (oversized_map_name_ == stem)
        oversized_map_name_.clear();
    selected_start_markers_.clear();
    for (const auto& schema : selected_map_metadata_->schemas)
        for (const auto& position : schema.start_positions)
            selected_start_markers_.push_back({1, position.index, position.x, position.z});
    if (selected_start_markers_.empty())
        selected_start_markers_.push_back({1, 0, 0, 0});
    return true;
}

void Runtime::configure_campaign_players() {
    // The mission seats its own two players in these slots. The player's
    // skirmish setup is kept, and the preferences write that instead.
    keep_player_skirmish_settings();
    const auto& file = campaign_runtime().file;
    skirmish_settings_.slot_count = 2;
    for (auto& slot : skirmish_settings_.slots)
        slot.controller = entry::controller::disabled;
    auto& human = skirmish_settings_.slots[0];
    auto& cpu = skirmish_settings_.slots[1];
    human.controller = entry::controller::human;
    human.side = preferences_.side;
    human.alliance = 0;
    human.color = 0;
    cpu.controller = entry::controller::computer;
    cpu.side = preferences_.side == 0 ? 1 : 0;
    cpu.alliance = 1;
    cpu.color = 1;
    human.metal = static_cast<int32_t>(file.metal[0]);
    human.energy = static_cast<int32_t>(file.energy[0]);
    cpu.metal = static_cast<int32_t>(file.metal[1]);
    cpu.energy = static_cast<int32_t>(file.energy[1]);
    match_local_player_ = 0;
    state_.player_count = 2;
}

void Runtime::spawn_campaign_units() {
    const auto& file = campaign_runtime().file;
    if (!match_)
        return;
    if (file.units == nullptr && file.unit_count != 0)
        throw std::runtime_error("campaign schema has no unit list");
    // Mission start: the schema's units and their scripts, then the
    // view on the schema's first start position.
    if (!oa::sim::match_runtime::create_mission_units(*match_, file.units, file.unit_count)) {
        raise_match_fault(*match_);
        throw std::runtime_error("campaign mission units were not created");
    }
    camera_->start_battle();
    std::size_t placed = 0;
    for (const auto& slot : match_->world().slots)
        if (slot.unit_index != 0 && slot.record.type_index != 0)
            ++placed;
    // The eleventh slot record has no player to take its side.
    for (std::size_t player = 0; player < match_->world().players.size(); ++player) {
        const auto& setup = skirmish_settings_.slots[player];
        if (setup.controller != entry::controller::disabled)
            match_->world().players[player].setup_side = static_cast<uint8_t>(setup.side);
    }
    // A mission grants its resources as start storage and stores.
    oa::ui::hud::MissionResources resources{};
    static_assert(sizeof file.metal == sizeof resources.metal);
    static_assert(sizeof file.energy == sizeof resources.energy);
    std::memcpy(resources.metal, file.metal, sizeof resources.metal);
    std::memcpy(resources.energy, file.energy, sizeof resources.energy);
    oa::ui::hud::set_starting_resources(
        match_->state(), oa::data::campaign::SessionKind::campaign, &resources, nullptr
    );
    status_ = "Campaign mission " + selected_map_name_runtime_ + " with " + std::to_string(placed) +
              " placed units.";
    std::cerr << status_ << '\n';
}

std::string Runtime::session_ai_profile_path() {
    if (campaign_mission_) {
        const char* path =
            missions::campaign_path(&campaign_runtime().file, missions::CampaignPath::ai_profile);
        return path != nullptr ? path : std::string();
    }
    if (selected_map_name_runtime_.empty())
        return {};
    auto session = std::make_unique<missions::CampaignFile>();
    missions::campaign_file_init(session.get());
    std::string path;
    if (load_skirmish_session(
            session.get(),
            assets_,
            *this,
            preferences_.difficulty,
            skirmish_settings_,
            selected_map_name_runtime_
        ))
        if (const char* resolved =
                missions::campaign_path(session.get(), missions::CampaignPath::ai_profile))
            path = resolved;
    missions::campaign_file_free(session.get());
    return path;
}

std::string Runtime::session_schema() {
    if (campaign_mission_)
        return campaign_runtime().file.schema;
    if (selected_map_name_runtime_.empty())
        return {};
    auto session = std::make_unique<missions::CampaignFile>();
    missions::campaign_file_init(session.get());
    std::string schema;
    if (load_skirmish_session(
            session.get(),
            assets_,
            *this,
            preferences_.difficulty,
            skirmish_settings_,
            selected_map_name_runtime_
        ))
        schema = session->schema;
    missions::campaign_file_free(session.get());
    return schema;
}

void Runtime::campaign_session_rules(int32_t (&record)[4]) {
    missions::campaign_session_record(&campaign_runtime().file, record);
}

void Runtime::mark_campaign_units(oa::UnitDef* headers, uint32_t count) {
    auto& state = campaign_runtime();
    if (campaign::load_unit_availability(headers, count, &state.file, &state.files))
        return;
    // Without a use-only file every unit stays buildable. One that is there
    // but cannot be read leaves them buildable too, and is reported.
    const char* path = missions::campaign_path(&state.file, missions::CampaignPath::use_only);
    if (path != nullptr && state.files.size != nullptr &&
        state.files.size(state.files.context, path) >= 0)
        std::cerr << "use-only file " << path << " unreadable; every unit stays buildable\n";
}

void Runtime::load_mission_features(
    std::span<const oa::formats::tdf::OwnedDocument> documents,
    const oa::sim::map_runtime::FeatureDefHost& host
) {
    mission_features_.clear();
    // A resumed save's Features section places every feature.
    if (resuming_saved_game())
        return;
    const auto copy = [this](const missions::CampaignFile& file) {
        mission_features_.assign(
            static_cast<std::size_t>(file.features != nullptr ? file.feature_count : 0), {}
        );
        for (std::size_t index = 0; index < mission_features_.size(); ++index) {
            const auto& source = file.features[index];
            auto& placement = mission_features_[index];
            static_assert(sizeof placement.name == sizeof source.name);
            std::memcpy(placement.name, source.name, sizeof placement.name);
            placement.x = source.x;
            placement.z = source.z;
        }
    };
    if (campaign_mission_) {
        copy(campaign_runtime().file);
    } else if (!selected_map_name_runtime_.empty()) {
        auto session = std::make_unique<missions::CampaignFile>();
        missions::campaign_file_init(session.get());
        if (load_skirmish_session(
                session.get(),
                assets_,
                *this,
                preferences_.difficulty,
                skirmish_settings_,
                selected_map_name_runtime_
            ))
            copy(*session);
        missions::campaign_file_free(session.get());
    }
    for (const auto& placement : mission_features_) {
        const std::string_view name(
            placement.name, ::strnlen(placement.name, sizeof placement.name)
        );
        if (name.empty())
            continue;
        const auto loaded =
            oa::sim::map_runtime::find_or_load_feature(feature_table_, documents, name, &host);
        if (!loaded.ok())
            throw std::runtime_error(
                "cannot load schema feature '" + std::string(name) + "': " + loaded.error->message
            );
    }
}

void Runtime::place_mission_feature_draws() {
    if (!match_ || mission_features_.empty())
        return;
    sync_dead_feature_draws();
    auto& world = match_->state();
    const auto drawn = [&](int32_t cell_x, int32_t cell_z, uint16_t index) {
        const auto same = [&](const auto& draw) {
            return draw.cell_x == cell_x && draw.cell_z == cell_z && draw.feature_index == index;
        };
        return std::any_of(match_features_.begin(), match_features_.end(), same) ||
               std::any_of(match_gaf_features_.begin(), match_gaf_features_.end(), same);
    };
    for (const auto& placement : mission_features_) {
        const std::string_view name(
            placement.name, ::strnlen(placement.name, sizeof placement.name)
        );
        if (name.empty())
            continue;
        const auto index = oa::sim::map_runtime::find_feature_index(feature_table_, name);
        if (index >= world.feature_def_count)
            continue;
        int32_t cell_x = 0;
        int32_t cell_z = 0;
        oa::sim::feature_runtime::feature_placement_cell(
            world.feature_defs[index], placement, &cell_x, &cell_z
        );
        const auto* plot = oa::world_plot(&world, cell_x, cell_z);
        if (plot != nullptr && plot->feature == index && !drawn(cell_x, cell_z, index))
            place_catalog_feature_draw(cell_x, cell_z, index);
    }
}

Runtime::ComputerProfileFile Runtime::computer_profile_file() {
    ComputerProfileFile file;
    auto take = [&](const std::string& path) {
        const std::optional<std::vector<uint8_t>> bytes = assets_.load_file_contents(path);
        if (!bytes)
            return false;
        file.path = path;
        file.text.assign(bytes->begin(), bytes->end());
        return true;
    };
    if (const auto path = session_ai_profile_path(); !path.empty() && take(path))
        return file;
    take(oa::data::defs::data_path(oa::data::defs::DataDirectory::ai, kDefaultAiProfile));
    return file;
}

namespace {

/// The profile lines `report_computer_profile_faults` logs, and the path they name.
struct ProfileFaults {
    const std::string* path{};        ///< the profile's path
    const oa::World* world{};         ///< the match, whose unit types name the units
    std::vector<std::string> lines{}; ///< one log line per weight or limit line without a number
};

/// Adds the log line of one profile line that gives no number.
///
/// @param context the ProfileFaults being filled
/// @param line a line of the profile
void note_profile_fault(void* context, const oa::sim::ai::ProfileLine& line) noexcept {
    if (!oa::sim::ai::computer_profile_line_lacks_number(line))
        return;
    auto& faults = *static_cast<ProfileFaults*>(context);
    try {
        std::string written;
        for (uint32_t index = 0; index < line.count; ++index) {
            if (index != 0)
                written += ' ';
            written += line.words[index];
        }
        std::string command(line.words[0]);
        std::transform(command.begin(), command.end(), command.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        const std::string name(line.words[1]);
        const std::string reading = command == "weight"
                                        ? "the weight of " + name + " is multiplied by 0"
                                        : name + " is limited to 0";
        const std::string head = "open-annihilation: computer players: " + *faults.path + " line " +
                                 std::to_string(line.number) + " \"" + written + "\"";
        if (oa::sim::ai::computer_profile_line_skipped(line, *faults.world))
            faults.lines.push_back(
                head + " writes a name with a space in it, so the line is skipped, where in 3.1c " +
                reading
            );
        else
            faults.lines.push_back(
                head + " has no number after " + name + ", so " + reading + ", as in 3.1c"
            );
    } catch (const std::exception&) {
        // A line that cannot be written out is left unlogged; the profile applies all the same.
    }
}

} // namespace

void Runtime::report_computer_profile_faults(const ComputerProfileFile& file) {
    if (!match_ || file.text.empty())
        return;
    const auto& players = match_->state().game.players;
    const bool computer =
        std::any_of(std::begin(players), std::end(players), [](const oa::Player& player) {
            return player.in_use != 0 && player.status == OA_PLAYER_STATUS_COMPUTER;
        });
    if (!computer)
        return;
    ProfileFaults faults;
    faults.path = &file.path;
    faults.world = &match_->state();
    oa::sim::ai::computer_profile_lines(file.text, note_profile_fault, &faults);
    for (const std::string& line : faults.lines)
        report_data_fault(line);
}

void Runtime::clear_brain_start_notes() {
    brain_starts_noted_ = false;
    brain_start_rule_ = oa::data::brain_facts::StartRule::unknown;
    brain_map_starts_.clear();
    brain_player_start_.fill(-1);
    brain_player_placed_.fill(false);
    brain_start_from_map_ = false;
    brain_start_from_commander_ = false;
}

void Runtime::note_brain_map_starts() {
    brain_map_starts_.clear();
    for (const oa::sim::unit_spawn::StartMarker& marker : selected_start_markers_) {
        if (marker.kind != 1)
            continue;
        oa::data::brain_facts::MapStart stored;
        stored.index = marker.index;
        stored.x = marker.x;
        stored.z = marker.z;
        brain_map_starts_.push_back(stored);
    }
}

void Runtime::note_campaign_map_starts() {
    brain_map_starts_.clear();
    const auto& file = campaign_runtime().file;
    if (file.rules == nullptr)
        return;
    for (int32_t rule_index = 0; rule_index < file.rule_count; ++rule_index) {
        const missions::MissionRule& rule = file.rules[rule_index];
        if (rule.type != missions::MissionRuleType::start_position)
            continue;
        oa::data::brain_facts::MapStart stored;
        stored.index = rule.index;
        stored.x = rule.x;
        stored.z = rule.z;
        brain_map_starts_.push_back(stored);
    }
}

void Runtime::remember_brain_player_start(
    uint8_t player, int32_t start_index, bool map_placed, bool placed_here
) {
    if (player >= OA_PLAYER_COUNT)
        return;
    if (!placed_here && brain_player_placed_[player])
        return;
    if (start_index < 0 || start_index > 32767)
        brain_player_start_[player] = -1;
    else
        brain_player_start_[player] = static_cast<int16_t>(start_index);
    if (!placed_here)
        return;
    brain_player_placed_[player] = true;
    if (map_placed)
        brain_start_from_map_ = true;
    else
        brain_start_from_commander_ = true;
}

void Runtime::publish_brain_starts(bool fixed_by_setup) {
    bool every_here = true;
    bool any_player = false;
    if (match_ != nullptr) {
        oa::World& world = match_->state();
        for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
            oa::Player& record = world.game.players[player];
            if (record.in_use == 0)
                continue;
            const oa::PlayerSetupInfo* info = oa::world_player_info(&world, &record);
            if (info != nullptr && (info->options & OA_SETUP_OPTION_WATCHER) != 0)
                continue;
            any_player = true;
            if (!brain_player_placed_[player])
                every_here = false;
        }
    }
    const bool map_only =
        any_player && every_here && brain_start_from_map_ && !brain_start_from_commander_;
    if (campaign_mission_ || map_only)
        brain_start_rule_ = oa::data::brain_facts::StartRule::fixed;
    else if (fixed_by_setup)
        brain_start_rule_ = oa::data::brain_facts::StartRule::fixed;
    else
        brain_start_rule_ = oa::data::brain_facts::StartRule::random;
    brain_starts_noted_ = true;
    if (match_ == nullptr || !match_->seat_state())
        return;
    oa::sim::brains::publish_match_starts(
        *match_, brain_start_rule_, brain_map_starts_, brain_player_start_
    );
}

void Runtime::publish_replay_starts(const std::array<int32_t, OA_PLAYER_COUNT>& dealt) {
    if (match_ == nullptr || !match_->seat_state() || !selected_map_metadata_)
        return;
    const oa::World& world = match_->state();
    int32_t seated = 0;
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
        const oa::Player& record = world.game.players[player];
        const oa::PlayerSetupInfo* info = oa::world_player_info(&world, &record);
        if (record.in_use == 0 || info == nullptr)
            continue;
        if ((info->options & OA_SETUP_OPTION_WATCHER) != 0)
            continue;
        ++seated;
    }
    const oa::formats::ota::Schema* schema =
        oa::formats::ota::select_multiplayer_schema(*selected_map_metadata_, seated);
    if (schema == nullptr || schema->start_positions.empty())
        return;
    std::vector<oa::data::brain_facts::MapStart> starts;
    starts.reserve(schema->start_positions.size());
    for (const oa::formats::ota::StartPosition& position : schema->start_positions) {
        oa::data::brain_facts::MapStart stored;
        stored.index = position.index;
        stored.x = position.x;
        stored.z = position.z;
        starts.push_back(stored);
    }
    // The host's lobby block says whether the starts were fixed. No host
    // block, or a block with the bit clear, is random.
    oa::data::brain_facts::StartRule rule = oa::data::brain_facts::StartRule::random;
    if (const oa::PlayerSetupInfo* host = oa::netgame::match::launch_host_info(&match_->state())) {
        if ((host->options & OA_SETUP_OPTION_FIXED_LOCATIONS) != 0)
            rule = oa::data::brain_facts::StartRule::fixed;
    }
    std::array<int16_t, OA_PLAYER_COUNT> indices{};
    indices.fill(-1);
    if (rule == oa::data::brain_facts::StartRule::fixed) {
        for (std::size_t player = 0; player < indices.size(); ++player) {
            const int32_t index = dealt[player];
            if (index >= 0 && index <= 32767)
                indices[player] = static_cast<int16_t>(index);
        }
    }
    oa::sim::brains::publish_replay_start_list(*match_, rule, starts, indices);
}

int32_t Runtime::replay_schema_start_nearest(int32_t x, int32_t z) const {
    if (match_ == nullptr || !selected_map_metadata_)
        return -1;
    const oa::World& world = match_->state();
    int32_t seated = 0;
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
        const oa::Player& record = world.game.players[player];
        const oa::PlayerSetupInfo* info = oa::world_player_info(&world, &record);
        if (record.in_use == 0 || info == nullptr)
            continue;
        if ((info->options & OA_SETUP_OPTION_WATCHER) != 0)
            continue;
        ++seated;
    }
    const oa::formats::ota::Schema* schema =
        oa::formats::ota::select_multiplayer_schema(*selected_map_metadata_, seated);
    if (schema == nullptr || schema->start_positions.empty())
        return -1;
    int32_t best_index = -1;
    uint64_t best_distance = ~uint64_t{0};
    for (const oa::formats::ota::StartPosition& position : schema->start_positions) {
        const int64_t dx = static_cast<int64_t>(position.x) - x;
        const int64_t dz = static_cast<int64_t>(position.z) - z;
        const uint64_t distance = static_cast<uint64_t>(dx * dx) + static_cast<uint64_t>(dz * dz);
        if (best_index < 0 || distance < best_distance ||
            (distance == best_distance && position.index < best_index)) {
            best_distance = distance;
            best_index = position.index;
        }
    }
    return best_index;
}

void Runtime::configure_computer_players() {
    if (!match_)
        return;
    brain_game_facts_stored_ = false;
    clear_brain_start_notes();
    // The facts read every AI profile and the map's mission file, so a match
    // no brain can be seated in does without them.
    bool brain_may_play = !options_.brain_shadow.empty() ||
                          (pending_brain_seats_.has_value() && !pending_brain_seats_->empty());
    for (const std::optional<BrainSeatChoice>& choice : brain_seat_choices_)
        brain_may_play = brain_may_play || choice.has_value();
    if (brain_may_play)
        store_brain_game_facts();
    install_brain_log_hooks();
    // Every type's build list as the game holds it, its CANBUILD entries then
    // the download menus': per type, a count then its ids.
    const auto& tables = unit_table_.tables;
    std::vector<uint16_t> lists;
    for (uint32_t type = 0; type < tables.count; ++type) {
        const auto& unit = tables.records[type];
        const uint16_t* ids = oa::data::defs::unit_def_build_ids(&tables, unit);
        const uint32_t count = ids != nullptr ? unit.build_id_count : 0;
        lists.push_back(static_cast<uint16_t>(count));
        lists.insert(lists.end(), ids, ids + count);
    }
    const ComputerProfileFile profile = computer_profile_file();
    report_computer_profile_faults(profile);
    if (!oa::sim::ai::configure_match_computer_players(
            *match_, profile.text, lists, campaign_mission_
        ))
        throw std::runtime_error("cannot store the computer players' profile and build lists");
    if (tables.build_menu_runs != nullptr &&
        !oa::sim::ai::set_match_build_menus(
            *match_, std::span<const uint16_t>(tables.build_menu_runs, tables.build_menu_run_length)
        ))
        throw std::runtime_error("cannot store the players' build menus");
    take_pending_brain_seats();
}

void Runtime::store_brain_game_facts() {
    if (!match_ || brain_game_facts_stored_)
        return;
    oa::sim::brains::set_match_game_facts(*match_, brain_game_facts());
    brain_game_facts_stored_ = true;
}

void Runtime::reload_computer_profiles() {
    if (!match_)
        return;
    const ComputerProfileFile profile = computer_profile_file();
    report_computer_profile_faults(profile);
    if (oa::sim::ai::reload_match_computer_profiles(*match_, profile.text))
        return;
    status_ = "ReloadAIProfiles: cannot store the computer players' profile";
    std::cerr << "open-annihilation: " << status_ << '\n';
}

std::optional<std::array<int32_t, 2>> Runtime::campaign_start_view() {
    if (!campaign_mission_ || !match_)
        return std::nullopt;
    const auto& file = campaign_runtime().file;
    if (file.rules == nullptr || file.rule_count <= 0)
        return std::nullopt;
    std::vector<oa::present::world_renderer::StartEntry> entries(
        static_cast<std::size_t>(file.rule_count)
    );
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const auto& rule = file.rules[index];
        entries[index] = {static_cast<int32_t>(rule.type), rule.index, rule.x, rule.z};
    }
    auto view = std::make_unique<oa::Game>();
    const auto& game = match_->state().game;
    view->map_pixel_width = game.map_pixel_width;
    view->map_pixel_height = game.map_pixel_height;
    view->viewport_width = kBattlefieldWidth;
    view->viewport_height = kBattlefieldHeight;
    view->camera_x = static_cast<uint32_t>(match_camera_x_);
    view->camera_y = static_cast<uint32_t>(match_camera_z_);
    oa::present::world_renderer::camera_to_start_entry(*view, entries.data(), file.rule_count);
    return std::array{static_cast<int32_t>(view->camera_x), static_cast<int32_t>(view->camera_y)};
}

void Runtime::load_campaign_missions(std::size_t campaign_index) {
    campaign_mission_labels_.clear();
    campaign_mission_files_.clear();
    selected_mission_index_ = 0;
    campaign_mission_first_visible_ = 0;
    if (campaign_index >= campaign_labels_.size())
        return;
    show_campaign_pack(campaign_labels_[campaign_index]);
    auto& state = campaign_runtime();
    const auto env = campaign_env(assets_, preferences_.difficulty, difficulty_names());
    if (!missions::campaign_load_file(
            &state.file, &env, campaign_labels_[campaign_index].c_str()
        )) {
        std::cerr << "campaign file unavailable: " << state.events.message << '\n';
        return;
    }
    // The missions as players see them in the game's language.
    auto names =
        std::make_unique<char[][missions::kCampaignNameBytes]>(missions::kMaxCampaignMissions);
    const auto count = missions::campaign_load_mission_titles(
        &state.file, game_language(), names.get(), missions::kMaxCampaignMissions
    );
    for (int32_t index = 0; index < count && index < missions::kMaxCampaignMissions; ++index) {
        char file[missions::kCampaignNameBytes];
        if (!missions::campaign_mission_file(&state.file, index, file, sizeof(file)))
            continue;
        campaign_mission_labels_.emplace_back(names[index]);
        campaign_mission_files_.emplace_back(file);
    }
    if (first_draw_after_setup(screen_))
        fill_frontend_list("Missions", campaign_mission_labels_.size());
}

void Runtime::discover_campaigns() {
    campaign_files_.clear();
    campaign_labels_.clear();
    selected_campaign_index_ = 0;
    campaign_first_visible_ = 0;
    refresh_campaign_packs();
    const auto env = campaign_list_env(assets_, preferences_.difficulty, difficulty_names());
    const uint8_t side = preferences_.side == 0 ? uint8_t{0} : uint8_t{1};
    char side_key[campaign::kSideNameBytes];
    campaign::copy_campaign_side_key(side_key, sizeof side_key, side_table_, side);
    std::vector<char> names(64 * 1024);
    const auto count =
        missions::campaign_load_names(env.files, side_key, names.data(), names.size());
    const char* entry = names.data();
    for (int32_t i = 0; i < count; ++i) {
        campaign_labels_.emplace_back(entry);
        campaign_files_.push_back("camps/" + campaign_labels_.back() + ".tdf");
        entry += std::strlen(entry) + 1;
    }
    name_campaigns();
    const std::string preferred = campaign::campaign_default_title(side_table_, side);
    for (std::size_t i = 0; i < campaign_labels_.size(); ++i)
        if (names_equal(campaign_labels_[i], preferred)) {
            selected_campaign_index_ = i;
            break;
        }
    if (first_draw_after_setup(screen_)) {
        fill_frontend_list("Campaign", campaign_labels_.size());
        select_frontend_list_row("Campaign", selected_campaign_index_);
    }
    load_campaign_missions(selected_campaign_index_);
}

void Runtime::activate_campaign_gadget() {
    if (!hovered_ || *hovered_ >= resources_.layout.gadgets.size())
        return;
    const auto name = resources_.layout.gadgets[*hovered_].common.name;
    // The pressed control takes the keyboard focus, so Up and Down leave the
    // lists alone after a button.
    campaign_setup_focus_ = name;
    const bool previous = names_equal(name, "PrevMenu");
    if (previous || names_equal(name, "Difficulty")) {
        auto& setup = new_game_setup();
        const auto host = single_player_host();
        campaign::campaign_setup_click(&setup, &host, name.c_str());
        if (previous) {
            load(Screen::single_player);
            return;
        }
        preferences_.difficulty = static_cast<uint32_t>(setup.difficulty);
        write_number(init::general_section, "Difficulty", preferences_.difficulty);
        flush_preferences();
        sync_campaign_option_widgets();
        rebuild_surface();
        return;
    }
    // The side buttons, emblem or name, pick their side.
    if (name == "Side0" || name == oa::data::defs::side_name(0)) {
        pick_campaign_side(0);
        return;
    }
    if (name == "Side1" || name == oa::data::defs::side_name(1)) {
        pick_campaign_side(1);
        return;
    }
    if (name == "Start")
        start_campaign_setup();
}

void Runtime::pick_campaign_side(uint32_t side) {
    const uint8_t picked = side == 0 ? uint8_t{0} : uint8_t{1};
    set_button_status(oa::data::defs::side_name(picked), 1);
    set_button_status(picked == 0 ? "Side0" : "Side1", 1);
    auto host = single_player_host();
    host.light_button = [](void* context, const char* name, int32_t level) {
        if (auto* gadget = static_cast<Runtime*>(context)->widget(name))
            gadget->common.foreground_color = static_cast<uint16_t>(level);
    };
    campaign::announce_side_pick(picked, &host);
    preferences_.side = picked;
    write_number(init::general_section, "side", picked);
    flush_preferences();
    // The Campaign list plays its own sound as it refills: on every pick of
    // Arm, and on a pick of Core where the screen lists the campaigns.
    if (picked == 0 || !new_game_setup().fixed_side_campaign)
        play_ui_sound("smlbutton", 0);
    discover_campaigns();
    sync_campaign_option_widgets();
    rebuild_surface();
}

void Runtime::fade_campaign_buttons() {
    if (screen_ != Screen::new_campaign && screen_ != Screen::any_mission)
        return;
    const uint32_t tick = frontend_tick();
    if (static_cast<int32_t>(tick - campaign_light_tick_) < 1)
        return;
    campaign_light_tick_ = tick;
    for (auto& gadget : resources_.layout.gadgets)
        if (gadget.common.type == oa::ui::gui_layout::GadgetType::button &&
            gadget.common.foreground_color != 0)
            gadget.common.foreground_color =
                static_cast<uint16_t>(campaign::faded_button_light(gadget.common.foreground_color));
}

void Runtime::name_campaigns() {
    campaign::FrontendHost host;
    host.context = this;
    host.translate = translation_hook;
    campaign_shown_labels_.clear();
    campaign_shown_labels_.reserve(campaign_labels_.size());
    for (const std::string& label : campaign_labels_) {
        std::string title = campaign_title(label);
        campaign_shown_labels_.push_back(
            title.empty() ? campaign::shown_campaign_name(&host, label) : std::move(title)
        );
    }
}

bool Runtime::select_campaign_list_row(std::string_view gadget_name, float canvas_y) {
    const auto* list = widget(std::string(gadget_name));
    if (list == nullptr)
        return false;
    auto item_height =
        static_cast<std::size_t>(oa::formats::fnt::line_height(resources_.font)) + 1U;
    if (const auto* fields = std::get_if<oa::ui::gui_layout::ListBoxFields>(&list->fields);
        fields != nullptr && fields->item_height > 0)
        item_height = static_cast<std::size_t>(fields->item_height);
    const auto local_y = static_cast<int32_t>(canvas_y) - list->common.y - 2;
    if (local_y < 0 || item_height == 0)
        return false;
    // A list its scroll bar scrolls picks as 3.1c does, from the row it shows first.
    const auto bound = frontend_list_first(gadget_name).has_value();
    const auto picked = bound ? frontend_list_row_at(gadget_name, canvas_y) : std::nullopt;
    if (bound && !picked)
        return false;
    const auto row = static_cast<std::size_t>(local_y) / item_height;
    if (gadget_name == "Campaign") {
        const auto index = picked ? *picked : campaign_first_visible_ + row;
        if (index >= campaign_files_.size())
            return false;
        // Only a press that changes the campaign refills the Missions list;
        // one on the selected row keeps the chosen mission.
        const bool changed = index != selected_campaign_index_;
        selected_campaign_index_ = index;
        select_frontend_list_row("Campaign", index);
        if (changed)
            load_campaign_missions(index);
        rebuild_surface();
        return true;
    }
    const auto index = picked ? *picked : campaign_mission_first_visible_ + row;
    if (index >= campaign_mission_files_.size())
        return false;
    selected_mission_index_ = index;
    select_frontend_list_row("Missions", index);
    rebuild_surface();
    return true;
}

void Runtime::step_campaign_list(bool forward) {
    const auto campaigns = names_equal(campaign_setup_focus_, "Campaign");
    if (!campaigns && !names_equal(campaign_setup_focus_, "Missions"))
        return;
    const auto row = step_frontend_list_row(campaign_setup_focus_, forward);
    if (!row)
        return;
    if (campaigns && *row < campaign_files_.size()) {
        // Any Mission refills its Missions list on every step, even one that
        // stays at either end; a new campaign lists no missions.
        const bool moved = *row != selected_campaign_index_;
        selected_campaign_index_ = *row;
        if (moved || screen_ == Screen::any_mission)
            load_campaign_missions(*row);
    } else if (!campaigns && *row < campaign_mission_files_.size()) {
        selected_mission_index_ = *row;
    }
    rebuild_surface();
}

std::string Runtime::resolve_campaign_mission_file() {
    if (campaign_mission_files_.empty())
        discover_campaigns();
    if (selected_mission_index_ < campaign_mission_files_.size())
        return campaign_mission_files_[selected_mission_index_];
    return {};
}

void Runtime::play_briefing_narration(std::string_view narration, uint32_t delay) {
    if (options_.mute || narration.empty())
        return;
    std::string error;
    if (!audio_player_.play_stream(
            narration, delay * kMillisecondsPerSecond / kSoundClockTicksPerSecond, error
        ))
        std::cerr << "briefing narration: " << error << '\n';
}

void Runtime::stop_briefing_audio() {
    audio_player_.stop_stream();
}

bool Runtime::briefing_in_modern_fonts() const {
    return missions::campaign_briefing_text(&campaign_runtime().file) != nullptr &&
           oa::present::game_text_hooks().draw != nullptr &&
           oa::present::game_text_settings().style.modern_fonts;
}

campaign::BriefingRegion Runtime::briefing_region() {
    const auto* text_region = widget("TextRegion");
    const auto& font = briefing_text_font();
    auto line_height = static_cast<int32_t>(oa::formats::fnt::line_height(font));
    int32_t row_reach = 0;
    // A briefing the modern fonts draw takes their line's height: a
    // Chinese, Japanese or Korean one that of its ideographs, which may
    // stand taller than the font's letters, any other that of a capital.
    // In Chinese, Japanese or Korean the rows are spaced to hold it, and
    // in every language the page holds the rows whose line, standing on the
    // font's baseline, ends inside the region.
    const char* text = missions::campaign_briefing_text(&campaign_runtime().file);
    const bool in_modern_fonts = briefing_in_modern_fonts();
    if (in_modern_fonts) {
        const bool wide = oa::base::text::has_wide_script(text);
        if (const auto layers = oa::present::modern_text(
                wide ? "\xE4\xB8\xAD" : "H",
                oa::ui::frontend_renderer::fnt_font_face(font),
                1,
                std::min(
                    oa::present::held_text_size(oa::present::game_text_settings().style.size),
                    oa::present::game_font_text_size
                ),
                false
            )) {
            if (wide)
                line_height = std::max(line_height, layers->height);
            row_reach = oa::ui::frontend_renderer::fnt_font_baseline(font) - layers->baseline +
                        layers->height;
        }
    }
    // A row the modern fonts draw keeps a hyphen it breaks at. They draw a
    // text whole, with the setting off too, when it holds a letter the game
    // font lacks (Bengali's), though its rows are laid out as the game
    // font's; those rows keep the hyphen as well.
    const bool keep_hyphen =
        in_modern_fonts ||
        (text != nullptr && oa::present::game_text_hooks().draw != nullptr &&
         oa::present::drawn_whole_in_modern_fonts(
             oa::present::decode_game_text(text, oa::present::game_text_settings().utf8),
             oa::ui::frontend_renderer::fnt_font_characters(font)
         ));
    return {
        text_region != nullptr ? text_region->common.x : 0,
        text_region != nullptr ? text_region->common.y : 0,
        text_region != nullptr ? text_region->common.height : 0,
        line_height,
        row_reach,
        keep_hyphen
    };
}

int32_t Runtime::briefing_wrap_width() {
    const auto* text_region = widget("TextRegion");
    if (text_region == nullptr)
        return 0;
    // 3.1c wraps a briefing at its TextRegion's width though the rows start
    // campaign::kRowInset in, and the font's letters, broken at spaces, keep
    // inside. A row the modern fonts draw wraps at the width it has, so that
    // its last letter and that letter's shadow stay inside the region. The
    // modern fonts draw shaped letters (Bengali's) with the setting off too,
    // and those letters fill the width they measure, so their rows wrap at
    // the width they have as well.
    const bool shaped_letters =
        shown_language().needs == oa::data::languages::TextNeeds::text_shaping;
    return briefing_in_modern_fonts() || shaped_letters
               ? text_region->common.width - campaign::kRowInset
               : text_region->common.width;
}

void Runtime::show_mission_briefing() {
    briefing_parent_ = screen_ == Screen::any_mission || screen_ == Screen::campaign_end
                           ? screen_
                           : Screen::new_campaign;
    if (campaign_mission_files_.empty())
        discover_campaigns();
    auto& state = campaign_runtime();
    show_campaign_pack(state.file.campaign_name);
    if (refuse_campaign_pack(state.file.campaign_name))
        return;
    const auto env = campaign_env(assets_, preferences_.difficulty, difficulty_names());
    if (state.file.campaign_name[0] == '\0' ||
        !missions::campaign_bind_mission(
            &state.file, &env, static_cast<int32_t>(selected_mission_index_)
        )) {
        status_ = state.events.message.empty() ? "No campaign mission is selected."
                                               : state.events.message;
        return;
    }
    const auto bg = preferences_.side == 0 ? "bitmaps/mbriefarm.pcx" : "bitmaps/mbriefcor.pcx";
    renderer::ScreenAssetNames names{
        oa::data::defs::gui_path("msnbrief.gui"),
        bg,
        "palettes/guipal.pal",
        "anims/commongui.gaf",
        "anims/commongui.gaf"
    };
    resources_ = renderer::load_screen(assets_, names);
    set_menu_gui(names.layout);
    const auto& art = campaign::planet_art(
        campaign::briefing_planet_index(
            missions::campaign_planet(&state.file), static_cast<int32_t>(preferences_.side)
        )
    );
    widget_sprites_.clear();
    widget_gaf_frames_.clear();
    widget_text_stages_.clear();
    widget_caption_only_.clear();
    briefing_art_ = {};
    const auto files =
        oa::data::defs::asset_store_files(&assets_, oa::data::defs::AssetLimit::file);
    uint8_t* planet_gaf = nullptr;
    uint32_t planet_gaf_size = 0;
    if (oa::data::defs::read_named_gaf(
            &files, oa::data::defs::gui_gaf_directory, art.gaf, &planet_gaf, &planet_gaf_size
        )) {
        try {
            const auto parsed = oa::formats::gaf::parse({planet_gaf, planet_gaf_size});
            if (parsed.ok())
                for (auto& sequence : parsed.archive->sequences) {
                    if (names_equal(sequence.name, art.panorama)) {
                        widget_sprites_["PANORAMA"] = {
                            renderer::SpriteArchive::screen, sequence.name
                        };
                        briefing_art_.panorama = decoded_briefing_frames(sequence);
                        briefing_art_.strip_width = 0;
                        for (const auto& frame : sequence.frames)
                            briefing_art_.strip_width += frame.width;
                    }
                    if (names_equal(sequence.name, art.rotation)) {
                        widget_sprites_["PLANET"] = {
                            renderer::SpriteArchive::screen, sequence.name
                        };
                        briefing_art_.planet = decoded_briefing_frames(sequence);
                    }
                    if (names_equal(sequence.name, kBriefingFrames) && !sequence.frames.empty())
                        briefing_art_.window =
                            decoded_briefing_frame(sequence.frames[std::min<std::size_t>(
                                preferences_.side, sequence.frames.size() - 1U
                            )]);
                    resources_.sprites.sequences.push_back(std::move(sequence));
                }
        } catch (const std::exception& error) {
            // The briefing then shows no planet.
            std::cerr << "briefing planet art " << art.gaf << ": " << error.what() << '\n';
        }
        files.release(files.context, planet_gaf);
    }
    set_button_stage("SHUTUP", 1);
    for (auto& gadget : resources_.layout.gadgets) {
        if (gadget.common.name == "TextRegion" || gadget.common.name == "MOREBAR" ||
            gadget.common.name == "PANORAMA" || gadget.common.name == "PLANET" ||
            gadget.common.name == "Start" || gadget.common.name == "PrevMenu" ||
            gadget.common.name == "SHUTUP")
            gadget.common.active = 1;
    }
    load_briefing_fonts();
    const auto region = briefing_region();
    const int32_t wrap_width = briefing_wrap_width();
    state.font = &briefing_text_font();
    state.events = {};
    const auto host = event_host();
    campaign::briefing_panel_enter(
        &state.panel,
        &state.file,
        static_cast<int32_t>(preferences_.side),
        &region,
        wrap_width,
        measure_font,
        &briefing_text_font(),
        lcg_random,
        nullptr,
        &host,
        !options_.mute
    );
    // The wind and gravity lines show from the first draw.
    campaign::briefing_solar_system_tick(
        &state.panel,
        &state.file,
        lcg_random,
        nullptr,
        frontend_tick(),
        briefing_art_.strip_width,
        &host
    );
    briefing_text_ = missions::campaign_briefing_text(&state.file) != nullptr
                         ? missions::campaign_briefing_text(&state.file)
                         : "";
    briefing_lines_.clear();
    briefing_first_visible_ = 0;
    screen_ = Screen::briefing;
    briefing_from_pause_ = false;
    hovered_.reset();
    selected_ = -1;
    // The panel takes the focus its GUI file names, Narration's button, and
    // not a record of the screen before. Enter and Escape press the file's
    // Start and Previous wherever the focus is.
    frontend_focus_ = panel_opening_focus();
    apply_output_mode();
    play_briefing_narration(state.events.narration, state.events.narration_delay);
    rebuild_surface();
}

void Runtime::show_in_game_briefing() {
    renderer::ScreenAssetNames names{
        oa::data::defs::gui_path("briefing.gui"),
        "bitmaps/igmbrief.pcx",
        "palettes/guipal.pal",
        "anims/brief.gaf",
        "anims/commongui.gaf"
    };
    renderer::ScreenResources loaded;
    try {
        loaded = renderer::load_screen(assets_, names);
    } catch (const std::exception& error) {
        status_ = std::string("in-game briefing: ") + error.what();
        return;
    }
    if (loaded.layout.gadgets.empty()) {
        status_ = "in-game briefing: guis/briefing.gui has no panel";
        return;
    }
    renderer::Surface below;
    compose_shown_match(below);
    const bool over_match = below.width != 0 && below.height != 0;
    resources_ = std::move(loaded);
    set_menu_gui(names.layout);
    briefing_parent_ = Screen::match;
    briefing_from_pause_ = true;
    // The briefing leaves the match palette on the display.
    show_background_in(match_palette_);
    auto& root = resources_.layout.gadgets.front().common;
    oa::ui::gui_input::place_root(
        root.x,
        root.y,
        root.width,
        root.height,
        kInGameBriefingFlags | oa::ui::gui_input::panel_flag::first_draw,
        over_match ? static_cast<int32_t>(below.width) : kCanvasWidth,
        over_match ? static_cast<int32_t>(below.height) : kCanvasHeight,
        oa::ui::gui_input::hud_strip_width
    );
    in_game_briefing_parent_ = std::move(below);
    auto& state = campaign_runtime();
    load_briefing_fonts();
    const auto region = briefing_region();
    const int32_t wrap_width = briefing_wrap_width();
    state.events = {};
    auto host = event_host();
    host.context = this;
    host.clear_attributes = [](void* context, const char* name, uint32_t bits) {
        if (auto* gadget = static_cast<Runtime*>(context)->widget(name))
            gadget->common.attributes =
                static_cast<int32_t>(static_cast<uint32_t>(gadget->common.attributes) & ~bits);
    };
    campaign::ingame_briefing_enter(
        &state.panel, &state.file, &region, wrap_width, measure_font, &briefing_text_font(), &host
    );
    screen_ = Screen::briefing;
    match_paused_ = true;
    hovered_.reset();
    frontend_focus_ = -1;
    selected_ = -1;
    apply_output_mode();
    rebuild_surface();
}

void Runtime::activate_briefing_gadget() {
    if (!hovered_ || *hovered_ >= resources_.layout.gadgets.size())
        return;
    click_briefing_gadget(resources_.layout.gadgets[*hovered_].common.name);
}

bool Runtime::press_briefing_default(bool escape) {
    // The briefing over a paused mission has one way out for both keys.
    if (briefing_from_pause_) {
        click_briefing_gadget("OK");
        return true;
    }
    const auto* gadget = widget(escape ? kBriefingEscapeDefault : kBriefingEnterDefault);
    if (gadget == nullptr || gadget->common.active == 0)
        return false;
    click_briefing_gadget(gadget->common.name);
    return true;
}

void Runtime::page_briefing_text(bool forward) {
    auto& pager = campaign_runtime().panel.pager;
    if (!forward) {
        if (pager.page <= 0)
            return;
        pager.page -= 2;
    }
    click_briefing_gadget("MOREBAR");
}

void Runtime::click_briefing_gadget(std::string name) {
    auto& state = campaign_runtime();
    const auto region = briefing_region();
    // The TextRegion and MOREBAR lay out the next page, whose highlighted
    // words start flashing afresh.
    if (name == "TextRegion" || name == "MOREBAR")
        briefing_page_ms_ = clock_milliseconds();
    if (briefing_from_pause_) {
        state.events = {};
        const auto host = event_host();
        campaign::ingame_briefing_click(
            &state.panel, &host, name.c_str(), &region, measure_font, &briefing_text_font()
        );
        for (const auto& sound : state.events.sounds)
            play_ui_sound(sound, 0);
        if (name == "OK") {
            campaign::ingame_briefing_click(
                &state.panel, &host, nullptr, &region, measure_font, &briefing_text_font()
            );
            screen_ = Screen::match;
            match_paused_ = true;
            in_game_briefing_parent_ = {};
            apply_output_mode();
            render_match_surface();
            return;
        }
        rebuild_surface();
        return;
    }
    state.events = {};
    const auto host = event_host();
    campaign::briefing_click(
        &state.panel,
        &state.file,
        &host,
        name.c_str(),
        &region,
        measure_font,
        &briefing_text_font(),
        !options_.mute
    );
    set_button_stage("SHUTUP", state.panel.narration_on ? 1 : 0);
    for (const auto& sound : state.events.sounds)
        play_ui_sound(sound, 0);
    if (state.events.stop_narration)
        stop_briefing_audio();
    if (!state.events.narration.empty())
        play_briefing_narration(state.events.narration, state.events.narration_delay);
    // Leaving the briefing drops its decoded planet art; a mission that
    // cannot start leaves the briefing showing it.
    if (state.events.signal == campaign::signal::start_mission) {
        start_campaign_mission();
        if (screen_ != Screen::briefing)
            briefing_art_ = {};
        return;
    }
    if (state.events.signal == campaign::signal::back) {
        briefing_art_ = {};
        // A save's list is only for the briefing's mission. Leaving the
        // briefing drops it, so the next start plays the set chosen there.
        if (mutators_held_for_next_match())
            cancel_loadout_once();
        // So are its Enhanced Mode rules.
        if (engine_settings_ && !engine_settings_->restored_enhanced_started)
            release_enhanced_rules_once();
        load(briefing_parent_);
        return;
    }
    rebuild_surface();
}

void Runtime::tick_mission_briefing() {
    auto& state = campaign_runtime();
    auto& panel = state.panel;
    const bool narration_on = panel.narration_on;
    const int32_t scroll = panel.panorama_scroll;
    const int32_t rotation = panel.rotation_frame;
    const std::string wind = panel.wind_label;
    const auto host = event_host();
    campaign::briefing_solar_system_tick(
        &panel, &state.file, lcg_random, nullptr, frontend_tick(), briefing_art_.strip_width, &host
    );
    // The ticker's redraw request is left aside: the screen is redrawn below
    // only when what it shows has changed.
    std::ignore = campaign::briefing_ticker(
        &panel,
        static_cast<uint32_t>(SDL_GetTicks()),
        frontend_tick() / campaign::kRotationTickDivisor,
        audio_player_.stream_busy(),
        static_cast<int32_t>(briefing_art_.planet.size()),
        nullptr
    );
    if (narration_on && !panel.narration_on)
        set_button_stage("SHUTUP", 0);
    if (narration_on != panel.narration_on || scroll != panel.panorama_scroll ||
        rotation != panel.rotation_frame || wind != panel.wind_label)
        rebuild_surface();
}

void Runtime::draw_briefing_overlays() {
    // The screen is drawn in its background's palette, as the gadgets are.
    const auto& pal =
        resources_.background.palette ? *resources_.background.palette : resources_.gui_palette;

    // A frame's covered pixels, one to one, with its first column and row at
    // (x, y), inside the clip rectangle and the screen.
    struct Clip {
        int left, top, right, bottom;
    };

    const Clip screen_clip{
        0, 0, static_cast<int>(surface_.width), static_cast<int>(surface_.height)
    };
    const auto blit_frame =
        [&](const oa::formats::gaf::RenderedFrame& frame, int x, int y, const Clip& clip) {
            const int left = std::max({clip.left, screen_clip.left, x});
            const int top = std::max({clip.top, screen_clip.top, y});
            const int right =
                std::min({clip.right, screen_clip.right, x + static_cast<int>(frame.width)});
            const int bottom =
                std::min({clip.bottom, screen_clip.bottom, y + static_cast<int>(frame.height)});
            for (int row = top; row < bottom; ++row)
                for (int column = left; column < right; ++column) {
                    const auto offset = static_cast<std::size_t>(row - y) * frame.width +
                                        static_cast<std::size_t>(column - x);
                    if (offset >= frame.coverage.size() || frame.coverage[offset] == 0)
                        continue;
                    const auto pal_i = static_cast<std::size_t>(frame.pixels[offset]) * 4U;
                    if (pal_i + 2 >= pal.size())
                        continue;
                    const auto di = (static_cast<std::size_t>(row) * surface_.width +
                                     static_cast<std::size_t>(column)) *
                                    3U;
                    surface_.rgb[di] = pal[pal_i];
                    surface_.rgb[di + 1] = pal[pal_i + 1];
                    surface_.rgb[di + 2] = pal[pal_i + 2];
                }
        };
    const auto gadget_clip = [](const oa::ui::gui_layout::Gadget& gadget) {
        return Clip{
            gadget.common.x,
            gadget.common.y,
            gadget.common.x + gadget.common.width,
            gadget.common.y + gadget.common.height
        };
    };
    auto& panel = campaign_runtime().panel;
    // The briefing opened from the pause menu has no planet art.
    const bool planet_art = !briefing_from_pause_;
    // The panorama's strip of frames, laid side by side, shows from its
    // scroll on; the strip's start follows its end.
    if (const auto* gadget = widget("PANORAMA");
        planet_art && gadget != nullptr && !briefing_art_.panorama.empty()) {
        const int width = briefing_art_.strip_width;
        const int start = width > 0 ? panel.panorama_scroll % width : 0;
        for (const int repeat : {0, width}) {
            int left = gadget->common.x - start + repeat;
            for (const auto& frame : briefing_art_.panorama) {
                blit_frame(frame, left, gadget->common.y, gadget_clip(*gadget));
                left += frame.width;
            }
        }
    }
    if (const auto* gadget = widget("PLANET");
        planet_art && gadget != nullptr && !briefing_art_.planet.empty()) {
        const auto frame =
            static_cast<std::size_t>(panel.rotation_frame) % briefing_art_.planet.size();
        blit_frame(
            briefing_art_.planet[frame], gadget->common.x, gadget->common.y, gadget_clip(*gadget)
        );
    }
    // The space behind the wind and gravity lines is black, up to the window
    // frame painted round it.
    if (const auto* solar = widget("SOLARSYSTEM"); planet_art && solar != nullptr) {
        const auto clip = gadget_clip(*solar);
        for (int row = std::max(clip.top, 0); row < std::min(clip.bottom, screen_clip.bottom);
             ++row)
            for (int column = std::max(clip.left, 0);
                 column < std::min(clip.right, screen_clip.right);
                 ++column) {
                const auto at = (static_cast<std::size_t>(row) * surface_.width +
                                 static_cast<std::size_t>(column)) *
                                3U;
                std::fill_n(surface_.rgb.begin() + static_cast<std::ptrdiff_t>(at), 3, uint8_t{0});
            }
    }
    if (planet_art && briefing_art_.window)
        blit_frame(*briefing_art_.window, 0, 0, screen_clip);
    const auto& page = panel.page;
    const auto& colours = kBriefingTextColours[preferences_.side == 0 ? 0 : 1];
    const auto pixel_count =
        static_cast<std::size_t>(surface_.width) * static_cast<std::size_t>(surface_.height);
    std::vector<uint8_t> indices(pixel_count, 0);
    std::vector<uint8_t> coverage(pixel_count, 0);
    const oa::formats::fnt::IndexedSurface target{
        surface_.width, surface_.height, surface_.width, indices, coverage
    };
    // Copies the glyphs drawn since the last copy onto the screen: an FNT
    // font's in `colour`, the GUI font's in their own colours.
    const auto copy_glyphs = [&](uint8_t colour, bool fnt_font) {
        for (std::size_t i = 0; i < pixel_count; ++i) {
            if (coverage[i] == 0)
                continue;
            coverage[i] = 0;
            const auto pal_i = static_cast<std::size_t>(fnt_font ? colour : indices[i]) * 4U;
            if (pal_i + 2 >= pal.size())
                continue;
            auto* pixel = surface_.rgb.data() + i * 3U;
            pixel[0] = pal[pal_i];
            pixel[1] = pal[pal_i + 1];
            pixel[2] = pal[pal_i + 2];
        }
    };
    // Each text's pen row is at its y; the font's lift raises its glyphs.
    // Every text has its own place, so where a pen stops is not needed.
    const auto& font = briefing_text_font();
    const bool fnt_font = briefing_text_font_.has_value();
    namespace renderer = oa::ui::frontend_renderer;
    auto canvas = oa::present::rgb_canvas(
        surface_.rgb,
        static_cast<int32_t>(surface_.width),
        static_cast<int32_t>(surface_.height),
        pal
    );
    // A text in a font, unless the Language settings give some of it to
    // the modern fonts, such as a Chinese briefing: those runs are laid on
    // the screen at once in the colour, on the font's baseline, and the
    // font's runs wait for copy_glyphs. A text given a width other than
    // kBriefingTextUnbounded loses its last characters where it would pass
    // that width, and nothing after them is drawn.
    const auto draw_text = [&](const oa::formats::fnt::Font& text_font,
                               std::string_view text,
                               int32_t x,
                               int32_t y,
                               uint8_t colour,
                               int32_t max_width,
                               int32_t most_size = oa::present::game_font_text_size) {
        const bool bounded = max_width != kBriefingTextUnbounded;
        int32_t room = std::max(max_width, 0); // the width left, when bounded
        int32_t pen = x;
        // Draws the start of a run of the font's bytes that fits the room
        // left, and gives whether the whole run fitted.
        const auto raster_run = [&](std::string_view bytes) {
            const std::string_view shown =
                bounded ? oa::formats::fnt::fit_text(text_font, bytes, static_cast<uint32_t>(room))
                        : bytes;
            std::ignore = oa::formats::fnt::raster_text(target, text_font, shown, pen, y);
            const auto width =
                static_cast<int32_t>(oa::formats::fnt::measure_text(text_font, shown));
            pen += width;
            room -= width;
            return shown.size() == bytes.size();
        };
        if (!renderer::needs_text_runs(text, true)) {
            std::ignore = raster_run(text);
            return;
        }
        const auto entry = static_cast<std::size_t>(colour) * 4U;
        const std::array<uint8_t, 3> rgb =
            entry + 2 < pal.size()
                ? std::array<uint8_t, 3>{pal[entry], pal[entry + 1], pal[entry + 2]}
                : std::array<uint8_t, 3>{255, 255, 255};
        const auto face = renderer::fnt_font_face(text_font);
        const int32_t baseline = y + renderer::fnt_font_baseline(text_font);
        for (const auto& run :
             renderer::split_game_text(text, renderer::fnt_font_characters(text_font), true)) {
            if (run.modern) {
                const int32_t size = std::min(renderer::screen_text_size(run), most_size);
                if (const auto layers = oa::present::modern_text(run.text, face, 1, size)) {
                    if (bounded && layers->advance > room) {
                        const std::size_t fitted =
                            oa::present::modern_text_fit(run.text, face, 1, size, room);
                        if (fitted != 0)
                            if (const auto part = oa::present::modern_text(
                                    run.text.substr(0, fitted), face, 1, size
                                ))
                                oa::present::lay_text(canvas, *part, pen, baseline, rgb);
                        return;
                    }
                    oa::present::lay_text(canvas, *layers, pen, baseline, rgb);
                    pen += layers->advance;
                    room -= layers->advance;
                    continue;
                }
            }
            const std::string bytes =
                run.modern ? oa::present::encode_game_text(run.text, false) : run.text;
            if (!raster_run(bytes))
                return;
        }
    };
    const auto draw_line = [&](std::string_view text,
                               int32_t x,
                               int32_t y,
                               uint8_t colour,
                               int32_t max_width = kBriefingTextUnbounded) {
        draw_text(font, text, x, y, colour, max_width);
    };
    for (uint32_t i = 0; i < page.row_count; ++i)
        draw_line(page.rows[i].text, page.rows[i].x, page.rows[i].y, colours[kBriefingRowColour]);
    // The wind and gravity lines, in the rows' font and colour, each held to
    // the gadget's width from its pen column on.
    if (const auto* solar = widget("SOLARSYSTEM"); planet_art && solar != nullptr) {
        const int32_t x = solar->common.x + kSolarLabelColumn;
        const int32_t y = solar->common.y + kSolarLabelFirstRow;
        const int32_t room = solar->common.width - kSolarLabelColumn - kSolarLabelRightGap;
        draw_line(panel.wind_label, x, y, colours[kBriefingRowColour], room);
        draw_line(
            panel.gravity_label, x, y + kSolarLabelRowStep, colours[kBriefingRowColour], room
        );
    }
    copy_glyphs(colours[kBriefingRowColour], fnt_font);
    // The highlighted words are drawn over their rows, all in the flash
    // colour while it shows.
    const auto since_layout = clock_milliseconds() - briefing_page_ms_;
    const bool flash = since_layout % (kHighlightShownMs + kHighlightFlashMs) >= kHighlightShownMs;
    for (const auto slot :
         {oa::ui::campaign::HighlightColor::green,
          oa::ui::campaign::HighlightColor::yellow,
          oa::ui::campaign::HighlightColor::red}) {
        bool drawn = false;
        for (uint32_t i = 0; i < page.highlight_count; ++i) {
            const auto& highlight = page.highlights[i];
            if (!flash && highlight.color != slot)
                continue;
            draw_line(
                highlight.text,
                highlight.x,
                highlight.y,
                flash ? kHighlightFlashColour : colours[static_cast<std::size_t>(slot)]
            );
            drawn = true;
        }
        if (drawn)
            copy_glyphs(
                flash ? kHighlightFlashColour : colours[static_cast<std::size_t>(slot)], fnt_font
            );
        if (flash)
            break;
    }
    // MORE... or BACK TO START on the MOREBAR, in the language shown as 3.1c
    // translates it, placed by its alignment as measured in the GUI label
    // font.
    const auto* more = widget("MOREBAR");
    const char* english = oa::ui::campaign::more_label_text(page.more);
    const char* translated = english[0] != '\0' ? game_translation(english) : nullptr;
    const std::string_view caption = translated != nullptr ? translated : english;
    if (more == nullptr || caption.empty())
        return;
    const auto& label_font =
        resources_.label_font.glyphs['I'] ? resources_.label_font : resources_.font;
    // Letters the modern fonts draw keep to the bar's rows, as the font's
    // own do: ideographs standing taller than the font's letters stay clear
    // of the page's last row, and descenders and the shadow clear of the
    // panel's art under the bar.
    const auto& more_font = briefing_more_font_ ? *briefing_more_font_ : resources_.font;
    const auto placed =
        renderer::fnt_caption_rows(more_font, caption, true, more->common.y, more->common.height);
    const auto width = renderer::measure_fnt_game_text(label_font, caption, true, placed.most_size);
    const auto attributes = static_cast<uint32_t>(more->common.attributes);
    int32_t x = more->common.x;
    if ((attributes & oa::ui::gui_layout::attribute::right_aligned) != 0)
        x += more->common.width - width;
    else if ((attributes & oa::ui::gui_layout::attribute::centered) != 0)
        x += more->common.width / 2 - width / 2;
    // The caption is placed from its measured width; where the pen stops is
    // not needed.
    draw_text(
        more_font,
        caption,
        x,
        placed.pen_row,
        colours[kBriefingMoreColour],
        kBriefingTextUnbounded,
        placed.most_size
    );
    copy_glyphs(colours[kBriefingMoreColour], briefing_more_font_.has_value());
}

void Runtime::load_briefing_fonts() {
    const char* language = game_language();
    briefing_text_font_ = load_panel_font(
        resources_.layout,
        kFirstSideFontRecord + static_cast<int32_t>(preferences_.side),
        assets_,
        language
    );
    const auto* more = widget("MOREBAR");
    briefing_more_font_ =
        more != nullptr
            ? load_panel_font(resources_.layout, more->common.font_number, assets_, language)
            : std::nullopt;
    briefing_page_ms_ = clock_milliseconds();
}

oa::formats::fnt::Font& Runtime::briefing_text_font() {
    return briefing_text_font_ ? *briefing_text_font_ : resources_.font;
}

std::string Runtime::briefing_row(std::size_t row) {
    const auto& page = campaign_runtime().panel.page;
    if (row >= page.row_count)
        return {};
    const auto& text = page.rows[row].text;
    std::string shown(std::begin(text), std::find(std::begin(text), std::end(text), '\0'));
    if (!shown.empty() && shown.back() == '\r')
        shown.pop_back();
    return shown;
}

void Runtime::start_campaign_mission() {
    // A mod that cannot start a game says so, and the briefing stays.
    if (refuse_incomplete_mod_start())
        return;
    const auto mission_file = resolve_campaign_mission_file();
    if (mission_file.empty()) {
        status_ = "The requested campaign has no mission file.";
        return;
    }
    auto& state = campaign_runtime();
    show_campaign_pack(state.file.campaign_name);
    if (refuse_campaign_pack(state.file.campaign_name))
        return;
    const auto env = campaign_env(assets_, preferences_.difficulty, difficulty_names());
    if (!missions::campaign_bind_mission(
            &state.file, &env, static_cast<int32_t>(selected_mission_index_)
        )) {
        status_ = "campaign start: " + state.events.message;
        return;
    }
    // The game's ending film belongs to its own campaigns.
    if (campaign_packs_.of_table(state.file.campaign_name) != nullptr)
        state.file.no_movie = 1;
    campaign_mission_ = true;
    bool campaign_seated = false;
    // A hold this start armed and the match never took must not seat a later
    // one. A hold already set, for a saved game, is left as it is.
    bool armed_brains = false;
    try {
        if (!load_campaign_map(mission_file)) {
            campaign_mission_ = false;
            status_ = "Campaign mission map '" + mission_file + "' is not available";
            return;
        }
        configure_campaign_players();
        campaign_seated = true;
        // The mission info sets the unit limit from the GlobalHeader's maxunits
        // and mission start leaves it for a campaign. A saved game has already
        // chosen this match's mutators; the campaign's set is what the missions
        // after this one start with.
        if (!mutators_held_for_next_match())
            hand_chosen_mutators(mutators_memory::Setup::campaign);
        if (!brain_seats_held_for_next_match()) {
            hand_setup_brain_seats(oa::data::brain_library::Setup::campaign);
            armed_brains = true;
        }
        // A loaded campaign keeps its recorded rules on a restart and the
        // next mission. Bootstrap's teardown belongs to the preceding world.
        if (engine_settings_ && engine_settings_->restored_enhanced_choice)
            engine_settings_->restored_enhanced_started = false;
        bootstrap_match(
            {.units_per_player = static_cast<uint16_t>(state.file.units_per_player),
             .place_commanders = false}
        );
        if (match_ && !altitude_sight_blocked_)
            enter_match_view();
    } catch (const std::exception& error) {
        campaign_mission_ = false;
        status_ = std::string("campaign start: ") + error.what();
        std::cerr << "unsupported operation: " << status_ << '\n';
        if (match_ == nullptr)
            offer_mutator_start_question();
    }
    if (armed_brains && brain_seats_held_for_next_match())
        cancel_brain_seats_once();
    // A start that never builds a match puts the player's setup back. The
    // preferences then keep those slots, not the mission's two players.
    if (campaign_seated && !match_)
        release_player_skirmish_settings();
}

void Runtime::leave_load_dialog() {
    if (save_dialog_open())
        close_save_dialog();
    else if (
        (options_parent_ == Screen::match && match_) || options_parent_ == Screen::campaign_end
    )
        leave_options_screen();
    else
        load(Screen::single_player);
}

std::string Runtime::bound_mission_name() {
    const auto& file = campaign_runtime().file;
    return {file.mission_name, ::strnlen(file.mission_name, sizeof file.mission_name)};
}

std::string Runtime::bound_mission_title() {
    auto& file = campaign_runtime().file;
    char title[missions::kCampaignNameBytes];
    if (!missions::campaign_mission_title(
            &file, file.mission_index, game_language(), title, sizeof title
        ))
        return bound_mission_name();
    return title;
}

int32_t Runtime::bound_mission_index() {
    return missions::campaign_mission_index(&campaign_runtime().file);
}

Runtime::RunningMissionFacts Runtime::running_mission_facts() {
    RunningMissionFacts facts;
    if (const char* loaded = missions::campaign_name_if_loaded(&campaign_object()))
        facts.campaign_name = loaded;
    facts.mission_number = bound_mission_index();
    facts.mission_name = bound_mission_name();
    facts.map_title = map_display_name();
    facts.source_expansion = campaign_source_expansion();
    return facts;
}

std::string Runtime::campaign_source_expansion() {
    const char* path =
        missions::campaign_path(&campaign_runtime().file, missions::CampaignPath::campaign);
    if (path == nullptr || path[0] == '\0')
        return {};
    oa::AssetData loaded;
    try {
        loaded = assets_.read(path);
    } catch (const std::exception&) {
        return {};
    }
    if (!loaded.archived)
        return {};
    std::error_code failure;
    const auto bytes = std::filesystem::file_size(loaded.source, failure);
    if (failure)
        return {};
    const auto found = oa::data::content_bundles::match_file(
        oa::platform::path_to_utf8(loaded.source.filename()), static_cast<uint64_t>(bytes)
    );
    if (!found || found.bundle == nullptr)
        return {};
    if (found.bundle->kind != oa::data::content_bundles::Kind::expansion)
        return {};
    if (found.bundle->id == "music")
        return {};
    return std::string(found.bundle->id);
}

void Runtime::reload_campaign_file() {
    auto& state = campaign_runtime();
    char name[missions::kCampaignNameBytes]{};
    if (const char* loaded = missions::campaign_name_if_loaded(&state.file))
        std::snprintf(name, sizeof name, "%s", loaded);
    const auto env = campaign_env(assets_, preferences_.difficulty, difficulty_names());
    if (!missions::campaign_load_file(&state.file, &env, name))
        status_ = "campaign restart: " + state.events.message;
}

bool Runtime::bind_campaign_mission(int32_t index) {
    auto& state = campaign_runtime();
    const auto env = campaign_env(assets_, preferences_.difficulty, difficulty_names());
    if (!missions::campaign_bind_mission(&state.file, &env, index)) {
        status_ = "campaign restart: " + state.events.message;
        return false;
    }
    selected_mission_index_ = static_cast<std::size_t>(index);
    return true;
}

void Runtime::restart_campaign_mission() {
    const auto parent = std::exchange(briefing_parent_, Screen::any_mission);
    start_campaign_mission();
    briefing_parent_ = parent;
}

} // namespace oa::app
