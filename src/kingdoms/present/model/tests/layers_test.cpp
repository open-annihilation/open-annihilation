// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/layers.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <cstdlib>
#include <span>
#include <type_traits>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present;
using namespace oa::kingdoms::present::model;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/model/tests/cases/layers_test.txt"};

enum ShadowLayerBuffer : int8_t { shadow_layer_cache, shadow_layer_holder, shadow_layer_device, shadow_layer_table, shadow_layer_side, shadow_layer_picture, shadow_layer_pixels, shadow_layer_model };

struct ShadowLayerCase {
    const char* name{};
    oa::test::Ref cache_ref{};
    oa::test::Ref model_ref{};
    oa::test::Ref device_methods{};
    uint32_t table_query{};
    uint32_t table_state{};
    uint32_t side_palette{};
    uint32_t side_extra{};
    oa::test::Ref picture_pixels{};
    uint8_t pixels_data[16]{};
    oa::test::Ref model_picture{};
    uint8_t model_detail{};
    oa::test::Ref model_side{};
    /// Index into shadow_layer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShadowLayerCalled : uint8_t { shadow_layer_calls_holder, shadow_layer_calls_acquire, shadow_layer_calls_leave, shadow_layer_calls_query, shadow_layer_calls_bind, shadow_layer_calls_pack, shadow_layer_calls_size, shadow_layer_calls_measure, shadow_layer_calls_project };
using ShadowLayerCall = oa::test::Call<ShadowLayerCalled, 6>;

inline const auto& shadow_layer_cases = reference_file.cases<ShadowLayerCase, 8>("shadow_layer");
inline const auto& shadow_layer_calls = reference_file.calls<ShadowLayerCalled, 6, 74>("shadow_layer");

enum BodyLayerBuffer : int8_t { body_layer_cache, body_layer_holder, body_layer_device, body_layer_table, body_layer_side, body_layer_picture, body_layer_pixels, body_layer_game, body_layer_settings, body_layer_options, body_layer_unit, body_layer_kind, body_layer_model };

struct BodyLayerCase {
    const char* name{};
    oa::test::Ref cache_ref{};
    oa::test::Ref model_ref{};
    oa::test::Ref layer_ref{};
    oa::test::Ref rect_ref{};
    uint8_t cached{};
    int32_t detail{};
    oa::test::Ref device_methods{};
    uint32_t table_query{};
    uint32_t table_state{};
    uint32_t side_palette{};
    uint32_t side_extra{};
    oa::test::Ref picture_pixels{};
    uint8_t pixels_data[16]{};
    uint8_t game_sea{};
    uint8_t game_mode{};
    int32_t game_view[2]{};
    uint32_t game_tick{};
    oa::test::Ref settings_options{};
    uint8_t options_shadow{};
    uint8_t options_lighting{};
    int32_t options_body_detail{};
    int32_t options_shadow_detail{};
    int32_t options_refresh{};
    uint16_t unit_slot{};
    int32_t unit_xyz[3]{};
    oa::test::Ref unit_type{};
    uint8_t unit_seat{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint32_t unit_flags{};
    uint32_t kind_flags{};
    uint32_t kind_special{};
    oa::test::Ref model_unit{};
    uint8_t model_mask{};
    uint8_t model_stone{};
    uint8_t model_frozen{};
    oa::test::Ref model_first{};
    int32_t model_box[4]{};
    oa::test::Ref model_second{};
    int32_t model_other[4]{};
    oa::test::Ref model_side{};
    oa::test::Ref world{};
    oa::test::Ref environment{};
    uint8_t paint{};
    uint8_t upload{};
    bool paint_written{};
    uint8_t paint_after{};
    bool upload_written{};
    uint8_t upload_after{};
    /// Index into body_layer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into body_layer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BodyLayerCalled : uint8_t { body_layer_calls_holder, body_layer_calls_acquire, body_layer_calls_leave, body_layer_calls_query, body_layer_calls_bind, body_layer_calls_pack, body_layer_calls_size, body_layer_calls_mesh, body_layer_calls_copy, body_layer_calls_mask, body_layer_calls_blue, body_layer_calls_key };
using BodyLayerCall = oa::test::Call<BodyLayerCalled, 6>;

inline const auto& body_layer_cases = reference_file.cases<BodyLayerCase, 16>("body_layer");
inline const auto& body_layer_changes = reference_file.changes<4>("body_layer");
inline const auto& body_layer_calls = reference_file.calls<BodyLayerCalled, 6, 123>("body_layer");

// clang-format on

/// Checks both cache passes against the ordered calls to the drawing device.
template <class Call>
struct Painter {
    static constexpr bool shadow = std::is_same_v<Call, ShadowLayerCall>;
    KingdomsModelObject& object;
    std::span<const Call> calls;
    size_t cursor{};

    /// Requires the next operation and returns its recorded arguments.
    const Call& next(int name) {
        OA_CHECK(cursor < calls.size());
        if (cursor >= calls.size())
            std::abort();
        auto& call = calls[cursor++];
        OA_CHECK(static_cast<int>(call.called) == name);
        return call;
    }

    /// Acquires the opened device.
    int64_t acquire() {
        next(shadow ? int(shadow_layer_calls_holder) : int(body_layer_calls_holder));
        return next(shadow ? int(shadow_layer_calls_acquire) : int(body_layer_calls_acquire))
            .result.buffer;
    }

    /// Returns the selected texture capability.
    int64_t query(int64_t device, int32_t key) {
        const auto& call =
            next(shadow ? int(shadow_layer_calls_query) : int(body_layer_calls_query));
        OA_CHECK(call.arguments[0].buffer == device);
        OA_CHECK(call.arguments[1].offset == key);
        return call.result.offset;
    }

    /// The packing operation returns a byte.
    bool pack(KingdomsModelLayer& layer) {
        OA_CHECK(layer.picture == 1);
        const auto& call = next(shadow ? int(shadow_layer_calls_pack) : int(body_layer_calls_pack));
        return static_cast<uint8_t>(call.result.offset) != 0;
    }

    /// Checks which layer was sent with which palette and packing.
    void bind(KingdomsModelLayer& layer, oa_ref32 palette, bool packed) {
        const auto& c = next(shadow ? int(shadow_layer_calls_bind) : int(body_layer_calls_bind));
        OA_CHECK(c.arguments[0].offset == offset(layer));
        OA_CHECK(c.arguments[1].offset == palette);
        OA_CHECK(static_cast<uint8_t>(c.arguments[2].offset) == int(packed));
    }

    /// Releases the same holder after processing the picture.
    void leave() {
        next(shadow ? int(shadow_layer_calls_holder) : int(body_layer_calls_holder));
        next(shadow ? int(shadow_layer_calls_leave) : int(body_layer_calls_leave));
    }

    /// Finds the layer in its owning record.
    int64_t offset(const KingdomsModelLayer& layer) const {
        return reinterpret_cast<const uint8_t*>(&layer) - reinterpret_cast<const uint8_t*>(&object);
    }

    /// Supplies the measured caster bounds.
    void measure(core::PictureRect& first, core::PictureRect&, uint8_t detail, bool caster) {
        const auto& c = next(shadow_layer_calls_measure);
        OA_CHECK(c.arguments[4].offset == detail);
        OA_CHECK(c.arguments[5].offset == int(caster));
        first = {-4, -3, 3, 4};
    }

    /// The picture already occupies the layer slot.
    void size(KingdomsModelLayer& layer, core::PictureRect rect) {
        const auto& c = next(shadow ? int(shadow_layer_calls_size) : int(body_layer_calls_size));
        OA_CHECK(c.arguments[0].offset == offset(layer));
        OA_CHECK(rect.x1 == -4 && rect.y1 == -3 && rect.x2 == 3 && rect.y2 == 4);
        OA_CHECK(c.arguments[2].offset == 1);
    }

    /// Draws only the shadow.
    void project(KingdomsModelLayer& layer) {
        OA_CHECK(&layer == &object.shadow);
        next(shadow_layer_calls_project);
    }

    /// Checks the lighting, seat and animated layer selection.
    void mesh(KingdomsModelLayer& layer, uint8_t seat, bool lit, bool cached) {
        const auto& c = next(body_layer_calls_mesh);
        OA_CHECK(layer.picture == 1);
        OA_CHECK(c.arguments[3].offset == seat);
        OA_CHECK(static_cast<uint8_t>(c.arguments[4].offset) == int(lit));
        OA_CHECK(c.arguments[5].offset == int(cached));
    }

    /// Checks the depth overlap before the moving layer.
    void copy_depth() { next(body_layer_calls_copy); }

    /// These units are complete.
    void copy_shimmer() { OA_CHECK(false); }

    /// Checks the silhouette index.
    void mask(KingdomsModelLayer&, uint8_t value) {
        OA_CHECK(next(body_layer_calls_mask).arguments[2].offset == value);
    }

    /// Checks the water depth.
    void tint(KingdomsModelLayer&, uint8_t value) {
        OA_CHECK(next(body_layer_calls_blue).arguments[1].offset == value);
    }

    /// Checks the lower cutoff for raised units.
    void erase(KingdomsModelLayer&, uint8_t value) {
        OA_CHECK(next(body_layer_calls_key).arguments[1].offset == value);
    }
};

/// Exercises the shadow pass through capability and packing decisions.
void check_shadow_layers() {
    for (const auto& c : shadow_layer_cases) {
        KingdomsModelObject object{};
        KingdomsUnit unit{};
        object.shadow.detail_divisor = c.model_detail;
        object.shadow.picture = 1;
        Painter<ShadowLayerCall> painter{object, {shadow_layer_calls + c.first_call, c.call_count}};
        render_build_model_shadow(painter, {object, unit, 0, c.side_palette});
        OA_CHECK(painter.cursor == c.call_count);
    }
}

/// Checks every changed byte in the model in addition to the rendering calls.
void check_body_layers() {
    for (const auto& c : body_layer_cases) {
        KingdomsModelObject object{};
        KingdomsUnit unit{};
        unit.seat_byte = c.unit_seat;
        unit.flags = c.unit_flags;
        unit.pos_y = c.unit_xyz[1];
        unit.build_remaining = std::bit_cast<float>(c.unit_build);
        object.silhouette = c.model_mask;
        object.is_stone = c.model_stone;
        object.is_frozen = c.model_frozen;
        auto setup = [](KingdomsModelLayer& layer, const int32_t* box) {
            layer.left = box[0];
            layer.top = box[1];
            layer.right = box[2];
            layer.bottom = box[3];
            layer.picture = 1;
        };
        setup(object.first_surface, c.model_box);
        setup(object.second_surface, c.model_other);
        using Bytes = std::array<uint8_t, sizeof(object)>;
        auto expected = std::bit_cast<Bytes>(object);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = body_layer_changes[c.first_change + i];
            OA_CHECK(change.buffer == body_layer_model);
            expected.at(change.offset) = change.value;
        }
        Painter<BodyLayerCall> painter{object, {body_layer_calls + c.first_call, c.call_count}};
        ModelLayers layers{
            object,
            unit,
            c.kind_flags,
            c.side_palette,
            c.game_sea,
            c.options_lighting != 0,
            c.paint != 0,
            c.upload != 0
        };
        ui_hud_draw_overlay_layer(painter, layers, c.cached != 0, c.detail);
        OA_CHECK(painter.cursor == c.call_count);
        OA_CHECK(std::bit_cast<Bytes>(object) == expected);
    }
}
} // namespace

int main() {
    check_shadow_layers();
    check_body_layers();
    return oa::test::check_exit_status();
}
