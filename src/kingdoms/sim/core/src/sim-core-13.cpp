// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A received unit state, hostile seats, shutting a match down, and one frame.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/kingdoms/sim/health.hpp"
#include "oa/kingdoms/sim/map/areas.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/sim/match_records.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace oa::kingdoms::sim::core::session {
namespace {

constexpr uint32_t type_low_mask = 0xffffu;
constexpr uint32_t position_bits = 16;
constexpr uint32_t position_shift = 16;
constexpr uint32_t angle_bits = 8;
constexpr uint32_t angle_shift = 8;
constexpr uint32_t dismiss_code = 1;
constexpr uint32_t speed_bits = 8;
constexpr int speed_shift = 16;
constexpr uint32_t occupy_bits = 2;
constexpr uint32_t occupy_mask = 3;
constexpr uint32_t carrier_slot_bits = 15;
constexpr int32_t piece_bits = 8;
constexpr uint32_t health_bits = 16;
constexpr uint32_t fraction_bits = 8;
/// Set on a unit whose build fraction an owner record changed.
constexpr uint32_t build_changed = 0x800u;
constexpr uint32_t activity_bits = 8;
constexpr uint32_t motion_bits = 32;
constexpr int motion_low_shift = 11;
constexpr int motion_high_shift = 12;
constexpr uint16_t motion_keep_low = 0xf7ff;
constexpr uint16_t motion_keep_high = 0xefff;
constexpr uint8_t detach_piece = 0xff;
constexpr uint32_t reparent_flag = 1;
constexpr uint32_t enemy_warmup_tick = 900;
constexpr int seat_count = 10;
constexpr uint8_t absent_index = 10;
constexpr uint8_t status_one = 1;
constexpr uint8_t status_two = 2;
constexpr uint8_t status_three = 3;
constexpr uint32_t mission_kind_one = 1;
constexpr uint32_t mission_kind_two = 2;
constexpr uint32_t mission_kind_three = 3;
constexpr int32_t phase_argument_one = 1;
constexpr int32_t phase_argument_three = 3;
constexpr int32_t frame_phase_slot = 0x15;
constexpr uint32_t frame_step = 1;
constexpr uint32_t mapped_shift = 10;
constexpr uint32_t drop_notice_first = 7;
constexpr uint32_t drop_notice_second = 3;
constexpr uint32_t seat_reject_reason = 0xc;
constexpr uint32_t info_flag_bit = 1;
constexpr int name_bytes = 256;
constexpr int timing_bytes = 0x224;
constexpr int calendar_epoch = 1900;
constexpr uint32_t seat_mask = 0xff;

template <typename Fn>
Fn require_hook(Fn function, const char* name) noexcept {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

[[nodiscard]] bool status_active(uint8_t status) noexcept {
    return status == status_one || status == status_two || status == status_three;
}

[[nodiscard]] KingdomsGame& match_of(units::UnitEnv& env) noexcept {
    if (env.game == nullptr)
        not_implemented("match");
    return *env.game;
}

[[nodiscard]] const KingdomsUnitDef&
definition_at(const units::UnitEnv& env, uint32_t type) noexcept {
    if (env.defs == nullptr || static_cast<int64_t>(type) >= env.def_count)
        not_implemented("unit def");
    return env.defs[type];
}

[[nodiscard]] KingdomsPlayerInfo&
info_at(const SeatInfoHooks& info, const KingdomsPlayer& player) noexcept {
    KingdomsPlayerInfo* block = require_hook(info.info_at, "player_info")(info.context, player);
    if (block == nullptr)
        not_implemented("unit seat");
    return *block;
}

[[nodiscard]] uint32_t
read_bits(const ApplyHooks& hooks, remote::BitCursor& cursor, uint32_t width) noexcept {
    return require_hook(hooks.read_bits, "read_bits")(
        hooks.context, cursor, static_cast<int32_t>(width)
    );
}

[[nodiscard]] bool carrier_alive(const units::UnitEnv& env, uint16_t slot) noexcept {
    return env.units != nullptr && slot < env.unit_count &&
           (env.units[slot].flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
}

// The unit a carrier word names, or null for a word of 0.
[[nodiscard]] const KingdomsUnit* carrier_named(const ApplyHooks& hooks, oa_ref32 ref) noexcept {
    if (ref == 0)
        return nullptr;
    const KingdomsUnit* named = require_hook(hooks.unit_at, "unit_at")(hooks.context, ref);
    if (named == nullptr)
        not_implemented("unit_at");
    return named;
}

[[nodiscard]] bool read_local_time(std::time_t seconds, std::tm& broken) noexcept {
#ifdef _WIN32
    return localtime_s(&broken, &seconds) == 0;
#else
    return localtime_r(&seconds, &broken) != nullptr;
#endif
}

void mark_frame(KingdomsGame& game, const FrameStep& step) noexcept {
    if (game.phase_timer.phase_marks == 0)
        return;
    auto timer = std::bit_cast<phases::PhaseClock>(game.phase_timer);
    phases::sim_accumulate_phase_cycles(timer, frame_phase_slot, step.calls.phase);
    game.phase_timer = std::bit_cast<KingdomsPhaseTimer>(timer);
}

void write_timing(const FrameClock& clock, double now, const PumpHooks& hooks) noexcept {
    const std::time_t now_time = std::time(nullptr);
    std::tm date{};
    if (!read_local_time(now_time, date))
        date = std::tm{};
    char line[timing_bytes];
    char* cursor = line;
    std::size_t room = sizeof line;
    char stamp[64];
    format_clock_text(
        stamp,
        sizeof stamp,
        date.tm_sec,
        date.tm_min,
        date.tm_hour,
        date.tm_mday,
        date.tm_mon,
        date.tm_year,
        date.tm_wday,
        date.tm_yday,
        date.tm_isdst
    );
    const int time_wrote = std::snprintf(cursor, room, "Time: %s", stamp);
    if (time_wrote > 0 && static_cast<std::size_t>(time_wrote) < room) {
        cursor += time_wrote;
        room -= static_cast<std::size_t>(time_wrote);
    }
    volatile double elapsed = now - clock.started_at;
    const int frames_wrote = std::snprintf(
        cursor,
        room,
        "%d frames in %f seconds for new TAK.\n",
        static_cast<int>(clock.frames),
        elapsed
    );
    if (frames_wrote > 0 && static_cast<std::size_t>(frames_wrote) < room) {
        cursor += frames_wrote;
        room -= static_cast<std::size_t>(frames_wrote);
    }
    const uint32_t mapped =
        require_hook(hooks.mapped_bytes, "mapped_bytes")(hooks.context) >> mapped_shift;
    std::snprintf(cursor, room, "%dK mapped in.\n", static_cast<int>(mapped));
    require_hook(hooks.debug_line, "debug_line")(hooks.context, line);
    require_hook(hooks.write_timing_file, "write_timing_file")(hooks.context, line);
}

[[nodiscard]] uint32_t session_kind(const PumpHooks& hooks, const KingdomsGame& game) noexcept {
    return require_hook(hooks.session_kind, "session_kind")(hooks.context, game.mission);
}

// Both a null block and a constructed one return. Neither takes the closing sample.
void leave_now(const PumpHooks& hooks) noexcept {
    require_hook(hooks.leave_match, "leave_match")(hooks.context);
    (void)require_hook(hooks.open_end_match, "open_end_match")(hooks.context);
}

// A null block and a constructed one both set the noted bit, then return.
void note_drop(const PumpHooks& hooks, KingdomsGame& game, uint32_t flag) noexcept {
    (void)require_hook(hooks.open_drop, "open_drop")(hooks.context, flag);
    game.link_flags = static_cast<uint16_t>(game.link_flags | link_drop_noted);
}

} // namespace

void format_clock_text(
    char* out,
    std::size_t room,
    int sec,
    int min,
    int hour,
    int day,
    int month,
    int year,
    int weekday,
    int yday,
    int isdst
) noexcept {
    (void)yday;
    (void)isdst;
    static const char* days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char* months[] = {
        "Jan",
        "Feb",
        "Mar",
        "Apr",
        "May",
        "Jun",
        "Jul",
        "Aug",
        "Sep",
        "Oct",
        "Nov",
        "Dec",
    };
    std::snprintf(
        out,
        room,
        "%.3s %.3s %02d %.2d:%.2d:%.2d %d\n",
        days[weekday],
        months[month],
        day,
        hour,
        min,
        sec,
        calendar_epoch + year
    );
}

void sim_apply_full_unit_state(
    units::UnitEnv& env,
    remote::BitCursor& cursor,
    KingdomsUnit& unit,
    uint32_t experience_bits,
    const map::MapWorld& world,
    const map::FootprintHooks& footprints,
    const ApplyHooks& hooks
) noexcept {
    KingdomsGame& game = match_of(env);
    const uint32_t type_bits = read_bits(hooks, cursor, game.type_id_bits);
    const uint32_t type_id = type_bits & type_low_mask;
    if (type_id == 0) {
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
            return;
        if ((unit.flags & OA_KINGDOMS_UNIT_DYING) == 0) {
            require_hook(env.calls.send_unit_death, "send_unit_death")(env.calls.context, unit, 0);
            return;
        }
        units::sim_remove_unit(env, unit);
        return;
    }

    bool replace = true;
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
        unit.type_index == static_cast<uint16_t>(type_id))
        replace = false;
    if (cursor.take_bit() != 0)
        return;

    units::UnitSpawnMessage message{};
    message.pos_x = static_cast<int32_t>(read_bits(hooks, cursor, position_bits) << position_shift);
    message.pos_y = static_cast<int32_t>(read_bits(hooks, cursor, position_bits) << position_shift);
    message.pos_z = static_cast<int32_t>(read_bits(hooks, cursor, position_bits) << position_shift);
    message.heading = static_cast<uint16_t>(read_bits(hooks, cursor, angle_bits) << angle_shift);
    message.pitch = static_cast<uint16_t>(read_bits(hooks, cursor, angle_bits) << angle_shift);
    message.bank = static_cast<uint16_t>(read_bits(hooks, cursor, angle_bits) << angle_shift);

    const int32_t max_velocity = definition_at(env, type_id).max_velocity;
    message.speed = max_velocity;
    if (max_velocity > 0) {
        const uint32_t sample = read_bits(hooks, cursor, speed_bits);
        const int32_t scaled = units::scale_spread(static_cast<int32_t>(sample));
        const int64_t wide = static_cast<int64_t>(scaled) * static_cast<int64_t>(max_velocity);
        message.speed = static_cast<int32_t>(wide >> speed_shift);
    }

    const uint32_t occupy = read_bits(hooks, cursor, occupy_bits);
    const uint32_t carrier = cursor.take_bit();
    CarryLink link{};
    if (carrier != 0) {
        link.slot = unit.slot_index;
        link.other = static_cast<uint16_t>(read_bits(hooks, cursor, carrier_slot_bits));
        link.piece = static_cast<int8_t>(require_hook(hooks.read_signed_bits, "read_signed_bits")(
            hooks.context, cursor, piece_bits
        ));
        link.occupy = static_cast<uint8_t>(occupy);
        if (link.other == 0)
            return;
        if (!carrier_alive(env, link.other))
            return;
    }

    KingdomsUnit* current = &unit;
    if (replace) {
        message.message_type = spawn_message_kind;
        message.type = static_cast<uint16_t>(type_id);
        message.slot = unit.slot_index;
        message.flag_bits = occupy & occupy_mask;
        KingdomsUnit* spawned = units::net_handle_unit_spawn(env, unit.seat_byte, message);
        if (spawned == nullptr)
            return;
        current = spawned;
    } else {
        map::sim_move_unit_cell(
            unit, message.pos_x, message.pos_y, message.pos_z, occupy, world, footprints
        );
        unit.bank = message.bank;
        unit.heading = message.heading;
        unit.pitch = message.pitch;
        unit.speed_limit = message.speed;
    }

    if (carrier != 0) {
        const KingdomsUnit* found =
            carrier_alive(env, link.other) ? &env.units[link.other] : nullptr;
        if (carrier_named(hooks, current->carrier) != found ||
            current->attach_piece != link.piece) {
            require_hook(hooks.reparent, "reparent")(hooks.context, &link, reparent_flag);
        }
    } else if (current->carrier != 0) {
        CarryLink detach{};
        detach.slot = current->slot_index;
        detach.piece = static_cast<int8_t>(detach_piece);
        detach.occupy = static_cast<uint8_t>(occupy);
        require_hook(hooks.reparent, "reparent")(hooks.context, &detach, reparent_flag);
    }

    require_hook(hooks.clear_script_word, "clear_script_word")(hooks.context, *current);

    current->health =
        static_cast<int16_t>(static_cast<uint16_t>(read_bits(hooks, cursor, health_bits)));
    const auto fraction = static_cast<uint8_t>(read_bits(hooks, cursor, fraction_bits));
    namespace shared = oa::sim::match_records;
    if (shared::build_fraction_differs(
            fraction, current->build_remaining, shared::StoredNan::kept
        )) {
        current->build_remaining = shared::build_fraction(fraction);
        current->flags |= build_changed;
    }

    const uint32_t activity = read_bits(hooks, cursor, activity_bits);
    orders::net_send_unit_activity(*current, activity, activity_or_mode, hooks.activity);
    orders::net_send_unit_activity(
        *current, static_cast<uint8_t>(~activity), activity_and_mode, hooks.activity
    );

    const uint32_t level = read_bits(hooks, cursor, experience_bits);
    const KingdomsUnitDef& definition = definition_at(env, current->def);
    oa::kingdoms::sim::health::set_veteran_level(*current, definition, static_cast<int32_t>(level));

    if (current->motion == 0)
        return;
    movement::Motion* motion =
        require_hook(hooks.motion_record, "motion_record")(hooks.context, *current);
    if (motion == nullptr)
        not_implemented("unit motion");
    motion->speed = static_cast<int32_t>(read_bits(hooks, cursor, motion_bits));
    motion->along = static_cast<int32_t>(read_bits(hooks, cursor, motion_bits));
    motion->cross = static_cast<int32_t>(read_bits(hooks, cursor, motion_bits));
    motion->lateral = static_cast<int32_t>(read_bits(hooks, cursor, motion_bits));
    const uint32_t low_bit = cursor.take_bit();
    motion->flags =
        static_cast<uint16_t>((motion->flags & motion_keep_low) | (low_bit << motion_low_shift));
    const uint32_t high_bit = cursor.take_bit();
    motion->flags =
        static_cast<uint16_t>((motion->flags & motion_keep_high) | (high_bit << motion_high_shift));
}

uint32_t sim_local_has_no_enemy(const KingdomsGame& game) noexcept {
    const KingdomsPlayer& local = game.players[game.local_seat];
    if (local.units_built == 0)
        return 0;
    for (int seat = 0; seat < seat_count; ++seat) {
        if (static_cast<uint8_t>(seat) == game.local_seat)
            continue;
        if (local.allied[seat] != 0)
            continue;
        if (game.players[seat].unit_limit != 0)
            return 0;
    }
    return 1;
}

uint32_t sim_local_unit_limit_zero(const KingdomsGame& game) noexcept {
    const KingdomsPlayer& local = game.players[game.local_seat];
    if (local.units_built == 0)
        return 0;
    return local.unit_limit == 0 ? 1u : 0u;
}

uint32_t
sim_no_active_enemy_after_warmup(const KingdomsGame& game, const SeatInfoHooks& info) noexcept {
    if (game.sim_tick < enemy_warmup_tick)
        return 0;
    const KingdomsPlayer& local = game.players[game.local_seat];
    for (int seat = 0; seat < seat_count; ++seat) {
        if (static_cast<uint8_t>(seat) == game.local_seat)
            continue;
        const KingdomsPlayer& player = game.players[seat];
        if (player.occupied == 0)
            continue;
        const uint8_t status = player.status;
        if (!status_active(status))
            continue;
        if (player.index == absent_index)
            continue;
        const KingdomsPlayerInfo& block = info_at(info, player);
        if ((block.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0)
            continue;
        if (player.units_built == 0)
            return 0;
        if (player.unit_limit == 0)
            continue;
        if (local.allied[seat] == 0)
            return 0;
    }
    return 1;
}

uint32_t sim_local_unit_limit_zero_after_warmup(const KingdomsGame& game) noexcept {
    if (game.sim_tick < enemy_warmup_tick)
        return 0;
    return sim_local_unit_limit_zero(game);
}

void sim_shutdown_match(
    KingdomsGame& game,
    uint32_t settings,
    map::LoadedPictures& pictures,
    const map::LoadedMapHooks& maps,
    const ShutdownHooks& hooks
) noexcept {
    const uint32_t desktop = require_hook(hooks.desktop, "desktop")(hooks.context);
    const uint32_t child =
        require_hook(hooks.close_desktop, "close_desktop")(hooks.context, desktop);
    require_hook(hooks.release_present, "release_present")(hooks.context);
    if (child != 0)
        require_hook(hooks.dismiss, "dismiss")(hooks.context, child, dismiss_code);
    require_hook(hooks.release_palette, "release_palette")(hooks.context);
    require_hook(hooks.release_sound, "release_sound")(hooks.context);
    require_hook(hooks.release_map, "release_map")(hooks.context);
    map::release_loaded_maps(game, pictures, maps);
    require_hook(hooks.clear_labels, "clear_labels")(hooks.context);
    require_hook(hooks.release_cursor, "release_cursor")(hooks.context);
    require_hook(hooks.release_fog, "release_fog")(hooks.context);
    require_hook(hooks.release_messages, "release_messages")(hooks.context, &game.messages[0]);
    require_hook(hooks.release_mission_files, "release_mission_files")(hooks.context);
    require_hook(hooks.release_units, "release_units")(hooks.context);
    require_hook(hooks.release_files, "release_files")(hooks.context);
    if (settings != 0) {
        require_hook(hooks.release_settings, "release_settings")(hooks.context, settings);
        require_hook(hooks.free_object, "free_object")(hooks.context, settings);
    }
    require_hook(hooks.free_object, "free_object")(hooks.context, game.input_block);
}

void sim_set_match_phase_3(KingdomsGame& game, const PhaseHooks& hooks) noexcept {
    const uint32_t kind =
        require_hook(hooks.session_kind, "session_kind")(hooks.context, game.mission);
    if (kind != mission_kind_one) {
        uint32_t alliance = 0;
        auto* object = static_cast<uint32_t*>(
            phases::sim_reset_seat_alliances(game, remote::alliance_reset_argument, &alliance, {})
        );
        require_hook(hooks.alliance_rebuild, "alliance_rebuild")(hooks.context, object);
    }
    require_hook(hooks.set_phase, "set_phase")(hooks.context, phase_argument_three);
}

void sim_pump_match_frame(
    KingdomsGame& game,
    FrameClock& clock,
    const FrameStep& step,
    const SeatInfoHooks& info,
    const PumpHooks& hooks
) noexcept {
    require_hook(hooks.render_view, "render_view")(hooks.context);
    mark_frame(game, step);
    tick::sim_pump_frame(game, step.clock, step.speed, step.input, step.records, step.calls);
    clock.frames += frame_step;
    const double now = require_hook(hooks.frame_seconds, "frame_seconds")(hooks.context);
    const int32_t stop = static_cast<int32_t>(tick::sim_read_autostop(step.clock));
    if (stop != 0) {
        const int32_t again = static_cast<int32_t>(tick::sim_read_autostop(step.clock));
        volatile double sum = static_cast<double>(again) + clock.started_at;
        volatile double sample = now;
        if (!(sum >= sample)) {
            write_timing(clock, sample, hooks);
            game.link_flags = static_cast<uint16_t>(game.link_flags | OA_KINGDOMS_LINK_LOCAL_LOST);
        }
    }

    if ((game.link_flags & OA_KINGDOMS_LINK_LOCAL_LOST) != 0) {
        const uint32_t kind = session_kind(hooks, game);
        if (kind != mission_kind_three) {
            leave_now(hooks);
            return;
        }
        if (require_hook(hooks.host_still_connected, "host_still_connected")(hooks.context) != 0) {
            KingdomsPlayer& local = game.players[game.local_seat];
            if ((game.link_flags & link_drop_noted) == 0) {
                KingdomsPlayerInfo& local_info = info_at(info, local);
                local_info.flags_hi =
                    static_cast<uint8_t>(local_info.flags_hi | OA_KINGDOMS_INFO_HI_OPEN);
                require_hook(hooks.prepare_drop, "prepare_drop")(hooks.context);
                const int32_t count = require_hook(hooks.drop_count, "drop_count")(hooks.context);
                if (count > 0 && local.send_block == 0) {
                    if (require_hook(hooks.pending_drop, "pending_drop")(hooks.context) > 0) {
                        note_drop(hooks, game, 1);
                        return;
                    }
                    const uint32_t seat =
                        require_hook(hooks.drop_seat, "drop_seat")(hooks.context) & seat_mask;
                    if (seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
                        not_implemented("unit seat");
                    if ((info_at(info, game.players[seat]).flags & info_flag_bit) != 0) {
                        note_drop(hooks, game, 0);
                        return;
                    }
                }
                require_hook(hooks.notify_drop, "notify_drop")(
                    hooks.context, drop_notice_first, drop_notice_second
                );
                leave_now(hooks);
                return;
            }
            const bool open = (info_at(info, local).flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0;
            const int32_t count =
                open ? require_hook(hooks.drop_count, "drop_count")(hooks.context) : 0;
            if (!open || count == 0) {
                for (int seat = 0; seat < seat_count; ++seat) {
                    KingdomsPlayer& player = game.players[seat];
                    if (player.occupied == 0)
                        continue;
                    if (player.status != status_two)
                        continue;
                    if (player.index == absent_index)
                        continue;
                    if (player.unit_limit != 0 || player.units_built == 0) {
                        const uint32_t id =
                            require_hook(hooks.seat_id, "seat_id")(hooks.context, player.index);
                        require_hook(hooks.reject_seat, "reject_seat")(
                            hooks.context, id, seat_reject_reason
                        );
                    }
                }
                if (session_kind(hooks, game) == mission_kind_three) {
                    require_hook(hooks.notify_drop, "notify_drop")(
                        hooks.context, drop_notice_first, drop_notice_second
                    );
                }
                leave_now(hooks);
                return;
            }
        }
    }

    if (game.restart != 0) {
        if (session_kind(hooks, game) == mission_kind_one) {
            require_hook(hooks.leave_match, "leave_match")(hooks.context);
            const uint32_t saved =
                require_hook(hooks.mission_saved, "mission_saved")(hooks.context, game.mission);
            const uint32_t word =
                require_hook(hooks.mission_word, "mission_word")(hooks.context, game.mission);
            require_hook(hooks.mission_apply, "mission_apply")(hooks.context, game.mission, word);
            require_hook(hooks.mission_restore, "mission_restore")(
                hooks.context, game.mission, saved
            );
            require_hook(hooks.set_phase, "set_phase")(hooks.context, phase_argument_one);
        } else if (session_kind(hooks, game) == mission_kind_two) {
            const uint16_t saved_count = game.player_count;
            require_hook(hooks.leave_match, "leave_match")(hooks.context);
            game.player_count = saved_count;
            const char* name =
                require_hook(hooks.mission_name, "mission_name")(hooks.context, game.mission);
            if (name == nullptr)
                not_implemented("mission name");
            std::size_t length = 0;
            while (length < static_cast<std::size_t>(name_bytes) && name[length] != '\0')
                ++length;
            if (length == static_cast<std::size_t>(name_bytes))
                not_implemented("mission name");
            char copy[name_bytes];
            std::memcpy(copy, name, length + 1u);
            require_hook(hooks.reload_named, "reload_named")(hooks.context, game.mission, copy);
            tick::sim_apply_seat_modes(game, step.calls);
            require_hook(hooks.set_phase, "set_phase")(hooks.context, phase_argument_one);
        }
    }

    mark_frame(game, step);
}

} // namespace oa::kingdoms::sim::core::session
