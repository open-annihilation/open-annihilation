// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>
#include <optional>
#include <type_traits>

namespace oa::sim::unit_events {

/// Each matching child occupies one place in the carrier.
struct OneChild {
    /// Count the child independently of its size.
    constexpr uint32_t operator()(const auto&) const noexcept { return 1; }
};

/// Totals contributions from this carrier's children, following even unrelated siblings.
///
/// @param self carrier identity in the caller's reference space
/// @param head first child reference
/// @param resolve looks up a reference, returning null at the end
/// @param parent reads a child's carrier reference
/// @param next reads its sibling reference
/// @param limit maximum links to visit, or no limit
/// @param contribution amount to add for a matching child, one by default
/// @return the sum modulo 32 bits, read as a signed word
template <class Ref, class Resolve, class Parent, class Next, class Contribution = OneChild>
[[nodiscard]] int32_t attached_child_count(
    Ref self,
    Ref head,
    Resolve resolve,
    Parent parent,
    Next next,
    std::optional<uint32_t> limit,
    Contribution contribution = {}
) {
    uint32_t count = 0;
    for (const auto* child = resolve(head); child; child = resolve(next(*child))) {
        if (limit) {
            if (*limit == 0)
                break;
            --*limit;
        }
        if (parent(*child) == self)
            count += contribution(*child);
    }
    return static_cast<int32_t>(count);
}

/// Carries the fields of one link before the network layer encodes it.
struct CarryLink {
    uint8_t record_type{};
    uint16_t child{};
    uint16_t parent{}; ///< zero sets the child down
    int8_t piece{};
    uint8_t mode{};
};

/// Selects the game's unit flags and handling of a lost carrier.
struct CarryRules {
    uint8_t record_type{};
    uint32_t live{};
    uint32_t building{};
    uint32_t without_piece{};
    bool detach_missing_parent{};
};

/// Tests the live child, its cargo and the proposed carrier.
///
/// @param access unit records and their links
/// @param child_id child slot or resolved unit
/// @param parent_id carrier slot or resolved unit, zero for a drop
/// @param rules unit flag masks
/// @return true for a free-standing parent and a mobile child carrying nothing
template <class Access, class Identity>
[[nodiscard]] bool
carry_link_accepted(Access& access, Identity child_id, Identity parent_id, CarryRules rules) {
    auto* child = access.find(child_id);
    if (!child || !(child->flags & rules.live) || (child->flags & rules.building) ||
        access.first(*child))
        return false;
    if (!parent_id)
        return true;
    auto* parent = access.find(parent_id);
    return parent && parent != child && (parent->flags & rules.live) && !access.parent(*parent);
}

/// Shares an accepted link before applying it on this machine.
///
/// @param[in,out] access unit lookup, broadcast and local handling
/// @param rules wire type and unit flags
/// @param child child slot or resolved unit
/// @param parent carrier slot or resolved unit, zero for a drop
/// @param piece piece or -1
/// @param mode movement layer
/// @param play whole sound request passed to the local handler
template <class Access, class Identity>
void set_carry_link(
    Access& access,
    CarryRules rules,
    Identity child,
    Identity parent,
    int8_t piece,
    uint8_t mode,
    uint32_t play
) {
    if (!carry_link_accepted(access, child, parent, rules))
        return;
    const auto slot = [](Identity value) -> uint16_t {
        if constexpr (std::is_pointer_v<Identity>)
            return value ? value->slot_index : 0;
        else
            return value;
    };
    const CarryLink link{rules.record_type, slot(child), slot(parent), piece, mode};
    access.share(link);
    access.apply(link, play);
}

/// Moves an accepted child from its bucket or sibling list to the new list.
///
/// Access reads and writes links by value. The sibling walk uses slots, but
/// splicing copies the stored reference intact. A bad sibling stops the change.
///
/// @param[in,out] access unit and motion records, bucket operations and effects
/// @param link accepted link
/// @param rules unit flag masks
/// @param play whether to play the remote link effects
template <class Access>
void link_carried_unit(Access& access, CarryLink link, CarryRules rules, bool play) {
    access.begin();
    auto& child = access.unit(link.child);
    const auto old = access.parent(child);
    if (!old) {
        access.remove(link.child);
    } else if (old < access.size()) {
        auto& carrier = access.unit(old);
        auto current = access.first(carrier);
        decltype(current) previous{};
        auto remaining = access.size();
        while (current && current != link.child) {
            if (!remaining) {
                access.fault("attachment sibling cycle");
                return;
            }
            --remaining;
            if (current >= access.size()) {
                access.fault("attachment sibling index outside pool");
                return;
            }
            previous = current;
            current = access.next(access.unit(current));
        }
        if (current == link.child) {
            if (previous)
                access.set_next(access.unit(previous), access.next_ref(child));
            else
                access.set_first(carrier, access.next_ref(child));
        }
    }

    child.attach_piece = static_cast<decltype(child.attach_piece)>(link.piece);
    access.set_parent(child, link.parent);
    if (link.parent) {
        auto& carrier = access.unit(link.parent);
        access.set_next(child, access.first_ref(carrier));
        access.set_first(carrier, access.reference(link.child));
        if (link.piece == -1)
            child.flags |= rules.without_piece;
        else
            child.flags &= ~rules.without_piece;
    } else {
        access.set_next(child, 0);
        child.flags &= ~rules.without_piece;
        access.insert(link.child);
    }

    if (auto* motion = access.motion(link.child)) {
        constexpr uint32_t mode_mask = 3;
        motion->flags = static_cast<decltype(motion->flags)>(
            (motion->flags & ~mode_mask) | (link.mode & mode_mask)
        );
        if constexpr (Access::stop_on_detach) {
            if (!link.parent) {
                motion->speed = 0;
                motion->along = 0;
                motion->cross = 0;
                motion->lateral = 0;
            }
        }
    }

    if constexpr (Access::link_sounds) {
        if (play && !access.local(link.child)) {
            const auto carrier = link.parent ? link.parent : old;
            if (carrier && !(access.unit(carrier).flags & rules.building)) {
                if (link.parent)
                    access.load(link.child, link.parent);
                else
                    access.unload(link.child);
            }
        }
    }
    if (link.parent && access.local(link.child) && !access.air_base(link.parent))
        access.carried(link.child);
    access.finish(link.child, old, link.parent);
}

/// Applies a received link without sharing it again.
///
/// @param[in,out] access the same records and effects as link_carried_unit
/// @param link received slots, piece and mode
/// @param rules unit flags and policy for a missing or dead parent
/// @param play sound request, tested in its low byte
template <class Access>
void apply_carry_link(Access& access, CarryLink link, CarryRules rules, uint32_t play) {
    if (link.parent && rules.detach_missing_parent) {
        const auto* parent = access.find(link.parent);
        if (!parent || !(parent->flags & rules.live))
            link.parent = 0;
    }
    if (carry_link_accepted(access, link.child, link.parent, rules))
        link_carried_unit(access, link, rules, static_cast<uint8_t>(play) != 0);
}

} // namespace oa::sim::unit_events
