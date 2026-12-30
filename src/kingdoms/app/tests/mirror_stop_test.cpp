// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A remote unit walks, its owner stops, and the copy ends where the
// owner's route left it until the next full record names the owner's
// integer position. The walk and stop records below carry the points of
// one unit of the recorded relay game 513a65dedcef72 (sent stream
// 513a65dedcef72-steve-out.rec.zst): its last walking update at tick
// 15498 names (2336,5184) and (2352,5200), its stop update at tick 15639
// carries no points, and its full record at tick 15649 names the integer
// position (155058176, 4194304, 341573632).

#include "skirmish.hpp"

#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/netgame/transport/bitstream.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using namespace oa::kingdoms::netgame::match_status;
namespace net = oa::netgame;
namespace movement = sim::movement;
namespace remote = sim::core::remote;
namespace session = sim::core::session;
namespace walk = sim::core::walk;

constexpr int32_t k_start_x = 2336 << 16;
constexpr int32_t k_start_y = 64 << 16;
constexpr int32_t k_start_z = 5184 << 16;
constexpr int32_t k_full_x = 155058176;
constexpr int32_t k_full_y = 4194304;
constexpr int32_t k_full_z = 341573632;

struct Fixture {
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    std::array<KingdomsUnitDef, 4> defs{};
    std::array<KingdomsUnit, 4> units{};
    std::array<movement::Motion, 1> motions{};
    std::array<movement::Navigator, 1> paths{};
    std::array<movement::RemotePath, 1> remote_paths{};
    std::array<uint8_t, 6 * sim::orders::goal_slot_bytes> goal_bytes{};
    std::array<uint8_t, 6> goal_used{};
    sim::orders::GoalStore goal_store{
        goal_bytes.data(), goal_used.data(), static_cast<uint32_t>(goal_used.size())
    };
    sim::orders::OrderQueueEnv order_queue{};
    sim::core::units::UnitEnv world{};
    walk::WalkHooks walk_hooks{};
    std::string_view load_failure{};
    uint32_t move_count{};
    uint32_t settle_count{};

    Fixture() {
        game->unit_array_begin = 0x1000;
        game->unit_def_count = 4;
        game->type_id_bits = 7;
        game->map_bits_x = 10;
        game->map_bits_y = 10;
        auto& sender = game->players[0];
        sender.occupied = 1;
        sender.status = 3;
        sender.index = 0;
        sender.units_begin = 1;
        sender.units_end = 3;

        auto& def = defs[1];
        def.max_velocity = 2 << 16;
        def.acceleration = 2 << 16;
        def.brake_rate = 2 << 16;
        def.turn_rate = 0x4000;
        def.turn_in_place_rate = 0x4000;
        def.speed_byte = 1;
        def.sight_distance = 0;
        def.move_rate_1 = 1 << 16;
        def.move_rate_2 = 2 << 16;

        auto& unit = units[1];
        unit.slot_index = 1;
        unit.type_index = 1;
        unit.def = 1;
        unit.motion = 1;
        unit.seat = 1;
        unit.seat_byte = 0;
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        unit.pos_x = k_start_x;
        unit.pos_y = k_start_y;
        unit.pos_z = k_start_z;
        unit.heading = 24576;
        unit.speed_limit = 2 << 16;
        unit.health = 16000;
        for (int i = 2; i <= 3; ++i) {
            units[i].slot_index = static_cast<uint16_t>(i);
            units[i].seat = 1;
        }

        motions[0].navigator = 2;
        remote_paths[0].unit = 1;

        world.game = game.get();
        world.units = units.data();
        world.unit_count = static_cast<int32_t>(units.size());
        world.defs = defs.data();
        world.def_count = static_cast<int32_t>(defs.size());
        world.map.units_end = units.data() + units.size() - 1;
        world.motion.blocks = motions.data();
        world.motion.capacity = static_cast<int32_t>(motions.size());
        world.motion.paths = paths;
        world.motion.remote_paths = remote_paths;

        walk_hooks.context = this;
        walk_hooks.record_at = [](void* context, walk::RecordKind kind, oa_ref32 ref) -> void* {
            auto& self = *static_cast<Fixture*>(context);
            switch (kind) {
            case walk::RecordKind::motion:
                return ref >= 1 && ref <= self.motions.size() ? &self.motions[ref - 1] : nullptr;
            case walk::RecordKind::navigator:
                return ref == 2 ? static_cast<void*>(&self.remote_paths[0]) : nullptr;
            case walk::RecordKind::player:
                return ref == 1 ? static_cast<void*>(&self.game->players[0]) : nullptr;
            case walk::RecordKind::unit_position:
                return ref == self.game->unit_array_begin ? static_cast<void*>(&self.units[0])
                                                          : nullptr;
            default:
                return nullptr;
            }
        };
        auto& motion = walk_hooks.world.motion;
        motion.context = this;
        motion.accumulate_phase = [](void*, KingdomsGame&, int32_t) {};
        motion.send_activity = [](void*, KingdomsUnit&, int32_t, int32_t) {};
        motion.navigator_step = [](void* context, void* object) {
            auto& self = *static_cast<Fixture*>(context);
            auto& route = *static_cast<movement::RemotePath*>(object);
            movement::path_step_remote(route, self.units[route.unit]);
        };
        motion.navigator_query = [](void*, void* object) {
            return movement::path_remote_ready(*static_cast<movement::RemotePath*>(object));
        };
        motion.orders_when_due = [](void* context, movement::Motion& mot, KingdomsUnit& unit) {
            auto& self = *static_cast<Fixture*>(context);
            movement::RouteSurvey survey{};
            survey.disabled = 1;
            movement::movement_step_around_cells(
                mot,
                unit,
                self.defs[unit.def],
                self.game->players[0],
                *self.game,
                &self.remote_paths[0],
                survey
            );
        };
        auto& ground = walk_hooks.world.ground;
        ground.context = this;
        ground.clear_weapon_busy = [](void*, KingdomsUnit*, int32_t) {};
        ground.toggle_activity = [](void*, KingdomsUnit*, int32_t, int32_t) {};
        ground.play_and_post = [](void*, uint32_t, const char*, int32_t, int32_t) {};
        ground.post_script_event = [](void*, KingdomsUnit*, const char*) {};
        ground.terrain_enabled = [](void*, const movement::LiveNavigator& nav) {
            return movement::path_remote_extra(*static_cast<movement::RemotePath*>(nav.object));
        };
        ground.terrain_present = [](void*, KingdomsPlayer*, int32_t) { return 0; };
        ground.terrain_ground = [](void*, KingdomsPlayer*, int32_t) { return 0; };
        ground.terrain_water = [](void*, KingdomsPlayer*, int32_t) { return 0; };
        ground.terrain_factor = [](void*, const movement::LiveNavigator& nav, int32_t* out) {
            movement::path_copy_remote_dword(*static_cast<movement::RemotePath*>(nav.object), *out);
            return out;
        };
        ground.goal_present = [](void*, const movement::LiveNavigator& nav) {
            return static_cast<int32_t>(
                movement::path_remote_ready(*static_cast<movement::RemotePath*>(nav.object))
            );
        };
        ground.read_route =
            [](void*, const movement::LiveNavigator& nav, movement::RouteSpan* out, int32_t count) {
                std::array<int32_t, 9> points{};
                movement::path_expand_remote_points(
                    *static_cast<movement::RemotePath*>(nav.object), points.data(), count
                );
                out->from = {points[0], points[1], points[2]};
                out->to = {points[3], points[4], points[5]};
                out->after =
                    count == 3 ? movement::WorldPoint{points[6], points[7], points[8]} : out->to;
            };
        ground.scaled_speed_limit = [](void*, KingdomsUnit* unit, int32_t* out) {
            *out = unit->speed_limit;
            return out;
        };
        auto& footprints = walk_hooks.world.footprint;
        footprints.context = this;
        footprints.cell_height = [](void*, int16_t, int16_t) { return uint8_t{0}; };
        footprints.note_motion_tick = [](void*, oa_ref32, uint32_t) {};
        footprints.retarget_grid_link = [](void*, KingdomsUnit&, uint32_t) {};
        footprints.unlink_grid_unit = [](void*, KingdomsUnit&) {};
        footprints.stamp_class_grids = [](void*, KingdomsUnit&) {};
        footprints.refresh_window = [](void*, uint32_t, uint32_t) {};
        footprints.grow_footprint = [](void*, uint32_t, uint32_t) {};
        walk_hooks.world.map_world.game = game.get();
        walk_hooks.world.map_world.units = units.data();
        walk_hooks.world.map_world.units_end = units.data() + units.size() - 1;
        walk_hooks.world.map_world.definitions = defs.data();
        walk_hooks.world.map_world.definition_count = static_cast<int32_t>(defs.size());
        walk_hooks.world.motion_plots.plot_at =
            [](void*, int32_t, int32_t) -> const sim::map::MapPlot* { return nullptr; };
        auto& scripts = walk_hooks.world.scripts;
        scripts.context = this;
        scripts.start_named_script = [](void*,
                                        oa_ref32,
                                        const char*,
                                        oa_ref32,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t,
                                        int32_t) { return 0; };
        scripts.query_script =
            [](void*, oa_ref32, const char*, int32_t*, int32_t*, int32_t*, int32_t*) { return 0; };
        scripts.refresh_piece_transforms = [](void*, KingdomsUnit*) {};
        scripts.resolve_vertices = [](void*, oa_ref32) -> const sim::script::calls::ScriptVertex* {
            return nullptr;
        };

        order_queue.game = game.get();
        order_queue.units = units.data();
        order_queue.unit_count = static_cast<uint32_t>(units.size());
    }

    OwnerStream make_stream() {
        return {
            world,
            goal_store,
            order_queue,
            walk_hooks,
            load_failure,
            this,
            [](void* owner, KingdomsUnit& unit) {
                auto& self = *static_cast<Fixture*>(owner);
                ++self.move_count;
                walk::step_motion(*self.game, unit, self.defs[unit.def], self.walk_hooks);
            },
            [](void* owner, KingdomsUnit& unit) {
                auto& self = *static_cast<Fixture*>(owner);
                ++self.settle_count;
                walk::settle_unit(*self.game, unit, self.defs[unit.def], self.walk_hooks);
            },
            [](void* owner, KingdomsUnit& unit, net::BitReader& reader) {
                auto& self = *static_cast<Fixture*>(owner);
                auto cursor = remote::BitCursor{
                    .stream = &reader,
                    .single_bit = [](void* source) -> uint32_t {
                        return net::bit_reader_read_bit(static_cast<net::BitReader*>(source));
                    },
                };
                session::ApplyHooks apply{};
                apply.context = owner;
                apply.read_bits = [](void*, remote::BitCursor& c, int32_t width) {
                    return net::bit_reader_read(static_cast<net::BitReader*>(c.stream), width);
                };
                apply.read_signed_bits = [](void*, remote::BitCursor& c, int32_t width) {
                    return static_cast<int32_t>(
                        net::bit_reader_read_signed(static_cast<net::BitReader*>(c.stream), width)
                    );
                };
                apply.clear_script_word = [](void*, KingdomsUnit&) {};
                apply.motion_record = [](void* context, KingdomsUnit& target) {
                    return &static_cast<Fixture*>(context)->motions[target.motion - 1];
                };
                apply.reparent = [](void*, const session::CarryLink*, uint32_t) {};
                apply.activity.context = owner;
                apply.activity.start_script = [](void*, uint32_t, const char*, int32_t, int32_t) {};
                apply.activity.walk_callbacks = [](void*, KingdomsUnit&, int32_t) {};
                apply.activity.player_from_ref = [](void* context, uint32_t) {
                    return &static_cast<Fixture*>(context)->game->players[0];
                };
                sim::map::MapWorld map{};
                map.game = self.game.get();
                map.units = self.units.data();
                map.units_end = self.units.data() + self.units.size() - 1;
                map.definitions = self.defs.data();
                map.definition_count = static_cast<int32_t>(self.defs.size());
                sim::map::FootprintHooks footprints{};
                footprints.context = owner;
                footprints.cell_height = [](void*, int16_t, int16_t) { return uint8_t{0}; };
                footprints.note_motion_tick = [](void*, oa_ref32, uint32_t) {};
                footprints.retarget_grid_link = [](void*, KingdomsUnit&, uint32_t) {};
                footprints.unlink_grid_unit = [](void*, KingdomsUnit&) {};
                footprints.stamp_class_grids = [](void*, KingdomsUnit&) {};
                footprints.refresh_window = [](void*, uint32_t, uint32_t) {};
                footprints.grow_footprint = [](void*, uint32_t, uint32_t) {};
                session::sim_apply_full_unit_state(
                    self.world, cursor, unit, 4, map, footprints, apply
                );
            },
        };
    }
};

/// One 0x2C record: header, the given delta for window slot 0, end of
/// deltas, then a full record written by `write_full`.
template <class Full>
std::array<uint8_t, 64>
make_record(uint32_t tick, bool with_delta, int32_t count, Full write_full) {
    std::array<uint8_t, 64> bytes{};
    net::BitWriter writer{};
    net::bit_writer_init(&writer, bytes.data(), bytes.size() / 4);
    net::bit_writer_write(&writer, 0x2cu, 8);
    net::bit_writer_write(&writer, 0u, 16);
    net::bit_writer_write(&writer, tick, 32);
    if (with_delta) {
        net::bit_writer_write(&writer, 0u, 16); // window slot 0
        net::bit_writer_write(&writer, 1u, 7);  // type 1
        net::bit_writer_write_bit(&writer, 0);  // blocked
        net::bit_writer_write_bit(&writer, 0);  // held
        net::bit_writer_write(&writer, static_cast<uint32_t>(count), 2);
        if (count >= 1) {
            net::bit_writer_write_bit(&writer, 0);
            net::bit_writer_write(&writer, 2336u / 16, 10);
            net::bit_writer_write_bit(&writer, 0);
            net::bit_writer_write(&writer, 5184u / 16, 10);
        }
        if (count >= 2) {
            net::bit_writer_write_bit(&writer, 0);
            net::bit_writer_write(&writer, 2352u / 16, 10);
            net::bit_writer_write_bit(&writer, 0);
            net::bit_writer_write(&writer, 5200u / 16, 10);
        }
        net::bit_writer_write_bit(&writer, count == 0 ? 1 : 0); // stopping
        if (count == 0)
            net::bit_writer_write(&writer, 0u, 8); // rest heading high byte
    }
    net::bit_writer_write(&writer, 0xffffu, 16);
    write_full(writer);
    const auto length = net::bit_writer_byte_length(&writer);
    net::bit_writer_patch_byte(&writer, 1, static_cast<uint8_t>(length));
    net::bit_writer_patch_byte(&writer, 2, static_cast<uint8_t>(length >> 8));
    bytes[63] = static_cast<uint8_t>(length);
    return bytes;
}

void write_empty_full(net::BitWriter& writer) {
    net::bit_writer_write(&writer, 0u, 7); // no unit
}

void write_walker_full(net::BitWriter& writer) {
    net::bit_writer_write(&writer, 1u, 7); // type 1
    net::bit_writer_write_bit(&writer, 0); // dying
    net::bit_writer_write(&writer, static_cast<uint32_t>(k_full_x >> 16), 16);
    net::bit_writer_write(&writer, static_cast<uint32_t>(k_full_y >> 16), 16);
    net::bit_writer_write(&writer, static_cast<uint32_t>(k_full_z >> 16), 16);
    net::bit_writer_write(&writer, 24576u >> 8, 8); // heading high byte
    net::bit_writer_write(&writer, 0u, 8);          // pitch
    net::bit_writer_write(&writer, 0u, 8);          // bank
    net::bit_writer_write(&writer, 255u, 8);        // speed byte
    net::bit_writer_write(&writer, 1u, 2);          // occupy
    net::bit_writer_write_bit(&writer, 0);          // carrier
    net::bit_writer_write(&writer, 16000u, 16);     // health
    net::bit_writer_write(&writer, 0u, 8);          // build
    net::bit_writer_write(&writer, 0u, 8);          // activity
    net::bit_writer_write(&writer, 0u, 4);          // level
    net::bit_writer_write(&writer, 0u, 32);         // motion speed
    net::bit_writer_write(&writer, 0u, 32);         // motion along
    net::bit_writer_write(&writer, 0u, 32);         // motion cross
    net::bit_writer_write(&writer, 0u, 32);         // motion lateral
    net::bit_writer_write_bit(&writer, 0);          // on road
    net::bit_writer_write_bit(&writer, 0);          // in water
}

} // namespace

int main() {
    Fixture fixture;
    auto stream = fixture.make_stream();
    const auto hooks = owner_stream(stream);
    KingdomsMatchSettings settings{};
    settings.unit_modulus = 3;

    const auto apply = [&](const std::array<uint8_t, 64>& bytes, uint32_t tick) {
        fixture.game->sim_tick = static_cast<int32_t>(tick);
        const auto length = bytes[63];
        const auto status = net_apply_unit_state(
            fixture.world,
            &fixture.game->players[0],
            std::span(bytes).first(length),
            settings,
            hooks
        );
        OA_CHECK(status == net::WireError::ok);
        OA_CHECK(fixture.load_failure.empty());
    };

    // Walking update (tick 10 of the record's own clock; the full record
    // of this record lands on the second window unit).
    apply(make_record(10, true, 2, write_empty_full), 10);
    const auto& route = fixture.remote_paths[0];
    OA_CHECK(route.count == 2);
    OA_CHECK(route.points[0].x == 2336 && route.points[0].z == 5184);
    OA_CHECK(route.points[1].x == 2352 && route.points[1].z == 5200);
    OA_CHECK(fixture.units[1].pos_x == 153122992);
    OA_CHECK(fixture.units[1].pos_y == k_start_y);
    OA_CHECK(fixture.units[1].pos_z == 339769520);

    // Stop update: no points, the stopping bit set.
    apply(make_record(11, true, 0, write_empty_full), 11);
    OA_CHECK(fixture.remote_paths[0].count == 0);
    // The copy ends the stop update where its own route left it: it does
    // not reach the owner's halted position on this update.
    OA_CHECK(fixture.units[1].pos_x == 153122992);
    OA_CHECK(fixture.units[1].pos_y == k_start_y);
    OA_CHECK(fixture.units[1].pos_z == 339769520);
    OA_CHECK(fixture.units[1].pos_x != k_full_x);
    OA_CHECK(fixture.motions[0].speed == 0);

    // Next full record of the walking unit (tick 12 selects window slot 0).
    apply(make_record(12, false, 0, write_walker_full), 12);
    OA_CHECK(fixture.units[1].pos_x == k_full_x);
    OA_CHECK(fixture.units[1].pos_y == k_full_y);
    OA_CHECK(fixture.units[1].pos_z == k_full_z);
    return oa::test::check_exit_status();
}
