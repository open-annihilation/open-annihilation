// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/console/labels.hpp"
#include "command_lookup.hpp"
#include "oa/kingdoms/ui/frontend/reject.hpp"
#include "oa/ui/services/commands.hpp"
#include "oa/ui/services/gift_command.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/text.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <fstream>
#include <string>

namespace oa::kingdoms::ui::console {
namespace {
namespace services = ::oa::ui::services;
constexpr uint32_t text_size = sizeof(TokenRecord::text);
constexpr int32_t one_argument = 2;
constexpr int32_t two_arguments = 3;
constexpr uint8_t computer = 2;
constexpr uint8_t remote_seat = 3;
constexpr uint8_t last_playable = 3;
constexpr uint8_t chat_channel = 2;
constexpr uint8_t system_sender = 10;

using command_lookup::compare;
using command_lookup::lower_bound;
using command_lookup::name_of;
using command_lookup::need;

/// Selects an occupied human, computer or remote player by seat byte.
KingdomsPlayer* player(KingdomsGame& game, int32_t index) {
    const auto seat = static_cast<uint8_t>(index);
    if (seat >= OA_KINGDOMS_PLAYER_COUNT)
        return nullptr;
    auto& p = game.players[seat];
    return p.occupied && p.status >= 1 && p.status <= last_playable &&
                   p.index != OA_KINGDOMS_PLAYER_COUNT
               ? &p
               : nullptr;
}

/// Stores 1 when the byte is 0 and 0 otherwise.
uint8_t toggle_flag(uint8_t& byte) {
    byte = byte == 0 ? static_cast<uint8_t>(1) : static_cast<uint8_t>(0);
    return byte;
}

/// Writes one cheat result where the battle log can read it.
void report_cheat(const char* name, unsigned value) {
    std::printf("Cheat %s %u\n", name, value);
    std::fflush(stdout);
}

/// Applies the same On, Off and toggle vocabulary to both display switches.
void set_switch(uint8_t& flag, const CommandLine& line, CommandContext& state) {
    if (line.tokens.count == 1) {
        flag = !flag;
        return;
    }
    const char* value = console_get_token(line, 1, "");
    if (compare(value, "Off") == 0)
        flag = 0;
    else if (compare(value, "On") == 0)
        flag = 1;
    else
        console_notice(state, "Unknown argument.  Try \"on\" or \"off\"");
}

/// Converts the contour to 8 fractional bits, keeping the low word of the truncated result.
int32_t contour(double number) {
    constexpr double scale = 256.0;
    return base::game_math::truncate_low32(number * scale);
}

/// Accepts a share fraction before rounding it to single precision.
void set_fraction(float& target, const CommandLine& line) {
    if (line.tokens.count >= one_argument) {
        const double value = console_get_token_float(line, 1, 0);
        if (value >= 0 && value <= 1)
            target = static_cast<float>(value);
    }
}
} // namespace

void console_notice(CommandContext& state, const char* text) {
    net_handle_chat(state, text, chat_channel, 0, system_sender);
}

void net_handle_chat(
    CommandContext& state, const char* text, uint8_t channel, uint16_t extra, uint8_t sender
) {
    if (!text || !*text || !need(state.interface_options, "interface settings")->max_text_lines)
        return;

    constexpr uint8_t channel_mask = 0x0f;
    constexpr int32_t playing = 3;
    constexpr int32_t priority = 7, volume = 127;
    auto& game = state.game;
    if ((game.ring_write + 1) % OA_KINGDOMS_MESSAGE_COUNT == game.ring_read) {
        if (++game.ring_read == OA_KINGDOMS_MESSAGE_COUNT)
            game.ring_read = 0;
    }
    auto& message = game.messages[game.ring_write];
    base::text::copy_terminated(message.text, text);
    message.tick = game.sim_tick;
    message.tag = static_cast<uint8_t>((message.tag & ~channel_mask) | (channel & channel_mask));
    message.code = extra;
    message.seat = static_cast<int8_t>(sender);
    if (++game.ring_write == OA_KINGDOMS_MESSAGE_COUNT)
        game.ring_write = 0;

    if (sender != system_sender && sender != game.local_seat)
        (void)audio::sound::audio_play_named_sound(
            *need(state.playback, "message playback"), "MessageArrived", priority, 0, volume
        );
    if (game.match_phase == playing)
        return;
    const auto& hooks = need(state.desktop, "battle desktop")->hooks;
    const auto lock = need(hooks.gui_lock, "text_get_lock_singleton");
    const auto owner = lock(hooks.context);
    need(hooks.enter, "text_acquire_thread_lock")(hooks.context, owner);
    const auto panel =
        need(hooks.find_panel, "gui_find_desktop_window")(hooks.context, "BattleMenu", "Panel");
    if (panel.window)
        need(state.hooks.present_chat, "battle menu chat")(
            state.hooks.context, panel.window, text, sender
        );
    need(hooks.leave, "text_release_thread_lock")(hooks.context, lock(hooks.context));
}

void console_clear_tokens(CommandLine& line) {
    line.tokens.count = 0;
}

const char* console_get_token(const CommandLine& line, int32_t index, const char* fallback) {
    if (index < 0 || index >= line.tokens.count)
        return fallback;
    auto ref = line.tokens.words[index];
    auto* source = &line;
    while (ref > text_size) {
        source = need(source->caller, "command arguments");
        ref -= text_size;
    }
    if (!ref)
        not_implemented("token text");
    return source->tokens.text + ref - 1;
}

int32_t console_get_token_int(const CommandLine& line, int32_t index, int32_t fallback) {
    const char* text = console_get_token(line, index, nullptr);
    return text ? services::parse_int(text) : fallback;
}

double console_get_token_float(const CommandLine& line, int32_t index, float fallback) {
    const char* text = console_get_token(line, index, nullptr);
    return text ? services::parse_double(text) : fallback;
}

void console_tokenize_line(CommandLine& line, const char* begin, const char* end) {
    line.caller = nullptr;
    auto& record = line.tokens;
    const char* words[std::extent_v<decltype(TokenRecord::words)>]{};
    record.count = services::split_token_line(words, record.text, begin, end);
    for (int32_t i = 0; i < record.count; ++i)
        record.words[i] = static_cast<oa_ref32>(words[i] - record.text) + 1;
}

void console_substitute_percent_args(CommandLine& line, const CommandLine& caller) {
    line.caller = &caller;
    for (int32_t i = 0; i < line.tokens.count; ++i) {
        const auto index =
            services::token_argument_index(console_get_token(line, i, ""), caller.tokens.count);
        if (index >= 0)
            line.tokens.words[i] = text_size + caller.tokens.words[index];
    }
}

void console_set_fallback_handler(CommandTable& table, oa_ref32 handler, uint32_t mask) {
    table.fallback = handler;
    table.fallback_mask = mask;
}

uint32_t console_dispatch_command(CommandContext& state, const CommandLine& line, uint32_t mask) {
    const auto& table = state.table;
    return services::command_dispatch_choice<oa_ref32>(
        line.tokens.count < 1,
        mask,
        [&](services::CommandChoice<oa_ref32>& chosen) {
            const auto* word = console_get_token(line, 0, "");
            const auto pos = lower_bound(table, word);
            if (pos >= table.count || compare(word, name_of(table, table.rows[pos].name)) != 0)
                return false;
            const oa_ref32 handler = table.rows[pos].handler;
            const uint32_t classes = table.rows[pos].mask;
            chosen.handler = handler;
            chosen.mask = classes;
            return true;
        },
        [&](services::CommandChoice<oa_ref32>& chosen) {
            if (!table.fallback)
                return false;
            chosen.handler = table.fallback;
            chosen.mask = table.fallback_mask;
            return true;
        },
        [&](const services::CommandChoice<oa_ref32>& chosen) {
            if (!chosen.handler || chosen.handler > table.handlers.size())
                not_implemented("command handler");
            const auto call = table.handlers[chosen.handler - 1];
            if (!call)
                return false;
            call(state, line);
            return true;
        }
    );
}

uint32_t console_exec_script(
    CommandContext& state, std::string_view text, const CommandLine& caller, uint32_t mask
) {
    uint32_t result = 0;
    CommandLine line{};
    while (!text.empty()) {
        const auto end = text.find('\n');
        const auto part = text.substr(0, end);
        console_tokenize_line(line, part.data(), part.data() + part.size());
        console_substitute_percent_args(line, caller);
        if (line.tokens.count &&
            !std::string_view(console_get_token(line, 0, "")).starts_with("//"))
            result |= console_dispatch_command(state, line, mask);
        if (end == std::string_view::npos)
            break;
        text.remove_prefix(end + 1);
    }
    return result;
}

uint32_t console_exec_typed_line(CommandContext& state, const char* text, int32_t save) {
    constexpr uint32_t normal_classes = 0x11, developer_classes = 0x17, cheats = 2;
    if (!state.developer) {
        if (!text)
            return 0;
    } else if (!text)
        text = state.previous;
    else if (save && compare(text, "DebugRepeatLast") != 0)
        base::text::copy_terminated(state.previous, text);
    CommandLine line{};
    console_tokenize_line(line, text);
    uint32_t mask = state.developer ? developer_classes : normal_classes;
    if (need(state.hooks.cheats, "effective cheats")(
            state.hooks.context, *need(state.match, "match settings")
        ))
        mask |= cheats;
    return console_dispatch_command(state, line, mask);
}

void console_dispatch_key(CommandContext& state) {
    constexpr int32_t backspace = 8, tab = 9, enter = 13, escape = 27;
    constexpr int32_t first_printable = 33, last_printable = 126;
    constexpr int32_t first_special = 145, last_special = 146, first_extended = 161,
                      last_extended = 396, extra_key = 407;
    constexpr uint8_t normal_order = 1;
    const auto& h = state.hooks;
    const auto key = need(h.pop_key, "pop key")(h.context);
    if (key == enter)
        need(h.show_dialog, "focus console")(h.context, state.game);
    else if (key == escape) {
        auto& desktop = *need(state.desktop, "battle desktop");
        if (desktop.game.order_mode == normal_order) {
            (void)hud::clear_selection(desktop);
            hud::ui_hud_query_desktop_root(desktop.hooks);
        } else
            hud::reset_order(desktop);
    } else if (
        key == backspace || key == tab || (key >= first_printable && key <= last_printable) ||
        (key >= first_special && key <= last_special) ||
        (key >= first_extended && key <= last_extended) || key == extra_key
    )
        need(h.run_binding, "run key binding")(h.context, key);
}

void console_set_ai_weight(CommandContext& state, const CommandLine& line) {
    if (!state.plan_matches)
        return;
    const auto& h = state.hooks;
    UnitMask mask{};
    const int32_t single = need(h.parse_mask, "defs_or_name_into_bitset")(
        h.context, mask, console_get_token(line, 1, "")
    );
    const float value = static_cast<float>(console_get_token_float(line, 2, 0));
    for (int32_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i)
        if (state.game.players[i].squad_group)
            need(h.weight, "sim_store_def_byte")(h.context, i, mask, value, single);
}

void console_set_ai_limit(CommandContext& state, const CommandLine& line) {
    if (!state.plan_matches)
        return;
    const auto& h = state.hooks;
    UnitMask mask{};
    const int32_t single = need(h.parse_mask, "defs_or_name_into_bitset")(
        h.context, mask, console_get_token(line, 1, "")
    );
    const int32_t value = console_get_token_int(line, 2, 0);
    for (int32_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& p = state.game.players[i];
        if (p.occupied && p.status == computer)
            need(h.limit, "sim_store_def_limit")(h.context, i, mask, value, single);
    }
}

void console_set_render_target(CommandContext& state, const CommandLine& line) {
    constexpr float default_target = 45;
    state.render_target = line.tokens.count == one_argument
                              ? static_cast<float>(console_get_token_int(line, 1, 0))
                              : default_target;
}

void console_set_render_min(CommandContext& state, const CommandLine& line) {
    constexpr float default_minimum = 5;
    state.render_min = line.tokens.count == one_argument
                           ? static_cast<float>(console_get_token_int(line, 1, 0))
                           : default_minimum;
}

void console_set_max_fps(CommandContext& state, const CommandLine& line) {
    constexpr float disabled_interval = -1.0f / 15.0f;
    if (line.tokens.count != one_argument) {
        state.frame_interval = -state.frame_interval;
        return;
    }
    const auto rate = console_get_token_int(line, 1, 0);
    state.frame_interval = rate < 1 ? disabled_interval : static_cast<float>(1.0 / rate);
}

void console_set_kenny(CommandContext& state, const CommandLine& line) {
    constexpr int32_t no_animation = 101;
    auto& visual = *need(state.visual, "visual settings");
    visual.unit_redraw_pct = line.tokens.count == 1
                                 ? (visual.unit_redraw_pct ? 0 : no_animation)
                                 : std::clamp(console_get_token_int(line, 1, 0), 0, no_animation);
}

void console_set_switch_alt(CommandContext& state, const CommandLine& line) {
    auto& settings = *need(state.interface_options, "interface settings");
    settings.use_default_alt = line.tokens.count < one_argument
                                   ? !settings.use_default_alt
                                   : !console_get_token_int(line, 1, 0);
    need(state.hooks.apply, "apply interface settings")(state.hooks.context, settings, 0, 0);
}

void console_set_edge(CommandContext& state, const CommandLine& line) {
    constexpr int32_t right = 32, bottom = 128;
    auto& g = state.game;
    g.screen_div_x = static_cast<int32_t>(
        static_cast<uint32_t>(g.map_pixels_x) - console_get_token_int(line, 1, right)
    );
    g.screen_div_y = static_cast<int32_t>(
        static_cast<uint32_t>(g.map_pixels_y) - console_get_token_int(line, 2, bottom)
    );
}

void console_move_point(CommandContext& state, const CommandLine& line) {
    constexpr uint32_t tile = 0x100000;
    if (compare(console_get_token(line, 0, ""), "move") != 0)
        return;
    auto& g = state.game;
    g.point_x = static_cast<int32_t>(g.point_x + tile * console_get_token_int(line, 1, 0));
    g.point_y = static_cast<int32_t>(g.point_y + tile * console_get_token_int(line, 2, 0));
}

void console_fill_local_pool(CommandContext& state, const CommandLine&) {
    const auto seat = state.game.local_seat;
    if (seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        return;
    const oa_ref32 ref = state.game.players[seat].float_object;
    if (ref == 0 || ref > state.pools.size())
        return;
    auto& pool = state.pools[ref - 1];
    float gap = pool.cap - pool.level;
    // Under console.atm-amount the command gives a set amount, up to the cap.
    if (state.rules != nullptr && state.rules->console.atm_amount.enabled)
        gap = std::min(gap, static_cast<float>(state.rules->console.atm_amount.amount));
    pool.level = gap + pool.level;
    pool.total += static_cast<double>(gap);
}

void console_set_view_seat(CommandContext& state, const CommandLine& line) {
    const auto index = console_get_token_int(line, 1, 0);
    if (player(state.game, index))
        state.game.periodic_seat = static_cast<uint8_t>(index);
}

void console_set_radar(CommandContext& state, const CommandLine&) {
    uint8_t value = 0;
    if (state.console_settings) {
        value = toggle_flag(state.console_settings->before_no_shake[2]);
        if (state.hooks.refresh_radar)
            state.hooks.refresh_radar(state.hooks.context, value);
    }
    report_cheat("radar", value);
}

void console_set_line_of_sight(CommandContext& state, const CommandLine& line) {
    if (state.hooks.line_of_sight)
        state.hooks.line_of_sight(state.hooks.context, &line);
    else if (state.match)
        state.match->los_on = toggle_flag(state.match->los_on);
    report_cheat("los", state.match ? state.match->los_on : 0u);
}

void console_set_mapping(CommandContext& state, const CommandLine&) {
    if (state.hooks.mapping)
        state.hooks.mapping(state.hooks.context);
    else if (state.match)
        state.match->mapping_on = toggle_flag(state.match->mapping_on);
    report_cheat("mapping", state.match ? state.match->mapping_on : 0u);
}

void console_set_double_shot(CommandContext& state, const CommandLine&) {
    uint8_t value = 0;
    if (state.console_settings) {
        value = toggle_flag(state.console_settings->before_no_shake[0]);
        if (value)
            state.console_settings->before_no_shake[1] = 0;
    }
    report_cheat("double", value);
}

void console_set_half_shot(CommandContext& state, const CommandLine&) {
    uint8_t value = 0;
    if (state.console_settings) {
        value = toggle_flag(state.console_settings->before_no_shake[1]);
        if (value)
            state.console_settings->before_no_shake[0] = 0;
    }
    report_cheat("half", value);
}

void console_set_now_i_see(CommandContext& state, const CommandLine&) {
    if (state.hooks.reveal)
        state.hooks.reveal(state.hooks.context);
    else if (state.match) {
        state.match->los_on = 0;
        state.match->mapping_on = 0;
    }
    report_cheat("nowisee", state.match ? state.match->los_on + state.match->mapping_on : 0u);
}

void console_make_poster(CommandContext& state, const CommandLine& line) {
    if (state.hooks.poster)
        state.hooks.poster(state.hooks.context, &line);
}

void console_fill_selected_mana(CommandContext& state, const CommandLine&) {
    if (state.hooks.fill_mana)
        state.hooks.fill_mana(state.hooks.context);
}

void console_set_scroll_speed(CommandContext& state, const CommandLine& line) {
    frontend::ui_set_scroll_speed(
        *need(state.interface_options, "interface settings"), console_get_token_int(line, 1, 0)
    );
}

void console_set_contour(CommandContext& state, const CommandLine& line) {
    constexpr float default_second = 0.75f;
    state.contour_first = contour(console_get_token_float(line, 1, 0));
    state.contour_second = contour(console_get_token_float(line, 2, default_second));
}

void console_set_film_directory(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count < one_argument)
        return;
    auto& g = state.game;
    base::text::copy_terminated(g.base_dir, console_get_token(line, 1, ""));
    const size_t length = std::strlen(g.base_dir);
    if (length && (g.base_dir[length - 1] == '/' || g.base_dir[length - 1] == '\\'))
        g.base_dir[length - 1] = 0;
    need(state.hooks.film_directory, "movie directory flag")(state.hooks.context, g);
}

void console_set_film_speed(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count < one_argument)
        return;
    const auto rate = console_get_token_int(line, 1, 0);
    if (rate > 0) {
        state.game.movie_rate = rate;
        need(state.hooks.film_speed, "movie rate flag")(state.hooks.context, state.game);
    }
}

void console_set_lock_updates(CommandContext& state, const CommandLine& line) {
    constexpr int32_t max_steps = 5;
    if (line.tokens.count < one_argument) {
        state.locked = !state.locked;
        return;
    }
    state.locked = 1;
    state.step = std::clamp(console_get_token_int(line, 1, 0), 1, max_steps);
}

void console_set_profile(CommandContext& state, const CommandLine& line) {
    auto& timer = state.game.phase_timer;
    if (line.tokens.count < one_argument) {
        timer.phase_marks = !timer.phase_marks;
        return;
    }
    const auto count = console_get_token_int(line, 1, 0);
    timer.phase_marks = count > 0;
    if (count > 0) {
        timer.sample_index = -1;
        timer.sample_count = count;
    }
}

void console_toggle_profile_ignore(CommandContext& state, const CommandLine& line) {
    static constexpr const char* phases[] = {"Network",       "Units",          "Logic",
                                             "RenderTerrain", "RenderFog",      "RenderMisc",
                                             "RenderBlood",   "RenderObjSort",  "RenderWakes",
                                             "RenderLow",     "RenderUnits",    "RenderUnitXfer",
                                             "RenderTall",    "RenderMissionQ", "RenderAnims",
                                             "RenderWeapons", "RenderExplode",  "RenderDamage",
                                             "SFX",           "Weapon",         "Explode",
                                             "Misc",          "Frame",          "Search",
                                             "Radar",         "Steering",       "UnitScripts",
                                             "Visibility",    "AirTraffic",     "GUI",
                                             "Draw",          "Formations",     "UnitMissions",
                                             "Strategy",      "StrategySearch", "Tactics",
                                             "Mechanical",    "UnitFX",         "Mobile",
                                             "VTOLControl",   "CrawlerControl", "Nav",
                                             "Profile"};
    static_assert(std::size(phases) == OA_KINGDOMS_PHASE_SLOT_COUNT);
    auto& timer = state.game.phase_timer;
    for (int32_t i = 1; i < line.tokens.count; ++i) {
        const auto word = console_get_token(line, i, "");
        for (size_t j = 0; j < std::size(phases); ++j)
            if (compare(word, phases[j]) == 0)
                timer.held[j] = !timer.held[j];
    }
}

void console_include_debugdat(CommandContext& state, const CommandLine& line) {
    const std::string path = std::string("debugdat\\") + console_get_token(line, 0, "") + ".txt";
    const auto& h = state.hooks;
    const auto file = need(h.open, "vfs_open_rb_skip_loose_if_keyed")(h.context, path.c_str());
    if (!file)
        return;
    auto& g = state.game;
    const int32_t x = g.point_x, z = g.point_z, y = g.point_y;
    const auto text = need(h.read, "vfs_read_entire_open_file")(h.context, path.c_str(), file);
    if (!text.empty())
        (void)console_exec_script(state, text, line, UINT32_MAX);
    need(h.close, "vfs_close_locked_file")(h.context, file);
    g.point_x = x;
    g.point_z = z;
    g.point_y = y;
}

void console_spawn_or_run_debugdat(CommandContext& state, const CommandLine& line) {
    constexpr uint32_t spacing = 0x200000, next_row = 0xa00000;
    constexpr int fraction_bits = 16;
    auto& g = state.game;
    int32_t x = g.point_x, z = g.point_z, y = g.point_y;
    const auto seat = console_get_token_int(line, 1, 0);
    bool placed = false;
    for (int32_t i = 1; i < g.unit_def_count; ++i) {
        auto& env = *need(state.units, "unit environment");
        if (i >= env.def_count)
            not_implemented("unit definition range");
        const auto& def = need(env.defs, "unit definitions")[i];
        if (!need(state.hooks.matches, "unit name pattern")(
                state.hooks.context, def.unitname, console_get_token(line, 0, "")
            ) ||
            static_cast<uint8_t>(seat) >= OA_KINGDOMS_PLAYER_COUNT)
            continue;
        if (placed)
            x = static_cast<int32_t>(static_cast<uint32_t>(x) - def.extent_min_x);
        sim::map::map_snap_immobile_to_cell(def, x, z, y, state.heights);
        (void)sim::core::units::sim_place_unit(env, seat, i, x, z, y, 1, 1, 0, 0, 1);
        x = static_cast<int32_t>(spacing + x + def.extent_max_x);
        if (x >= static_cast<int32_t>(static_cast<uint32_t>(g.screen_div_x) << fraction_bits)) {
            y = static_cast<int32_t>(y + next_row);
            x = next_row;
        }
        placed = true;
    }
    if (!placed)
        console_include_debugdat(state, line);
}

void console_debug_break(CommandContext& state, const CommandLine& line) {
    if (!state.developer || !state.breaks)
        return;
    constexpr uint32_t allocation_bytes = 32u * 1024u * 1024u;
    constexpr int32_t allocation = 1, named_allocation = 2, division = 3;
    const auto code = console_get_token_int(line, 1, 0);
    DebugFault kind{};
    uint32_t bytes = 0;
    switch (code) {
    case 0:
        kind = DebugFault::breakpoint;
        break;
    case allocation:
        kind = DebugFault::allocation;
        bytes = allocation_bytes;
        break;
    case named_allocation:
        kind = DebugFault::named_allocation;
        bytes = allocation_bytes;
        break;
    case division:
        kind = DebugFault::division;
        break;
    default:
        return;
    }
    need(state.hooks.fault, "debug fault")(state.hooks.context, kind, bytes);
}

void console_print_weights(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count != two_arguments)
        return;
    const auto index = console_get_token_int(line, 1, 0);
    if (!player(state.game, index))
        return;
    const auto* path = console_get_token(line, 2, "");
    std::fstream stream(
        ::oa::platform::path_from_utf8(path),
        std::ios::in | std::ios::out | std::ios::binary | std::ios::trunc
    );
    if (stream)
        need(state.hooks.write_weights, "sim_log_match_status")(state.hooks.context, index, stream);
}

void console_send_error(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count != one_argument)
        return;
    constexpr int32_t full_percent = 100;
    auto value = console_get_token_int(line, 1, 0);
    if (value < 0 || value > full_percent)
        value = 0;
    need(state.hooks.send_error, "set error percentage")(
        state.hooks.context, *need(state.extra, "extra game settings"), value
    );
}

namespace {

/// Gives mana to an ally named by slot or by name under sharing.give-commands, and says
/// what happened.
///
/// The player's name may hold spaces: it is every token before the amount. A remote ally's
/// free room is not known here; what does not fit comes back from its machine.
void give_named_mana(CommandContext& state, const CommandLine& line) {
    constexpr std::size_t text_bytes = 160;
    char text[text_bytes];
    const auto say = [&](const char* format, const auto&... values) {
        std::snprintf(text, sizeof text, format, values...);
        console_notice(state, text);
    };
    const int32_t last = line.tokens.count - 1;
    if (last < one_argument)
        return console_notice(state, "Usage: +givemana <player> <amount>");
    uint32_t amount = 0;
    if (!services::read_gift_amount(console_get_token(line, last, ""), amount))
        return console_notice(state, "The amount must be a whole number of at least 1.");
    char wanted[services::gift_name_bytes];
    services::join_gift_name(
        [&](int32_t at) { return console_get_token(line, at, ""); }, 1, last, wanted
    );
    auto& game = state.game;
    bool several = false;
    const uint8_t to = services::find_gift_player(
        wanted,
        OA_KINGDOMS_PLAYER_COUNT,
        [&](uint8_t seat) -> const char* {
            const auto* named = player(game, seat);
            return named != nullptr ? named->name : nullptr;
        },
        several
    );
    if (several)
        return say("More than one player's name begins with \"%s\".", wanted);
    if (to >= OA_KINGDOMS_PLAYER_COUNT)
        return say("No player matches \"%s\".", wanted);
    const auto& self = game.players[game.local_seat];
    const auto& ally = game.players[to];
    if (&ally == &self)
        return console_notice(state, "You cannot give mana to yourself.");
    if (self.allied[to] == 0 || ally.allied[self.index] == 0)
        return console_notice(state, "You can only give to allies.");
    if (state.pools.size() < OA_KINGDOMS_PLAYER_COUNT)
        not_implemented("seat pools");
    const auto pools = state.pools.first<OA_KINGDOMS_PLAYER_COUNT>();
    const auto& stored = pools[self.float_object - 1];
    if (stored.level < 1.0F)
        return console_notice(state, "You have no mana to give.");
    float given = std::min(static_cast<float>(amount), stored.level);
    if (ally.status != remote_seat) {
        const auto& store = pools[ally.float_object - 1];
        const float room = store.cap - store.level;
        if (room < 1.0F)
            return say("%s has no room for more mana.", ally.name);
        given = std::min(given, room);
    }
    sim::economy::pool::sim_transfer_seat_resource(self, ally, given, pools, state.sharing);
    say("Gave %.0f mana to %s.", static_cast<double>(given), ally.name);
}

} // namespace

void console_give_mana(CommandContext& state, const CommandLine& line) {
    if (state.rules != nullptr && state.rules->sharing.give_commands.enabled)
        return give_named_mana(state, line);
    if (line.tokens.count != two_arguments)
        return;
    const auto& source = state.game.players[state.game.local_seat];
    const auto seat = console_get_token_int(line, 1, 0);
    const auto amount = static_cast<float>(console_get_token_float(line, 2, 0));
    if (auto* to = player(state.game, seat)) {
        if (state.pools.size() < OA_KINGDOMS_PLAYER_COUNT)
            not_implemented("seat pools");
        sim::economy::pool::sim_transfer_seat_resource(
            source, *to, amount, state.pools.first<OA_KINGDOMS_PLAYER_COUNT>(), state.sharing
        );
    }
}

void console_set_share_mana_limit(CommandContext& state, const CommandLine& line) {
    set_fraction(state.share_limit, line);
}

void console_set_share_mana_pct(CommandContext& state, const CommandLine& line) {
    set_fraction(state.share_pct, line);
}

void console_toggle_compression(CommandContext& state, const CommandLine&) {
    if (!(state.game.send_enable & OA_KINGDOMS_SEND_ENABLE))
        return;
    const auto& h = state.hooks;
    const bool off = !need(h.stored_only, "session compression")(h.context, state.game);
    need(h.set_stored_only, "set session compression")(h.context, state.game, off);
    console_notice(
        state,
        off ? "Ok.  Outgoing packet compression turned OFF"
            : "Ok.  Outgoing packet compression turned ON"
    );
}

void console_name_unit(CommandContext& state, const CommandLine& line) {
    char name[1024]{};
    for (int32_t i = 1; i < line.tokens.count; ++i) {
        if (*name)
            base::text::append_terminated(name, " ");
        base::text::append_terminated(name, console_get_token(line, i, ""));
    }
    const auto selected =
        need(state.hooks.selected, "ui_hud_append_selected_units")(state.hooks.context);
    for (auto* unit : selected)
        netgame::records::net_send_unit_name(
            *need(state.session, "record session"), *unit, state.names, name, 1
        );
}

void console_set_wacky_water(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count == 1)
        state.water = !state.water;
    else if (line.tokens.count >= two_arguments) {
        const auto property = console_get_token(line, 1, "");
        if (!compare(property, "Freq"))
            state.frequency = console_get_token_float(line, 2, 0);
        if (!compare(property, "Amp"))
            state.amplitude = console_get_token_int(line, 2, 0);
    }
}

void console_set_vet_mul(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count >= one_argument)
        state.vet_mul = static_cast<float>(console_get_token_float(line, 1, 0));
}

void console_set_vet_max(CommandContext& state, const CommandLine& line) {
    if (line.tokens.count >= one_argument)
        state.vet_max = console_get_token_int(line, 1, 0);
}

void console_set_no_unit_color_key(CommandContext& state, const CommandLine& line) {
    set_switch(state.no_color_key, line, state);
}

void console_set_stats(CommandContext& state, const CommandLine& line) {
    set_switch(state.stats, line, state);
}

} // namespace oa::kingdoms::ui::console
