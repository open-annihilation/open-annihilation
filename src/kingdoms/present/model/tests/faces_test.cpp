// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selection height, model caching, quad winding, rotation and fixed-point edges.
#include "oa/kingdoms/present/model/faces.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace model = oa::kingdoms::present::model;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/model/tests/cases/faces_test.txt"
};

enum PickBuffer : int8_t {
    pick_unit,
    pick_point,
    pick_definition,
    pick_text,
    pick_node,
    pick_faces,
    pick_indices,
    pick_vertices
};

struct PickCase {
    const char* name{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_point{};
    int32_t unit_position[3]{};
    uint16_t unit_angle{};
    int32_t point_position[3]{};
    uint8_t definition_name[5]{};
    int32_t definition_height{};
    oa::test::Ref definition_object{};
    uint32_t definition_size{};
    uint32_t definition_model{};
    uint8_t text_key[5]{};
    int32_t node_selection{};
    uint16_t indices_order[8]{};
    int32_t vertices_xyz[12]{};
    int32_t result{};
    /// Index into pick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PickCalled : uint8_t {
    pick_calls_unlock,
    pick_calls_open,
    pick_calls_cached,
    pick_calls_extent
};

inline const auto& pick_cases = reference_file.cases<PickCase, 30>("pick");
inline const auto& pick_changes = reference_file.changes<9>("pick");
inline const auto& pick_calls = reference_file.calls<PickCalled, 1, 12>("pick");

enum TurnsBuffer : int8_t {
    turns_unit,
    turns_point,
    turns_definition,
    turns_text,
    turns_node,
    turns_faces,
    turns_indices,
    turns_vertices
};

struct TurnsCase {
    const char* name{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_point{};
    int32_t vertices_xyz[12]{};
    int32_t result{};
    /// Index into turns_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TurnsCalled : uint8_t { turns_calls_turn };

using TurnsCall = oa::test::Call<TurnsCalled, 2>;

inline const auto& turns_cases = reference_file.cases<TurnsCase, 1>("turns");
inline const auto& turns_calls = reference_file.calls<TurnsCalled, 2, 4>("turns");

const oa_ref32 root_slot = pick_cases[0].definition_model;
constexpr oa_ref32 definition_slot = 7;
constexpr oa_ref32 face_slot = 11;
constexpr oa_ref32 vertex_slot = 13;
constexpr oa_ref32 first_indices = 15;
constexpr oa_ref32 second_indices = 16;

struct Fixture {
    const PickCase& sample;
    data::defs_units::LoadedUnit loaded{};
    KingdomsModelNode root{};
    KingdomsModelFace faces[2]{};
    KingdomsPoint vertices[4]{};
    uint32_t calls{};
    std::string opened{};
    std::vector<uint32_t> visited_x{};

    void check_call(PickCalled called, oa::test::Ref result, oa::test::Ref argument = {}) {
        OA_CHECK(calls < sample.call_count);
        if (calls >= sample.call_count)
            return;
        const auto& expected = pick_calls[sample.first_call + calls++];
        OA_CHECK(expected.called == called);
        OA_CHECK(
            expected.result.buffer == result.buffer && expected.result.offset == result.offset
        );
        OA_CHECK(expected.argument_count == (called == pick_calls_unlock ? 0 : 1));
        if (expected.argument_count != 0) {
            OA_CHECK(expected.arguments[0].buffer == argument.buffer);
            OA_CHECK(expected.arguments[0].offset == argument.offset);
        }
    }
};

model::ModelPickHooks bindings(Fixture& state) {
    model::ModelPickHooks hooks{};
    hooks.context = &state;
    hooks.definition = [](void* context, oa_ref32 slot) -> data::defs_units::LoadedUnit& {
        OA_CHECK(slot == definition_slot);
        return static_cast<Fixture*>(context)->loaded;
    };
    hooks.unlock = [](void* context) {
        static_cast<Fixture*>(context)->check_call(pick_calls_unlock, {-1, 0});
    };
    hooks.open_model = [](void* context, const char* name) {
        auto& f = *static_cast<Fixture*>(context);
        f.opened = name;
        OA_CHECK(f.loaded.def.model == 0);
        const bool fallback = name == f.loaded.def.unitname;
        const oa::test::Ref source =
            fallback ? oa::test::Ref{pick_definition, offsetof(KingdomsUnitDef, unitname)}
                     : f.sample.definition_object;
        f.check_call(pick_calls_open, {pick_node, 0}, source);
        OA_CHECK(f.opened == (fallback ? "Base" : "Hull"));
        return root_slot;
    };
    hooks.defs_load_unit_model = [](void* context, KingdomsUnitDef& definition) {
        auto& f = *static_cast<Fixture*>(context);
        OA_CHECK(&definition == &f.loaded.def);
        OA_CHECK(definition.model == root_slot);
        OA_CHECK(definition.extent_or_model == f.sample.definition_height);
        f.check_call(pick_calls_cached, {pick_node, 0}, {pick_definition, 0});
        return definition.model;
    };
    hooks.render_max_piece_extent = [](void* context, oa_ref32 slot) {
        auto& f = *static_cast<Fixture*>(context);
        OA_CHECK(slot == root_slot);
        const int32_t height = f.vertices[3].y;
        f.check_call(pick_calls_extent, {-1, height}, {pick_node, 0});
        return height;
    };
    hooks.node = [](void* context, oa_ref32 slot) -> const KingdomsModelNode& {
        OA_CHECK(slot == root_slot);
        return static_cast<Fixture*>(context)->root;
    };
    hooks.faces = [](void* context, oa_ref32 slot) -> const KingdomsModelFace* {
        OA_CHECK(slot == face_slot);
        auto& f = *static_cast<Fixture*>(context);
        OA_CHECK(f.root.selection_face >= 0);
        return f.faces;
    };
    hooks.index = [](void* context, oa_ref32 slot, int32_t corner) -> uint16_t {
        auto& f = *static_cast<Fixture*>(context);
        OA_CHECK(slot == (f.root.selection_face == 0 ? first_indices : second_indices));
        OA_CHECK(corner >= 0 && corner < 4);
        if (corner < 0 || corner >= 4)
            return 0;
        return f.sample.indices_order[(slot == first_indices ? 0 : 4) + corner];
    };
    hooks.vertex = [](void* context, oa_ref32 slot, uint16_t index) -> const KingdomsPoint& {
        OA_CHECK(slot == vertex_slot);
        auto& f = *static_cast<Fixture*>(context);
        const auto& vertex = f.vertices[index];
        f.visited_x.push_back(static_cast<uint32_t>(vertex.x));
        return vertex;
    };
    return hooks;
}

void check_pick(const PickCase& sample, std::span<const TurnsCall> turns = {}) {
    Fixture state{sample};
    KingdomsUnit unit{};
    unit.def = definition_slot;
    unit.pos_x = sample.unit_position[0];
    unit.pos_y = sample.unit_position[1];
    unit.pos_z = sample.unit_position[2];
    unit.heading = sample.unit_angle;
    const KingdomsPoint point{
        sample.point_position[0], sample.point_position[1], sample.point_position[2]
    };

    auto& definition = state.loaded.def;
    std::memcpy(definition.unitname, sample.definition_name, sizeof sample.definition_name);
    definition.extent_or_model = sample.definition_height;
    definition.model = sample.definition_model;
    definition.object_name =
        sample.definition_object.buffer == pick_text ? data::defs_units::named_asset : 0;
    definition.object_name_length = sample.definition_size;
    definition.object_name_capacity = sample.definition_size;
    state.loaded.assets.object_name.assign(
        reinterpret_cast<const char*>(sample.text_key), sample.definition_size
    );

    state.root.vertex_count = 4;
    state.root.face_count = 2;
    state.root.selection_face = sample.node_selection;
    state.root.faces = face_slot;
    state.root.vertices = vertex_slot;
    state.faces[0].index_count = state.faces[1].index_count = 4;
    state.faces[0].vertex_indices = first_indices;
    state.faces[1].vertex_indices = second_indices;
    for (size_t i = 0; i < 4; ++i) {
        const auto* xyz = sample.vertices_xyz + i * 3;
        state.vertices[i] = {xyz[0], xyz[1], xyz[2]};
    }

    using Bytes = std::array<uint8_t, sizeof(KingdomsUnitDef)>;
    auto expected = std::bit_cast<Bytes>(definition);
    for (uint32_t i = 0; i < sample.change_count; ++i) {
        const auto& change = pick_changes[sample.first_change + i];
        OA_CHECK(change.buffer == pick_definition);
        expected.at(change.offset) = change.value;
    }

    const int32_t hit = model::render_pick_model_piece(unit, point, bindings(state));
    if (hit != sample.result)
        std::fprintf(stderr, "%s: got %d, expected %d\n", sample.name, hit, sample.result);
    OA_CHECK(hit == sample.result);
    OA_CHECK(std::bit_cast<Bytes>(definition) == expected);
    OA_CHECK(state.calls == sample.call_count);
    // Replay already-loaded cases through a contiguous, relocated model block.
    if (sample.definition_model) {
        model::LoadedGeometry tree{};
        tree.root = root_slot;
        auto append = [&](const void* data, std::size_t size) {
            const auto link = tree.root + static_cast<oa_ref32>(tree.bytes.size());
            const auto* bytes = static_cast<const uint8_t*>(data);
            tree.bytes.insert(tree.bytes.end(), bytes, bytes + size);
            return link;
        };
        tree.bytes.resize(sizeof state.root);
        state.faces[0].vertex_indices = append(sample.indices_order, 4 * sizeof(uint16_t));
        state.faces[1].vertex_indices = append(sample.indices_order + 4, 4 * sizeof(uint16_t));
        state.root.faces = append(state.faces, sizeof state.faces);
        state.root.vertices = append(state.vertices, sizeof state.vertices);
        std::memcpy(tree.bytes.data(), &state.root, sizeof state.root);
        const auto hooks = tree.picker(definition);
        OA_CHECK(model::render_pick_model_piece(unit, point, hooks) == sample.result);
        OA_CHECK(std::bit_cast<Bytes>(definition) == expected);
    }
    if (!turns.empty()) {
        OA_CHECK(state.visited_x.size() == turns.size());
        for (size_t i = 0; i < std::min(state.visited_x.size(), turns.size()); ++i) {
            // With zero heading and whole coordinates, the turn word also identifies X.
            OA_CHECK(state.visited_x[i] == turns[i].arguments[0].offset);
        }
    }
}
} // namespace

int main() {
    OA_CHECK(model::no_selection_face == -1);
    OA_CHECK(model::selection_slot == 0);
    for (const auto& sample : pick_cases)
        check_pick(sample);
    for (const auto& trace : turns_cases) {
        // The bottom-face case with a distinct whole X for each corner.
        auto sample = pick_cases[0];
        std::ranges::copy(trace.vertices_xyz, sample.vertices_xyz);
        sample.name = trace.name;
        sample.result = trace.result;
        check_pick(sample, std::span(turns_calls).subspan(trace.first_call, trace.call_count));
    }
    return oa::test::check_exit_status();
}
