// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <new>
#include <cstring>
#include <span>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::model;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/model/tests/cases/scene_test.txt"};

enum ModelTablesBuffer : int8_t { model_tables_cache, model_tables_game, model_tables_scene, model_tables_side };

struct ModelTablesCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref object{};
    oa::test::Ref game_display{};
    uint32_t scene_count{};
    oa::test::Ref scene_palette{};
    uint32_t scene_alpha{};
    uint32_t scene_shade{};
    uint32_t scene_blue{};
    uint32_t side_shade{};
    uint32_t side_blue{};
    uint32_t side_alpha{};
    oa::test::Ref match{};
    /// Index into model_tables_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into model_tables_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ModelTablesCalled : uint8_t { model_tables_calls_draw };

inline const auto& model_tables_cases = reference_file.cases<ModelTablesCase, 8>("model_tables");
inline const auto& model_tables_changes = reference_file.changes<16>("model_tables");
inline const auto& model_tables_calls = reference_file.calls<ModelTablesCalled, 2, 8>("model_tables");

enum ModelChainBuffer : int8_t { model_chain_root, model_chain_a, model_chain_b, model_chain_c, model_chain_models, model_chain_game, model_chain_cache };

struct ModelChainCase {
    const char* name{};
    oa::test::Ref actor{};
    oa::test::Ref root_carrier{};
    oa::test::Ref root_chain{};
    oa::test::Ref root_next{};
    oa::test::Ref root_model{};
    uint32_t root_flags{};
    oa::test::Ref a_carrier{};
    oa::test::Ref a_chain{};
    oa::test::Ref a_next{};
    oa::test::Ref a_model{};
    uint32_t a_flags{};
    oa::test::Ref b_carrier{};
    oa::test::Ref b_chain{};
    oa::test::Ref b_next{};
    oa::test::Ref b_model{};
    uint32_t b_flags{};
    oa::test::Ref c_carrier{};
    oa::test::Ref c_chain{};
    oa::test::Ref c_next{};
    oa::test::Ref c_model{};
    uint32_t c_flags{};
    oa::test::Ref game_cache{};
    oa::test::Ref match{};
    /// Index into model_chain_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ModelChainCalled : uint8_t { model_chain_calls_rotate, model_chain_calls_draw };
using ModelChainCall = oa::test::Call<ModelChainCalled, 2>;

inline const auto& model_chain_cases = reference_file.cases<ModelChainCase, 12>("model_chain");
inline const auto& model_chain_calls = reference_file.calls<ModelChainCalled, 2, 33>("model_chain");

// clang-format on

/// Display tables at the instant each cached model was submitted.
struct TableSample {
    uint32_t alpha{};
    uint32_t shade{};
    uint32_t blue{};
};

constexpr TableSample submitted[]{
    {31768u, 3313u, 395127u},
    {31769u, 3312u, 395126u},
    {31975u, 3086u, 395144u},
    {33767u, 62222u, 456840u},
    {2147451879u, 2147480334u, 2147088520u},
    {4294935527u, 4294963982u, 4294572168u},
    {2147515417u, 2147486960u, 2147878774u},
    {0u, 0u, 0u},
};

struct DrawScene {
    media::video::DisplayTables display{};
    KingdomsSide palette{};
    ModelState model{};
    TableSample sample{};
    uint32_t count{};
    size_t calls{};

    static const KingdomsSide& side(void* context, oa_ref32 slot) {
        OA_CHECK(slot == 7);
        return static_cast<DrawScene*>(context)->palette;
    }

    static void draw(void* context, ModelView object) {
        auto& state = *static_cast<DrawScene*>(context);
        ++state.calls;
        OA_CHECK(&state.model.object == &object.object);
        OA_CHECK(object.object.draw_count == state.count);
        OA_CHECK(state.display.alpha == state.sample.alpha);
        OA_CHECK(state.display.shade == state.sample.shade);
        OA_CHECK(state.display.blue == state.sample.blue);
        if (state.count == 0)
            object.object.draw_count = UINT32_MAX;
    }
};

void check_tables() {
    static_assert(std::size(submitted) == oa::test::row_count<decltype(model_tables_cases)>);
    for (size_t i = 0; i < std::size(model_tables_cases); ++i) {
        const auto& row = model_tables_cases[i];
        DrawScene state{};
        state.sample = submitted[i];
        state.count = row.scene_count;
        state.display.alpha = row.scene_alpha;
        state.display.shade = row.scene_shade;
        state.display.blue = row.scene_blue;
        state.palette.alpha_file = row.side_alpha;
        state.palette.shade_file = row.side_shade;
        state.palette.blue_file = row.side_blue;
        state.model.object.draw_count = row.scene_count;
        state.model.object.palette_slot = 7;
        auto expected = state.model.object;
        const auto display = state.display;
        for (const auto& change :
             std::span{model_tables_changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == model_tables_scene && change.offset < sizeof expected);
            if (change.offset < sizeof expected)
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        ModelScene scene{state.display, &state, nullptr, nullptr, DrawScene::side, DrawScene::draw};
        render_draw_side_model(scene, ModelView{state.model});
        OA_CHECK(std::memcmp(&expected, &state.model.object, sizeof expected) == 0);
        OA_CHECK(std::memcmp(&display, &state.display, sizeof display) == 0);
        OA_CHECK(state.calls == row.call_count && row.call_count == 1);
        const auto& call = model_tables_calls[row.first_call];
        OA_CHECK(call.called == model_tables_calls_draw && call.argument_count == 2);
        OA_CHECK(call.arguments[0].buffer == model_tables_cache);
        OA_CHECK(call.arguments[1].buffer == model_tables_scene);
    }
}

struct Attachments {
    KingdomsUnit units[4]{};
    ModelState models[4]{};
    std::span<const ModelChainCall> calls{};
    KingdomsSide palette{};
    size_t draws{};

    static oa_ref32 link(oa::test::Ref ref) {
        return ref.buffer < 0 ? 0 : static_cast<oa_ref32>(ref.buffer + 1);
    }

    void
    put(size_t i,
        oa::test::Ref carrier,
        oa::test::Ref first,
        oa::test::Ref next,
        oa::test::Ref model,
        uint32_t flags) {
        auto& unit = units[i];
        unit.carrier = link(carrier);
        unit.chain = link(first);
        unit.chain_next = link(next);
        unit.flags = flags;
        unit.script_machine = static_cast<oa_ref32>(model.offset / sizeof(KingdomsModelObject) + 1);
        auto& state = models[i];
        state.reference = unit.script_machine;
        state.object.root_piece = state.reference + sizeof(KingdomsModelObject);
        state.pieces.resize(1);
    }

    static SceneModel model(void* context, oa_ref32 ref) {
        auto& self = *static_cast<Attachments*>(context);
        OA_CHECK(!self.calls.empty());
        if (!self.calls.empty()) {
            const auto& call = self.calls.front();
            if (call.called == model_chain_calls_rotate) {
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(link(call.arguments[0]) == ref);
                self.calls = self.calls.subspan(1);
            } else {
                OA_CHECK(ref == 1);
            }
        }
        return {ModelView{self.models[ref - 1]}, {}};
    }

    static void draw(void* context, ModelView state) {
        auto& self = *static_cast<Attachments*>(context);
        ++self.draws;
        OA_CHECK(!self.calls.empty());
        if (self.calls.empty())
            return;
        const auto& call = self.calls.front();
        OA_CHECK(call.called == model_chain_calls_draw && call.argument_count == 2);
        OA_CHECK(call.arguments[0].buffer == model_chain_cache);
        OA_CHECK(call.arguments[1].buffer == model_chain_models);
        OA_CHECK(
            &state.object ==
            &self.models[call.arguments[1].offset / sizeof(KingdomsModelObject)].object
        );
        self.calls = self.calls.subspan(1);
    }
};

void check_chain() {
    for (const auto& row : model_chain_cases) {
        Attachments state{};
        state.calls = std::span{model_chain_calls}.subspan(row.first_call, row.call_count);
        state.put(
            0, row.root_carrier, row.root_chain, row.root_next, row.root_model, row.root_flags
        );
        state.put(1, row.a_carrier, row.a_chain, row.a_next, row.a_model, row.a_flags);
        state.put(2, row.b_carrier, row.b_chain, row.b_next, row.b_model, row.b_flags);
        state.put(3, row.c_carrier, row.c_chain, row.c_next, row.c_model, row.c_flags);
        media::video::DisplayTables display{};
        ModelScene scene{display, &state};
        scene.unit = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
            return static_cast<Attachments*>(owner)->units[ref - 1];
        };
        scene.model = Attachments::model;
        scene.side = [](void* owner, oa_ref32) -> const KingdomsSide& {
            return static_cast<Attachments*>(owner)->palette;
        };
        scene.draw = Attachments::draw;
        // Measurement stops at the recorded boundary just before the side picture.
        const auto calls = state.calls;
        const bool visible = prepare_unit_models(scene, state.units[0]);
        OA_CHECK(visible == (row.call_count != 0));
        OA_CHECK(state.calls.size() == (visible ? 1u : 0u));
        if (!state.calls.empty())
            OA_CHECK(state.calls.front().called == model_chain_calls_draw);
        OA_CHECK(state.draws == 0);
        OA_CHECK(state.models[0].object.draw_count == 0);

        state.calls = calls;
        render_draw_unit_models(scene, state.units[0]);
        OA_CHECK(state.calls.empty());
        OA_CHECK(state.draws == (row.call_count ? 1u : 0u));
    }
}

enum LayerBoundsBuffer : int8_t {
    layer_bounds_object,
    layer_bounds_geometry,
    layer_bounds_vertices,
    layer_bounds_one,
    layer_bounds_two
};

struct LayerBoundsCase {
    const char* name{};
    oa::test::Ref state{};
    oa::test::Ref front{};
    oa::test::Ref back{};
    int32_t detail{};
    uint32_t shadow{};
    int32_t object_count{};
    oa::test::Ref object_anode{};
    oa::test::Ref object_apoints{};
    uint16_t object_aflags{};
    oa::test::Ref object_bnode{};
    oa::test::Ref object_bpoints{};
    uint16_t object_bflags{};
    oa::test::Ref object_cnode{};
    oa::test::Ref object_cpoints{};
    uint16_t object_cflags{};
    int32_t geometry_a{};
    int32_t geometry_b{};
    int32_t geometry_c{};
    int32_t vertices_coordinates[27]{};
    /// Index into layer_bounds_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& layer_bounds_cases = reference_file.cases<LayerBoundsCase, 46>("layer_bounds");
inline const auto& layer_bounds_changes = reference_file.changes<1472>("layer_bounds");

/// Exercise both model stores with the same links and transformed vertex samples.
void check_layer_bounds() {
    using Rect = present::core::PictureRect;
    using Piece = KingdomsModelPiece;
    using Point = KingdomsPoint;
    for (const auto& row : layer_bounds_cases) {
        ModelState model{};
        model.pieces.resize(3);
        model.object.piece_count = row.object_count;
        constexpr oa_ref32 base = 8;
        model.object.root_piece = base;
        std::array<uint8_t, 3 * sizeof(Piece) + 9 * sizeof(Point)> cache{};
        std::array<KingdomsModelNode, 3> nodes{};
        const auto put = [&](size_t index,
                             oa::test::Ref node,
                             oa::test::Ref points,
                             uint16_t flags,
                             int32_t count) {
            OA_CHECK(
                node.buffer == layer_bounds_geometry && points.buffer == layer_bounds_vertices
            );
            auto& p = model.pieces[index];
            p.model = static_cast<oa_ref32>(node.offset / 8 + 1);
            nodes[index].vertex_count = count;
            p.flags = flags;
            const size_t offset = 3 * sizeof(Piece) + static_cast<size_t>(points.offset);
            p.vertices = static_cast<oa_ref32>(base + offset);
            new (cache.data() + index * sizeof(Piece)) Piece(p);
            auto& data = model.points[p.vertices];
            data = std::make_unique<Point[]>(3);
            const auto* xyz = row.vertices_coordinates + points.offset / sizeof(int32_t);
            for (size_t j = 0; j < 3; ++j, xyz += 3)
                data[j] = {xyz[0], xyz[1], xyz[2]};
            std::memcpy(cache.data() + offset, data.get(), 3 * sizeof(Point));
        };
        put(0, row.object_anode, row.object_apoints, row.object_aflags, row.geometry_a);
        put(1, row.object_bnode, row.object_bpoints, row.object_bflags, row.geometry_b);
        put(2, row.object_cnode, row.object_cpoints, row.object_cflags, row.geometry_c);
        PieceHooks hooks{};
        hooks.context = &nodes;
        hooks.node = [](void* ctx, oa_ref32 link) -> const KingdomsModelNode& {
            return static_cast<decltype(nodes)*>(ctx)->at(link - 1);
        };
        using Bytes = std::array<uint8_t, sizeof(Rect)>;
        Bytes a{}, b{};
        a.fill(0xa5);
        b.fill(0xa5);
        for (const auto& change :
             std::span{layer_bounds_changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == row.front.buffer || change.buffer == row.back.buffer);
            (change.buffer == row.front.buffer ? a : b).at(change.offset) = change.value;
        }
        for (const auto& state : {ModelView{model}, ModelView{model.object, cache, base}}) {
            Rect first{}, second{};
            render_measure_model_layers(
                {state, hooks}, first, second, row.detail, static_cast<uint8_t>(row.shadow)
            );
            OA_CHECK(std::bit_cast<Bytes>(first) == a);
            OA_CHECK(std::bit_cast<Bytes>(second) == b);
        }
    }
}
} // namespace

int main() {
    check_tables();
    check_chain();
    check_layer_bounds();
    return oa::test::check_exit_status();
}
