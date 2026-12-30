// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/textures.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace {

namespace model = oa::kingdoms::present::model;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/model/tests/cases/textures_test.txt"};

enum TexturesBuffer : int8_t { textures_game, textures_links, textures_input };

struct TexturesCase {
    uint32_t game_old_count{};
    uint32_t game_old_list{};
    uint32_t game_play_count{};
    uint32_t game_play_list{};
    uint8_t game_percent{};
    uint32_t input_first{};
    uint32_t input_next{};
    uint32_t input_count{};
    uint32_t input_failed{};
    oa::test::Ref game_ref{};
    /// Index into textures_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into textures_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TexturesCalled : uint8_t { textures_calls_count, textures_calls_allocate, textures_calls_first, textures_calls_next, textures_calls_close, textures_calls_load };
using TexturesCall = oa::test::Call<TexturesCalled, 2>;

inline const auto& textures_cases = reference_file.cases<TexturesCase, 9>("textures");
inline const auto& textures_changes = reference_file.changes<227>("textures");
inline const auto& textures_calls = reference_file.calls<TexturesCalled, 2, 77>("textures");

// clang-format on

struct TextureWalk {
    const TexturesCase& row;
    const KingdomsGame& game;
    std::span<const TexturesCall> calls;
    uint32_t position{};

    TexturesCall take(TexturesCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    static int32_t count(void* context, std::string_view pattern) {
        auto& walk = *static_cast<TextureWalk*>(context);
        OA_CHECK(pattern == "textures\\*.GAF");
        const auto call = walk.take(textures_calls_count);
        OA_CHECK(call.arguments[1].offset == 0);
        OA_CHECK(call.result.offset == walk.row.input_count);
        return static_cast<int32_t>(call.result.offset);
    }

    static std::vector<oa::FoundEntry> find(void* context, std::string_view pattern) {
        auto& walk = *static_cast<TextureWalk*>(context);
        OA_CHECK(pattern == "textures\\*.GAF");
        const auto allocation = walk.take(textures_calls_allocate);
        OA_CHECK(allocation.arguments[1].offset == 4 * walk.row.input_count);
        OA_CHECK(allocation.result.buffer == textures_links);
        const auto call = walk.take(textures_calls_first);
        OA_CHECK((call.result.offset == UINT32_MAX) == (walk.row.input_failed != 0));
        if (walk.row.input_failed)
            return {};
        constexpr const char* names[] = {"logos.GAF", "LOGOS.gaf", "trees.gaf", "logos2.GAF"};
        std::vector<oa::FoundEntry> entries(walk.row.input_count);
        for (uint32_t i = 0; i < walk.row.input_count; ++i)
            entries[i].name = names[i == 0 ? walk.row.input_first : walk.row.input_next];
        return entries;
    }

    void advance() {
        const auto step = take(textures_calls_next);
        ++position;
        OA_CHECK(step.arguments[0].offset == 11);
        OA_CHECK(step.result.offset == (position == row.input_count ? UINT32_MAX : 0));
    }

    static oa_ref32 load(void* context, std::string_view path) {
        auto& walk = *static_cast<TextureWalk*>(context);
        while (!walk.calls.empty() && walk.calls.front().called == textures_calls_next)
            walk.advance();
        if (walk.row.input_count == 8 && walk.row.input_first == 0 && walk.row.input_next == 3 &&
            walk.position == 4)
            OA_CHECK(walk.game.texture_percent == 42);
        const auto step = walk.take(textures_calls_load);
        const auto index = walk.position == 0 ? walk.row.input_first : walk.row.input_next;
        OA_CHECK(index == 2 || index == 3);
        OA_CHECK(path == (index == 2 ? "textures\\trees.GAF" : "textures\\logos2.GAF"));
        return static_cast<oa_ref32>(step.result.offset);
    }

    void finish() {
        if (!row.input_failed) {
            while (!calls.empty() && calls.front().called == textures_calls_next)
                advance();
            OA_CHECK(position == row.input_count);
            const auto close = take(textures_calls_close);
            OA_CHECK(close.arguments[0].offset == 11);
        }
        OA_CHECK(calls.empty());
    }
};

void check_textures() {
    for (const auto& c : textures_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->texture_count = static_cast<int32_t>(c.game_old_count);
        game->texture_list = c.game_old_list;
        game->anim_play_count = static_cast<int32_t>(c.game_play_count);
        game->anim_play_list = c.game_play_list;
        game->texture_percent = c.game_percent;
        auto expected = std::make_unique<KingdomsGame>(*game);
        std::array<oa_ref32, 8> table{};
        table.fill(0xeeeeeeeeu);
        auto* game_bytes = reinterpret_cast<uint8_t*>(expected.get());
        auto* table_bytes = reinterpret_cast<uint8_t*>(table.data());
        for (const auto& change :
             std::span{textures_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == textures_game)
                game_bytes[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == textures_links && change.offset < c.input_count * 4);
                table_bytes[change.offset] = change.value;
            }
        }

        TextureWalk walk{c, *game, std::span{textures_calls}.subspan(c.first_call, c.call_count)};
        std::vector<oa_ref32> links(c.input_count, 0xeeeeeeeeu);
        // The table occupies the first slot of the match.
        OA_CHECK(expected->texture_list != 0);
        expected->texture_list = 1;
        model::render_load_logo_textures(
            *game, links, 1, {&walk, TextureWalk::count, TextureWalk::find, TextureWalk::load}
        );
        walk.finish();
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
        OA_CHECK(links.size() == c.input_count);
        if (!links.empty())
            OA_CHECK(std::memcmp(links.data(), table.data(), links.size() * sizeof(oa_ref32)) == 0);
    }
}

void installed_textures() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("unit textures"));
    store.discover(oa::kingdoms_discovery_plan());
    auto game = std::make_unique<KingdomsGame>();
    model::TextureFiles files;
    model::render_load_logo_textures(*game, files, store);
    OA_CHECK(game->texture_list == 1);
    OA_CHECK(game->texture_percent == 100);
    OA_CHECK(!files.archives.empty());
    OA_CHECK(files.links.size() == store.find("textures\\*.GAF").size());
    uint32_t opened = 0;
    for (const auto link : files.links) {
        if (!link)
            continue;
        ++opened;
        OA_CHECK(link == opened);
    }
    OA_CHECK(opened == files.archives.size());
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_textures();
    else
        check_textures();
    return oa::test::check_exit_status();
}
