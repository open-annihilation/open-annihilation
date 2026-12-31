// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/script/values.hpp"
#include "oa/sim/script_vm.hpp"

#include <cstdint>
#include <optional>
#include <span>

namespace oa::kingdoms::sim::script {

/// The live model and its writable pieces in script order.
struct HostModel {
    KingdomsModelObject& object;
    std::span<KingdomsModelPiece> pieces;
};

/// Match services for one unit. A missing service stops play when reached.
struct HostServices {
    void* context{};
    /// Resolves the model after binding, using the owning unit's current model link.
    HostModel (*model)(void*, oa_ref32){};
    /// Resolves the current grid, motion, orders and piece links on demand.
    /// The host supplies the live model and its pieces.
    values::ValueWorld (*world)(void*, KingdomsUnit&){};
    /// Starts a script effect on a zero-based piece.
    void (*emit)(void*, KingdomsUnit&, uint32_t piece, int32_t effect){};
    /// Detaches a piece with the supplied explosion flags.
    void (*explode)(void*, KingdomsUnit&, uint32_t piece, int32_t flags){};
    /// Links the unit in a slot to a piece of this one. The slot, the piece and the mode are the
    /// script's own numbers, so the match passes over what cannot be linked.
    void (*attach)(void*, KingdomsUnit&, int32_t slot, int32_t piece, int32_t mode){};
    /// Sets the unit in a slot down where it is, when this unit carries it and there is room.
    void (*drop)(void*, KingdomsUnit&, int32_t slot){};
    /// Sound, mission command, piece string and piece query for this unit's image.
    oa::sim::script_vm::MachineHooks commands{};
};

/// A stable host for one machine, from Create through its final tick.
/// Keep the host, unit and all match services alive until the machine is released.
class UnitHost final : public oa::sim::script_vm::Host {
  public:

    /// Binds the unit before the model exists. The first model operation resolves its link.
    /// @param[in,out] unit placed unit owning the machine
    /// @param services borrowed match operations
    UnitHost(KingdomsUnit& unit, HostServices services) noexcept;
    UnitHost(const UnitHost&) = delete;
    UnitHost& operator=(const UnitHost&) = delete;

    /// Binds the two shadow instructions and the image's optional commands.
    /// @return hooks for machine::profile
    [[nodiscard]] oa::sim::script_vm::MachineHooks hooks() noexcept;

    /// Reads the signed translation of one piece axis.
    int32_t piece_position(uint32_t piece, uint32_t axis) const override;
    /// Reads the unsigned angle word of one piece axis.
    int32_t piece_angle(uint32_t piece, uint32_t axis) const override;
    /// Reads the visibility bit.
    uint32_t piece_visible(uint32_t piece) const override;
    /// Reads the cache bit.
    uint32_t piece_cached(uint32_t piece) const override;
    /// Reads the shading bit.
    uint32_t piece_shaded(uint32_t piece) const override;
    /// Sets a signed translation and invalidates stale transforms.
    void set_piece_position(uint32_t piece, uint32_t axis, int32_t value) override;
    /// Sets an angle word and invalidates stale transforms.
    void set_piece_angle(uint32_t piece, uint32_t axis, uint32_t value) override;
    /// Updates visibility and clears the marker on a change.
    void set_piece_visible(uint32_t piece, uint32_t value) override;
    /// Marks the layers for refresh and sets the cache bit.
    void set_piece_cached(uint32_t piece, uint32_t value) override;
    /// Sets the shading bit and invalidates the cached picture.
    void set_piece_shaded(uint32_t piece, uint32_t value) override;
    /// Starts the requested effect on the piece.
    void emit_sfx(uint32_t piece, int32_t effect) override;
    /// Starts a flying piece with the requested flags.
    void explode(uint32_t piece, int32_t flags) override;
    /// Reads the selector and up to two operands used by the unit.
    int32_t
    get_unit_value(int32_t selector, int32_t first, int32_t second, int32_t, int32_t) override;
    /// Writes the selector and marks the unit changed.
    void set_unit_value(int32_t selector, int32_t value) override;
    /// Links another unit to a piece of this one. No installed script does, but a mod's can.
    void attach_unit(int32_t slot, int32_t piece, int32_t mode) override;
    /// Sets down a unit this one carries. No installed script does, but a mod's can.
    void drop_unit(int32_t slot) override;
    /// Passed over. The machine's profile sends this instruction to the shadow bit instead.
    void ignored_piece_op(uint32_t, uint32_t, uint32_t) override;
    /// Clears the piece shadow bit.
    void dont_shadow(uint32_t piece) override;
    /// Finds a slot on the unit's carry chain.
    uint32_t is_carrying_unit(uint32_t slot) override;
    /// Returns the carrying unit's slot or zero.
    uint32_t carrier_unit_id() override;
    /// Draws from the match's generator.
    uint32_t random_bounded(uint32_t bound) override;

  private:

    /// Resolves the current model for one piece. A script can number more pieces than the model
    /// has. A read of one it does not have answers zero, and a write is passed over.
    /// @return the model, or no value when it does not have the piece
    std::optional<HostModel> model(uint32_t piece) const;
    /// Sets or clears the shadow bit.
    void set_shadow(uint32_t piece, uint32_t value);
    /// Resolves the match tables, including any motion attached after Create.
    values::ValueWorld world() const;
    KingdomsUnit& unit_;
    HostServices services_;
};

} // namespace oa::kingdoms::sim::script
