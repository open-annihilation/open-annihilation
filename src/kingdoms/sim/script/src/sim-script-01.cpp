// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Turns, piece positions, angles and queries, sea occupancy and flying pieces.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/core/cache.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/sim/debris_pool.hpp"
#include "oa/sim/occupy.hpp"
#include "oa/sim/piece_query.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>

namespace oa::kingdoms::sim::script::calls {
namespace {

/// Divisor of the road and water multipliers. They are stored in 16.16.
constexpr int32_t scale_divisor = 65536;

/// Low sixteen bits, kept as a signed step.
[[nodiscard]] int16_t low16(int32_t value) noexcept {
    return static_cast<int16_t>(static_cast<uint16_t>(value));
}

/// `multiplier * rate / 65536`, truncated toward zero.
///
/// Both factors are whole numbers whose product fits in a double's significand,
/// and the divisor is a power of two, so the truncation is exact.
[[nodiscard]] int32_t scaled_limit(int32_t multiplier, uint16_t rate) noexcept {
    const double product = static_cast<double>(multiplier) * static_cast<double>(rate);
    const double scaled = product * (1.0 / static_cast<double>(scale_divisor));
    return oa::base::game_math::truncate_low32(scaled);
}

/// Limits `step` by the low sixteen bits of `full`, as an unsigned bound.
[[nodiscard]] int16_t clamp_to_full(int16_t step, int32_t full) noexcept {
    const int32_t step_s = step;
    const uint32_t bound = static_cast<uint16_t>(full);
    if (step_s >= static_cast<int32_t>(bound))
        return low16(full);
    if (step_s > -static_cast<int32_t>(bound))
        return step;
    const uint32_t negated = 0u - static_cast<uint32_t>(full);
    return low16(static_cast<int32_t>(negated));
}

/// Wrapped 32-bit sum.
[[nodiscard]] int32_t add32(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

/// Wrapped 32-bit difference.
[[nodiscard]] int32_t sub32(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

/// Unit fields the sea occupy update reads. The height is the whole vertical
/// position; the update keeps its high word.
struct OccupyUnit {
    KingdomsUnit* unit{};
    const ScriptCallHooks* hooks{};

    /// Returns the layer word.
    [[nodiscard]] uint32_t flags() const noexcept { return unit->flags; }

    /// Returns the unit's 16.16 vertical position.
    [[nodiscard]] int32_t altitude() const noexcept { return unit->pos_y; }

    /// Returns the occupy code last stored.
    [[nodiscard]] int32_t occupy_code() const noexcept {
        return static_cast<int32_t>(unit->sfx_occupy);
    }

    /// Stores the occupy code the script was told.
    void store_occupy_code(int32_t code) noexcept {
        unit->sfx_occupy = static_cast<uint32_t>(code);
    }
};

/// Definition fields the sea occupy update reads. The model top is the whole
/// model extent; the update keeps its high word.
struct OccupyDefinition {
    const KingdomsUnitDef* definition{};

    /// Returns the waterline byte.
    [[nodiscard]] uint8_t water_line() const noexcept { return definition->waterline; }

    /// Returns the model extent, 16.16.
    [[nodiscard]] int32_t model_height() const noexcept { return definition->extent_or_model; }
};

/// Map sea level, one unsigned byte.
struct OccupySea {
    uint8_t level{};

    /// Returns the sea level in whole world units.
    [[nodiscard]] uint8_t sea_level() const noexcept { return level; }
};

/// Starts setSFXoccupy with the new code. The stored code is still the old one.
void tell_occupy(void* context, int32_t code) {
    auto* viewed = static_cast<OccupyUnit*>(context);
    const ScriptCallHooks& hooks = *viewed->hooks;
    if (hooks.start_named_script == nullptr)
        oa::kingdoms::sim::script::not_implemented("start_named_script");
    hooks.start_named_script(
        hooks.context, viewed->unit->script, "setSFXoccupy", 0, 1, 1, code, 0, 0, 0
    );
}

} // namespace

void turn_direction(
    TurnStep& turn,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    uint16_t steering,
    int16_t step,
    int32_t in_place,
    const ScriptCallHooks& hooks
) noexcept {
    if (step == 0) {
        turn.clamped_step = 0;
    } else {
        const uint16_t rate = in_place != 0 ? definition.turn_in_place_rate : definition.turn_rate;
        int16_t clamped = 0;
        if ((steering & road_turn_scale) != 0)
            clamped = clamp_to_full(step, scaled_limit(definition.road_multiplier, rate));
        else if ((steering & water_turn_scale) != 0)
            clamped = clamp_to_full(step, scaled_limit(definition.water_multiplier, rate));
        else
            clamped = clamp_to_full(step, static_cast<int32_t>(rate));
        turn.clamped_step = clamped;
        unit.heading = static_cast<uint16_t>(
            static_cast<uint16_t>(unit.heading) + static_cast<uint16_t>(clamped)
        );
        unit.flags |= heading_changed_bit;
    }

    const int32_t degrees = static_cast<int32_t>(step) / angle_units_per_degree;
    const int32_t previous = turn.started_degrees;
    const int32_t product = previous * degrees;
    if (product < 0 || (product == 0 && previous + degrees != 0)) {
        if (hooks.start_named_script == nullptr)
            oa::kingdoms::sim::script::not_implemented("start_named_script");
        hooks.start_named_script(
            hooks.context, unit.script, "TurnDirection", 0, 1, 1, degrees, 0, 0, 0
        );
        turn.started_degrees = static_cast<int16_t>(degrees);
    }
}

PackedPieceAngles* pack_piece_angles(
    PackedPieceAngles& out,
    const KingdomsUnit& unit,
    const PieceMachine& machine,
    const ScriptPiece* pieces,
    int32_t piece_index
) noexcept {
    oa::sim::piece_query::Turns piece_turns{};
    if (piece_index == -1) {
        // For an enclosed passenger the three turns overlap the start of the
        // background cursor, in pitch, heading, bank order.
        static_assert(
            offsetof(PieceMachine, background) + sizeof(ScriptPiece) ==
            sizeof(PieceMachine) + offsetof(ScriptPiece, pitch)
        );
        std::array<int16_t, 3> turns{};
        std::memcpy(turns.data(), &machine.background, sizeof turns);
        const auto [pitch, heading, bank] = turns;
        piece_turns = {bank, heading, pitch};
    } else {
        const ScriptPiece& piece = pieces[piece_index];
        piece_turns = {piece.bank, piece.heading, piece.pitch};
    }
    const oa::sim::piece_query::Turns unit_turns{
        static_cast<int16_t>(unit.bank),
        static_cast<int16_t>(unit.heading),
        static_cast<int16_t>(unit.pitch)
    };
    const auto sum = oa::sim::piece_query::piece_direction(piece_turns, unit_turns);
    out = {sum.xy, sum.xz, sum.yz};
    return &out;
}

bool query_blood_point(
    KingdomsUnit* unit,
    const ScriptPiece* pieces,
    WorldVec& point,
    WorldVec& direction,
    const ScriptCallHooks& hooks
) noexcept {
    if (unit == nullptr)
        return false;
    if (hooks.query_script == nullptr)
        oa::kingdoms::sim::script::not_implemented("query_script");
    int32_t piece_index = -1;
    hooks.query_script(
        hooks.context, unit->script, "QueryBlood", &piece_index, nullptr, nullptr, nullptr
    );
    if (piece_index == -1)
        return false;
    if (hooks.refresh_piece_transforms == nullptr)
        oa::kingdoms::sim::script::not_implemented("refresh_piece_transforms");
    hooks.refresh_piece_transforms(hooks.context, unit);

    if (hooks.resolve_vertices == nullptr)
        oa::kingdoms::sim::script::not_implemented("resolve_vertices");
    const ScriptVertex* vertices =
        hooks.resolve_vertices(hooks.context, pieces[piece_index].vertices);
    const int32_t world_x = add32(unit->pos_x, vertices[0].x);
    const int32_t world_y = add32(unit->pos_y, vertices[0].y);
    const int32_t world_z = sub32(unit->pos_z, vertices[0].z);
    point.x = world_x;
    point.y = world_y;
    point.z = world_z;
    direction.x = sub32(add32(unit->pos_x, vertices[1].x), world_x);
    direction.y = sub32(add32(unit->pos_y, vertices[1].y), world_y);
    direction.z = sub32(sub32(unit->pos_z, vertices[1].z), world_z);
    return true;
}

void update_sfx_occupy(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    uint8_t sea_level,
    const ScriptCallHooks& hooks
) noexcept {
    OccupyUnit viewed{&unit, &hooks};
    const OccupyDefinition defined{&definition};
    const OccupySea sea{sea_level};
    oa::sim::occupy::OccupyPolicy policy{};
    policy.waterline_first = false;
    policy.air_uses_bands = false;
    policy.air_code = air_occupy_code;
    oa::sim::occupy::ScriptCall script{};
    script.context = &viewed;
    script.changed = tell_occupy;
    oa::sim::occupy::update_sea_occupy(viewed, defined, sea, policy, script);
}

namespace {
namespace debris = oa::sim::debris_pool;
namespace cache = oa::kingdoms::sim::core::cache;

constexpr uint16_t shown = 1;
constexpr uint32_t take_children = 0x40;
constexpr uint32_t spray_capacity = 100;
constexpr uint32_t blood_colours = 3;
constexpr int32_t splash = 9;
constexpr int32_t alternate_splash = 10;
constexpr int32_t whole_shift = 16;
constexpr uint32_t reject_none = 0;

/// Requires an operation at the point of use.
template <class Function>
Function required(Function fn, const char* name) noexcept {
    if (!fn)
        not_implemented(name);
    return fn;
}

/// Resolves a child or sibling in the unit's array.
ScriptPiece& linked(const PieceLinks& links, oa_ref32 ref) noexcept {
    return *required(links.piece, "resolve_piece")(links.context, ref);
}

/// Resolves the model that owns the untransformed vertices.
const PieceModel& model_of(const PieceLinks& links, const ScriptPiece& piece) noexcept {
    return *required(links.model, "resolve_model")(links.context, piece.model);
}

/// Resolves one array of model or transformed vertices.
const ScriptVertex* points(const PieceLinks& links, oa_ref32 ref) noexcept {
    return required(links.vertices, "resolve_vertices")(links.context, ref);
}

/// Extends one axis of a model box.
void extend(int32_t value, int32_t& low, int32_t& high) noexcept {
    if (value < low)
        low = value;
    else if (value > high)
        high = value;
}

/// Returns the number of bytes in a piece's transformed vertex array.
uint32_t vertex_bytes(const PieceModel& model) noexcept {
    return static_cast<uint32_t>(model.vertex_count) * static_cast<uint32_t>(sizeof(ScriptVertex));
}

/// Reads a record at its offset within the bounded cache.
template <class T>
T& cached(std::span<uint8_t> bytes, oa_ref32 offset) noexcept {
    return *reinterpret_cast<T*>(bytes.data() + offset);
}

constexpr debris::PieceFields<FlyingSlot, map::CellPoint> slot_fields{
    .live = &FlyingSlot::live, .flags = &FlyingSlot::flags
};

/// Maps a one-based cache owner back to the slot the cache must clear on reuse.
oa_ref32* owner_slot(void* context, oa_ref32 owner) noexcept {
    return &static_cast<FlyingPool*>(context)->slots[owner - 1];
}

/// Carves one block for the request, machine, nodes and vertex room.
bool carve(
    FlyingStore store, int32_t index, int32_t pieces, int32_t vertices, uint32_t flags
) noexcept {
    auto& pool = store.pool;
    const auto size = offsetof(FlyingBlock, root) +
                      static_cast<uint64_t>(pieces) * sizeof(ScriptPiece) +
                      static_cast<uint64_t>(vertices) * sizeof(ScriptVertex);
    if (size + cache::cache_block_header > store.bytes.size())
        return false;
    auto slots = live_slots(pool);
    cache::ObjectCache buffer{
        .capacity = pool.capacity,
        .base = store.bytes.data(),
        .cursor = static_cast<int32_t>(static_cast<uint32_t>(pool.cursor) - pool.storage),
        .context = &pool,
        .resolve_slot = owner_slot
    };
    FlyingSlot claim{.flags = flags};
    const auto owner = static_cast<oa_ref32>(index) + 1;
    if (!cache::sim_carve_cache_block(buffer, claim.block, owner, static_cast<int32_t>(size)))
        return false;
    pool.cursor = static_cast<int32_t>(pool.storage + static_cast<uint32_t>(buffer.cursor));
    if (!debris::claim_slot(slots.data(), flying_capacity, claim, slot_fields, reject_none))
        return false;
    pool.slots[index] = slots[static_cast<size_t>(index)].block;
    return true;
}

/// Joins the request's motion with the rotation words of the piece it names.
struct Motion {
    int32_t lifetime{};
    uint32_t flags{};
    map::CellPoint velocity{};
    map::CellPoint position{};
    int32_t rates[3]{};
    int16_t spin[3]{};
};

constexpr debris::PieceFields<Motion, map::CellPoint> motion_fields{
    nullptr,
    &Motion::lifetime,
    &Motion::flags,
    &Motion::velocity,
    &Motion::position,
    &Motion::rates,
    &Motion::spin
};

/// Settles one piece and publishes each change before any effect can observe it.
bool step_flight(
    FlyingStore store,
    FlyingBlock& block,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    int32_t alternate,
    int32_t disabled,
    const FlyingHooks& hooks
) noexcept {
    auto& request = block.request;
    auto& root = cached<ScriptPiece>(store.bytes, request.piece);
    const int32_t bank_rate = request.spin_rate[0];
    const int32_t pitch_rate = request.spin_rate[1];
    const int32_t heading_rate = request.spin_rate[2];
    Motion motion{
        request.lifetime,
        request.flags,
        request.velocity,
        request.position,
        {bank_rate, pitch_rate, heading_rate},
        {root.pitch, root.heading, root.bank}
    };
    // Keep the signed decrement in range even when the count wraps.
    if (motion.lifetime == std::numeric_limits<int32_t>::min())
        motion.lifetime = std::numeric_limits<int32_t>::max();
    request.lifetime = sub32(request.lifetime, 1);
    auto above = [&](const Motion& piece) {
        return (piece.position.y >> whole_shift) > game.sea_level;
    };
    auto clear = [&](const Motion& piece) {
        const int32_t ground = map::map_average_cell_bytes(game, plots, request.position);
        return ground < (piece.velocity.y >> whole_shift) + (piece.position.y >> whole_shift);
    };
    auto land = [&](const Motion&) {
        required(hooks.effect, "effect")(hooks.context, store.pool, request.position, 0, 0);
    };
    auto water = [&](const Motion&) {
        if (!disabled)
            required(hooks.effect, "effect")(
                hooks.context,
                store.pool,
                request.position,
                alternate ? alternate_splash : splash,
                -1
            );
    };
    auto moved = [&](const Motion& piece) {
        request.position = piece.position;
        root.pitch = piece.spin[0];
        root.heading = piece.spin[1];
        root.bank = piece.spin[2];
        request.velocity.y = piece.velocity.y;
        if (block.machine.spray_emitter)
            required(hooks.step_emitter, "step_emitter")(
                hooks.context, block.machine.spray_emitter
            );
    };
    return debris::settle_piece(
        motion, motion_fields, game.gravity, false, 0, above, clear, land, water, moved
    );
}

} // namespace

void count_piece_tree(
    const ScriptPiece& root, int32_t& pieces, int32_t& vertices, const PieceLinks& links
) noexcept {
    const ScriptPiece* node = &root;
    for (;;) {
        pieces = add32(pieces, 1);
        vertices = add32(vertices, model_of(links, *node).vertex_count);
        if (node->child)
            count_piece_tree(linked(links, node->child), pieces, vertices, links);
        if (!node->sibling)
            return;
        node = &linked(links, node->sibling);
    }
}

void copy_piece_tree(
    const ScriptPiece& root,
    std::span<uint8_t> bytes,
    oa_ref32& pieces,
    oa_ref32& vertices,
    const PieceLinks& links
) noexcept {
    const oa_ref32 here = pieces;
    auto* copy = new (bytes.data() + here) ScriptPiece(root);
    copy->vertices = vertices;
    pieces += sizeof(ScriptPiece);
    vertices += vertex_bytes(model_of(links, root));
    auto branch = [&](oa_ref32 source) -> oa_ref32 {
        if (!source)
            return 0;
        const oa_ref32 target = pieces;
        copy_piece_tree(linked(links, source), bytes, pieces, vertices, links);
        cached<ScriptPiece>(bytes, target).parent = here;
        return target;
    };
    copy->child = branch(root.child);
    copy->sibling = branch(root.sibling);
}

void expand_piece_box(
    const ScriptPiece& root, ScriptVertex& low, ScriptVertex& high, const PieceLinks& links
) noexcept {
    const ScriptPiece* node = &root;
    for (;;) {
        const auto& model = model_of(links, *node);
        if (model.vertex_count) {
            const auto* vertices = links.model_vertices
                                       ? links.model_vertices(links.context, model.vertices)
                                       : points(links, model.vertices);
            for (int32_t i = 0; i < model.vertex_count; ++i) {
                const auto& v = vertices[i];
                extend(v.x, low.x, high.x);
                extend(v.y, low.y, high.y);
                extend(v.z, low.z, high.z);
            }
        }
        if (node->child)
            expand_piece_box(linked(links, node->child), low, high, links);
        if (!node->sibling)
            return;
        node = &linked(links, node->sibling);
    }
}

void hide_piece_tree(ScriptPiece& root, const PieceLinks& links) noexcept {
    ScriptPiece* node = &root;
    for (;;) {
        node->flags &= ~shown;
        if (node->child)
            hide_piece_tree(linked(links, node->child), links);
        if (!node->sibling)
            return;
        node = &linked(links, node->sibling);
    }
}

int32_t find_flying_slot(const FlyingPool& pool) noexcept {
    const auto slots = live_slots(pool);
    return debris::find_free_slot(slots.data(), flying_capacity, &FlyingSlot::live);
}

void release_flying_slot(FlyingStore store, int32_t index, const FlyingHooks& hooks) noexcept {
    const oa_ref32 ref = store.pool.slots[index];
    FlyingSlot slot{.live = ref != 0, .block = ref};
    debris::release_slot(slot, &FlyingSlot::live, [&](const FlyingSlot& entry) {
        auto& machine = cached<FlyingBlock>(store.bytes, entry.block).machine;
        if (machine.spray_emitter)
            required(hooks.drop_emitter, "drop_emitter")(hooks.context, machine.spray_emitter, 1);
        const auto release = required(hooks.free_surface, "free_surface");
        release(hooks.context, machine.first_surface);
        release(hooks.context, machine.second_surface);
    });
    store.pool.slots[index] = 0;
}

void tick_flying_pieces(
    FlyingStore store,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    int32_t alternate,
    int32_t disabled,
    const FlyingHooks& hooks
) noexcept {
    auto slots = live_slots(store.pool);
    debris::settle_slots(slots.data(), flying_capacity, slot_fields, [&](const FlyingSlot& slot) {
        auto& block = cached<FlyingBlock>(store.bytes, slot.block);
        if (step_flight(store, block, game, plots, alternate, disabled, hooks))
            return true;
        release_flying_slot(store, static_cast<int32_t>(&slot - slots.data()), hooks);
        return false;
    });
}

void launch_flying_piece(
    FlyingStore store,
    const FlyingRequest& request,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    PieceMachine& machine,
    ScriptPiece* pieces,
    uint8_t blood,
    const PieceLinks& links,
    const ScriptCallHooks& scripts,
    const FlyingHooks& hooks
) noexcept {
    auto& source = pieces[request.piece_index];
    const auto& model = model_of(links, source);
    int32_t count = 1;
    int32_t vertices = model.vertex_count;
    const bool subtree = (request.flags & take_children) != 0 && source.child;
    if (subtree)
        count_piece_tree(linked(links, source.child), count, vertices, links);
    const int32_t index = find_flying_slot(store.pool);
    if (index < 0 || !carve(store, index, count, vertices, request.flags))
        return;
    const auto ref = store.pool.slots[index];
    auto& block = *new (store.bytes.data() + ref) FlyingBlock{};
    auto& flight = block.request;
    flight = request;
    auto& root = block.root;
    root = source;
    const oa_ref32 first = ref + offsetof(FlyingBlock, root);
    root.vertices =
        first + static_cast<uint32_t>(count) * static_cast<uint32_t>(sizeof(ScriptPiece));
    if (subtree) {
        oa_ref32 next = first + sizeof(ScriptPiece);
        oa_ref32 room = root.vertices + vertex_bytes(model);
        root.child = next;
        copy_piece_tree(linked(links, source.child), store.bytes, next, room, links);
        cached<ScriptPiece>(store.bytes, root.child).parent = first;
    } else {
        root.child = 0;
    }
    root.parent = 0;
    root.sibling = 0;
    flight.piece = first;
    flight.definition = unit.def;
    flight.seat = unit.seat_byte;
    flight.position = {unit.pos_x, unit.pos_y, unit.pos_z};
    block.machine.piece_count = count;
    block.machine.transform_dirty = 1;
    block.machine.no_shadow = 1;
    block.machine.root_piece = first;
    block.machine.palette_slot = definition.side + offsetof(KingdomsSide, palette);
    if (blood) {
        int32_t answer = -1;
        required(scripts.query_script, "query_script")(
            scripts.context, unit.script, "QueryBlood", &answer, nullptr, nullptr, nullptr
        );
        if (answer != -1) {
            block.machine.spray_emitter = required(hooks.make_emitter, "make_emitter")(
                hooks.context, spray_capacity, definition, blood_colours
            );
            const map::CellPoint position{unit.pos_x, unit.pos_y, unit.pos_z};
            required(hooks.place_emitter, "place_emitter")(
                hooks.context, block.machine.spray_emitter, spray_capacity, position
            );
        }
    }
    machine.draw_count = 0;
    source.flags &= ~shown;
    if (subtree)
        hide_piece_tree(linked(links, source.child), links);
    ScriptVertex low = *points(links, source.vertices);
    ScriptVertex high = low;
    expand_piece_box(source, low, high, links);
    root.centre = {add32(high.x, low.x) / 2, add32(high.y, low.y) / 2, add32(high.z, low.z) / 2};
    flight.centre = root.centre;
    root.offset.x = sub32(root.offset.x, model.offset.x);
    root.offset.y = sub32(root.offset.y, model.offset.y);
    root.offset.z = sub32(root.offset.z, model.offset.z);
}

namespace {
namespace query = oa::sim::piece_query;

/// The model stores offsets and the machine stores translations. Parent links
/// name pieces in the same machine array, independent of their model indices.
struct PieceAccess {
    const PieceTable& table;

    int32_t piece_count() const noexcept { return static_cast<int32_t>(table.pieces.size()); }

    const ScriptPiece& piece(int32_t i) const noexcept {
        return table.pieces[static_cast<size_t>(i)];
    }

    int32_t parent_of(int32_t i) const noexcept {
        const oa_ref32 parent = piece(i).parent;
        if (!parent)
            return -1;
        const auto* entry = &linked(table.links, parent);
        return static_cast<int32_t>(entry - table.pieces.data());
    }

    int32_t offset_x(int32_t i) const noexcept { return model_of(table.links, piece(i)).offset.x; }

    int32_t offset_y(int32_t i) const noexcept { return model_of(table.links, piece(i)).offset.y; }

    int32_t offset_z(int32_t i) const noexcept { return model_of(table.links, piece(i)).offset.z; }

    int32_t translation_x(int32_t i) const noexcept { return piece(i).offset.x; }

    int32_t translation_y(int32_t i) const noexcept { return piece(i).offset.y; }

    int32_t translation_z(int32_t i) const noexcept { return piece(i).offset.z; }

    int16_t turn_xy(int32_t i) const noexcept { return piece(i).bank; }

    int16_t turn_xz(int32_t i) const noexcept { return piece(i).heading; }

    int16_t turn_yz(int32_t i) const noexcept { return piece(i).pitch; }
};

/// Reads the signed coordinates from their world bit patterns.
WorldVec signed_point(query::WorldPoint p) noexcept {
    return {static_cast<int32_t>(p.x), static_cast<int32_t>(p.y), static_cast<int32_t>(p.z)};
}

/// Weapon and aim each select a single script. The weapon slot is a separate
/// argument to that script, so all 256 byte values reach it.
struct PieceQuery {
    const KingdomsUnit& unit;
    const ScriptCallHooks& hooks;
    const char* name{};
    uint32_t slot{};

    void ask(int32_t& answer, int32_t* weapon) const noexcept {
        required(hooks.query_script, "query_script")(
            hooks.context, unit.script, name, &answer, weapon, nullptr, nullptr
        );
    }

    void operator()(uint8_t, std::array<int32_t, 4>& args) const noexcept {
        int32_t weapon = static_cast<uint8_t>(slot);
        ask(args[0], &weapon);
    }

    void operator()(std::array<int32_t, 4>& args) const noexcept { ask(args[0], nullptr); }
};

/// Places the selected piece at its model origin in world space.
struct PlacePiece {
    const KingdomsUnit& unit;
    const PieceTable& table;

    WorldVec operator()(uint32_t piece) const noexcept {
        return piece_world_position(unit, table, static_cast<int32_t>(piece));
    }
};

} // namespace

WorldVec
piece_model_position(const KingdomsUnit* unit, const PieceTable& table, int32_t index) noexcept {
    if (!unit || !unit->script_machine)
        return {};
    const query::Turns root{
        static_cast<int16_t>(unit->bank),
        static_cast<int16_t>(unit->heading),
        static_cast<int16_t>(unit->pitch)
    };
    const auto p = query::model_position(PieceAccess{table}, index, root);
    return {p.x, p.y, p.z};
}

WorldVec
piece_world_position(const KingdomsUnit& unit, const PieceTable& table, int32_t index) noexcept {
    const auto p = piece_model_position(&unit, table, index);
    return signed_point(
        query::world_point(
            {p.x, p.y, p.z},
            static_cast<uint32_t>(unit.pos_x),
            static_cast<uint32_t>(unit.pos_y),
            static_cast<uint32_t>(unit.pos_z)
        )
    );
}

WorldVec
piece_box_center(const KingdomsUnit& unit, const PieceTable& table, int32_t index) noexcept {
    const auto& piece = table.pieces[static_cast<size_t>(index)];
    const int32_t count = model_of(table.links, piece).vertex_count;
    const auto* vertices = count > 0 ? points(table.links, piece.vertices) : nullptr;
    return signed_point(
        query::vertex_box_center(
            vertices,
            count,
            &ScriptVertex::x,
            &ScriptVertex::y,
            &ScriptVertex::z,
            static_cast<uint32_t>(unit.pos_x),
            static_cast<uint32_t>(unit.pos_y),
            static_cast<uint32_t>(unit.pos_z)
        )
    );
}

int32_t
sim_query_weapon(const KingdomsUnit& unit, uint32_t slot, const ScriptCallHooks& hooks) noexcept {
    const PieceQuery ask{unit, hooks, query_weapon_name, slot};
    return static_cast<int32_t>(query::weapon_piece(true, 0, 1, 0, ask));
}

WorldVec query_weapon_world(
    const KingdomsUnit& unit,
    const PieceTable& table,
    uint32_t slot,
    int32_t index,
    const ScriptCallHooks& hooks
) noexcept {
    const PieceQuery ask{unit, hooks, query_weapon_name, slot};
    return query::weapon_world(
        index < 0, 0, 1, static_cast<uint32_t>(index), ask, PlacePiece{unit, table}
    );
}

WorldVec sim_query_aim_from(
    const KingdomsUnit& unit, const PieceTable& table, uint32_t slot, const ScriptCallHooks& hooks
) noexcept {
    const PieceQuery aim{unit, hooks, aim_from_name, slot};
    auto weapon = [&](uint8_t) { return sim_query_weapon(unit, slot, hooks); };
    return query::aim_from_world(true, 0, 1, -1, 0, aim, weapon, PlacePiece{unit, table});
}

WorldVec sim_query_sweet_spot(
    const KingdomsUnit& unit, const PieceTable& table, const ScriptCallHooks& hooks
) noexcept {
    const PieceQuery ask{unit, hooks, "SweetSpot"};
    auto centre = [&](uint32_t piece) {
        return piece_box_center(unit, table, static_cast<int32_t>(piece));
    };
    return query::placed_piece(true, 0, ask, centre);
}

WorldVec sim_query_nano_piece(
    const KingdomsUnit& unit, const PieceTable& table, const ScriptCallHooks& hooks
) noexcept {
    const PieceQuery ask{unit, hooks, "QueryNanoPiece"};
    return query::placed_piece(true, 0, ask, PlacePiece{unit, table});
}

} // namespace oa::kingdoms::sim::script::calls
