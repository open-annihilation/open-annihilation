// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Script axes, transform markers and the boundary of the model's piece array.
#include "oa/sim/model_runtime/model_host.hpp"
#include "oa/test/check.hpp"

#include <memory>

namespace {

/// A model on its own. Reading and moving pieces need no match operations.
struct PieceHost final : oa::sim::model_runtime::ModelHost {
    using ModelHost::ModelHost;

    void emit_sfx(uint32_t, int32_t) override {}

    void explode(uint32_t, int32_t) override {}

    int32_t get_unit_value(int32_t, int32_t, int32_t, int32_t, int32_t) override { return 0; }

    void set_unit_value(int32_t, int32_t) override {}

    void attach_unit(int32_t, int32_t, int32_t) override {}

    void drop_unit(int32_t) override {}

    void ignored_piece_op(uint32_t, uint32_t, uint32_t) override {}

    void dont_shadow(uint32_t) override {}

    uint32_t is_carrying_unit(uint32_t) override { return 0; }

    uint32_t carrier_unit_id() override { return 0; }

    uint32_t random_bounded(uint32_t) override { return 0; }
};

} // namespace

int main() {
    auto model = std::make_shared<oa::formats::objects3d::Model>();
    model->objects.resize(1);
    auto instance = oa::sim::model_runtime::make_instance(model);
    PieceHost host(instance);
    auto& piece = instance.pieces().front();
    piece.translation = {-7, 19, -31};
    piece.rotation = {.xy = -1, .xz = 13, .yz = -32768};
    piece.transform_marker = 9;
    OA_CHECK(host.piece_position(0, 0) == -7);
    OA_CHECK(host.piece_position(0, 1) == 19);
    OA_CHECK(host.piece_position(0, 2) == -31);
    OA_CHECK(host.piece_angle(0, 0) == 32768);
    OA_CHECK(host.piece_angle(0, 1) == 13);
    OA_CHECK(host.piece_angle(0, 2) == 65535);
    OA_CHECK(host.piece_position(1, 0) == 0);
    OA_CHECK(host.piece_angle(1, 0) == 0);
    OA_CHECK(host.piece_position(0, 3) == 0);
    OA_CHECK(host.piece_angle(0, 3) == 0);

    const auto original = instance.pose_revision();
    host.set_piece_position(1, 0, 65536);
    host.set_piece_position(0, 3, 65536);
    host.set_piece_position(0, 2, -31);
    OA_CHECK(instance.pose_revision() == original);
    OA_CHECK(piece.transform_marker == 9);
    host.set_piece_position(0, 2, 65536);
    OA_CHECK(instance.pose_revision() != original);
    OA_CHECK(piece.transform_marker == 0);
    OA_CHECK(piece.translation.z == 65536);
    return oa::test::check_exit_status();
}
