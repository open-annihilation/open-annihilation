// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/movement/carry_links.hpp"
#include "carry_pool.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"
#include "oa/sim/unit_events/carry.hpp"

namespace oa::kingdoms::sim::movement {
namespace {

namespace links = oa::sim::unit_events;
constexpr uint32_t no_piece = 0x8000;
constexpr int32_t carry_priority = 4;
constexpr uint8_t local_player = 1;
constexpr uint8_t computer_player = 2;
constexpr uint32_t unit_bytes = sizeof(KingdomsUnit);
constexpr links::CarryRules rules{
    OA_KINGDOMS_NET_CARRY_LINK, OA_KINGDOMS_UNIT_ALIVE, OA_KINGDOMS_UNIT_STRUCTURE, no_piece, true
};

template <class T>
T* required(T* value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// A send tests the actual units before reading their slots. The same seven
/// bytes go to the network and the local handler, in that order.
struct Sender {
    const CarryLinks& owner;
    KingdomsCarryRecord record{};

    static KingdomsUnit* find(KingdomsUnit* unit) { return unit; }

    static oa_ref32 first(const KingdomsUnit& unit) { return unit.chain; }

    static oa_ref32 parent(const KingdomsUnit& unit) { return unit.carrier; }

    void share(links::CarryLink link) {
        record.type = link.record_type;
        base::bytes::store_le16(record.child, link.child);
        base::bytes::store_le16(record.parent, link.parent);
        record.piece = link.piece;
        record.mode = link.mode;
        const uint32_t from = required(owner.local_route, "local_route")(owner.context);
        required(owner.broadcast_record, "net_broadcast_record")(owner.context, from, record);
    }

    void apply(links::CarryLink, uint32_t play) { net_handle_carry_link(owner, record, play); }
};

/// Received slots are checked again. Lists store unit references, while
/// the shared walk uses indexes into the same pool.
struct Receiver {
    static constexpr bool stop_on_detach = true;
    static constexpr bool link_sounds = true;
    const CarryLinks& owner;
    const KingdomsGame& game;

    KingdomsUnit* find(uint16_t slot) const {
        return carried_unit(game, owner.units, slot, "net_handle_carry_link");
    }

    std::size_t size() const { return owner.units.size(); }

    KingdomsUnit& unit(uint32_t index) const {
        if (index >= size())
            fault("carry unit");
        return owner.units[index];
    }

    oa_ref32 reference(uint32_t index) const {
        return index ? game.unit_array_begin + index * unit_bytes : 0;
    }

    uint32_t slot(oa_ref32 ref) const {
        if (!ref)
            return 0;
        const uint32_t delta = ref - game.unit_array_begin;
        if (ref <= game.unit_array_begin || delta % unit_bytes != 0)
            fault("carry reference");
        return delta / unit_bytes;
    }

    uint32_t parent(const KingdomsUnit& u) const { return slot(u.carrier); }

    uint32_t first(const KingdomsUnit& u) const { return slot(u.chain); }

    uint32_t next(const KingdomsUnit& u) const { return slot(u.chain_next); }

    static oa_ref32 first_ref(const KingdomsUnit& u) { return u.chain; }

    static oa_ref32 next_ref(const KingdomsUnit& u) { return u.chain_next; }

    void set_parent(KingdomsUnit& u, uint16_t index) const { u.carrier = reference(index); }

    static void set_first(KingdomsUnit& u, oa_ref32 ref) { u.chain = ref; }

    static void set_next(KingdomsUnit& u, oa_ref32 ref) { u.chain_next = ref; }

    static void begin() {}

    [[noreturn]] static void fault(const char* reason) { not_implemented(reason); }

    map::GridCell& cell(const KingdomsUnit& u) const {
        return *required(
            required(owner.grid_cell, "grid_cell")(owner.context, u), "carry grid cell"
        );
    }

    map::UnitWindow window() const { return {owner.units.data(), &owner.units.back()}; }

    void remove(uint16_t index) const {
        auto& u = unit(index);
        sim_unlink_grid_unit(cell(u), u, window());
    }

    void insert(uint16_t index) const {
        auto& u = unit(index);
        sim_link_grid_head(cell(u), u, window());
    }

    Motion* motion(uint16_t index) const {
        return required(
            required(owner.motion, "motion")(owner.context, unit(index).motion), "carry motion"
        );
    }

    bool local(uint16_t index) const {
        const auto* seat =
            required(required(owner.seat, "seat")(owner.context, unit(index).seat), "carry seat");
        return seat->occupied != 0 &&
               (seat->status == local_player || seat->status == computer_player);
    }

    bool air_base(uint16_t index) const {
        const auto* def = required(
            required(owner.definition, "unit_definition")(owner.context, unit(index).def),
            "carry definition"
        );
        return (def->trait_flags & OA_KINGDOMS_TRAIT_AIRBASE) != 0;
    }

    map::CellPoint position(uint16_t index) const {
        const auto& u = unit(index);
        return {u.pos_x, u.pos_y, u.pos_z};
    }

    void play(uint16_t child, const char* name) const {
        required(owner.play_sound, "play_sound")(
            owner.context, name, carry_priority, position(child)
        );
        required(owner.spawn_effect, "spawn_effect")(
            owner.context, position(child), game.fx_mindspin
        );
    }

    void load(uint16_t child, uint16_t carrier) const {
        play(child, "load");
        required(owner.spawn_effect, "spawn_effect")(
            owner.context, position(carrier), game.fx_transswirl
        );
    }

    void unload(uint16_t child) const { play(child, "unload"); }

    void carried(uint16_t child) const {
        required(owner.queue_becarried, "sim_queue_becarried")(owner.context, unit(child));
    }

    void finish(uint16_t child, uint32_t, uint16_t) const {
        required(owner.refresh, "refresh")(owner.context, unit(child));
    }
};

} // namespace

void net_send_carry_link(
    const CarryLinks& owner,
    KingdomsUnit& child,
    KingdomsUnit* parent,
    int32_t piece,
    int32_t mode,
    int32_t play
) {
    Sender sender{owner};
    links::set_carry_link(
        sender,
        rules,
        &child,
        parent,
        static_cast<int8_t>(piece),
        static_cast<uint8_t>(mode),
        static_cast<uint32_t>(play)
    );
}

void net_handle_carry_link(
    const CarryLinks& owner, const KingdomsCarryRecord& record, uint32_t play
) {
    Receiver receiver{owner, *required(owner.game, "carry match")};
    const links::CarryLink link{
        record.type,
        base::bytes::load_le16(record.child),
        base::bytes::load_le16(record.parent),
        record.piece,
        record.mode
    };
    links::apply_carry_link(receiver, link, rules, play);
}

} // namespace oa::kingdoms::sim::movement
