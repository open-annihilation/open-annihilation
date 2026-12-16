// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_shroud.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>

namespace {
using namespace oa::kingdoms;
using sim::visibility::ShroudPicture;

// clang-format off
// Reference cases, generated: set qgnzrppyxn, 4 cases. Do not edit by hand.
enum ShroudStartBuffer : int8_t { shroud_start_picture, shroud_start_match, shroud_start_info, shroud_start_manager, shroud_start_device, shroud_start_table, shroud_start_old };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShroudStartRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShroudStartCase {
    ShroudStartRef match_info{};
    uint32_t match_fog{};
    ShroudStartRef device_methods{};
    uint32_t old_texture{};
    ShroudStartRef match_slot{};
    ShroudStartRef active{};
    /// Index into shroud_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shroud_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ShroudStartCase shroud_start_cases[] = {
    {{shroud_start_info, 0}, 2578125090u, {shroud_start_table, 0}, 0u, {shroud_start_match, 0}, {-1, 0}, 0, 24, 0, 6},
    {{shroud_start_info, 0}, 297665538u, {shroud_start_table, 0}, 0u, {shroud_start_match, 0}, {shroud_start_old, 0}, 24, 25, 6, 8},
    {{shroud_start_info, 0}, 1164022307u, {shroud_start_table, 0}, 515u, {shroud_start_match, 0}, {shroud_start_old, 0}, 49, 24, 14, 12},
    {{shroud_start_info, 0}, 0u, {shroud_start_table, 0}, 318u, {shroud_start_match, 0}, {shroud_start_old, 0}, 73, 22, 26, 13},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShroudStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShroudStartChange shroud_start_changes[] = {
    {shroud_start_picture, 32774, 0x20},
    {shroud_start_picture, 32775, 0x41},
    {shroud_start_picture, 32779, 0x3f},
    {shroud_start_picture, 32780, 0xcd},
    {shroud_start_picture, 32781, 0xcc},
    {shroud_start_picture, 32782, 0xcc},
    {shroud_start_picture, 32783, 0xbe},
    {shroud_start_picture, 32784, 0x7b},
    {shroud_start_picture, 32785, 0x14},
    {shroud_start_picture, 32786, 0x2e},
    {shroud_start_picture, 32787, 0x3e},
    {shroud_start_picture, 32788, 0xae},
    {shroud_start_picture, 32789, 0x47},
    {shroud_start_picture, 32790, 0xe1},
    {shroud_start_picture, 32791, 0x3d},
    {shroud_start_picture, 32792, 0x52},
    {shroud_start_picture, 32793, 0xb8},
    {shroud_start_picture, 32794, 0x9e},
    {shroud_start_picture, 32795, 0x3e},
    {shroud_start_picture, 32797, 0x01},
    {shroud_start_picture, 32798, 0x01},
    {shroud_start_picture, 32799, 0xab},
    {shroud_start_picture, 32800, 0x11},
    {shroud_start_picture, 32801, 0x22},
    {shroud_start_picture, 32768, 0x62},
    {shroud_start_picture, 32774, 0x20},
    {shroud_start_picture, 32775, 0x41},
    {shroud_start_picture, 32779, 0x3f},
    {shroud_start_picture, 32780, 0xcd},
    {shroud_start_picture, 32781, 0xcc},
    {shroud_start_picture, 32782, 0xcc},
    {shroud_start_picture, 32783, 0xbe},
    {shroud_start_picture, 32784, 0x7b},
    {shroud_start_picture, 32785, 0x14},
    {shroud_start_picture, 32786, 0x2e},
    {shroud_start_picture, 32787, 0x3e},
    {shroud_start_picture, 32788, 0xae},
    {shroud_start_picture, 32789, 0x47},
    {shroud_start_picture, 32790, 0xe1},
    {shroud_start_picture, 32791, 0x3d},
    {shroud_start_picture, 32792, 0x52},
    {shroud_start_picture, 32793, 0xb8},
    {shroud_start_picture, 32794, 0x9e},
    {shroud_start_picture, 32795, 0x3e},
    {shroud_start_picture, 32797, 0x01},
    {shroud_start_picture, 32798, 0x01},
    {shroud_start_picture, 32799, 0xbe},
    {shroud_start_picture, 32800, 0x04},
    {shroud_start_picture, 32801, 0x02},
    {shroud_start_picture, 32774, 0x20},
    {shroud_start_picture, 32775, 0x41},
    {shroud_start_picture, 32779, 0x3f},
    {shroud_start_picture, 32780, 0xcd},
    {shroud_start_picture, 32781, 0xcc},
    {shroud_start_picture, 32782, 0xcc},
    {shroud_start_picture, 32783, 0xbe},
    {shroud_start_picture, 32784, 0x7b},
    {shroud_start_picture, 32785, 0x14},
    {shroud_start_picture, 32786, 0x2e},
    {shroud_start_picture, 32787, 0x3e},
    {shroud_start_picture, 32788, 0xae},
    {shroud_start_picture, 32789, 0x47},
    {shroud_start_picture, 32790, 0xe1},
    {shroud_start_picture, 32791, 0x3d},
    {shroud_start_picture, 32792, 0x52},
    {shroud_start_picture, 32793, 0xb8},
    {shroud_start_picture, 32794, 0x9e},
    {shroud_start_picture, 32795, 0x3e},
    {shroud_start_picture, 32797, 0x01},
    {shroud_start_picture, 32798, 0x01},
    {shroud_start_picture, 32799, 0x61},
    {shroud_start_picture, 32800, 0x92},
    {shroud_start_picture, 32801, 0x23},
    {shroud_start_picture, 32768, 0x4d},
    {shroud_start_picture, 32774, 0x20},
    {shroud_start_picture, 32775, 0x41},
    {shroud_start_picture, 32779, 0x3f},
    {shroud_start_picture, 32780, 0xcd},
    {shroud_start_picture, 32781, 0xcc},
    {shroud_start_picture, 32782, 0xcc},
    {shroud_start_picture, 32783, 0xbe},
    {shroud_start_picture, 32784, 0x7b},
    {shroud_start_picture, 32785, 0x14},
    {shroud_start_picture, 32786, 0x2e},
    {shroud_start_picture, 32787, 0x3e},
    {shroud_start_picture, 32788, 0xae},
    {shroud_start_picture, 32789, 0x47},
    {shroud_start_picture, 32790, 0xe1},
    {shroud_start_picture, 32791, 0x3d},
    {shroud_start_picture, 32792, 0x52},
    {shroud_start_picture, 32793, 0xb8},
    {shroud_start_picture, 32794, 0x9e},
    {shroud_start_picture, 32795, 0x3e},
    {shroud_start_picture, 32797, 0x01},
    {shroud_start_picture, 32798, 0x01},
};
enum ShroudStartCalled : uint8_t { shroud_start_calls_manager, shroud_start_calls_lock, shroud_start_calls_unlock, shroud_start_calls_query, shroud_start_calls_create, shroud_start_calls_drop, shroud_start_calls_reserve, shroud_start_calls_bind };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShroudStartCall {
    ShroudStartCalled called{};
    uint8_t argument_count{};
    ShroudStartRef arguments[6]{};
    ShroudStartRef result{};
};
inline constexpr ShroudStartCall shroud_start_calls[] = {
    {shroud_start_calls_reserve, 1, {{-1, 32802}}, {shroud_start_picture, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_lock, 1, {{shroud_start_manager, 0}}, {shroud_start_device, 0}},
    {shroud_start_calls_query, 2, {{shroud_start_device, 0}, {-1, 4}}, {-1, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_unlock, 1, {{shroud_start_manager, 0}}, {-1, 0}},
    {shroud_start_calls_drop, 1, {{shroud_start_old, 0}}, {-1, 0}},
    {shroud_start_calls_reserve, 1, {{-1, 32802}}, {shroud_start_picture, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_lock, 1, {{shroud_start_manager, 0}}, {shroud_start_device, 0}},
    {shroud_start_calls_query, 2, {{shroud_start_device, 0}, {-1, 4}}, {-1, 1}},
    {shroud_start_calls_create, 6, {{shroud_start_device, 0}, {-1, 3}, {-1, 128}, {-1, 128}, {shroud_start_picture, 0}, {-1, 0}}, {-1, 98}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_unlock, 1, {{shroud_start_manager, 0}}, {-1, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_lock, 1, {{shroud_start_manager, 0}}, {shroud_start_device, 0}},
    {shroud_start_calls_bind, 2, {{shroud_start_device, 0}, {shroud_start_old, 32768}}, {-1, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_unlock, 1, {{shroud_start_manager, 0}}, {-1, 0}},
    {shroud_start_calls_drop, 1, {{shroud_start_old, 0}}, {-1, 0}},
    {shroud_start_calls_reserve, 1, {{-1, 32802}}, {shroud_start_picture, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_lock, 1, {{shroud_start_manager, 0}}, {shroud_start_device, 0}},
    {shroud_start_calls_query, 2, {{shroud_start_device, 0}, {-1, 4}}, {-1, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_unlock, 1, {{shroud_start_manager, 0}}, {-1, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_lock, 1, {{shroud_start_manager, 0}}, {shroud_start_device, 0}},
    {shroud_start_calls_bind, 2, {{shroud_start_device, 0}, {shroud_start_old, 32768}}, {-1, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_unlock, 1, {{shroud_start_manager, 0}}, {-1, 0}},
    {shroud_start_calls_drop, 1, {{shroud_start_old, 0}}, {-1, 0}},
    {shroud_start_calls_reserve, 1, {{-1, 32802}}, {shroud_start_picture, 0}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_lock, 1, {{shroud_start_manager, 0}}, {shroud_start_device, 0}},
    {shroud_start_calls_query, 2, {{shroud_start_device, 0}, {-1, 4}}, {-1, 3}},
    {shroud_start_calls_create, 6, {{shroud_start_device, 0}, {-1, 3}, {-1, 128}, {-1, 128}, {shroud_start_picture, 0}, {-1, 0}}, {-1, 77}},
    {shroud_start_calls_manager, 0, {}, {shroud_start_manager, 0}},
    {shroud_start_calls_unlock, 1, {{shroud_start_manager, 0}}, {-1, 0}},
};
// End of reference cases qgnzrppyxn.
// clang-format on

struct Replay {
    const ShroudStartCase& c;
    std::span<const ShroudStartCall> calls{
        std::span{shroud_start_calls}.subspan(c.first_call, c.call_count)
    };
    std::size_t next{};
    KingdomsGame game{};
    app::MatchShroud owner{};

    static Replay& get(void* p) { return *static_cast<Replay*>(p); }

    const ShroudStartCall& take(ShroudStartCalled kind) {
        OA_CHECK(next < calls.size());
        const auto& call = calls[next < calls.size() ? next++ : 0];
        OA_CHECK(call.called == kind);
        return call;
    }

    static uint8_t side(void* p, oa_ref32 info) {
        auto& r = get(p);
        OA_CHECK(info == r.game.players[0].player_info);
        OA_CHECK(!r.owner.picture);
        if (r.c.active.buffer == shroud_start_old)
            OA_CHECK(r.take(shroud_start_calls_drop).arguments[0].buffer == shroud_start_old);
        const auto& call = r.take(shroud_start_calls_reserve);
        OA_CHECK(static_cast<std::size_t>(call.arguments[0].offset) == sizeof(ShroudPicture));
        return 0;
    }

    static void* manager(void* p) {
        get(p).take(shroud_start_calls_manager);
        return p;
    }

    static void* lock(void* p, void* store) {
        OA_CHECK(store == p);
        get(p).take(shroud_start_calls_lock);
        return &get(p).game;
    }

    static void unlock(void* p, void* store) {
        OA_CHECK(store == p);
        get(p).take(shroud_start_calls_unlock);
    }

    static int query(void* p, void* device, int32_t argument) {
        auto& r = get(p);
        OA_CHECK(device == &r.game);
        const auto& call = r.take(shroud_start_calls_query);
        OA_CHECK(call.arguments[1].offset == argument);
        return static_cast<int>(call.result.offset);
    }

    static uint32_t create(
        void* p,
        void* device,
        int32_t kind,
        int32_t width,
        int32_t height,
        ShroudPicture& picture,
        int32_t extra
    ) {
        auto& r = get(p);
        OA_CHECK(device == &r.game);
        const auto& call = r.take(shroud_start_calls_create);
        OA_CHECK(call.arguments[1].offset == kind && call.arguments[2].offset == width);
        OA_CHECK(call.arguments[3].offset == height && call.arguments[5].offset == extra);
        OA_CHECK(call.arguments[4].buffer == shroud_start_picture && picture.shroud.texture == 0);
        return static_cast<uint32_t>(call.result.offset);
    }

    static void bind(void* p, void* device, void* handle) {
        auto& r = get(p);
        OA_CHECK(device == &r.game);
        const auto& call = r.take(shroud_start_calls_bind);
        OA_CHECK(call.arguments[1].buffer == shroud_start_old);
        const auto* bytes = reinterpret_cast<const std::byte*>(r.owner.picture.get());
        OA_CHECK(bytes + call.arguments[1].offset == handle);
        OA_CHECK(r.owner.picture->shroud.texture == r.c.old_texture);
    }

    void run() {
        game.players[0].player_info = 1;
        game.sides[0].fog_color = c.match_fog;
        const sim::visibility::ShroudDevice device{
            .context = this,
            .manager = manager,
            .lock = lock,
            .unlock = unlock,
            .query = query,
            .create_texture = create,
            .bind = bind,
            .side_index = side
        };
        if (c.active.buffer == shroud_start_old) {
            owner.picture = std::make_unique<ShroudPicture>();
            owner.picture->shroud.texture = c.old_texture;
            owner.device = device;
        }
        owner.open(game, device);
        OA_CHECK(next == calls.size());
        ShroudPicture expected{};
        auto target = std::as_writable_bytes(std::span{&expected, 1});
        for (const auto& item :
             std::span{shroud_start_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(item.buffer == shroud_start_picture && item.offset < target.size());
            if (item.offset < target.size())
                target[item.offset] = static_cast<std::byte>(item.value);
        }
        OA_CHECK(
            owner.picture && std::memcmp(owner.picture.get(), &expected, sizeof expected) == 0
        );
        // The final handle belongs to the test, outside the replacement being checked.
        owner.picture.reset();
    }
};

} // namespace

int main() {
    for (const auto& c : shroud_start_cases)
        Replay{c}.run();
    return oa::test::check_exit_status();
}
