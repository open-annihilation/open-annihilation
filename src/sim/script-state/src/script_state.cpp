// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/script_state.hpp"

#include <bit>
#include <limits>
#include <utility>

namespace oa::sim::script_state {
namespace {

[[nodiscard]] constexpr uint32_t unsigned_bits(int32_t value) noexcept {
    return std::bit_cast<uint32_t>(value);
}

[[nodiscard]] constexpr int32_t signed_bits(uint32_t value) noexcept {
    return std::bit_cast<int32_t>(value);
}

void write_u32(std::span<uint8_t> bytes, std::size_t offset, uint32_t value) noexcept {
    bytes[offset] = static_cast<uint8_t>(value);
    bytes[offset + 1] = static_cast<uint8_t>(value >> 8U);
    bytes[offset + 2] = static_cast<uint8_t>(value >> 16U);
    bytes[offset + 3] = static_cast<uint8_t>(value >> 24U);
}

[[nodiscard]] uint32_t read_u32(std::span<const uint8_t> bytes, std::size_t offset) noexcept {
    return static_cast<uint32_t>(bytes[offset]) | (static_cast<uint32_t>(bytes[offset + 1]) << 8U) |
           (static_cast<uint32_t>(bytes[offset + 2]) << 16U) |
           (static_cast<uint32_t>(bytes[offset + 3]) << 24U);
}

[[nodiscard]] bool field_fits(std::size_t offset, std::size_t size, std::size_t stride) noexcept {
    return offset <= stride && size <= stride - offset;
}

[[nodiscard]] bool piece_fields_fit(const PieceLayout& piece) noexcept {
    const auto axis_bytes = layout::axis_count * layout::dword_bytes;
    return piece.stride != 0 && field_fits(piece.move_target, axis_bytes, piece.stride) &&
           field_fits(piece.move_speed, axis_bytes, piece.stride) &&
           field_fits(piece.turn_target, axis_bytes, piece.stride) &&
           field_fits(piece.turn_speed, axis_bytes, piece.stride) &&
           field_fits(piece.spin_target_speed, axis_bytes, piece.stride) &&
           field_fits(piece.spin_acceleration, axis_bytes, piece.stride) &&
           field_fits(piece.position, axis_bytes, piece.stride) &&
           field_fits(piece.angle, axis_bytes, piece.stride) &&
           field_fits(piece.visible, layout::dword_bytes, piece.stride) &&
           field_fits(piece.cached, layout::dword_bytes, piece.stride) &&
           field_fits(piece.shaded, layout::dword_bytes, piece.stride);
}

[[nodiscard]] LayoutStatus layout_failure(
    std::size_t static_count, std::size_t piece_count, const MachineLayout& layout
) noexcept {
    if (layout.thread_count == 0 || !piece_fields_fit(layout.piece))
        return LayoutStatus::bad_layout;
    if (static_count > max_static_count || piece_count > max_piece_count)
        return LayoutStatus::count_limit;
    return LayoutStatus::size_overflow;
}

void write_i32_axes(
    std::span<uint8_t> bytes,
    std::size_t base,
    std::size_t field,
    const std::array<AxisRecord, layout::axis_count>& axes,
    int32_t AxisRecord::* member
) noexcept {
    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        write_u32(
            bytes, base + field + axis * layout::dword_bytes, unsigned_bits(axes[axis].*member)
        );
    }
}

void write_u32_axes(
    std::span<uint8_t> bytes,
    std::size_t base,
    std::size_t field,
    const std::array<AxisRecord, layout::axis_count>& axes,
    uint32_t AxisRecord::* member
) noexcept {
    for (std::size_t axis = 0; axis < axes.size(); ++axis)
        write_u32(bytes, base + field + axis * layout::dword_bytes, axes[axis].*member);
}

void read_i32_axes(
    std::span<const uint8_t> bytes,
    std::size_t base,
    std::size_t field,
    std::array<AxisRecord, layout::axis_count>& axes,
    int32_t AxisRecord::* member
) noexcept {
    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        axes[axis].*member =
            signed_bits(read_u32(bytes, base + field + axis * layout::dword_bytes));
    }
}

void read_u32_axes(
    std::span<const uint8_t> bytes,
    std::size_t base,
    std::size_t field,
    std::array<AxisRecord, layout::axis_count>& axes,
    uint32_t AxisRecord::* member
) noexcept {
    for (std::size_t axis = 0; axis < axes.size(); ++axis)
        axes[axis].*member = read_u32(bytes, base + field + axis * layout::dword_bytes);
}

[[nodiscard]] DecodeResult failure(DecodeErrorCode code, std::string message) {
    return DecodeResult{std::nullopt, DecodeError{code, std::move(message)}};
}

} // namespace

std::optional<std::size_t> encoded_size(
    std::size_t static_count, std::size_t piece_count, const MachineLayout& layout
) noexcept {
    if (layout.thread_count == 0 || !piece_fields_fit(layout.piece) ||
        static_count > max_static_count || piece_count > max_piece_count) {
        return std::nullopt;
    }

    const auto core = core_size(layout.thread_count);
    constexpr auto maximum = std::numeric_limits<std::size_t>::max();
    if (static_count > (maximum - core) / layout::dword_bytes)
        return std::nullopt;
    const auto through_statics = core + static_count * layout::dword_bytes;
    if (layout.piece.stride == 0 || piece_count > (maximum - through_statics) / layout.piece.stride)
        return std::nullopt;
    return through_statics + piece_count * layout.piece.stride;
}

std::optional<std::size_t>
encoded_size(std::size_t static_count, std::size_t piece_count) noexcept {
    return encoded_size(static_count, piece_count, total_annihilation_layout());
}

LayoutStatus encode_layout(
    std::span<uint8_t> bytes,
    uint32_t script_identity_token,
    std::span<const ContextRecord> contexts,
    uint32_t active_context_count,
    std::span<const int32_t> statics,
    std::span<const PieceRecord> pieces,
    const MachineLayout& layout
) noexcept {
    if (contexts.size() != layout.thread_count)
        return LayoutStatus::bad_layout;
    const auto size = encoded_size(statics.size(), pieces.size(), layout);
    if (!size.has_value())
        return layout_failure(statics.size(), pieces.size(), layout);
    if (bytes.size() != *size)
        return LayoutStatus::size_mismatch;

    std::size_t offset = 0;
    write_u32(bytes, offset, script_identity_token);
    offset += layout::dword_bytes;
    for (const auto& context : contexts) {
        write_u32(bytes, offset, context.execution_state);
        write_u32(bytes, offset + layout::dword_bytes, context.program_counter);
        write_u32(bytes, offset + 2 * layout::dword_bytes, unsigned_bits(context.stack_pointer));
        write_u32(bytes, offset + 3 * layout::dword_bytes, unsigned_bits(context.sleep_remaining));
        write_u32(bytes, offset + 4 * layout::dword_bytes, context.wait_piece);
        write_u32(bytes, offset + 5 * layout::dword_bytes, context.wait_axis);
        write_u32(bytes, offset + 6 * layout::dword_bytes, context.child_context);
        write_u32(bytes, offset + 7 * layout::dword_bytes, context.signal_mask);
        // The save holds every context word as it stands, except the return
        // callback, which is always zero.
        write_u32(bytes, offset + 8 * layout::dword_bytes, 0);
        for (std::size_t slot = 0; slot < context.slots.size(); ++slot) {
            write_u32(
                bytes,
                offset + (static_cast<std::size_t>(layout::ContextWord::first_stack_slot) + slot) *
                             layout::dword_bytes,
                unsigned_bits(context.slots[slot])
            );
        }
        offset += layout::context_bytes;
    }
    write_u32(bytes, offset, active_context_count);
    offset += layout::dword_bytes;

    for (const auto value : statics) {
        write_u32(bytes, offset, unsigned_bits(value));
        offset += layout::dword_bytes;
    }

    for (const auto& piece : pieces) {
        for (std::size_t byte = 0; byte < layout.piece.stride; ++byte)
            bytes[offset + byte] = 0;
        write_i32_axes(
            bytes, offset, layout.piece.move_target, piece.axes, &AxisRecord::move_target
        );
        write_i32_axes(
            bytes, offset, layout.piece.move_speed, piece.axes, &AxisRecord::move_speed_per_tick
        );
        write_u32_axes(
            bytes, offset, layout.piece.turn_target, piece.axes, &AxisRecord::turn_target
        );
        write_i32_axes(
            bytes, offset, layout.piece.turn_speed, piece.axes, &AxisRecord::turn_speed_per_tick
        );
        write_i32_axes(
            bytes,
            offset,
            layout.piece.spin_target_speed,
            piece.axes,
            &AxisRecord::spin_target_speed_per_tick
        );
        write_i32_axes(
            bytes,
            offset,
            layout.piece.spin_acceleration,
            piece.axes,
            &AxisRecord::spin_acceleration_per_update
        );
        write_i32_axes(bytes, offset, layout.piece.position, piece.axes, &AxisRecord::position);
        write_u32_axes(bytes, offset, layout.piece.angle, piece.axes, &AxisRecord::angle);
        write_u32(bytes, offset + layout.piece.visible, piece.visible);
        write_u32(bytes, offset + layout.piece.cached, piece.cached);
        write_u32(bytes, offset + layout.piece.shaded, piece.shaded);
        offset += layout.piece.stride;
    }
    return LayoutStatus::ok;
}

LayoutStatus decode_layout(
    std::span<const uint8_t> bytes,
    uint32_t expected_script_identity_token,
    uint32_t& script_identity_token,
    std::span<ContextRecord> contexts,
    uint32_t& active_context_count,
    std::span<int32_t> statics,
    std::span<PieceRecord> pieces,
    const MachineLayout& layout
) noexcept {
    if (contexts.size() != layout.thread_count)
        return LayoutStatus::bad_layout;
    const auto size = encoded_size(statics.size(), pieces.size(), layout);
    if (!size.has_value())
        return layout_failure(statics.size(), pieces.size(), layout);
    if (bytes.size() != *size)
        return LayoutStatus::size_mismatch;

    const auto identity = read_u32(bytes, 0);
    script_identity_token = identity;
    if (identity != expected_script_identity_token)
        return LayoutStatus::identity_mismatch;

    std::size_t offset = layout::dword_bytes;
    for (auto& context : contexts) {
        context.execution_state = read_u32(bytes, offset);
        context.program_counter = read_u32(bytes, offset + layout::dword_bytes);
        context.stack_pointer = signed_bits(read_u32(bytes, offset + 2 * layout::dword_bytes));
        context.sleep_remaining = signed_bits(read_u32(bytes, offset + 3 * layout::dword_bytes));
        context.wait_piece = read_u32(bytes, offset + 4 * layout::dword_bytes);
        context.wait_axis = read_u32(bytes, offset + 5 * layout::dword_bytes);
        context.child_context = read_u32(bytes, offset + 6 * layout::dword_bytes);
        context.signal_mask = read_u32(bytes, offset + 7 * layout::dword_bytes);
        // Restore discards the saved return callback word.
        offset += layout::context_bytes;
        const auto context_base = offset - layout::context_bytes;
        for (std::size_t slot = 0; slot < context.slots.size(); ++slot) {
            context.slots[slot] = signed_bits(read_u32(
                bytes,
                context_base +
                    (static_cast<std::size_t>(layout::ContextWord::first_stack_slot) + slot) *
                        layout::dword_bytes
            ));
        }
    }
    active_context_count = read_u32(bytes, offset);
    offset += layout::dword_bytes;

    for (auto& value : statics) {
        value = signed_bits(read_u32(bytes, offset));
        offset += layout::dword_bytes;
    }

    for (auto& piece : pieces) {
        read_i32_axes(
            bytes, offset, layout.piece.move_target, piece.axes, &AxisRecord::move_target
        );
        read_i32_axes(
            bytes, offset, layout.piece.move_speed, piece.axes, &AxisRecord::move_speed_per_tick
        );
        read_u32_axes(
            bytes, offset, layout.piece.turn_target, piece.axes, &AxisRecord::turn_target
        );
        read_i32_axes(
            bytes, offset, layout.piece.turn_speed, piece.axes, &AxisRecord::turn_speed_per_tick
        );
        read_i32_axes(
            bytes,
            offset,
            layout.piece.spin_target_speed,
            piece.axes,
            &AxisRecord::spin_target_speed_per_tick
        );
        read_i32_axes(
            bytes,
            offset,
            layout.piece.spin_acceleration,
            piece.axes,
            &AxisRecord::spin_acceleration_per_update
        );
        read_i32_axes(bytes, offset, layout.piece.position, piece.axes, &AxisRecord::position);
        read_u32_axes(bytes, offset, layout.piece.angle, piece.axes, &AxisRecord::angle);
        piece.visible = read_u32(bytes, offset + layout.piece.visible);
        piece.cached = read_u32(bytes, offset + layout.piece.cached);
        piece.shaded = read_u32(bytes, offset + layout.piece.shaded);
        offset += layout.piece.stride;
    }
    return LayoutStatus::ok;
}

std::vector<uint8_t> encode(const State& state, const MachineLayout& layout) {
    const auto size = encoded_size(state.statics.size(), state.pieces.size(), layout);
    if (!size.has_value())
        return {};

    std::vector<uint8_t> output(*size);
    const auto status = encode_layout(
        output,
        state.script_identity_token,
        state.contexts,
        state.active_context_count,
        state.statics,
        state.pieces,
        layout
    );
    if (status != LayoutStatus::ok)
        return {};
    return output;
}

DecodeResult decode(
    std::span<const uint8_t> bytes,
    uint32_t expected_script_identity_token,
    std::size_t static_count,
    std::size_t piece_count,
    const MachineLayout& layout
) {
    const auto size = encoded_size(static_count, piece_count, layout);
    if (!size.has_value()) {
        if (static_count > max_static_count || piece_count > max_piece_count) {
            return failure(
                DecodeErrorCode::count_limit,
                "script state static or piece count exceeds the portable limit"
            );
        }
        return failure(
            DecodeErrorCode::size_overflow, "script state size overflows the host size type"
        );
    }
    if (bytes.size() != *size) {
        return failure(
            DecodeErrorCode::size_mismatch,
            "script state payload length does not match its COB counts"
        );
    }

    State state;
    state.contexts.resize(layout.thread_count);
    state.statics.resize(static_count);
    state.pieces.resize(piece_count);
    uint32_t identity = 0;
    const auto status = decode_layout(
        bytes,
        expected_script_identity_token,
        identity,
        state.contexts,
        state.active_context_count,
        state.statics,
        state.pieces,
        layout
    );
    if (status == LayoutStatus::identity_mismatch) {
        return failure(
            DecodeErrorCode::identity_mismatch,
            "script state identity token does not match the loaded COB"
        );
    }
    if (status != LayoutStatus::ok) {
        return failure(
            DecodeErrorCode::size_overflow, "script state size overflows the host size type"
        );
    }
    state.script_identity_token = identity;
    return DecodeResult{std::move(state), std::nullopt};
}

int32_t claim_context(
    std::span<ContextRecord> contexts,
    uint32_t& active_context_count,
    int32_t script_index,
    std::span<const uint32_t> script_entry_points
) noexcept {
    if (script_index < 0 || static_cast<std::size_t>(script_index) >= script_entry_points.size())
        return -1;

    for (std::size_t index = 0; index < contexts.size(); ++index) {
        auto& context = contexts[index];
        if (context.execution_state != 0)
            continue;
        context.execution_state = active_execution_state;
        context.program_counter = script_entry_points[static_cast<std::size_t>(script_index)];
        context.stack_pointer = claimed_stack_pointer;
        context.signal_mask = claimed_signal_mask;
        ++active_context_count;
        return static_cast<int32_t>(index);
    }
    return -1;
}

int32_t claim_context(
    State& state, int32_t script_index, std::span<const uint32_t> script_entry_points
) noexcept {
    return claim_context(
        state.contexts, state.active_context_count, script_index, script_entry_points
    );
}

} // namespace oa::sim::script_state
