// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check texture emitter creation and copying, packed colours and strided pictures.
#include "oa/kingdoms/present/effects/texture_emitters.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <span>

namespace {

using namespace oa::kingdoms;
namespace effects = oa::kingdoms::present::effects;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/effects/tests/cases/texture_emitters_test.txt"
};

enum BaseCopyBuffer : int8_t { base_copy_out, base_copy_input };

struct BaseCopyCase {
    oa::test::Ref destination{};
    oa::test::Ref source{};
    uint8_t input_name[32]{};
    int32_t input_x{};
    int32_t input_y{};
    int32_t input_rate{};
    int32_t input_countdown{};
    oa::test::Ref result{};
    /// Index into base_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& base_copy_cases = reference_file.cases<BaseCopyCase, 3>("base_copy");
inline const auto& base_copy_changes = reference_file.changes<99>("base_copy");

enum ColoursBuffer : int8_t { colours_texture };

struct ColoursCase {
    oa::test::Ref effect{};
    int32_t texture_intensity{};
    uint32_t texture_palette[256]{};
    /// Index into colours_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& colours_cases = reference_file.cases<ColoursCase, 3>("colours");
inline const auto& colours_changes = reference_file.changes<1527>("colours");

enum LineCopyBuffer : int8_t { line_copy_out, line_copy_input };

struct LineCopyCase {
    oa::test::Ref destination{};
    uint32_t owner{};
    oa::test::Ref source{};
    uint8_t input_name[32]{};
    int32_t input_x{};
    int32_t input_y{};
    int32_t input_rate{};
    int32_t input_countdown{};
    int32_t input_x1{};
    int32_t input_y1{};
    uint8_t input_fade{};
    oa::test::Ref result{};
    /// Index into line_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& line_copy_cases = reference_file.cases<LineCopyCase, 2>("line_copy");
inline const auto& line_copy_changes = reference_file.changes<86>("line_copy");

enum MakeEmitterBuffer : int8_t { make_emitter_out, make_emitter_input, make_emitter_label };

struct MakeEmitterCase {
    uint32_t owner{};
    oa::test::Ref type_name{};
    oa::test::Ref source{};
    uint8_t input_name[32]{};
    int32_t input_x{};
    int32_t input_y{};
    int32_t input_rate{};
    int32_t input_countdown{};
    uint8_t label_text[16]{};
    oa::test::Ref result{};
    /// Index into make_emitter_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_emitter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MakeEmitterCalled : uint8_t { make_emitter_calls_allocate };

inline const auto& make_emitter_cases = reference_file.cases<MakeEmitterCase, 20>("make_emitter");
inline const auto& make_emitter_changes = reference_file.changes<120>("make_emitter");
inline const auto& make_emitter_calls =
    reference_file.calls<MakeEmitterCalled, 1, 12>("make_emitter");

enum PictureBuffer : int8_t { picture_texture, picture_memory };

struct PictureCase {
    oa::test::Ref effect{};
    int32_t texture_width{};
    int32_t texture_height{};
    uint32_t texture_stride{};
    uint16_t texture_first{};
    uint16_t texture_second{};
    uint16_t texture_middle{};
    uint16_t texture_last{};
    oa::test::Ref texture_indices{};
    oa::test::Ref texture_pixels{};
    uint8_t memory_indices[12]{};
    /// Index into picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& picture_cases = reference_file.cases<PictureCase, 9>("picture");
inline const auto& picture_changes = reference_file.changes<48>("picture");

enum SprayCopyBuffer : int8_t { spray_copy_out, spray_copy_input };

struct SprayCopyCase {
    oa::test::Ref destination{};
    oa::test::Ref source{};
    uint8_t input_name[32]{};
    int32_t input_x{};
    int32_t input_y{};
    int32_t input_rate{};
    int32_t input_countdown{};
    int32_t input_dx_min{};
    int32_t input_dx_max{};
    int32_t input_dy_min{};
    int32_t input_dy_max{};
    oa::test::Ref result{};
    /// Index into spray_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& spray_copy_cases = reference_file.cases<SprayCopyCase, 1>("spray_copy");
inline const auto& spray_copy_changes = reference_file.changes<42>("spray_copy");

/// Applies all changed bytes to a copy of the initial state, leaving padding intact.
template <class Buffer, class Case, class Change>
Buffer expected_bytes(Buffer before, const Case& row, const Change* changes, int8_t buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : std::span(changes + row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    return before;
}

/// Reads the opaque operation table identity selected for one emitter.
template <class Case, class Change>
uint32_t table_of(const Case& row, const Change* changes, int8_t buffer) {
    auto bytes = expected_bytes(std::array<uint8_t, 68>{}, row, changes, buffer);
    uint32_t table{};
    std::memcpy(&table, bytes.data(), sizeof table);
    return table;
}

/// Maps the four distinct operation tables to local slots in base, burst, lightning, spray order.
void resolve_table(void* record) {
    const uint32_t tables[] = {
        table_of(base_copy_cases[0], base_copy_changes, base_copy_out),
        table_of(make_emitter_cases[0], make_emitter_changes, make_emitter_out),
        table_of(make_emitter_cases[2], make_emitter_changes, make_emitter_out),
        table_of(make_emitter_cases[4], make_emitter_changes, make_emitter_out),
    };
    uint32_t table{};
    std::memcpy(&table, record, sizeof table);
    const auto found = std::find(std::begin(tables), std::end(tables), table);
    OA_CHECK(found != std::end(tables));
    const uint32_t slot = static_cast<uint32_t>(found - std::begin(tables)) + 1;
    std::memcpy(record, &slot, sizeof slot);
}

/// Sets up the shared fields, including a running countdown and nonzero padding.
template <class Emitter, class Case>
Emitter settings(const Case& row) {
    Emitter source;
    std::memset(&source, 0x6c, sizeof source);
    std::memcpy(source.name, row.input_name, sizeof source.name);
    source.x = row.input_x;
    source.y = row.input_y;
    source.update_rate = row.input_rate;
    source.update_rate_copy = row.input_countdown;
    return source;
}

/// Checks every byte of the destination and that the source stays intact.
template <class Emitter, class Case, class Change, class Copy>
void check_copy(const Emitter& source, const Case& row, const Change* changes, Copy copy) {
    Emitter destination;
    std::memset(&destination, 0xa5, sizeof destination);
    const Emitter original = source;
    auto expected = expected_bytes(destination, row, changes, row.destination.buffer);
    resolve_table(&expected);
    OA_CHECK(row.result.buffer == row.destination.buffer);
    OA_CHECK(row.result.offset == 0);
    OA_CHECK(copy(destination, source) == &destination);
    OA_CHECK(std::memcmp(&destination, &expected, sizeof destination) == 0);
    OA_CHECK(std::memcmp(&source, &original, sizeof source) == 0);
}

/// Checks the name terminator, update countdown, speed ranges, endpoints, fade and owner.
void check_copies() {
    for (const auto& row : base_copy_cases) {
        const auto source = settings<KingdomsEmitterBurst>(row);
        check_copy(
            source,
            row,
            base_copy_changes,
            effects::render_copy_texture_emitter<KingdomsEmitterBurst>
        );
    }
    for (const auto& row : spray_copy_cases) {
        auto source = settings<KingdomsEmitterSpray>(row);
        source.dx_min = row.input_dx_min;
        source.dx_max = row.input_dx_max;
        source.dy_min = row.input_dy_min;
        source.dy_max = row.input_dy_max;
        check_copy(
            source, row, spray_copy_changes, effects::ParticleTextureSprayEmitter::construct
        );
    }
    for (const auto& row : line_copy_cases) {
        auto source = settings<KingdomsEmitterLightning>(row);
        source.x1 = row.input_x1;
        source.y1 = row.input_y1;
        source.fade = row.input_fade;
        check_copy(source, row, line_copy_changes, [&](auto& destination, const auto& input) {
            return effects::ParticleTextureLineLightningEmitter::construct(
                destination, row.owner, input
            );
        });
    }
}

/// Gives each allocation exactly the requested space or one byte too little.
template <class Emitter>
void check_factory(const MakeEmitterCase& row, std::size_t available) {
    const auto source = settings<Emitter>(row);
    const auto original = source;
    std::array<std::byte, 68> bytes;
    bytes.fill(std::byte{0xa5});
    auto expected = expected_bytes(bytes, row, make_emitter_changes, make_emitter_out);
    const bool success = row.result.buffer == make_emitter_out;
    if (success)
        resolve_table(expected.data());
    std::span storage(bytes.data(), available);
    const auto* name = reinterpret_cast<const char*>(row.label_text);
    const auto* input = row.source.buffer == make_emitter_input ? &source : nullptr;
    void* result = effects::render_make_texture_emitter(storage, row.owner, name, input);
    OA_CHECK(row.result.offset == 0);
    OA_CHECK(result == (success ? bytes.data() : nullptr));
    OA_CHECK(storage.size() == (success ? 0 : available));
    OA_CHECK(storage.data() == bytes.data() + (success ? available : 0));
    OA_CHECK(bytes == expected);
    OA_CHECK(std::memcmp(&source, &original, sizeof source) == 0);
}

/// Checks both fresh and copied emitters, including failure and unknown names.
void check_make_emitter() {
    for (const auto& row : make_emitter_cases) {
        if (!row.call_count) {
            check_factory<KingdomsEmitterBurst>(row, 68);
            continue;
        }
        OA_CHECK(row.call_count == 1);
        const auto& call = make_emitter_calls[row.first_call];
        OA_CHECK(call.called == make_emitter_calls_allocate);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == -1);
        OA_CHECK(call.result.buffer == row.result.buffer);
        OA_CHECK(call.result.offset == row.result.offset);
        const auto size = static_cast<std::size_t>(call.arguments[0].offset);
        const auto available = call.result.buffer == make_emitter_out ? size : size - 1;
        switch (size) {
        case 52:
            check_factory<KingdomsEmitterBurst>(row, available);
            break;
        case 65:
            check_factory<KingdomsEmitterLightning>(row, available);
            break;
        case 68:
            check_factory<KingdomsEmitterSpray>(row, available);
            break;
        default:
            OA_CHECK(false);
        }
    }
}

/// Checks every colour and the bytes on both sides of the table.
void check_colours() {
    for (const auto& row : colours_cases) {
        KingdomsEffect effect;
        std::memset(&effect, 0xa5, sizeof effect);
        effect.start_intensity = row.texture_intensity;
        std::memcpy(effect.palette, row.texture_palette, sizeof effect.palette);
        const auto expected = expected_bytes(effect, row, colours_changes, colours_texture);
        effects::pack_colours(&effect);
        OA_CHECK(std::memcmp(&effect, &expected, sizeof effect) == 0);
    }
}

/// Checks consecutive source indices, row pitch, overlap and empty pictures.
void check_pictures() {
    for (const auto& row : picture_cases) {
        KingdomsEffect effect{};
        effect.width = row.texture_width;
        effect.height = row.texture_height;
        effect.surface = row.texture_stride;
        effect.packed[0] = row.texture_first;
        effect.packed[1] = row.texture_second;
        effect.packed[128] = row.texture_middle;
        effect.packed[255] = row.texture_last;
        OA_CHECK(row.texture_indices.buffer == picture_memory);
        OA_CHECK(row.texture_pixels.buffer == picture_memory);
        effect.tail_b = static_cast<uint32_t>(row.texture_indices.offset);
        effect.tail_c = static_cast<uint32_t>(row.texture_pixels.offset);
        std::array<uint8_t, 64> memory;
        memory.fill(0xa5);
        std::memcpy(memory.data() + effect.tail_b, row.memory_indices, sizeof row.memory_indices);
        const auto expected = expected_bytes(memory, row, picture_changes, picture_memory);
        effects::render_expand_effect_picture(effect, memory);
        OA_CHECK(memory == expected);
    }
}

} // namespace

int main() {
    check_copies();
    check_make_emitter();
    check_colours();
    check_pictures();
    return oa::test::check_exit_status();
}
