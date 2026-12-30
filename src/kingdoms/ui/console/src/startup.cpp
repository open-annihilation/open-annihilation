// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/startup.hpp"

#include "command_lookup.hpp"
#include "oa/netgame/transport/condenser.hpp"
#include "oa/ui/services/commands.hpp"

#include <algorithm>

namespace oa::kingdoms::ui::console {
namespace {
namespace services = ::oa::ui::services;
using namespace services::command_class;

/// The name and native handler live outside the packed binding. An empty
/// handler is skipped when the line is typed, so the match keeps running.
struct NamedCommand {
    const char* name{};
    uint32_t mask{};
    CommandHandler handler{};
    bool previous_handler{};
};

constexpr NamedCommand options[]{
    {"NoShake", option},
    {"Contour", option, console_set_contour},
    {"ScrollSpeed", option, console_set_scroll_speed},
    {"LeftClick", option},
    {"RightClick", option},
    {"Music", option},
    {"MusicPlay", option},
    {"MusicStop", option},
    {"Shading", option},
    {"AntiAlias", option},
    {"Shadow", option},
    {"SwitchAlt", option, console_set_switch_alt},
    {"RCache", option},
    {"Selectable", option},
    {"Logo", option},
    {"Clock", option},
    {"NetStats", option},
    {"BigBrother", option},
    {"Kingdoms", option},
    {"Drop", option},
    {"ShootAll", option},
    {"GiveMana", option, console_give_mana},
    {"ShareManaLimit", option, console_set_share_mana_limit},
    {"ShareManaPct", option, console_set_share_mana_pct},
    {"ShowRanges", option},
    {"Compression", option, console_toggle_compression},
    {"BPS", option},
    {"SFX", option},
    {"Light", option},
    {"LightRange", option},
    {"fsr", option},
    {"nameunit", option, console_name_unit},
    {"WackyWater", option, console_set_wacky_water},
    {"WavyFog", option},
    {"RollingFog", option},
    {"FogColor", option},
    {"vidmode", option},
    {"showblood", option},
    {"quit", option},
    {"sing", option},
    {"kenny", option, console_set_kenny},
    {"showsrs", option},
    {"dynamic", option},
    {"rendertarget", option, console_set_render_target},
    {"rendermin", option, console_set_render_min},
    {"mcache", option},
    {"fixcursor", option},
    {"page", option},
    {"p", option, nullptr, true},
};

constexpr NamedCommand cheats[]{
    {"ATM", cheat, console_fill_local_pool},
    {"Radar", cheat, console_set_radar},
    {"View", cheat, console_set_view_seat},
    {"LOS", cheat, console_set_line_of_sight},
    {"Mapping", cheat, console_set_mapping},
    {"DoubleShot", cheat, console_set_double_shot},
    {"HalfShot", cheat, console_set_half_shot},
    {"NowISee", cheat, console_set_now_i_see},
    {services::poster_command, cheat, console_make_poster},
    {"ManaMe", cheat, console_fill_selected_mana},
};

constexpr NamedCommand developers[]{
    {"AI", developer},
    {"Assert", developer},
    {"Assign", developer},
    {"AutoGates", developer},
    {"BurnAll", developer},
    {"BurnOne", developer},
    {"Control", developer},
    {"Damage", developer},
    {"DebugBreak", developer, console_debug_break},
    {"DPrint", developer},
    {"Edge", developer, console_set_edge},
    {"Feature", developer},
    {"Film", developer, console_set_film_directory},
    {"FilmSpeed", developer, console_set_film_speed},
    {"FogDebug", developer},
    {"Gods", developer},
    {"ILose", developer},
    {"Include", developer, console_include_debugdat},
    {"IWin", developer},
    {"Kill", developer},
    {"LotsaBlood", developer},
    {"MaxFPS", developer, console_set_max_fps},
    {"Mem", developer},
    {"MemDump", developer},
    {"Move", developer, console_move_point},
    {"NoMana", developer},
    {"PrintWeights", developer, console_print_weights},
    {"Profile", developer, console_set_profile},
    {"ProfileSearch", developer},
    {"ProfileIgnore", developer, console_toggle_profile_ignore},
    {"Reload", developer},
    {"ReloadAIProfiles", developer},
    {"Save", developer},
    {"SeaLevel", developer},
    {"Search", developer},
    {"Senderror", developer, console_send_error},
    {"SingleStep", developer},
    {"TestMesgBoxes", developer},
    {"ToggleSteering", developer},
    {"ToggleStrategy", developer},
    {"ToggleAirTrafficCheck", developer},
    {"ToggleFogRender", developer},
    {"Tune", developer},
    {"Vet", developer},
    {"VetMul", developer, console_set_vet_mul},
    {"VetMax", developer, console_set_vet_max},
    {"VTune", developer},
    {"refx", option},
    {"reexp", option},
    {"resoundclass", option},
    {"buildlog", developer},
    {"nounitcolorkey", developer, console_set_no_unit_color_key},
    {"lockupdates", developer, console_set_lock_updates},
    {"stats", developer, console_set_stats},
    {"wind", developer},
};

static_assert(
    std::size(options) + std::size(cheats) + std::size(developers) == match_command_count
);
using List = std::span<const NamedCommand>;

} // namespace

MatchCommands::MatchCommands(netgame::records::RecordSession& session) : state{session.game} {
    std::ranges::copy(unit_command_names(), names.begin());
    state.table = {names, handlers, rows};
    state.session = &session;
}

void core_add_debug_vars(MatchCommands& commands) {
    constexpr oa_ref32 names = unit_command_count + match_command_count;
    constexpr oa_ref32 handlers = unit_handler_count + match_command_count;
    constexpr CommandHandler directives[]{
        [](CommandContext& state, const CommandLine&) {
            auto flag = static_cast<uint32_t>(state.plan_matches);
            core_set_quality_match_flag(flag);
            state.plan_matches = static_cast<int32_t>(flag);
        },
        console_set_ai_weight,
        console_set_ai_limit
    };
    static_assert(std::size(directives) == profile_names.size());
    for (oa_ref32 i = 0; i < profile_names.size(); ++i) {
        commands.names[names + i] = profile_names[i];
        commands.handlers[handlers + i] = directives[i];
        console_register_command(
            commands.state.table, {names + i + 1, handlers + i + 1, profile_class}
        );
    }
}

void core_register_status_labels(StatusTable& table, MatchCommands& commands) {
    table.register_orders();
    core_add_debug_vars(commands);
}

void core_register_startup_hooks(MatchCommands& commands) {
    auto& state = commands.state;
    auto& session = *command_lookup::need(state.session, "match traffic");
    oa_ref32 names = unit_command_count;
    oa_ref32 handlers = unit_handler_count;
    services::register_match_commands(
        List{options},
        List{cheats},
        List{developers},
        [&] { ::oa::netgame::traffic_stats_reset(&session.traffic, state.game.sim_tick); },
        [&](List list) {
            std::array<CommandBinding, match_command_count> bindings{};
            size_t count = 0;
            for (const auto& item : list) {
                commands.names[names++] = item.name;
                if (!item.previous_handler) {
                    if (item.handler)
                        commands.handlers[handlers] = item.handler;
                    ++handlers;
                }
                bindings[count++] = {names, handlers, item.mask};
            }
            console_register_command_list(state.table, std::span{bindings}.first(count));
        },
        [&](uint32_t mask) {
            commands.handlers[handlers] = console_spawn_or_run_debugdat;
            console_set_fallback_handler(state.table, handlers + 1, mask);
        }
    );
}

} // namespace oa::kingdoms::ui::console
