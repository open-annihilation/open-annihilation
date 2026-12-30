// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Finish wait, screen file loading and result notifications on the game desktop.
#include "match_end.hpp"

#include "campaign.hpp"
#include "campaign_save.hpp"
#include "menu_controls.hpp"
#include "pad_menus.hpp"

#include "oa/base/text.hpp"
#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include "oa/kingdoms/ui/frontend/player_folders.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cstring>
#include <new>
#include <stdexcept>

namespace oa::kingdoms::app {
namespace screens = ui::frontend::screens;
namespace endgame = ui::screens_endgame;
namespace status = netgame::match_status;
namespace tick = sim::core::tick;
namespace session = sim::core::session;

std::shared_ptr<MenuInput> open_battle_desktop(const AssetStore& store, const std::string& side) {
    const auto hud = store.read("guis/" + side + "ingame.gui");
    auto decoded =
        formats::gui::parse({reinterpret_cast<const char*>(hud.bytes.data()), hud.bytes.size()});
    if (!decoded.ok() || decoded.value->roots.empty())
        throw std::runtime_error("Could not read the skirmish desktop.");
    return std::make_shared<MenuInput>(decoded.value->roots.front());
}

/// The player whose folder the score panel names, the last part of its path.
static std::string_view player_of(const char* directory) {
    const std::string_view path = directory ? directory : "";
    return path.substr(path.find_last_of("/\\") + 1);
}

MatchEnd& MatchEnd::from(void* context) {
    return *static_cast<MatchEnd*>(context);
}

oa_ref32 MatchEnd::allocate(uint32_t size) {
    auto& store = display.records.store;
    return store.allocate(store.context, size);
}

uint8_t* MatchEnd::bytes(oa_ref32 ref) {
    auto& store = display.records.store;
    return store.bytes(store.context, ref);
}

MatchEnd::MatchEnd(
    const MatchFinish& battle,
    const AssetStore& mounted,
    std::vector<std::string>& output,
    Campaign* campaign,
    const std::filesystem::path& player_root,
    std::function<int32_t(const char*)> player
)
    : files(mounted), input(*battle.desktop), reports(output), mission(battle.mission),
      rules(battle.rules), players(battle.players), resolve(battle.resolve),
      view_size{battle.picture.width(), battle.picture.height()}, game(battle.game),
      play_film(std::move(player)), launched(battle.launched_online) {
    display.records = input.desktop_records();
    playfield = &input.panel();
    input.load_language(files);
    bind_screens();
    replay.campaign = &movies;
    results.hooks.context = this;
    results.hooks.player_info = [](void* c, oa_ref32 ref) -> const KingdomsPlayerInfo& {
        const auto& owner = from(c);
        return owner.resolve(owner.players, ref);
    };
    results.hooks.image =
        [](void* c, const char* file, const char* sequence, int32_t frame, int32_t) {
            auto& pictures = from(c).images;
            auto& image = pictures.emplace_back();
            image.gaf.text = file;
            image.sequence.text = sequence;
            image.frame = frame;
            return static_cast<int32_t>(pictures.size() - 1);
        };
    room_hooks.context = this;
    room_hooks.desktop = display.records;
    room_hooks.screens = display.screens;
    room_hooks.init_strings = [](void* c, oa_ref32 block) {
        auto& self = from(c);
        new (self.bytes(block)) sim::ai::knowledge::AiNameList{};
        return block;
    };
    // The setup screen opens the room itself, with the seats the battle was started with.
    room_hooks.fill_options = [](void* c, netgame::lobby::BattleRoomMenu&, std::iostream&) {
        from(c).reports.emplace_back("Opened the skirmish room.");
    };
    // The connection screen opens the list of games itself, so no room is made for it here.
    lobby.context = this;
    lobby.play.store.context = this;
    lobby.play.store.allocate = [](void* c, uint32_t) -> oa_ref32 {
        auto& self = from(c);
        self.games_listed = true;
        self.reports.emplace_back("Opened the list of games.");
        return 0;
    };
    story = campaign;
    player_folders = player_root;
    if (story)
        bind_campaign();
    // A live battle has already held its last picture for the finish wait.
    if (game.finish_clock >= 0) {
        open_results();
        return;
    }
    clock_scale.time_scale = 30;
    ticks.command_line = "";
    finish.context = this;
    finish.display = &clock_scale;
    finish.clock.context = this;
    finish.clock.seconds = [](void* c) { return static_cast<double>(from(c).clock.frames) / 30.0; };
    finish.victory = [](void* c, int32_t) { ui::hud::ui_hud_show_victory_text(from(c).display); };
    finish.defeat = [](void* c, int32_t) { ui::hud::ui_hud_show_defeat_text(from(c).display); };
    finish.sweep_enabled = [](void*) -> uint8_t { return 0; };
    if (!battle.victory)
        status::net_clear_respawn_wait(game, game.local_seat, finish);
    else
        status::net_mark_respawn_wait(game, game.local_seat, finish);
}

oa_ref32 MatchEnd::open_results() {
    const auto ref = allocate(sizeof(endgame::ResultPanel));
    panel = new (bytes(ref)) endgame::ResultPanel{};
    endgame::tdf_load_campaign_outcome(*panel, results);
    return ref;
}

bool MatchEnd::advance(std::size_t frame) {
    if (panel)
        return false;
    // The playfield is frozen during the finish wait. Only its desktop and clock advance.
    tick::InputHold hold{};
    hold.quiet = 1;
    tick::TickHooks calls{};
    calls.context = this;
    calls.milliseconds = [](void* c) {
        auto& self = from(c);
        return static_cast<int32_t>(
            media::video::video_scale_display_clock(self.clock_scale, self.finish.clock)
        );
    };
    calls.list_units = [](void*) {};
    calls.refresh_desktop = [](void* c, int32_t, int32_t) {
        auto& self = from(c);
        self.root.x = self.banner->left;
        self.root.y = self.banner->top;
    };
    session::PumpHooks pump{};
    pump.context = this;
    pump.render_view = [](void* c) {
        auto& self = from(c);
        status::net_check_finish_clock(self.game, self.finish);
    };
    pump.frame_seconds = finish.clock.seconds;
    pump.session_kind = [](void* c, uint32_t) {
        return static_cast<uint32_t>(from(c).mission.header.kind);
    };
    pump.leave_match = [](void* c) { from(c).banner->close = 1; };
    pump.open_end_match = [](void* c) -> uint32_t {
        try {
            return from(c).open_results();
        } catch (...) {
            from(c).problem = std::current_exception();
            return 0;
        }
    };
    session::sim_pump_match_frame(game, clock, {ticks, speed, hold, {}, calls}, {}, pump);
    if (problem)
        std::rethrow_exception(problem);
    return frame == 0 || panel;
}

bool MatchEnd::handle(const MenuEvent& event) {
    if (!panel) {
        // The next frame opens the results.
        if (pad_menus::goes_back(event))
            game.link_flags |= OA_KINGDOMS_LINK_LOCAL_LOST;
        return false;
    }
    const bool changed = input.handle(event);
    if (auto note = input.take_activation(); note && !panel->panel.window.close) {
        auto name = input.take_choice();
        // Main Menu leaves a finished campaign without its ending. Escape presses that button,
        // and here it takes Proceed's way to the menu, which plays the ending first.
        if (panel->final_win && event.kind == MenuEvent::Kind::key &&
            event.key == menu_keys::escape) {
            name = "Proceed";
            const auto& records = display.records;
            const ui::gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
            note->source = access.reference(input.battle_panel(name.c_str(), "Button"));
        }
        if (!name.empty())
            reports.push_back(name);
        endgame::video_play_end_movie(*panel, *note, results);
        return true;
    }
    return changed;
}

std::string MatchEnd::panel_name() const {
    if (!panel)
        return {};
    const auto file = path.substr(path.rfind('/') + 1);
    return file.substr(0, file.rfind('.'));
}

std::string_view MatchEnd::cursor() const {
    return panel ? cursor_sequence : wait_cursor_sequence;
}

formats::gui::Widget MatchEnd::view() {
    auto shown = root;
    if (panel && !main_menu)
        input.update(shown, images);
    return shown;
}

void MatchEnd::decode() {
    auto decoded = formats::gui::parse(stream);
    if (!decoded.ok() || decoded.value->roots.empty())
        throw std::runtime_error("Could not read " + path);
    root = std::move(decoded.value->roots.front());
    ui::gui::panel::word_captions(root, [](const char* id) {
        return ui::language::wording(nullptr, id);
    });
    reports.push_back("Opened " + path);
}

void MatchEnd::bind_screens() {
    auto& screens = display.screens;
    screens.context = this;
    screens.construct_panel = [](void*, KingdomsWindow& w) { w = {}; };
    screens.file_size = [](void* c, const char* name) -> uint32_t {
        auto& self = from(c);
        self.path = name;
        std::replace(self.path.begin(), self.path.end(), '\\', '/');
        const auto file = self.files.read_if_present(self.path);
        if (!file || file->bytes.empty() || file->bytes.size() > UINT32_MAX)
            throw std::runtime_error("Missing screen " + self.path);
        self.data.assign(reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size());
        return static_cast<uint32_t>(self.data.size());
    };
    screens.take_bytes = [](void* c, uint32_t size) { return from(c).allocate(size); };
    screens.bytes_of = [](void* c, oa_ref32 ref) {
        return reinterpret_cast<char*>(from(c).bytes(ref));
    };
    screens.read_file = [](void* c, const char*, oa_ref32 dest, uint32_t offset, uint32_t size) {
        std::memcpy(from(c).bytes(dest), from(c).data.data() + offset, size);
    };
    // The frontend reads one file at a time on the desktop thread. Its stream
    // borrows a range in the desktop arena until the panel has been decoded.
    screens.make_stream = screens.take_bytes;
    screens.open_stream = [](void* c, oa_ref32, oa_ref32 ref, uint32_t length, int32_t, int32_t) {
        from(c).stream = {reinterpret_cast<const char*>(from(c).bytes(ref)), length};
    };
    screens.finish_stream = [](void* c, oa_ref32) { from(c).stream = {}; };
    screens.destroy_stream = [](void*, oa_ref32, int32_t) {};
    screens.release_bytes = [](void*, oa_ref32) {};
    screens.prepare_load = [](void*, oa_ref32, int32_t*) {};
    screens.load_panel = [](void* c, KingdomsWindow& w, oa_ref32) {
        auto& self = from(c);
        self.decode();
        self.input.install(self.root, w);
    };
    screens.build_widget = [](void* c, oa_ref32, oa_ref32& ref) {
        auto& self = from(c);
        self.decode();
        ref = self.allocate(sizeof(KingdomsWindow));
        auto& w = *new (self.bytes(ref)) KingdomsWindow{};
        self.banner = &w;
        w.width = self.root.width;
        w.height = self.root.height;
        w.enabled = 1;
    };
    // MenuInput already owns the help line and the key names decoded with the panel.
    screens.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
        return nullptr;
    };
    screens.set_active = [](void* c, KingdomsWindow& w, oa_ref32 parent) {
        w.parent = parent;
        const auto& records = from(c).display.records;
        ui::gui::ToolkitAccess(records.store, records.hooks, records.desktop).desktop_focus(&w);
    };
    screens.text_lock = [](void*) -> oa_ref32 { return 1; };
    screens.text_acquire = [](void*, oa_ref32) {};
    screens.text_release = screens.text_acquire;
    screens.help_caption = [](void* c, oa_ref32, oa_ref32, int32_t*) {
        return from(c).root.help.text.text.c_str();
    };
    screens.reserve_text = [](void* c, KingdomsStringObject& text, uint32_t size, int32_t) {
        text.characters = from(c).allocate(size + 1);
        return true;
    };
    screens.text_of = [](void* c, const KingdomsStringObject& text) {
        return reinterpret_cast<char*>(from(c).bytes(text.characters));
    };
    screens.release_caption = [](void*, const char*) {};
    screens.clear_caption = [](void*, KingdomsWindow& w, int32_t) { w.help_text = -1; };
    screens.apply_cursor = [](void*, oa_ref32) {};
    screens.free_object = screens.release_bytes;
    screens.cursors = [](void* c) -> std::span<const oa_ref32> { return from(c).cursors; };
    screens.cursor.context = this;
    screens.cursor.interface.context = this;
    screens.cursor.interface.acquire = [](void* c) -> KingdomsUi& {
        return from(c).interface_record;
    };
    screens.cursor.interface.release = [](void*) {};
    screens.cursor.acquire = [](void* c) -> KingdomsDrawPrefix& { return from(c).drawing; };
    screens.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
    screens.cursor.cursor = [](void*, KingdomsUi&) { return 0; };
    screens.cursor.select = [](void*, oa_ref32) {};
    screens.cursor.release = [](void*) {};
    screens.make_menu = [](void* c, uint32_t size) {
        return new (from(c).bytes(from(c).allocate(size))) screens::HelpPrefix{};
    };
    screens.choose_skirmish = [](void* c, screens::HelpPrefix&) { from(c).main_menu = true; };
    // Proceed leads from a battle the War Room launched back to the War Room. The runtime opens it
    // and tells the service, so the panel's own calls only note what was chosen.
    screens.launched_online = [](void* c) -> decltype(screens.launched_online(nullptr)) {
        return from(c).launched ? 1 : 0;
    };
    screens.session = [](void* c, oa_ref32) -> screens::SessionView& { return from(c).launcher; };
    screens.post_identity = [](void*, uint32_t, const uint8_t*) {};
    screens.logout = [](void*) {};
    screens.open_update_console = [](void* c) {
        auto& self = from(c);
        self.war_room_opened = true;
        self.reports.emplace_back("Opened the War Room.");
    };
    screens.windows.context = this;
    screens.windows.panel = [](void* c, const char*, const char*) { return from(c).playfield; };
    screens.windows.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
        w.left = x;
        w.top = y;
    };
    screens.view_size = [](void* c) { return from(c).view_size; };
}

void MatchEnd::bind_campaign() {
    progress_player = story->journal.player();
    results.player_name = progress_player.c_str();
    movies.context = this;
    movies.mode = [](void* c, oa_ref32) { return from(c).mission.header.kind; };
    movies.pause = [](void*, oa_ref32, int32_t) {};
    movies.side = [](void* c, oa_ref32) -> uint8_t {
        auto& self = from(c);
        const auto info = self.game.players[self.game.local_seat].player_info;
        const auto& player = self.resolve(self.players, info);
        return player.side;
    };
    movies.slot = [](void* c, oa_ref32, int32_t slot) {
        return sim::scenario::mission_units::sim_mission_string(from(c).mission, slot);
    };
    movies.play = [](void* c, const char* path) { return from(c).play_film(path); };
    replay.context = this;
    replay.select_mission = [](void* c, oa_ref32, int32_t number) {
        auto& self = from(c);
        self.replay_selected = true;
        self.replay_mission = number;
        self.reports.push_back("Replay mission " + std::to_string(number));
    };
    replay.mission_number = [](void* c, oa_ref32) { return from(c).replay_mission; };
    auto& hooks = results.hooks;
    hooks.mission_count = [](void* c, oa_ref32) { return from(c).story->book().table.count; };
    hooks.book = [](void* c) -> ui::frontend::LobbyBookNode& {
        auto& self = from(c);
        self.progress_book.mission_total = self.story->journal.mark();
        if (!self.progress_named) {
            const auto& file = self.story->journal.file();
            // The score screen reads the title as a C string.
            auto terminated = file;
            terminated.push_back('\0');
            const auto ref = self.allocate(static_cast<uint32_t>(terminated.size()));
            std::memcpy(self.bytes(ref), terminated.data(), terminated.size());
            auto& name = self.progress_book.node.book.name;
            name.characters = ref;
            name.length = static_cast<uint32_t>(file.size());
            self.progress_named = true;
        }
        return self.progress_book;
    };
    hooks.make_directory = [](void* c, const char* path) {
        if (!ui::frontend::players::make_folder(from(c).player_folders, player_of(path)))
            throw std::runtime_error("Could not open the campaign player's folder.");
    };
    hooks.save_summary = [](void* c,
                            const char* directory,
                            const char* file,
                            const char* description,
                            int32_t game_id) {
        from(c).write_progress(directory, file, description, game_id);
    };
    hooks.open_book = [](void* c, oa_ref32, int32_t advance) {
        from(c).story->journal.finish(advance != 0);
    };
}

void MatchEnd::write_progress(
    const char* directory, const char* file, const char* description, int32_t game_id
) {
    auto slashed = [](const char* text) {
        std::string value = text ? text : "";
        std::replace(value.begin(), value.end(), '\\', '/');
        return value;
    };
    const auto folder = slashed(directory);
    const auto leaf = slashed(file);
    const auto profile = ui::frontend::players::folder_of(player_folders, player_of(directory));
    const auto saved = ui::frontend::players::folder_of(profile, leaf);
    // Keep the last complete chapter until its replacement is ready. A hard link
    // to the installed game's progress must never change the installed file.
    oa::data::save_bank::FileSink sink{};
    sink.write_file = [](void*, const char* path, const uint8_t* data, std::size_t count) {
        const auto target = oa::platform::path_from_utf8(path);
        return oa::platform::replace_file(target, {data, count}, nullptr);
    };
    sim::features::FeatureObjects terrain{game};
    data::persist::SightGridStorage sight{};
    data::persist::UnitSaveHooks unit_hooks{};
    data::persist::PlayerScoreHooks scores{};
    scores.context = this;
    scores.info = [](void* context, oa_ref32 ref) -> KingdomsPlayerInfo& {
        auto& self = from(context);
        return const_cast<KingdomsPlayerInfo&>(self.resolve(self.players, ref));
    };
    sim::scenario::mission_end::EndState end{};
    sim::scenario::mission_end::EndHooks conditions{};
    sim::scenario::ActiveMapScript script{};
    sim::scenario::map_script::MapScriptHooks script_hooks{};
    std::unique_ptr<ui::hud::Radar> radar;
    auto& current = const_cast<sim::scenario::mission_state::Mission&>(mission);
    SessionSave saved_match{
        .mission = current,
        .settings = rules,
        .terrain = terrain,
        .names = {},
        .packed_plots = {},
        .sight = sight,
        .units = {},
        .unit_hooks = unit_hooks,
        .scores = scores,
        .end = end,
        .conditions = conditions,
        .script = script,
        .script_hooks = script_hooks,
        .radar = radar,
        .context = this,
        .text = [](void*, oa_ref32) -> const char* { return ""; },
        .advance =
            [](void* context, sim::scenario::mission_state::Mission& selected) {
                auto& self = from(context);
                const auto next = static_cast<uint32_t>(selected.mission_index) + 1u;
                const auto& table = self.story->book().table;
                if (next >= static_cast<uint32_t>(table.count))
                    return;
                oa::base::text::copy_terminated(selected.mission_name, table.missions[next].name);
            },
    };
    if (!sim_write_scenario_summary(
            saved_match, oa::platform::path_to_utf8(saved).c_str(), description, game_id, sink
        ))
        throw std::runtime_error("Could not write campaign progress.");
    reports.push_back("Campaign progress " + folder + "/" + leaf);
}
} // namespace oa::kingdoms::app
