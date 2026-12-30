// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_shroud.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>

namespace {
using namespace oa::kingdoms;
using sim::visibility::ShroudPicture;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/match_shroud_test.txt"};

enum ShroudStartBuffer : int8_t { shroud_start_picture, shroud_start_match, shroud_start_info, shroud_start_manager, shroud_start_device, shroud_start_table, shroud_start_old };

struct ShroudStartCase {
    oa::test::Ref match_info{};
    uint32_t match_fog{};
    oa::test::Ref device_methods{};
    uint32_t old_texture{};
    oa::test::Ref match_slot{};
    oa::test::Ref active{};
    /// Index into shroud_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shroud_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShroudStartCalled : uint8_t { shroud_start_calls_manager, shroud_start_calls_lock, shroud_start_calls_unlock, shroud_start_calls_query, shroud_start_calls_create, shroud_start_calls_drop, shroud_start_calls_reserve, shroud_start_calls_bind };
using ShroudStartCall = oa::test::Call<ShroudStartCalled, 6>;

inline const auto& shroud_start_cases = reference_file.cases<ShroudStartCase, 4>("shroud_start");
inline const auto& shroud_start_changes = reference_file.changes<95>("shroud_start");
inline const auto& shroud_start_calls = reference_file.calls<ShroudStartCalled, 6, 39>("shroud_start");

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
