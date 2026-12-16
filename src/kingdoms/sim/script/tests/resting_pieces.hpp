// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/script_vm.hpp"
#include "oa/test/check.hpp"

namespace oa::kingdoms::sim::script::test {

/// Supplies zero transforms and flags so the saved motion belongs to the machine alone.
struct RestingPieces final : oa::sim::script_vm::Host {
    /// Returns the resting offset.
    int32_t piece_position(uint32_t, uint32_t) const override { return 0; }

    /// Returns the resting angle.
    int32_t piece_angle(uint32_t, uint32_t) const override { return 0; }

    /// Reports each piece hidden.
    uint32_t piece_visible(uint32_t) const override { return 0; }

    /// Reports each piece uncached.
    uint32_t piece_cached(uint32_t) const override { return 0; }

    /// Reports each piece unshaded.
    uint32_t piece_shaded(uint32_t) const override { return 0; }

    /// Checks that the piece stays at its origin.
    void set_piece_position(uint32_t, uint32_t, int32_t value) override { OA_CHECK(value == 0); }

    /// Checks that the piece stays unturned.
    void set_piece_angle(uint32_t, uint32_t, uint32_t value) override { OA_CHECK(value == 0); }

    /// Checks that the piece stays hidden.
    void set_piece_visible(uint32_t, uint32_t value) override { OA_CHECK(value == 0); }

    /// Checks that the piece stays uncached.
    void set_piece_cached(uint32_t, uint32_t value) override { OA_CHECK(value == 0); }

    /// Checks that the piece stays unshaded.
    void set_piece_shaded(uint32_t, uint32_t value) override { OA_CHECK(value == 0); }

    /// Rejects an unexpected effect.
    void emit_sfx(uint32_t, int32_t) override { OA_CHECK(false); }

    /// Rejects an unexpected explosion.
    void explode(uint32_t, int32_t) override { OA_CHECK(false); }

    /// Rejects a unit query.
    int32_t get_unit_value(int32_t, int32_t, int32_t, int32_t, int32_t) override {
        OA_CHECK(false);
        return 0;
    }

    /// Rejects a unit change.
    void set_unit_value(int32_t, int32_t) override { OA_CHECK(false); }

    /// Rejects a pickup.
    void attach_unit(int32_t, int32_t, int32_t) override { OA_CHECK(false); }

    /// Rejects a drop.
    void drop_unit(int32_t) override { OA_CHECK(false); }

    /// Rejects an unknown piece operation.
    void ignored_piece_op(uint32_t, uint32_t, uint32_t) override { OA_CHECK(false); }

    /// Rejects a shadow change.
    void dont_shadow(uint32_t) override { OA_CHECK(false); }

    /// Rejects a carry query.
    uint32_t is_carrying_unit(uint32_t) override {
        OA_CHECK(false);
        return 0;
    }

    /// Rejects a carrier query.
    uint32_t carrier_unit_id() override {
        OA_CHECK(false);
        return 0;
    }

    /// Rejects a random draw.
    uint32_t random_bounded(uint32_t) override {
        OA_CHECK(false);
        return 0;
    }
};

} // namespace oa::kingdoms::sim::script::test
