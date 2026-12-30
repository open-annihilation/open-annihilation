// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu clips, mission selection and missing services.

#include "oa/kingdoms/media/video.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <string>

namespace {

namespace video = oa::kingdoms::media::video;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/media/video/tests/cases/show_test.txt"
};

enum ClipsBuffer : int8_t { clips_button, clips_text, clips_storage };

struct ClipsCase {
    const char* name{};
    oa::test::Ref control{};
    oa::test::Ref prefix{};
    int32_t button_left{};
    int32_t button_top{};
    /// Index into clips_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClipsCalled : uint8_t { clips_calls_open, clips_calls_allocate, clips_calls_release };

inline const auto& clips_cases = reference_file.cases<ClipsCase, 4>("clips");
inline const auto& clips_calls = reference_file.calls<ClipsCalled, 4, 24>("clips");

enum SideBuffer : int8_t { side_button, side_game };

struct SideCase {
    oa::test::Ref control{};
    uint32_t advance{};
    int32_t button_number{};
    uint32_t game_mission{};
    oa::test::Ref match{};
    /// Index into side_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into side_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SideCalled : uint8_t { side_calls_select, side_calls_number, side_calls_play };

using SideCall = oa::test::Call<SideCalled, 2>;

inline const auto& side_cases = reference_file.cases<SideCase, 12>("side");
inline const auto& side_changes = reference_file.changes<24>("side");
inline const auto& side_calls = reference_file.calls<SideCalled, 2, 48>("side");

struct OpenLog {
    std::array<video::MovieStorage, 8> storage{};
    std::string paths[4]{};
    uint32_t count{};
    uint32_t decoded{};
    uint32_t closed{};
    int depth{};

    static OpenLog& get(void* context) { return *static_cast<OpenLog*>(context); }

    video::ClipMovieHooks services() {
        video::ClipMovieHooks h{};
        h.context = this;
        h.open = [](void* p, const char* path, uint32_t flags, video::MovieInfo& info) {
            auto& log = get(p);
            OA_CHECK(flags == 1048576 && log.count < 4);
            if (log.count >= 4)
                return 0u;
            const auto index = log.count++;
            OA_CHECK(&info == &log.storage[4 + index].movie);
            log.paths[index] = path;
            info = {5, 3, {}, 8, 4};
            return 71u + index;
        };
        h.begin = [](void* p) { ++get(p).depth; };
        h.query = [](void* p, uint32_t selector) {
            OA_CHECK(get(p).depth == 1 && selector == 1);
            return 1u;
        };
        h.decode = [](void* p, oa::kingdoms::oa_ref32 slot, video::MovieInfo& info) {
            auto& log = get(p);
            OA_CHECK(log.depth == 1 && info.frame == 1);
            OA_CHECK(slot == 71 + log.decoded);
            ++log.decoded;
        };
        h.end = [](void* p) { --get(p).depth; };
        h.close = [](void* p, oa::kingdoms::oa_ref32 slot) {
            auto& log = get(p);
            OA_CHECK(slot == 71 + log.closed);
            ++log.closed;
        };
        return h;
    }
};

void check_menu_clips() {
    const char* const paths[][4] = {
        {"Movies\\gui\\girl4.bik",
         "Movies\\gui\\girl5.bik",
         "Movies\\gui\\girl6.bik",
         "Movies\\gui\\girl7.bik"},
        {"Movies\\gui\\knight4.bik",
         "Movies\\gui\\knight5.bik",
         "Movies\\gui\\knight6.bik",
         "Movies\\gui\\knight7.bik"},
        {"Movies\\gui\\machine4.bik",
         "Movies\\gui\\machine5.bik",
         "Movies\\gui\\machine6.bik",
         "Movies\\gui\\machine7.bik"},
        {"Movies\\gui\\snort4.bik",
         "Movies\\gui\\snort5.bik",
         "Movies\\gui\\snort6.bik",
         "Movies\\gui\\snort7.bik"},
    };
    static_assert(std::size(paths) == oa::test::row_count<decltype(clips_cases)>);
    for (std::size_t i = 0; i < std::size(clips_cases); ++i) {
        const auto& sample = clips_cases[i];
        video::MenuClipButton button{};
        button.window.left = sample.button_left;
        button.window.top = sample.button_top;
        auto expected = button;
        OpenLog log{};
        for (uint32_t j = 0; j < 4; ++j)
            log.storage[4 + j].pixel_slot = 77 + j;
        const auto services = log.services();
        video::video_open_bink_slots(button, sample.name, {&log.storage, &services});
        OA_CHECK(log.count == 4 && log.decoded == 4 && log.depth == 0);
        const auto* base = reinterpret_cast<const unsigned char*>(&button);
        // String storage belongs to the runtime. Only the opens reach the button.
        uint32_t opened = 0;
        for (uint32_t j = 0; j < sample.call_count; ++j) {
            const auto& call = clips_calls[sample.first_call + j];
            if (call.called != clips_calls_open)
                continue;
            OA_CHECK(log.paths[opened] == paths[i][opened]);
            const auto index = 4 + opened;
            const auto& clip = button.clips[index];
            OA_CHECK(
                reinterpret_cast<const unsigned char*>(&clip) == base + call.arguments[0].offset
            );
            expected.clips[index] = {
                71 + opened,
                77 + opened,
                0,
                static_cast<uint32_t>(call.arguments[2].offset),
                static_cast<int32_t>(call.arguments[3].offset),
                -1
            };
            OA_CHECK(log.storage[index].pixels.size() == 15);
            OA_CHECK(log.storage[index].movie.frame == 1);
            OA_CHECK(log.storage[opened].pixels.empty());
            ++opened;
        }
        OA_CHECK(log.count == opened);
        OA_CHECK(std::memcmp(&button, &expected, sizeof button) == 0);
        for (int index = 4; index < 8; ++index) {
            video::video_close_bink_clip(button.clips[index], log.storage[index], services);
            expected.clips[index].bink = 0;
            expected.clips[index].pixels = 0;
            OA_CHECK(log.storage[index].pixels.capacity() == 0);
            OA_CHECK(std::memcmp(&button, &expected, sizeof button) == 0);
        }
        OA_CHECK(log.closed == 4);
    }
}

struct SideLog {
    oa::kingdoms::KingdomsGame& game;
    const SideCase& sample;
    std::string path{};
    int lookups{};
    uint32_t count{};

    const SideCall& next(SideCalled kind) {
        OA_CHECK(count < sample.call_count);
        if (count >= sample.call_count)
            return side_calls[sample.first_call];
        const auto& call = side_calls[sample.first_call + count++];
        OA_CHECK(call.called == kind);
        return call;
    }
};

void select_mission(void* context, oa::kingdoms::oa_ref32 mission, int32_t number) {
    auto& log = *static_cast<SideLog*>(context);
    const auto& call = log.next(side_calls_select);
    OA_CHECK(mission == call.arguments[0].offset);
    OA_CHECK(static_cast<uint32_t>(number) == call.arguments[1].offset);
    log.game.mission = 0x2222u;
}

int32_t mission_number(void* context, oa::kingdoms::oa_ref32 mission) {
    const auto& call = static_cast<SideLog*>(context)->next(side_calls_number);
    OA_CHECK(mission == call.arguments[0].offset);
    return static_cast<int32_t>(call.result.offset);
}

video::CampaignMovieHooks campaign_services(SideLog& log) {
    video::CampaignMovieHooks h{};
    h.context = &log;
    h.mode = [](void* p, oa::kingdoms::oa_ref32 mission) {
        auto& state = *static_cast<SideLog*>(p);
        const auto& call = state.next(side_calls_play);
        OA_CHECK(call.arguments[0].offset == 1);
        OA_CHECK(mission == 0x2222u && state.game.match_phase == 0);
        return 1;
    };
    h.side = [](void*, oa::kingdoms::oa_ref32 mission) -> uint8_t {
        OA_CHECK(mission == 0x2222u);
        return 1;
    };
    h.play = [](void* p, const char* path) {
        auto& state = *static_cast<SideLog*>(p);
        OA_CHECK(state.path.empty() && state.game.match_phase == 0);
        state.path = path;
        return 1;
    };
    h.slot = [](void* p, oa::kingdoms::oa_ref32 mission, int32_t index) -> const char* {
        auto& state = *static_cast<SideLog*>(p);
        OA_CHECK(mission == 0x2222u && index == 7);
        OA_CHECK(state.path == "Movies\\Aramon.bik");
        ++state.lookups;
        return nullptr;
    };
    return h;
}

void check_side_movie() {
    for (const auto& sample : side_cases) {
        video::SideMovieButton button{};
        button.mission_number = sample.button_number;
        OA_CHECK(
            reinterpret_cast<const unsigned char*>(&button.mission_number) ==
            reinterpret_cast<const unsigned char*>(&button) + 0x99
        );
        const auto before = button;
        oa::kingdoms::KingdomsGame game{};
        game.mission = sample.game_mission;
        std::memcpy(game.sides[1].name, "Aramon", 7);
        auto expected = game;
        expected.match_phase = 1;
        for (uint32_t i = 0; i < sample.change_count; ++i) {
            const auto& change = side_changes[sample.first_change + i];
            OA_CHECK(change.buffer == side_game);
            reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
        }
        SideLog log{game, sample};
        const auto campaign = campaign_services(log);
        const video::SideMovieHooks hooks{&log, select_mission, mission_number, &campaign};
        video::video_start_side_movie(game, button, sample.advance, hooks);
        OA_CHECK(log.count == sample.call_count);
        OA_CHECK(log.lookups == 1 && log.path == "Movies\\Aramon.bik");
        OA_CHECK(std::memcmp(&button, &before, sizeof button) == 0);
        OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    }
}

void select_noop(void*, oa::kingdoms::oa_ref32, int32_t) {
}

int32_t number_noop(void*, oa::kingdoms::oa_ref32) {
    return 0;
}

void open_unset() {
    video::MenuClipButton button{};
    video::MenuClipHooks hooks{};
    video::video_open_bink_slots(button, "Movies\\gui\\girl", hooks);
}

void services_unset() {
    video::MenuClipButton button{};
    std::array<video::MovieStorage, 8> storage{};
    video::video_open_bink_slots(button, "Movies\\gui\\girl", {&storage, nullptr});
}

void select_unset() {
    oa::kingdoms::KingdomsGame game{};
    video::SideMovieHooks hooks{};
    video::video_start_side_movie(game, {}, 0u, hooks);
}

void number_unset() {
    oa::kingdoms::KingdomsGame game{};
    video::SideMovieHooks hooks{};
    hooks.select_mission = select_noop;
    video::video_start_side_movie(game, {}, 0u, hooks);
}

void play_unset() {
    oa::kingdoms::KingdomsGame game{};
    video::SideMovieHooks hooks{};
    hooks.select_mission = select_noop;
    hooks.mission_number = number_noop;
    video::video_start_side_movie(game, {}, 1u, hooks);
}
} // namespace

int main() {
    check_menu_clips();
    check_side_movie();
    oa::test::expect_abort_with("not implemented: open_clip", open_unset);
    oa::test::expect_abort_with("not implemented: open_clip", services_unset);
    oa::test::expect_abort_with("not implemented: select_mission", select_unset);
    oa::test::expect_abort_with("not implemented: mission_number", number_unset);
    oa::test::expect_abort_with("not implemented: play_named_movie", play_unset);
    return oa::test::check_exit_status();
}
