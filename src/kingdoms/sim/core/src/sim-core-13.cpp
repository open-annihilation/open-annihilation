// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A received unit state, hostile seats, shutting a match down, and one frame.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/kingdoms/sim/health.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace oa::kingdoms::sim::core::session {
namespace {

constexpr uint32_t bit_word_bits = 32;
constexpr uint32_t type_low_mask = 0xffffu;
constexpr uint32_t position_bits = 16;
constexpr uint32_t position_shift = 16;
constexpr uint32_t angle_bits = 8;
constexpr uint32_t angle_shift = 8;
constexpr uint32_t heading_dword_shift = 24;
constexpr uint32_t activity_or_mode = 1;
constexpr uint32_t activity_and_mode = 0;
constexpr uint32_t activity_byte_mask = 0xff;
constexpr uint32_t dismiss_code = 1;
constexpr uint32_t alliance_byte = 0;
constexpr uint32_t speed_bits = 8;
constexpr int speed_shift = 16;
constexpr uint32_t occupy_bits = 2;
constexpr uint32_t occupy_mask = 3;
constexpr uint32_t carrier_slot_bits = 15;
constexpr uint32_t piece_bits = 8;
constexpr uint32_t health_bits = 16;
constexpr uint32_t fraction_bits = 8;
constexpr uint32_t activity_bits = 8;
constexpr uint32_t motion_bits = 32;
constexpr int motion_low_shift = 11;
constexpr int motion_high_shift = 12;
constexpr uint16_t motion_keep_low = 0xf7ff;
constexpr uint16_t motion_keep_high = 0xefff;
constexpr uint32_t build_scale_bits = 0x3B808081u;
constexpr uint8_t spawn_message_kind = 6;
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
constexpr uint32_t frame_phase_slot = 0x15;
constexpr uint32_t frame_step = 1;
constexpr uint32_t mapped_shift = 10;
constexpr uint32_t leave_window = 0x9f;
constexpr uint32_t drop_window = 0xab;
constexpr uint32_t drop_notice_first = 7;
constexpr uint32_t drop_notice_second = 3;
constexpr uint32_t seat_reject_reason = 0xc;
constexpr uint32_t info_flag_bit = 1;
constexpr int name_bytes = 256;
constexpr int timing_bytes = 0x224;
constexpr int broken_time_words = 9;

template <typename Fn>
Fn require_hook(Fn function, const char* name) noexcept {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

template <typename T>
T* ref_as(oa_ref32 ref) noexcept {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(ref));
}

[[nodiscard]] bool status_active(uint8_t status) noexcept {
    return status == status_one || status == status_two || status == status_three;
}

[[nodiscard]] uint32_t take_bit(BitCursor& cursor) noexcept {
    const uint32_t bit_index = cursor.bit;
    const uint32_t value = (cursor.words[cursor.index] >> bit_index) & 1u;
    const uint32_t next = bit_index + 1u;
    if (next == bit_word_bits) {
        cursor.bit = 0;
        cursor.index += 1u;
    } else {
        cursor.bit = next;
    }
    return value;
}

[[nodiscard]] uint32_t
read_bits(const ApplyHooks& hooks, BitCursor& cursor, uint32_t width) noexcept {
    return require_hook(hooks.read_bits, "read_bits")(hooks.context, &cursor, width);
}

[[nodiscard]] bool
carrier_alive(const KingdomsGame& game, uint32_t slot, uintptr_t& found) noexcept {
    const uintptr_t begin = game.unit_array_begin;
    const uintptr_t end = game.unit_array_end;
    const uintptr_t slot_at = begin + static_cast<uintptr_t>(slot) * sizeof(KingdomsUnit);
    found = 0;
    if (slot_at == 0 || slot_at < begin || slot_at > end)
        return false;
    const auto* unit = reinterpret_cast<const KingdomsUnit*>(slot_at);
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return false;
    found = slot_at;
    return true;
}

void store_build_fraction(KingdomsUnit& unit, uint32_t byte) noexcept {
    const float scale = std::bit_cast<float>(build_scale_bits);
    volatile double product = static_cast<double>(byte) * static_cast<double>(scale);
    volatile double current = static_cast<double>(unit.build_remaining);
    const bool product_number = product == product;
    const bool current_number = current == current;
    if (!product_number || !current_number || product == current)
        return;
    unit.build_remaining = static_cast<float>(product);
    unit.flags |= full_state_build_bit;
}

// The timing line starts with the 26-character English clock text, newline included.
void format_clock_text(char* out, std::size_t room, const std::tm& kept) noexcept {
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
        "%.3s %.3s%3d %.2d:%.2d:%.2d %d\n",
        days[kept.tm_wday],
        months[kept.tm_mon],
        kept.tm_mday,
        kept.tm_hour,
        kept.tm_min,
        kept.tm_sec,
        1900 + kept.tm_year
    );
}

void write_timing(const FrameClock& clock, double now, const PumpHooks& hooks) noexcept {
    const std::time_t now_time = std::time(nullptr);
    const std::tm* broken = std::localtime(&now_time);
    std::tm kept{};
    if (broken != nullptr) {
        const int words[broken_time_words] = {
            broken->tm_sec,
            broken->tm_min,
            broken->tm_hour,
            broken->tm_mday,
            broken->tm_mon,
            broken->tm_year,
            broken->tm_wday,
            broken->tm_yday,
            broken->tm_isdst,
        };
        kept.tm_sec = words[0];
        kept.tm_min = words[1];
        kept.tm_hour = words[2];
        kept.tm_mday = words[3];
        kept.tm_mon = words[4];
        kept.tm_year = words[5];
        kept.tm_wday = words[6];
        kept.tm_yday = words[7];
        kept.tm_isdst = words[8];
    }
    char line[timing_bytes];
    char* cursor = line;
    std::size_t room = sizeof line;
    char stamp[64];
    format_clock_text(stamp, sizeof stamp, kept);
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
    std::FILE* file = std::fopen("c:\\TAKTimings.txt", "a+");
    if (file == nullptr)
        return;
    const std::size_t length = std::strlen(line);
    std::fwrite(line, 1, length, file);
    std::fclose(file);
}

[[nodiscard]] uint32_t session_kind(const PumpHooks& hooks, const KingdomsGame& game) noexcept {
    return require_hook(hooks.session_kind, "session_kind")(hooks.context, game.mission);
}

/// Leaves the match and shows the leave window.
///
/// @return true when the window was shown and the frame should return
bool show_leave(const PumpHooks& hooks, bool& mark_only) noexcept {
    require_hook(hooks.leave_match, "leave_match")(hooks.context);
    const uint32_t window =
        require_hook(hooks.find_window, "find_window")(hooks.context, leave_window);
    if (window == 0) {
        mark_only = true;
        return false;
    }
    require_hook(hooks.show_window, "show_window")(hooks.context, window);
    return true;
}

void note_drop_window(const PumpHooks& hooks, uint32_t window, uint32_t flag) noexcept {
    if (window != 0)
        require_hook(hooks.set_window_flag, "set_window_flag")(hooks.context, window, flag);
}

} // namespace

void sim_apply_full_unit_state(
    KingdomsGame& game,
    BitCursor& cursor,
    KingdomsUnit& unit,
    uint32_t experience_bits,
    const ApplyHooks& hooks
) noexcept {
    const uint32_t type_bits = read_bits(hooks, cursor, game.type_id_bits);
    if ((type_bits & type_low_mask) == 0) {
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
            return;
        if ((unit.flags & OA_KINGDOMS_UNIT_DYING) == 0) {
            require_hook(hooks.send_death, "send_death")(hooks.context, unit, 0);
            return;
        }
        require_hook(hooks.step_unit, "step_unit")(hooks.context, unit);
        return;
    }

    bool replace = true;
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
        unit.type_index == static_cast<uint16_t>(type_bits))
        replace = false;
    if (take_bit(cursor) != 0)
        return;

    const uint32_t pos_x = read_bits(hooks, cursor, position_bits) << position_shift;
    const uint32_t pos_y = read_bits(hooks, cursor, position_bits) << position_shift;
    const uint32_t pos_z = read_bits(hooks, cursor, position_bits) << position_shift;
    const uint32_t heading_byte = read_bits(hooks, cursor, angle_bits);
    const uint32_t pitch_byte = read_bits(hooks, cursor, angle_bits);
    const uint32_t bank_byte = read_bits(hooks, cursor, angle_bits);
    const uint32_t orientation = (heading_byte << heading_dword_shift) | (bank_byte << angle_shift);
    const uint16_t pitch = static_cast<uint16_t>(pitch_byte << angle_shift);

    const auto* definitions = ref_as<const KingdomsUnitDef>(game.unit_defs);
    const int32_t max_velocity = definitions[type_bits & type_low_mask].max_velocity;
    int32_t speed = max_velocity;
    if (max_velocity > 0) {
        const uint32_t sample = read_bits(hooks, cursor, speed_bits);
        const int32_t scaled =
            require_hook(hooks.scale_speed, "scale_speed")(hooks.context, sample);
        const int64_t wide = static_cast<int64_t>(scaled) * static_cast<int64_t>(max_velocity);
        speed = static_cast<int32_t>(wide >> speed_shift);
    }

    const uint32_t occupy = read_bits(hooks, cursor, occupy_bits);
    const uint32_t carrier = take_bit(cursor);
    CarryLink link{};
    if (carrier != 0) {
        link.slot = unit.slot_index;
        link.other = static_cast<uint16_t>(read_bits(hooks, cursor, carrier_slot_bits));
        link.piece = static_cast<int8_t>(require_hook(hooks.read_signed_bits, "read_signed_bits")(
            hooks.context, &cursor, piece_bits
        ));
        link.occupy = static_cast<uint8_t>(occupy);
        if (link.other == 0)
            return;
        uintptr_t found = 0;
        if (!carrier_alive(game, link.other, found))
            return;
    }

    KingdomsUnit* current = &unit;
    if (replace) {
        SpawnState message{};
        message.kind = spawn_message_kind;
        message.type_id = static_cast<uint16_t>(type_bits);
        message.slot = unit.slot_index;
        message.pos_x = static_cast<int32_t>(pos_x);
        message.pos_y = static_cast<int32_t>(pos_y);
        message.pos_z = static_cast<int32_t>(pos_z);
        message.orientation = orientation;
        message.pitch = pitch;
        message.speed = speed;
        message.occupy = occupy & occupy_mask;
        KingdomsUnit* spawned = require_hook(hooks.spawn, "spawn")(
            hooks.context, static_cast<uint32_t>(unit.seat_byte), &message
        );
        if (spawned == nullptr)
            return;
        current = spawned;
    } else {
        require_hook(hooks.place, "place")(
            hooks.context,
            unit,
            static_cast<int32_t>(pos_x),
            static_cast<int32_t>(pos_y),
            static_cast<int32_t>(pos_z),
            occupy
        );
        unit.bank = static_cast<uint16_t>(bank_byte << angle_shift);
        unit.heading = static_cast<uint16_t>(heading_byte << angle_shift);
        unit.pitch = pitch;
        unit.speed_limit = speed;
    }

    if (carrier != 0) {
        uintptr_t found = 0;
        if (link.other != 0)
            (void)carrier_alive(game, link.other, found);
        if (found != current->carrier || current->attach_piece != link.piece) {
            require_hook(hooks.reparent, "reparent")(hooks.context, &link, reparent_flag);
        }
    } else if (current->carrier != 0) {
        CarryLink detach{};
        detach.slot = current->slot_index;
        detach.piece = static_cast<int8_t>(detach_piece);
        detach.occupy = static_cast<uint8_t>(occupy);
        require_hook(hooks.reparent, "reparent")(hooks.context, &detach, reparent_flag);
    }

    ref_as<ScriptMachineHold>(current->script_machine)->cleared = 0;

    current->health =
        static_cast<int16_t>(static_cast<uint16_t>(read_bits(hooks, cursor, health_bits)));
    store_build_fraction(*current, read_bits(hooks, cursor, fraction_bits));

    const uint32_t activity = read_bits(hooks, cursor, activity_bits);
    require_hook(hooks.set_activity, "set_activity")(
        hooks.context, *current, activity, activity_or_mode
    );
    require_hook(hooks.set_activity, "set_activity")(
        hooks.context, *current, (~activity) & activity_byte_mask, activity_and_mode
    );

    const uint32_t level = read_bits(hooks, cursor, experience_bits);
    const auto& definition = *ref_as<const KingdomsUnitDef>(current->def);
    oa::kingdoms::sim::health::set_veteran_level(*current, definition, static_cast<int32_t>(level));

    if (current->motion == 0)
        return;
    auto* motion = ref_as<ReceivedMotion>(current->motion);
    motion->extra = read_bits(hooks, cursor, motion_bits);
    motion->low = read_bits(hooks, cursor, motion_bits);
    motion->mid = read_bits(hooks, cursor, motion_bits);
    motion->high = read_bits(hooks, cursor, motion_bits);
    const uint32_t low_bit = take_bit(cursor);
    motion->flags =
        static_cast<uint16_t>((motion->flags & motion_keep_low) | (low_bit << motion_low_shift));
    const uint32_t high_bit = take_bit(cursor);
    motion->flags =
        static_cast<uint16_t>((motion->flags & motion_keep_high) | (high_bit << motion_high_shift));
}

uint32_t sim_local_has_no_enemy(const KingdomsGame& game) noexcept {
    const KingdomsPlayer& local = game.players[game.local_seat];
    if (local.pos_d == 0)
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
    if (local.pos_d == 0)
        return 0;
    return local.unit_limit == 0 ? 1u : 0u;
}

uint32_t sim_no_active_enemy_after_warmup(const KingdomsGame& game) noexcept {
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
        const auto* info = ref_as<const KingdomsPlayerInfo>(player.player_info);
        if ((info->flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0)
            continue;
        if (player.pos_d == 0)
            return 0;
        if (!status_active(status))
            continue;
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
    KingdomsGame& game, uint32_t settings, const ShutdownHooks& hooks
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
    require_hook(hooks.release_packets, "release_packets")(hooks.context);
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
        require_hook(hooks.alliance_begin, "alliance_begin")(
            hooks.context, &alliance, alliance_byte
        );
        require_hook(hooks.alliance_rebuild, "alliance_rebuild")(hooks.context, &alliance);
        require_hook(hooks.alliance_finish, "alliance_finish")(hooks.context, &alliance);
    }
    require_hook(hooks.set_phase, "set_phase")(hooks.context, phase_argument_three);
}

void sim_pump_match_frame(KingdomsGame& game, FrameClock& clock, const PumpHooks& hooks) noexcept {
    require_hook(hooks.render_view, "render_view")(hooks.context);
    if (game.phase_timer.phase_marks != 0) {
        require_hook(hooks.mark_phase, "mark_phase")(
            hooks.context, game.phase_timer, frame_phase_slot
        );
    }
    require_hook(hooks.pump_frame, "pump_frame")(hooks.context);
    clock.frames += frame_step;
    const double now = require_hook(hooks.frame_seconds, "frame_seconds")(hooks.context);
    const int32_t stop = require_hook(hooks.read_autostop, "read_autostop")(hooks.context);
    if (stop != 0) {
        const int32_t again = require_hook(hooks.read_autostop, "read_autostop")(hooks.context);
        volatile double sum = static_cast<double>(again) + clock.started_at;
        volatile double sample = now;
        if (!(sum >= sample)) {
            write_timing(clock, sample, hooks);
            game.link_flags = static_cast<uint16_t>(game.link_flags | OA_KINGDOMS_LINK_LOCAL_LOST);
        }
    }

    bool ended = false;
    bool mark_only = false;
    if ((game.link_flags & OA_KINGDOMS_LINK_LOCAL_LOST) != 0) {
        const uint32_t kind = session_kind(hooks, game);
        if (kind != mission_kind_three) {
            ended = show_leave(hooks, mark_only);
        } else if (
            require_hook(hooks.host_still_connected, "host_still_connected")(hooks.context) != 0
        ) {
            KingdomsPlayer& local = game.players[game.local_seat];
            if ((game.link_flags & link_drop_noted) == 0) {
                auto* info = ref_as<KingdomsPlayerInfo>(local.player_info);
                info->flags_hi = static_cast<uint8_t>(info->flags_hi | OA_KINGDOMS_INFO_HI_OPEN);
                require_hook(hooks.prepare_drop, "prepare_drop")(hooks.context);
                const int32_t count = require_hook(hooks.drop_count, "drop_count")(hooks.context);
                if (count > 0 && local.send_block == 0) {
                    if (require_hook(hooks.pending_drop, "pending_drop")(hooks.context) > 0) {
                        const uint32_t window = require_hook(hooks.find_window, "find_window")(
                            hooks.context, drop_window
                        );
                        note_drop_window(hooks, window, 1);
                        game.link_flags = static_cast<uint16_t>(game.link_flags | link_drop_noted);
                        return;
                    }
                    const uint32_t seat =
                        require_hook(hooks.drop_seat, "drop_seat")(hooks.context) & 0xffu;
                    auto* seat_info = ref_as<KingdomsPlayerInfo>(game.players[seat].player_info);
                    if ((seat_info->flags & info_flag_bit) != 0) {
                        const uint32_t window = require_hook(hooks.find_window, "find_window")(
                            hooks.context, drop_window
                        );
                        note_drop_window(hooks, window, 0);
                        game.link_flags = static_cast<uint16_t>(game.link_flags | link_drop_noted);
                        return;
                    }
                }
                require_hook(hooks.notify_drop, "notify_drop")(
                    hooks.context, drop_notice_first, drop_notice_second
                );
                ended = show_leave(hooks, mark_only);
            } else {
                auto* info = ref_as<KingdomsPlayerInfo>(local.player_info);
                const bool open = (info->flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0;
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
                        if (player.unit_limit != 0 || player.pos_d == 0) {
                            const uint32_t id =
                                require_hook(hooks.seat_id, "seat_id")(hooks.context, player.index);
                            require_hook(hooks.reject_seat, "reject_seat")(
                                hooks.context, id, seat_reject_reason
                            );
                        }
                    }
                    if (session_kind(hooks, game) != mission_kind_three) {
                        require_hook(hooks.notify_drop, "notify_drop")(
                            hooks.context, drop_notice_first, drop_notice_second
                        );
                    }
                    ended = show_leave(hooks, mark_only);
                }
            }
        }
    }
    if (ended)
        return;

    if (!mark_only && game.restart != 0) {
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
            const auto* name = reinterpret_cast<const char*>(static_cast<uintptr_t>(
                require_hook(hooks.mission_name, "mission_name")(hooks.context, game.mission)
            ));
            char copy[name_bytes];
            std::size_t length = 0;
            while (name[length] != '\0')
                ++length;
            std::memcpy(copy, name, length + 1u);
            require_hook(hooks.reload_named, "reload_named")(hooks.context, game.mission, copy);
            require_hook(hooks.after_reload, "after_reload")(hooks.context);
            require_hook(hooks.set_phase, "set_phase")(hooks.context, phase_argument_one);
        }
    }

    if (game.phase_timer.phase_marks != 0) {
        require_hook(hooks.mark_phase, "mark_phase")(
            hooks.context, game.phase_timer, frame_phase_slot
        );
    }
}

} // namespace oa::kingdoms::sim::core::session
