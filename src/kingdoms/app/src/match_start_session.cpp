// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match start, last part: seat orders, the session, the map script, the drawing and
// the hooks the match clock calls.

#include "match_setup.hpp"

#include "lan.hpp"
#include "load_clock.hpp"
#include "match_keys.hpp"
#include "match_trace.hpp"
#include "runtime_camera.hpp"
#include "seat_picture.hpp"
#include "skirmish.hpp"

#include "oa/base/text.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/audio/sound/world.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/netgame/lobby/seats.hpp"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/match_status/status.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records/directed_records.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/present/core/picture_animation.hpp"
#include "oa/kingdoms/present/core/renderer_resources.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/kingdoms/present/effects/airborne_particles.hpp"
#include "oa/kingdoms/present/effects/flames_and_spray.hpp"
#include "oa/kingdoms/present/effects/model_emitters.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"
#include "oa/kingdoms/present/live.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/pulses.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_commands.hpp"
#include "oa/kingdoms/sim/scenario/map_script.hpp"
#include "oa/kingdoms/sim/scenario/mission_end.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/kingdoms/sim/visibility/markers.hpp"
#include "oa/kingdoms/sim/visibility/shroud.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"
#include "oa/kingdoms/ui/hud/readout.hpp"
#include "oa/kingdoms/ui/hud/selection.hpp"
#include "oa/ui/player_mutes.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <ios>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

namespace {

/// Returns the match's records as its digests are worked out from them.
TickSample tick_sample(const Setup& state) {
    // The seat modulus sets the active pool, including its spare slot.
    // The backing store also has room for larger missions.
    return {
        state.game,
        std::span(state.slots).first(static_cast<size_t>(state.env.unit_count)),
        state.pools,
        state.shots,
        state.clock.generator,
        state.runtime_seed
    };
}

} // namespace

namespace {

/// Draws a small square round the place one unit of a drawn move goes to.
void mark_move_place(
    const KingdomsGame& game, const sim::map::CellPoint& place, const ui::hud::DragHooks& hooks
) {
    constexpr float half = 3.0F;
    constexpr uint32_t ink = 0xffffffff;
    constexpr uint32_t line_list = 2;
    auto at = present::view::project_world_point(game, place);
    if (hooks.screen && !hooks.screen(hooks.context, place, at))
        return;
    const auto left = static_cast<float>(at.x) - half;
    const auto right = static_cast<float>(at.x) + half;
    const auto top = static_cast<float>(at.y) - half;
    const auto bottom = static_cast<float>(at.y) + half;
    const std::array<std::array<float, 2>, 8> ends{{
        {left, top},
        {right, top},
        {right, top},
        {right, bottom},
        {right, bottom},
        {left, bottom},
        {left, bottom},
        {left, top},
    }};
    std::array<present::core::HandlerVertex, ends.size()> edges{};
    for (std::size_t index = 0; index < ends.size(); ++index)
        edges[index] = {ends[index][0], ends[index][1], 0, 1, ink, 0, 0, 0};
    const auto device = hooks.acquire(hooks.context);
    hooks.lines(hooks.context, device, line_list, edges);
    hooks.release(hooks.context);
}

} // namespace

namespace match_calls {

void bind_session(Setup& setup) {
    auto& game = setup.game;
    auto& env = setup.env;
    setup.load.grid_hooks.context = &setup;
    setup.load.grid_hooks.init_seat_orders = start_orders;
    setup.load.grid_hooks.fill_build_picture = [](void* owner, uint8_t seat) {
        auto& active = match(owner);
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("build picture seat");
        auto& data = active.knowledge[seat].emplace(open_match_seat_picture(
            active.game,
            seat,
            active.build_pictures,
            active.picture_storage[seat],
            active.pools[seat],
            active.definitions,
            active.weapons,
            active.clock.generator
        ));
        const auto& player = active.game.players[seat];
        active.seat_data[seat] = &data;
        active.status.pictures[seat] = data.picture;
        data.owned = seat_units(owner, player);
        data.pool_units = {active.env.units, active.env.map.units_end};
        data.sight.context = owner;
        data.sight.owner = [](void* context, const KingdomsUnit& unit) -> const KingdomsPlayer* {
            return unit_owner(context, unit);
        };
        data.sight.definition = unit_definition;
        data.sight.visible = unit_in_sight;
    };
    setup.load.grid_hooks.release_build_picture = [](void* owner, uint8_t seat) {
        auto& active = match(owner);
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("build picture seat");
        sim::orders::close_seat_picture(seat, active.build_pictures.data());
        active.status.pictures[seat] = nullptr;
        active.seat_data[seat] = nullptr;
        active.knowledge[seat].reset();
        active.picture_storage[seat] = {};
    };
    setup.load.grid_hooks.alloc_squads = [](void* owner, KingdomsPlayer& player) {
        const auto seat = player.index;
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("squad table");
        auto& state = match(owner);
        // Mirrored units receive hits too, but their seat has no local order table.
        auto& reactions = state.builders.at(seat).squad;
        reactions.context = owner;
        reactions.unit_definition = unit_definition;
        reactions.unit_owner = unit_owner;
        reactions.pieces = &state.pieces;
        reactions.notify_unit = state.activity.walk_callbacks;
        reactions.phase_mark = mark_phase;
        auto& lists = state.members.at(seat);
        for (size_t i = 0; i < lists.size(); ++i) {
            const size_t start = (seat * lists.size() + i) * state.member_capacity;
            lists[i].base = static_cast<oa_ref32>(1 + start * sizeof(oa_ref32));
            lists[i].units = std::span(state.member_slots).subspan(start, state.member_capacity);
        }
        sim::ai::knowledge::sim_alloc_squads(
            player,
            seat + 1u,
            static_cast<oa_ref32>(1 + seat * sizeof(squads::SquadTable)),
            match(owner).squads[seat]
        );
    };
    env.map.game = &game;
    env.map.motions = env.motion.blocks;
    env.map.motion_count = env.motion.capacity;
    env.map.plots = setup.plots.data();
    env.map.units = env.units;
    env.map.units_end = env.units + env.unit_count - 1;
    env.map.definitions = env.defs;
    env.map.definition_count = env.def_count;
    env.map.sight_words = env.sight_words;
    env.map.random_state = env.draw_state;
    env.calls.context = &setup;
    env.settle.context = &setup;
    env.settle.settle_pieces = [](void* owner, KingdomsUnit& actor) {
        auto& active = match(owner);
        auto& scripts = active.scripts;
        if (actor.def >= scripts.definitions.size())
            records::not_implemented("unit definition");
        auto& def = scripts.definitions[actor.def];
        char name[sim::script::script_title_bytes]{};
        std::memcpy(name, def.unitname, sizeof def.unitname);
        const auto root = sim::script::unit_model(def, name, scripts.hooks);
        const auto corners = active.geometry.models.at(root).selection_corners();
        if (!corners)
            return;
        sim::map::map_settle_pieces(
            active.game,
            active.env.plots,
            actor,
            def,
            *corners,
            actor.motion ? &active.motions.at(actor.motion - 1) : nullptr,
            owner,
            [](void* context) { return display_clock(match(context)); }
        );
    };
    env.calls.notify_placed = [](void* owner, KingdomsUnit& unit) {
        // Plain and COB maps do nothing at placement. The unit walk sends
        // UnitCreated after the unit script runs, even for reinforcements
        // spawned by a map command that is still on the script stack.
        auto& state = match(owner);
        const auto kind = state.script.kind;
        if (kind == scenario::MapScriptKind::scenario)
            scale_scenario_unit(state, unit);
        else if (kind != scenario::MapScriptKind::plain && kind != scenario::MapScriptKind::cob)
            records::not_implemented("scripted map unit placement");
    };
    env.calls.notify_removed = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        if (state.game.hover_unit == unit.slot_index)
            state.game.hover_unit = 0;
        if (state.unit_info_contact == unit.slot_index)
            state.unit_info_contact = 0;
        if (state.script.kind == scenario::MapScriptKind::cob)
            map_script::sim_script_unit_destroyed(
                state.script.holder, unit, state.load.script_hooks.owner
            );
        else if (state.script.kind == scenario::MapScriptKind::scenario)
            scenario::sim_count_scenario_unit(state.script.cart, unit);
        else if (state.script.kind != scenario::MapScriptKind::plain)
            records::not_implemented("scripted map unit removal");
    };
    env.calls.mission_placed = [](void* owner, KingdomsGame& game, KingdomsUnit& unit) {
        auto& state = match(owner);
        if (game.mission_end != 1)
            records::not_implemented("mission end reference");
        outcome::sim_fanout_end_slot3(state.end.lists, unit, state.end_hooks);
    };
    env.calls.mission_removed = [](void* owner, KingdomsGame& game, KingdomsUnit& unit) {
        auto& state = match(owner);
        if (game.mission_end != 1)
            records::not_implemented("mission end reference");
        outcome::sim_fanout_end_slot1(state.end.lists, unit, state.end_hooks);
    };
    env.calls.assign_squad = [](void* owner, KingdomsUnit& unit, int32_t which) {
        auto& state = match(owner);
        const auto seat = unit.seat_byte;
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("squad seat");
        const auto reference = match_unit_ref(state, unit);
        squads::sim_assign_unit_squad(
            unit,
            reference,
            which,
            state.game,
            state.game.players[seat],
            state.squads[seat],
            state.members[seat],
            unit.motion ? &state.motions.at(unit.motion - 1) : nullptr,
            {owner, [](void* context, oa_ref32 ref) {
                 // A navigator in the air, or of another machine's unit, keeps no mark.
                 auto& paths = match(context).paths;
                 if (ref > paths.size())
                     return;
                 auto& nav = paths.at(ref - 1);
                 if (nav.kind == sim::movement::navigator_kind_waypoint_path)
                     nav.flags |= sim::movement::path_mark_changed;
             }}
        );
    };
    setup.session.hooks.context = &setup;
    setup.session.hooks.chat =
        [](void* owner, std::string_view text, uint8_t channel, uint16_t flags, uint8_t seat) {
            char line[OA_KINGDOMS_MESSAGE_TEXT_BYTES];
            base::text::copy_terminated(line, text);
            auto& state = match(owner);
            constexpr uint8_t typed_chat = 8;
            if (channel == typed_chat && seat_muted(state, seat, oa::ui::player_mutes::mute_chat)) {
                *state.report << "Chat of seat " << +seat << " not shown\n";
                return;
            }
            const auto& pieces = state.pieces.hooks;
            pieces.post_text(pieces.context, line, channel, flags, seat);
            *state.report << "Chat " << line << '\n';
            hear_take_command(state, seat, line);
            if (state.room && seat != state.game.local_seat && seat == state.room->host_seat())
                if (const auto said = text.find(": "); said != std::string_view::npos)
                    state.base_offer.hear_host(text.substr(said + 2));
            if (channel == typed_chat)
                take_speed_lock_line(state, seat, line);
        };
    setup.session.hooks.team =
        [](void* owner, KingdomsPlayer& receiver, uint8_t sender, uint8_t value) {
            auto& state = match(owner);
            records::net_handle_directed_byte(state.session, receiver, sender, value);
            *state.report << "Sight from seat " << +sender << (value ? " shared" : " withheld")
                          << " at tick " << state.game.sim_tick << ".\n";
        };
    setup.session.hooks.speed = [](void* owner, uint8_t speed, int32_t send) {
        auto& state = match(owner);
        records::net_send_speed(state.delivery, state.speed, speed, send != 0, speed_hooks(state));
    };
    setup.session.hooks.finish = [](void* owner, uint8_t seat, bool victory) {
        auto& state = match(owner);
        if (victory)
            netgame::match_status::net_mark_respawn_wait(state.game, seat, state.status.finish);
        else
            netgame::match_status::net_clear_respawn_wait(state.game, seat, state.status.finish);
    };
    setup.session.hooks.builder =
        [](void* owner, KingdomsUnit* source, KingdomsUnit& subject, int32_t mode) {
            complete_product(owner, source, &subject, mode);
        };
    setup.session.hooks.broadcast =
        [](void* owner, uint32_t from, std::span<const uint8_t> bytes, records::Delivery mode) {
            auto& delivery = match(owner).delivery;
            if (mode == records::Delivery::unguaranteed)
                return records::net_broadcast_unguaranteed(delivery, from, bytes);
            return records::net_broadcast_record(delivery, from, bytes);
        };
    env.calls.send_unit_spawn = [](void* owner, KingdomsUnit& unit) {
        records::net_send_unit_spawn(match(owner).session, unit);
    };
    env.calls.send_build_complete = [](void* owner, KingdomsUnit& unit, KingdomsUnit& subject) {
        records::net_send_build_complete(match(owner).session, unit, subject);
    };
    map_script::MapScriptHooks& script = setup.load.script_hooks.owner;
    script.context = &setup;
    script.units = &env;
    script.convert_unit = convert_unit;
    setup.session.hooks.convert = receive_unit;
    script.sight_buffers = &setup.sight.buffers;
    script.choose_starts = choose_starts;
    script.finish_starts = [](void* owner, int32_t event, int32_t routes) {
        auto& state = match(owner);
        (void)netgame::match_status::net_submit_match_report(
            state.reports, event, static_cast<uint8_t>(routes), {}
        );
    };
    script.set_view =
        [](void* owner, int32_t x, int32_t y, int32_t glide, map_script::ViewOrigin origin) {
            auto& state = match(owner);
            move_fixed_view(state, x, y, glide, origin);
            if (glide) {
                present::view::render_set_view_or_target(state.game, x, y, glide, state.view_radar);
                return;
            }
            if (state.camera) {
                state.camera->set_position(x, y);
                return;
            }
            present::view::render_set_view_or_target(state.game, x, y, glide, state.view_radar);
        };
    setup.view_radar = {&setup, [](void* context, const KingdomsGame& current) {
                            auto* widget =
                                ui::hud::render_effect_singleton(match(context).battle_map);
                            if (!widget)
                                records::not_implemented("battle map");
                            ui::hud::render_project_view_to_widget(current, *widget);
                        }};
    setup.hooks.chase_focus = [](void* owner) {
        auto& state = match(owner);
        const int32_t x = state.game.view_x;
        const int32_t y = state.game.view_y;
        const bool tracking = state.game.focus_unit != 0;
        // The player's view shakes by the battle's rolls and spends none of them.
        auto rolls = state.runtime_seed;
        chase_fixed_view(state);
        present::view::render_chase_focus(
            state.game, state.slots, state.shots.shots, rolls, state.view_radar
        );
        if (state.camera)
            state.camera->note_chase(x, y);
        if (tracking && (x != state.game.view_x || y != state.game.view_y))
            *state.report << "Followed view to " << state.game.view_x << ',' << state.game.view_y
                          << " at tick " << state.game.sim_tick << ".\n";
    };
    script.sound_gap = [](void* owner, const KingdomsGame&) {
        return audio::sound::audio_available_voices(match(owner).sound_device->mixer);
    };
    script.marker_point =
        [](void* owner, const KingdomsGame&, sim::map::CellPoint& point, int32_t index) {
            return scenario::sim_marker_point(match(owner).markers, point, index);
        };
    script.player_info = [](void* owner, const KingdomsPlayer& seat) -> const KingdomsPlayerInfo* {
        return player_info(owner, seat.player_info);
    };
    script.type_id = [](void* owner, const char* name) -> uint32_t {
        const auto* type = defs::find_by_unitname(&match(owner).types, name);
        return type ? type->def.id : 0;
    };
    script.unit_def = [](void* owner, const KingdomsUnit& unit) {
        const auto& sight = match(owner).sight;
        return sight.definition(owner, unit.def);
    };

    auto& named = setup.named_build;
    named.context = &setup;
    named.unit_definition = unit_definition;
    named.init_goal = flight_point;
    named.attach_goal = attach_flight_goal;
    named.set_goal_limit = [](void*, void* bytes, uint16_t radius) {
        sim::orders::air_goal_set_arrival_radius(
            *static_cast<sim::orders::OrderTarget*>(bytes), static_cast<int16_t>(radius)
        );
    };
    named.type_id = [](void* owner, const char* name) {
        const auto& lookup = match(owner).load.script_hooks.owner;
        return static_cast<uint16_t>(lookup.type_id(lookup.context, name));
    };
    setup.alerts.context = &setup;
    setup.alerts.definition = [](void* context, oa_ref32 ref) -> const KingdomsUnitDef& {
        const auto& match_state = match(context);
        return *match_state.sight.definition(context, ref);
    };
    setup.alerts.side = [](void* context, oa_ref32 ref) -> const KingdomsSide& {
        auto& game = match(context).game;
        if (!ref || ref > static_cast<uint32_t>(game.side_count))
            records::not_implemented("unit side");
        return game.sides[ref - 1];
    };
    setup.alerts.named =
        [](void* owner, const char* name, int32_t priority, uint8_t repeat, int32_t volume) {
            match(owner).named_build.play_build_sound(owner, name, priority, repeat, volume);
        };
    named.play_build_sound =
        [](void* owner, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            const auto playback = match_playback(match(owner));
            static_cast<void>(audio::sound::audio_play_named_sound(
                playback, name, priority, static_cast<uint32_t>(repeat), volume
            ));
        };

    script.play_named_sound = named.play_build_sound;
    bind_profile(setup);
    auto& allies = setup.load.allies;
    allies.context = &setup;
    allies.seats = {&setup, player_info};
    allies.setup_for = [](void* owner, KingdomsGame& session, int32_t index) {
        auto& copy = match(owner).seat_setup;
        copy = std::bit_cast<KingdomsNetPlayerSetup>(
            *player_info(owner, session.players[index].player_info)
        );
        return &copy;
    };
    allies.next_allied_seat = [](void* owner, int32_t seat, int32_t start) {
        auto& active = match(owner);
        return sim::core::remote::sim_next_allied_seat(
            active.game, seat, start, active.load.allies.seats
        );
    };
    bind_class_paths(setup);
    setup.start = {
        .settings = &setup.rules,
        .mission = &setup.load,
        .sight = script.sight_buffers,
        .sight_queue = env.sight_queue,
        .sight_hooks = env.sight,
        .classes = setup.movement.classes,
        .path_hooks = &setup.path_hooks,
        .units = &env,
        .missing_service = &setup.load_failure
    };
    auto& hooks = setup.hooks;
    hooks.context = &setup;
    hooks.seconds = elapsed;
    if (setup.room) {
        // Chat and the other directed records share the room's channels.
        setup.session.hooks.direct = [](void* owner,
                                        uint32_t from,
                                        uint32_t to,
                                        std::span<const uint8_t> bytes,
                                        records::Delivery mode) {
            return match(owner).room->send_directed(from, to, bytes, mode);
        };
        hooks.send_ping = [](void* owner) { match(owner).room->send_ping(); };
        hooks.sync_object = [](void* owner, int32_t force) {
            auto& active = match(owner);
            // Channel deadlines follow the display even when the match clock stops. A counted
            // run has no display, and its channels keep to the machine's clock.
            const auto now = video::video_scale_display_clock(
                active.display,
                active.counted_run ? video::ClockHooks{.seconds = elapsed}
                                   : active.status.finish.clock
            );
            if (active.load_failure.empty() && !active.room->flush(now, force != 0))
                active.load_failure = "network channel flush";
        };
        hooks.dispatch_records = [](void* owner) {
            auto& active = match(owner);
            if (!active.load_failure.empty())
                return;
            auto& victory = current_victory(active);
            const auto seats = victory_seats(active);
            if (!active.room->dispatch(
                    active.rules,
                    owner_stream(active),
                    active.session,
                    {victory, active.selected.header, seats, {}},
                    active.clock.lock_step ? LanPace::locked : LanPace::live
                ))
                active.load_failure = "network state dispatch";
        };
    } else if (setup.recorded)
        bind_playback(setup);
    hooks.scan_units = [](void* owner) { match(owner).formations.scan(); };
    hooks.virtual_slot = [](void* owner) {
        auto& state = match(owner);
        auto* machine =
            state.chapter && state.chapter->owner ? &state.chapter->owner->machine : nullptr;
        state.script.holder.script.create_height = 0;
        if (state.script.kind == scenario::MapScriptKind::scenario)
            run_scenario(state);
        else if (!tick_skirmish_map(state.script, machine)) {
            if (state.chapter && state.chapter->command_error)
                records::not_implemented(state.chapter->command_error);
            records::not_implemented("scripted map tick");
        }
        if (state.chapter)
            ++state.chapter->map_ticks;
        if (state.recorder) {
            // The skirmish clock stays local. Only the watcher needs an owner stream.
            for (auto& player : state.game.players) {
                if (!player.occupied || !player.units_begin)
                    continue;
                const auto body_tick = player.body_tick;
                send_owner_state(state.walk.context, player);
                player.body_tick = body_tick;
            }
        }
        // The scripted map is the tick's last work of its own.
        end_stats_tick(state.frame_stats);
    };
    hooks.advance_messages = [](void* owner) {
        auto& state = match(owner);
        static_cast<void>(records::net_advance_message_ring(
            state.game, static_cast<uint32_t>(state.options.text_scroll_time)
        ));
    };
    hooks.before_tick = [](void* owner) {
        auto& state = match(owner);
        look_fixed_view(state);
        if (state.give_due_orders)
            state.give_due_orders();
    };
    hooks.ends_frame = [](void* owner) {
        const auto& state = match(owner);
        return state.sampled % FixedView::ticks_a_picture == 0 ||
               state.sampled == state.fixed_view.last_tick;
    };
    hooks.sample_tick = [](void* owner) {
        auto& state = match(owner);
        begin_stats_tick(state.frame_stats);
        if (state.trace_failed)
            return;
        const bool first = state.sampled == 0;
        if (first && !state.trace_path.empty())
            state.trace.open(state.trace_path, std::ios::binary);
        state.trace_failed = !write_match_tick(
            tick_sample(state),
            state.clock.match_seed,
            first,
            state.trace_path.empty() ? nullptr : &state.trace,
            *state.report
        );
        // The full state includes the local seat. Only the units can be
        // compared between a live network game and a watcher of its recording.
        if (state.game.sim_tick % report_interval == 0 &&
            ((state.room && state.presenting) || (state.recorded && !state.trace_path.empty())))
            *state.report << "Battle " << unit_digest(state) << '\n';
        // After this tick's records, before the count moves on. Combat that
        // this tick has not applied yet is noted once the run stops.
        if (state.note_tick)
            state.note_tick(state.note_tick_context, state);
        ++state.sampled;
    };
    setup.world_effects.pictures.context = &setup;
    setup.world_effects.pictures.draw = [](void* owner,
                                           const formats::gaf::Frame* frame,
                                           int32_t x,
                                           int32_t y,
                                           uint8_t shadow,
                                           int32_t fade,
                                           uint32_t alpha) {
        draw_world_frame(match(owner), frame, {{x, y}, shadow, fade, alpha});
    };
    setup.world_effects.pictures.place = [](void* owner, const sim::map::CellPoint& point) {
        match(owner).software->note_places({&point, 1});
    };
    setup.world_effects.pictures.standing =
        [](void* owner, const formats::gaf::Frame* frame, int32_t x, int32_t y, int32_t elevation) {
            draw_world_frame(match(owner), frame, {.at = {x, y}, .elevation = elevation});
        };
    setup.world_effects.pictures.blended =
        [](void* owner, const formats::gaf::Frame* frame, int32_t x, int32_t y, int32_t elevation) {
            draw_effect(match(owner), frame, {x, y}, elevation, 1, 0, 0, true);
        };
    setup.world_effects.pictures.sequence = [](void* owner,
                                               oa_ref32 slot) -> const formats::gaf::Sequence& {
        const auto* picture = match(owner).animations.sequence(slot);
        if (!picture)
            records::not_implemented("world sprite sequence");
        return *picture;
    };
    setup.world_effects.hooks.context = &setup;
    setup.world_effects.hooks.column =
        [](void*, const sim::map::CellPoint& point, int32_t size, int32_t duration, int32_t layer) {
            units::sim_effect_column(point, size, duration, layer);
        };
    setup.world_effects.hooks.settle = [](void* owner, effects::EffectPool& pool) {
        auto& state = match(owner);
        auto& cache = state.world_effects.manager->cache;
        sim::script::calls::FlyingHooks flight{};
        flight.context = owner;
        flight.step_emitter = [](void* context, oa_ref32 emitter) {
            return step_spray(match(context), emitter);
        };
        flight.drop_emitter = [](void* context, oa_ref32 emitter, uint8_t) {
            release_spray(match(context), emitter);
            return emitter;
        };
        flight.effect = [](void* context,
                           effects::EffectPool&,
                           const sim::map::CellPoint& point,
                           int32_t kind,
                           int32_t light) {
            auto& world = match(context).world_effects;
            effects::render_spawn_world_effect(*world.manager, world, point, kind, light);
        };
        flight.free_surface = [](void* context, KingdomsModelLayer& layer) {
            auto& active = match(context);
            const auto& store = active.world_effects.manager->cache;
            const auto offset =
                reinterpret_cast<const uint8_t*>(&layer) - reinterpret_cast<const uint8_t*>(&store);
            const auto slot = flying_picture_base +
                              static_cast<oa_ref32>(offset + offsetof(KingdomsModelLayer, picture));
            present::core::render_release_surface(
                layer, &active.active_types.pictures.memory, slot, model_picture_hooks(context)
            );
        };
        sim::script::calls::tick_flying_pieces(
            {pool, {reinterpret_cast<uint8_t*>(&cache), sizeof(cache)}},
            state.game,
            state.plots,
            state.selected.lava_world,
            state.selected.no_sea_level_trigger,
            flight
        );
    };
    hooks.destroy_fixed = [](void* owner) {
        auto& world = match(owner).world_effects;
        if (!world.manager)
            records::not_implemented("match effects manager");
        effects::render_expire_effect_nodes(*world.manager, world);
    };
    bind_feature_events(setup);
    hooks.tick_map_features = tick_map_features;
    hooks.hand_over_units = hand_over_units;
    bind_model_scene(setup);
    auto& visible = setup.battle.sight.effect_hooks;
    visible.context = &setup;
    visible.linked_draw = draw_shot_model;
    visible.draw_frame = [](void* owner,
                            int32_t x,
                            int32_t y,
                            int32_t half_width,
                            int32_t half_height,
                            int32_t alpha,
                            int32_t elevation) {
        auto& software = *match(owner).software;
        const std::size_t first = software.world.layers.size();
        auto pictures = model_picture_hooks(owner);
        pictures.query = [](void* context, int32_t selector) {
            return match(context).software->backend.query_value(selector);
        };
        pictures.mode = [](void* context, int32_t mode) {
            match(context).software->backend.set_state(mode);
        };
        pictures.quad = [](void* context,
                           oa_ref32 texture,
                           std::span<const present::core::MarkerVertex, 4> corners) {
            auto& state = match(context);
            const auto& display = state.battle.hooks;
            display.quad(
                display.context, state.software->holder.backend, texture, corners, nullptr
            );
        };
        present::core::render_draw_alpha_marker(
            x,
            y,
            half_width,
            half_height,
            static_cast<uint32_t>(alpha),
            match(owner).game.fx_white_texture,
            pictures
        );
        // A card's picture is made after the walk, and draws no rectangles.
        if (software.deferred())
            present::scene::record_light(software.world, first, {x, y}, elevation);
    };
    visible.prepare = [](void* owner, sim::visibility::EffectOwner&) {
        auto& state = match(owner);
        effects::FlyingDraw draw{};
        draw.context = owner;
        draw.paint = [](void* context, const KingdomsUnit& unit, sim::script::calls::FlyingBlock&) {
            display_unit(match(context), unit);
        };
        effects::render_draw_flying_pieces(
            *state.world_effects.manager, state.game, state.rules, state.sight.buffers, draw
        );
    };
    visible.resolve = [](void* owner, oa_ref32 slot) -> const sim::visibility::EffectNode* {
        return &match(owner).world_effects.manager->effect(slot);
    };
    visible.on_screen = [](void* owner, const sim::map::CellPoint& point) -> int {
        return present::view::console_test_point_in_view(match(owner).game, point);
    };
    visible.sprite = [](void* owner, std::span<const std::byte, 12> bytes) -> int {
        KingdomsFeatureCursor cursor{};
        std::memcpy(&cursor, bytes.data(), sizeof(cursor));
        auto& state = match(owner);
        const auto* frame =
            present::core::render_frame_pointer(cursor, state.animations.sequence(cursor.sequence));
        const auto& access = state.software->backend.hooks.pixels;
        return frame ? static_cast<int>(access.refer(access.context, frame)) : 0;
    };
    visible.draw_sprite = [](void* owner,
                             int slot,
                             int32_t x,
                             int32_t y,
                             int32_t shadow,
                             int32_t fade,
                             int32_t alpha,
                             int32_t elevation) {
        auto& state = match(owner);
        const auto& access = state.software->backend.hooks.pixels;
        const auto* frame = reinterpret_cast<const formats::gaf::Frame*>(
            access.resolve(access.context, static_cast<oa_ref32>(slot))
        );
        draw_effect(
            state,
            frame,
            {x, y},
            elevation,
            static_cast<uint8_t>(shadow),
            fade,
            static_cast<uint32_t>(alpha),
            false
        );
    };
    setup.battle.flight.context = &setup;
    setup.battle.flight.step = [](void* owner, oa_ref32 behavior, KingdomsShot& shot) {
        auto& state = match(owner);
        using enum defs::BehaviorKind;
        const auto kind = state.walk_state.spell_kind(behavior);
        if (kind == melee)
            return; // Melee has no flying picture.
        if (kind == lightning)
            return draw_bolt(state, state.types.weapons.at(behavior - 1).assets, shot);
        if (kind == fire || kind == bluefire || kind == dieselflame)
            return draw_flame(state, shot);
        if (const auto impact = wave_impact(kind)) {
            WaveContext wave{state, state.types.weapons.at(behavior - 1).assets, shot};
            return sim::combat::render_draw_wave(
                wave.assets.remote, shot, state.shot_env, wave.hooks(), *impact
            );
        }
        if (kind == hail)
            return sim::combat::sim_forward_hail_slot_38(shot, state.shot_hooks.hail);
        if (kind == wandering) {
            present::view::DueSprite sprite{};
            sprite.position = {shot.live_x, shot.live_y, shot.live_z};
            sprite.tick = shot.ready_tick;
            std::memcpy(&sprite.cursor, shot.weapon_art_state, sizeof sprite.cursor);
            const auto& frame = state.software->frame;
            present::view::render_draw_due_sprite(
                state.game,
                {frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()},
                state.env.plots,
                sprite,
                effect_pictures(state)
            );
            return;
        }
        auto draw = sim::visibility::draw_timed_effect;
        switch (kind) {
        case ballistic:
        case dropped:
            break;
        case line_mind:
        case line_stone:
        case line_frozen:
        case line_other:
        case guided:
            draw = sim::visibility::draw_due_effect;
            break;
        default:
            records::not_implemented("spell picture");
        }
        const auto seat = state.game.periodic_seat;
        const auto* spell = sim::combat::weapon_from(state.shot_env.weapons, shot.weapon);
        draw(
            shot,
            *spell,
            state.env.plots,
            state.game,
            state.rules,
            state.game.players[seat],
            state.sight.buffers.grid,
            state.los.at(seat).data(),
            state.battle.sight.effect_hooks
        );
    };
    auto& display = setup.battle.display;
    display.automatic = true;
    display.margin = 2;
    display.speed = setup.pace->refresh.detail_limit;
    auto& battle = setup.battle.hooks;
    battle.bounds = [](void* target,
                       oa_ref32 root,
                       sim::core::battle::AxisVector& low,
                       sim::core::battle::AxisVector& high,
                       int32_t recurse) {
        model_bounds(display_match(target), root, low, high, recurse);
    };
    battle.feature = draw_feature;
    battle.effects = [](void* context) {
        auto& active = display_match(context);
        effects::gui_draw_visible_effect_nodes(
            active.world_sprites,
            active.game,
            active.rules,
            active.sight.buffers,
            effect_pictures(active)
        );
    };
    battle.key = [](void* context, int32_t code) -> int32_t {
        const auto& active = display_match(context);
        constexpr int32_t shift = 0x198;
        // The marks of the orders show while an order given now would join them.
        return code == shift ? queue_held(active) : active.walk_state.keyboard->held(code);
    };
    battle.visible = [](void* context,
                        const KingdomsPlayer& viewer,
                        int16_t x,
                        int16_t z,
                        int16_t width,
                        int16_t depth,
                        int16_t height) -> int32_t {
        auto& active = display_match(context);
        const auto seat = active.game.periodic_seat;
        return sim::visibility::feature_in_sight(
            viewer,
            x,
            z,
            width,
            depth,
            height,
            active.rules,
            active.sight_words.data(),
            active.los.at(seat).data(),
            seat
        );
    };
    battle.weapon = [](void* context, oa_ref32 ref) -> const KingdomsWeapon& {
        const auto& weapons = display_match(context).weapons;
        if (!ref || ref >= weapons.size())
            records::not_implemented("battle mana definition");
        return weapons[ref];
    };
    battle.mana_per_shot =
        [](void* context, const KingdomsWeapon& spell, const KingdomsUnit& unit) {
            return sim::combat::mana_per_shot(spell, &unit, display_match(context).walk);
        };
    battle.panel = [](void* context, const char* name, const char* kind) {
        return display_match(context).panel_layout->battle_panel(name, kind);
    };
    battle.prepare_hud = prepare_scaled_hud;
    battle.finish_hud = finish_scaled_hud;
    battle.ghost = [](void* context) {
        auto& active = display_match(context);
        auto& band = active.selection;
        auto& view = active.battle;
        band.playfield = battle_pointer_area(active);
        band.max_x = view.display.width - 1;
        band.max_y = view.display.height - 1;
        sim::orders::OrderCommandWorld world{};
        world.tables = view.tables;
        world.plain_command_byte = left_click_orders(active) ? 1 : 0;
        video::ClockHooks clock{.seconds = elapsed};
        if (active.sampled == active.snapshot_tick && active.picture && active.picture->drag_start)
            pick_selection_drag(active, video::video_scale_display_clock(active.display, clock));
        const auto drawing = placement_drawing(view);
        const auto draw = [&] {
            ui::hud::ui_hud_draw_selected_model(
                active.game, band, world, active.display, clock, drawing
            );
        };
        if (!draw_build_tool(active, draw))
            draw();
        mark_drawn_move(active, [&](const sim::map::CellPoint& place) {
            mark_move_place(active.game, place, drawing);
        });
    };
    battle.shroud_picture = [](void* context) -> sim::visibility::ShroudPicture& {
        auto& picture = display_match(context).terrain.shroud.picture;
        if (!picture)
            records::not_implemented("battle shroud picture");
        return *picture;
    };
    battle.node = [](void* context, oa_ref32 link) {
        auto& active = display_match(context);
        if (link && link == active.spray.splash) {
            const auto& box = drawn_area(active);
            effects::render_draw_visible_particles(
                active.splash.list,
                active.emitters.spots,
                active.splash_vertices,
                active.game,
                {box.x1, box.y1, box.x2, box.y2},
                point_picture_hooks(active, active.spots_drawn),
                point_places(active)
            );
            return;
        }
        if (link && link == active.battle.display.overlay)
            return draw_smoke_ring(active, active.smoke, active.puffs);
        auto& wake = model_wake(active, link);
        auto& slot = wake.storage.slot;
        const auto& head = wake.nodes.at(slot.emitter.list.sentinel);
        slot.sentinel = {head.next, head.prev};
        const auto& frame = active.software->frame;
        Rect32 clip{frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()};
        if (active.turned_reach) {
            const auto& reach = *active.turned_reach;
            clip = {reach.x1, reach.y1, reach.x2, reach.y2};
        }
        effects::ParticleView camera{active.game, clip};
        const auto& display = active.battle.hooks;
        effects::ParticleDrawHooks draw{};
        draw.context = context;
        draw.holder = display.holder;
        draw.enter = display.acquire;
        draw.leave = display.release;
        // The software device draws points directly, without a texture stage.
        draw.mode = [](void* data, oa_ref32 device, uint32_t, uint32_t) {
            (void)display_backend(display_match(data), device);
        };
        draw.submit = [](void* data,
                         oa_ref32 device,
                         uint32_t primitive,
                         std::span<const effects::ParticleVertex> vertices) {
            std::array<KingdomsDrawVertex, ModelWake::capacity> points{};
            for (size_t i = 0; i < vertices.size(); ++i)
                points.at(i) = std::bit_cast<KingdomsDrawVertex>(vertices[i]);
            const auto target = display_match(data).software->drawing();
            target.lines(
                target.context,
                device,
                static_cast<int32_t>(primitive),
                std::span(points).first(vertices.size())
            );
        };
        draw.places = point_places(active);
        effects::render_submit_point_batch(wake.storage, wake.nodes, camera, draw);
    };
    battle.model_object = [](void* context, oa_ref32 link) -> const KingdomsModelObject& {
        return script_model(&display_match(context), link).object;
    };
    battle.definition = [](void* context, oa_ref32 ref) -> KingdomsUnitDef& {
        auto& active = display_match(context);
        if (!ref || ref >= active.definitions.size())
            records::not_implemented("battle unit type");
        return active.definitions[ref];
    };
    battle.player = [](void* context, oa_ref32 ref) -> const KingdomsPlayer& {
        const auto& players = display_match(context).game.players;
        // The battle names a seat by its number, counted from one. The match clock names the
        // player it waits for by the row's place in the game record.
        for (size_t row = 0; row < std::size(players); ++row)
            if (ref == row + 1 ||
                ref == offsetof(KingdomsGame, players) + row * sizeof(KingdomsPlayer))
                return players[row];
        records::not_implemented("battle player");
    };
    battle.label = [](void* context, const char* key) {
        return data::languages::translate(&display_match(context).battle_labels, key);
    };
    battle.squads = [](void* context, const KingdomsPlayer& seat) -> const squads::SquadTable& {
        return display_match(context).squads.at(seat.index);
    };
    hooks.refresh_desktop = [](void* owner, int32_t draw, int32_t) {
        auto& active = match(owner);
        if (!active.software || !active.battle_map)
            records::not_implemented("battle display");
        // The previous pass has finished with its sections.
        active.ground_cache.begin_view();
        active.drops_drawn = 0;
        active.spots_drawn = 0;
        auto& view = active.battle;
        auto& env = active.env;
        aim_turned_view(active, true);
        reach_turned_view(active);
        if (active.camera)
            active.camera->begin_world();
        active.software->bind_view(
            view, active.terrain, active.sections, active.hot, active.play_area
        );
        if (active.software->radar != active.battle_map.get()) {
            ui::hud::render_set_radar_view_mode(
                active.game, *active.battle_map, radar_layout(active)
            );
        }
        active.software->bind_radar(view, *active.battle_map);
        active.software->radar_outline = shown_radar_outline(active);
        active.software->shared_cameras = shared_camera_boxes(active);
        bind_order_marks(active);
        view.hooks.screen = nullptr;
        if (active.camera && active.camera->places_points())
            view.hooks.screen = [](void* context,
                                   const sim::map::CellPoint& point,
                                   present::core::PicturePoint& at) {
                return turned_place(display_match(context), point, at);
            };
        view.hooks.countdown = nullptr;
        if (active.show_countdown)
            view.hooks.countdown = [](void* context, const KingdomsUnit& unit) {
                auto& state = display_match(context);
                const auto* definition = unit_definition(&state, unit);
                return definition != nullptr
                           ? sim::orders::self_destruct_count(
                                 state.slots[unit.slot_index], *definition, state.pieces
                             )
                           : 0;
            };
        view.hooks.counters = nullptr;
        if (active.view_hacks.unit_counters.enabled)
            view.hooks.counters = [](void* context, const KingdomsUnit& unit) {
                return unit_counter_line(display_match(context), unit);
            };
        view.hooks.over_orders = nullptr;
        if (active.whiteboard.enabled || active.watched)
            view.hooks.over_orders = [](void* context) {
                auto& state = display_match(context);
                if (state.whiteboard.enabled)
                    draw_whiteboard_marks(state);
                if (state.watched_drawing.draw != nullptr)
                    state.watched_drawing.draw(state.watched_drawing.context, state);
            };
        view.display.filler_texture = active.game.fx_black_texture;
        view.display.message_limit = active.hide_recorded_chat ? 0 : active.options.max_text_lines;
        view.display.show_all_messages = active.options.chat_level != 0;
        view.display.chat_layout = active.view_hacks.chat_layout;
        view.display.bare = active.photo != nullptr;
        view.display.time = active.options.display_clock != 0;
        view.display.bars =
            active.photo ? active.photo->health_bars : active.visual.damage_bars != 0;
        view.display.blood = active.visual.pixel_sampling != 0;
        view.display.blood_spots = true;
        view.display.spots_node = active.spray.splash;
        view.display.overlay = active.smoke.count ? active.spray.smoke : 0;
        if (view.display.bars)
            active.software->bind_health(view.display, active.five_health_colours);
        view.sight.settings = &active.rules;
        view.sight.device = active.terrain.shroud.device;
        view.sight.bytes = active.los.at(active.game.periodic_seat);
        view.features = active.features.definitions;
        const auto& local = active.game.players[active.game.local_seat];
        view.first_slot = view.overlay.first_unit = static_cast<uint16_t>(local.units_begin);
        view.last_slot = view.overlay.last_unit = static_cast<uint16_t>(local.units_end);
        view.overlay.visibility = view.sight.bytes;
        view.overlay.units = active.slots;
        view.overlay.definitions = active.definitions;
        view.overlay.cells = active.search_cells;
        view.overlay.screen_height = view.display.height;
        fill_battle_issue_tables(active);
        view.shots = active.shot_env;
        view.phases = env.phase;
        view.display.hide_ring = static_cast<uint32_t>(
            active.capturing != 0 || (active.photo && !active.photo->selection)
        );
        if (active.pace == &active.fixed_pace.pace)
            active.fixed_pace.step();
        auto& pace = *active.pace;
        // The battle display moves its detail speed toward this rate after the
        // picture is drawn, so the models below use the speed it left last time.
        view.display.rate = static_cast<uint16_t>(pace.counted);
        pace.refresh.updates = 0;
        active.next_layer = 0;
        // A display frame steps twice. The result is latched on its own step,
        // and this draw is the picture of the frame that reached it.
        const bool card =
            active.picture && (active.presenting || active.sampled >= active.snapshot_tick);
        // Every world walk starts here, so the packs are bound before the
        // first model of the frame is found.
        bind_model_replacements(active);
        active.pack_draws.clear();
        active.pack_hooks = pack_draws(active);
        active.software->pack = &active.pack_hooks;
        active.software->begin_picture(
            card, active.camera ? active.camera->card_aim() : std::nullopt
        );
        view.sight.frame.beyond = active.software->world.fog_beyond =
            fog_cells_beyond(*active.software, active.game.view_x, active.game.view_y);
        // The world fills the battlefield the enlarged panels leave. A zoomed
        // frame is the world's own buffer, and this leaves that clip alone.
        clip_enlarged_play(active);
        const auto classic_count = active.game.hot_index;
        std::vector<uint16_t> classic_ids;
        const bool countable =
            classic_count >= 0 && static_cast<std::size_t>(classic_count) <= active.hot.size();
        if (countable)
            classic_ids.assign(
                active.hot.begin(), active.hot.begin() + static_cast<std::size_t>(classic_count)
            );
        const bool widened = countable && widen_turned_list(active, view);
        // Before the walk, so a name drawn on a unit uses this picture's part.
        hold_smooth_part(active, false);
        ui::hud::ui_hud_refresh_ingame_desktop(view, draw);
        stamp_field_marks(active);
        pace.refresh.detail_limit = view.display.speed;
        if (widened) {
            std::copy(classic_ids.begin(), classic_ids.end(), active.hot.begin());
            active.game.hot_index = classic_count;
            view.turned_rows = 0;
            view.feature_reach.reset();
        }
        // After the walk, so this picture is the one the next card blends from.
        hold_smooth_part(active, true);
        // The window moves the card by this margin. Words the walk drew on the
        // desktop, the news among them, move with that ground. The panels are
        // drawn after this returns, and they stay where they were placed.
        const auto& field = battle_screen_area(active);
        active.software->shift_past_desktop(field.x2 + 1, field.y2 + 1);
    };
    hooks.dispatch_keys = [](void* owner) {
        ui::console::console_dispatch_key(match(owner).commands.state);
    };
    hooks.edge_scroll = [](void* owner) {
        auto& state = match(owner);
        // Photo mode moves its view itself, and the picture's edges do not.
        if (!state.camera || state.photo)
            return;
        if (!state.pointer_seen)
            present::core::restore_cursor_sample(
                state.pointer, {state.window_width / 2, state.window_height / 2}
            );
        auto& game = state.game;
        const int32_t x = game.view_x, y = game.view_y;
        state.camera->step();
        if (x != game.view_x || y != game.view_y)
            *state.report << "Scrolled view to " << game.view_x << ',' << game.view_y << " at tick "
                          << game.sim_tick << ".\n";
    };
    hooks.list_units = [](void* owner) {
        auto& active = match(owner);
        aim_turned_view(active, false);
        const auto& box = active.play_area;
        present::view::render_list_playfield_units(
            active.game,
            active.rules,
            {box.x1, box.y1, box.x2, box.y2},
            active.slots,
            active.definitions,
            active.plots,
            active.sight.buffers,
            active.hot
        );
        fill_battle_issue_tables(active);
        const auto& local = active.game.players[active.game.local_seat];
        if (active.camera && active.camera->turned()) {
            if (const auto matrix = active.camera->projection()) {
                present::live::report_unit_screens(
                    *matrix,
                    box.x1,
                    box.y1,
                    active.report,
                    static_cast<int>(local.units_begin),
                    static_cast<int>(local.units_end),
                    [&](int slot) {
                        const auto& unit = active.slots[static_cast<std::size_t>(slot)];
                        return present::live::screen_unit(
                            slot, unit.pos_x, unit.pos_y, unit.pos_z, unit.flags, unit.health
                        );
                    }
                );
            }
        }
        if (active.sampled == active.snapshot_tick && active.picture) {
            if (active.picture->select_visible) {
                ui::hud::Desktop desktop{active.game, active.slots, active.hot, active.definitions};
                desktop.hooks.context = owner;
                desktop.hooks.refresh_selection = refresh_unit_panel;
                ui::hud::select_visible_units(desktop, true);
            } else
                refresh_unit_panel(owner);
        }
    };
    hooks.advance_effects = [](void* owner) {
        auto& state = match(owner);
        effects::render_advance_effect_nodes(state.world_sprites, state.world_effects.pictures);
    };
    hooks.tick_anim_plays = [](void* owner) {
        auto& state = match(owner);
        auto& cache = state.geometry;
        effects::EffectRecords<KingdomsFeatureCursor> cursors{};
        cursors.context = &cache;
        cursors.resolve = [](void* context, oa_ref32 link) -> KingdomsFeatureCursor& {
            return static_cast<present::model::ModelCache*>(context)->cursor(link);
        };
        effects::PictureHooks pictures{};
        pictures.context = &cache;
        pictures.sequence = [](void* context, oa_ref32 link) -> const formats::gaf::Sequence& {
            return *static_cast<present::model::ModelCache*>(context)->textures.at(link - 1);
        };
        effects::render_tick_anim_plays(
            state.game, {state.game.anim_play_list, cache.animations}, cursors, pictures
        );
        present::model::sync_mesh_cursors(cache);
    };
    hooks.counter = [](void*, tick::CounterParts& parts) {
        const auto count =
            static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        parts.low = static_cast<uint32_t>(count);
        parts.high = static_cast<uint32_t>(count >> 32);
    };
    hooks.milliseconds = [](void* owner) {
        return static_cast<int32_t>(display_clock(match(owner)));
    };
    hooks.session_kind = [](void* owner, oa_ref32) {
        return mission::campaign_kind(&match(owner).selected.header);
    };
    // Match start names every seat, including seats a save did not list.
    // The score reader then fills the seats that save recorded.
    hooks.init_seat = [](void* owner, int32_t seat, int32_t mode, int32_t side, int32_t) {
        if (seat < 0 || seat >= OA_KINGDOMS_PLAYER_COUNT)
            return;
        name_seat(
            match(owner),
            static_cast<uint8_t>(seat),
            static_cast<int8_t>(mode),
            static_cast<int8_t>(side),
            nullptr
        );
    };
    bind_footprint(setup);
    bind_player_status(setup);
    hooks.tick_player_status = [](void* owner, int32_t iterations, int32_t remaining) {
        auto& state = match(owner);
        if (state.before_first_pass)
            std::exchange(state.before_first_pass, {})();
        const bool waiting = !result_opens(state.game);
        netgame::match_status::net_tick_player_status(
            state.game, iterations, remaining, state.status
        );
        // The result can open before the requested picture. Capture that same frame, which ends
        // with its last step.
        if (state.counted_run && !state.play_past_end && waiting && result_opens(state.game))
            state.snapshot_tick = state.sampled + static_cast<std::size_t>(remaining);
        place_wild_units(state);
    };
    hooks.mission_name = [](void* owner, oa_ref32 ref) -> const char* {
        auto& state = match(owner);
        if (ref != state.game.mission)
            records::not_implemented("selected network mission");
        return state.selected.mission_name;
    };
    hooks.mission_ready = [](void* owner, oa_ref32 ref, const char* name) -> uint32_t {
        const auto& state = match(owner);
        return ref == state.game.mission && state.selected.after_kingdom &&
               !std::strcmp(name, state.selected.mission_name);
    };
    hooks.resolve_mission = [](void* owner, oa_ref32 ref, const char* name) -> int32_t {
        auto& state = match(owner);
        return state.hooks.mission_ready(owner, ref, name) && state.selected.strings[1][0] &&
               state.game.unit_def_count > 1;
    };
    hooks.host_id = [](void* owner) {
        auto& state = match(owner);
        return state.room ? state.room->host_id()
                          : static_cast<int32_t>(records::net_setup_host_id(state.session));
    };
    // A recorded match has no room, so no host can send it a file.
    hooks.host_seat = [](void* owner) -> uint32_t {
        auto& state = match(owner);
        return state.room ? state.room->host_seat()
                          : netgame::lobby::net_find_host_seat(state.session);
    };
    hooks.request_file = [](void* owner, char* path, KingdomsPlayer& seat) {
        if (auto* room = match(owner).room)
            (void)room->request_map_file(path, seat);
    };
    hooks.file_pending = [](void* owner) -> uint32_t {
        const auto* room = match(owner).room;
        return room ? room->file_transfer_pending() : 0;
    };
    hooks.file_progress = [](void* owner) -> uint32_t {
        const auto* room = match(owner).room;
        return room ? room->file_transfer_progress() : records::net_lowest_file_slot_progress({});
    };
    hooks.sleep = [](void* owner, uint32_t) {
        auto& state = match(owner);
        // The recorded players finished loading before their battle was played.
        if (state.recorded)
            std::ranges::fill(state.game.loaded_ack, uint8_t{1});
        if (!state.room)
            poll_load(state.game, owner, send_roster);
        else
            poll_network_loading(state);
    };
}

} // namespace match_calls

std::optional<uint32_t> battle_digest(const LiveBattle& battle) {
    if (!battle.state)
        return std::nullopt;
    const auto digest = digest_match(tick_sample(*battle.state));
    return digest ? std::optional(digest->total) : std::nullopt;
}

} // namespace oa::kingdoms::app
