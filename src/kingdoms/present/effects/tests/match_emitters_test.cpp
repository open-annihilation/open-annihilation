// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match particle rings, vertex ranges and picture choices for the three flame sizes.
#include "oa/kingdoms/present/effects/match_emitters.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/present/effects/flames_and_spray.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace fx = oa::kingdoms::present::effects;
namespace defs = oa::kingdoms::data::defs_effects;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsGame;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/effects/tests/cases/match_emitters_test.txt"};

enum MatchEmittersBuffer : int8_t { match_emitters_splash, match_emitters_smoke, match_emitters_splash_nodes, match_emitters_smoke_nodes, match_emitters_vertices, match_emitters_slots };

struct MatchEmittersCase {
    uint32_t initial{};
    uint32_t splash_operations{};
    uint32_t splash_allocator{};
    uint32_t splash_head{};
    uint32_t splash_count{};
    uint32_t splash_capacity{};
    uint8_t splash_tag{};
    uint32_t splash_begin{};
    uint32_t splash_end{};
    uint32_t splash_limit{};
    uint32_t smoke_operations{};
    uint32_t smoke_allocator{};
    uint32_t smoke_head{};
    uint32_t smoke_count{};
    uint32_t smoke_capacity{};
    oa::test::Ref splash_nodes_next{};
    oa::test::Ref splash_nodes_previous{};
    uint32_t splash_nodes_words[2]{};
    oa::test::Ref smoke_nodes_next{};
    oa::test::Ref smoke_nodes_previous{};
    uint32_t smoke_nodes_words[2]{};
    uint32_t slots_tokens[5]{};
    uint32_t splash_free{};
    uint32_t smoke_free{};
    uint32_t splash_link{};
    uint32_t smoke_link{};
    bool splash_free_written{};
    uint32_t splash_free_after{};
    bool smoke_free_written{};
    uint32_t smoke_free_after{};
    bool splash_link_written{};
    uint32_t splash_link_after{};
    bool smoke_link_written{};
    uint32_t smoke_link_after{};
    /// Index into match_emitters_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into match_emitters_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MatchEmittersCalled : uint8_t { match_emitters_calls_allocate, match_emitters_calls_pool, match_emitters_calls_release, match_emitters_calls_flames };

inline const auto& match_emitters_cases = reference_file.cases<MatchEmittersCase, 7>("match_emitters");
inline const auto& match_emitters_changes = reference_file.changes<2815>("match_emitters");
inline const auto& match_emitters_calls = reference_file.calls<MatchEmittersCalled, 2, 35>("match_emitters");

enum FlameLoadBuffer : int8_t { flame_load_game, flame_load_list, flame_load_sections, flame_load_input, flame_load_small, flame_load_medium, flame_load_large };

struct FlameLoadCase {
    uint32_t game_palette{};
    uint8_t input_files{};
    uint8_t input_sizes[3]{};
    uint8_t input_kinds[8]{};
    uint8_t input_pictures[8]{};
    oa::test::Ref game_ref{};
    int32_t small_count{};
    oa::test::Ref small_link{};
    int32_t medium_count{};
    oa::test::Ref medium_link{};
    int32_t large_count{};
    oa::test::Ref large_link{};
    bool small_count_written{};
    int32_t small_count_after{};
    bool medium_count_written{};
    int32_t medium_count_after{};
    bool large_count_written{};
    int32_t large_count_after{};
    /// Index into flame_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flame_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlameLoadCalled : uint8_t { flame_load_calls_scan, flame_load_calls_join, flame_load_calls_path, flame_load_calls_init, flame_load_calls_read, flame_load_calls_report, flame_load_calls_error, flame_load_calls_class_at, flame_load_calls_grow, flame_load_calls_name, flame_load_calls_get, flame_load_calls_archive, flame_load_calls_find, flame_load_calls_root, flame_load_calls_close, flame_load_calls_release, flame_load_calls_drop, flame_load_calls_free };

inline const auto& flame_load_cases = reference_file.cases<FlameLoadCase, 9>("flame_load");
inline const auto& flame_load_changes = reference_file.changes<15>("flame_load");
inline const auto& flame_load_calls = reference_file.calls<FlameLoadCalled, 5, 257>("flame_load");

// clang-format on

struct Records {
    fx::SplashEmitter splash{};
    fx::ParticleChain smoke{};
    std::array<fx::ParticleNode<fx::SplashParticle>, 2049> spots{};
    std::array<fx::ParticleNode<fx::SmokePuff>, 301> puffs{};
};

template <class Nodes>
oa_ref32 slot(const Nodes& nodes, uint32_t base, uint32_t value) {
    if (!value)
        return 0;
    const uint32_t distance = value - base;
    OA_CHECK(distance % sizeof(nodes[0]) == 0);
    OA_CHECK(distance / sizeof(nodes[0]) < nodes.size());
    return static_cast<oa_ref32>(distance / sizeof(nodes[0]) + 1);
}

template <class Nodes>
void resolve(Nodes& nodes, uint32_t base) {
    for (auto& node : nodes) {
        node.next = slot(nodes, base, node.next);
        node.previous = slot(nodes, base, node.previous);
    }
}

void add(oa::MutatorLayerSpec& layer, std::string path, std::vector<uint8_t> bytes) {
    auto& file = layer.entries.emplace_back();
    file.path = std::move(path);
    file.owner = "damage flames";
    file.kind = oa::MutatorSourceKind::contents;
    file.contents = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
}

// One indexed frame for each of three named sequences.
std::vector<uint8_t> fire_file() {
    using oa::base::bytes::store_le16;
    using oa::base::bytes::store_le32;
    std::vector<uint8_t> bytes(264);
    store_le32(bytes.data(), 0x00010100);
    store_le32(bytes.data() + 4, 3);
    for (uint32_t i = 0; i < 3; ++i) {
        const uint32_t start = 24 + 80 * i;
        store_le32(bytes.data() + 12 + 4 * i, start);
        auto* row = bytes.data() + start;
        store_le16(row, 1);
        row[8] = static_cast<uint8_t>('A' + i);
        store_le32(row + 40, start + 48);
        store_le32(row + 44, 1);
        store_le16(row + 48, 1);
        store_le16(row + 50, 1);
        store_le32(row + 64, start + 72);
        row[72] = 21;
    }
    return bytes;
}

void mount(oa::AssetStore& store, const FlameLoadCase& c) {
    constexpr const char* names[]{"smallflame", "mediumflame", "largeflame", "SmallFlame", "other"};
    constexpr const char* pictures[]{"absent", "A", "B", "C"};
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    add(layer, "anims/fire.gaf", fire_file());
    const std::string extra = "[smallflame]{gaf=fire;anim=A;}";
    add(layer, "gamedata/damageflames/nested/extra.tdf", {extra.begin(), extra.end()});
    add(layer, "gamedata/damageflames/extra.txt", {extra.begin(), extra.end()});
    unsigned index = 0;
    for (unsigned i = 0; i < c.input_files; ++i) {
        std::string text;
        if (c.input_sizes[i] != 255) {
            text = " ";
            for (unsigned j = 0; j < c.input_sizes[i]; ++j, ++index) {
                text += '[';
                text += names[c.input_kinds[index]];
                text += "]{gaf=fire;anim=";
                text += pictures[c.input_pictures[index]];
                text += ";}";
            }
        }
        add(layer,
            "gamedata/damageflames/" + std::to_string(i) + ".tdf",
            {text.begin(), text.end()});
    }
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
}

void compare_flames(
    const FlameLoadCase& c, const defs::FlameTable& table, defs::AnimationCache& cache
) {
    oa::kingdoms::KingdomsDamageFlame expected[3][8]{};
    for (const auto& change :
         std::span{flame_load_changes}.subspan(c.first_change, c.change_count)) {
        const int group = change.buffer - flame_load_small;
        OA_CHECK(group >= 0 && group < 3 && change.offset < sizeof(expected[0]));
        if (group >= 0 && group < 3 && change.offset < sizeof(expected[0]))
            reinterpret_cast<uint8_t*>(expected[group])[change.offset] = change.value;
    }
    const auto calls = std::span{flame_load_calls}.subspan(c.first_call, c.call_count);
    unsigned grown[3]{};
    for (const auto& call : calls) {
        if (call.called == flame_load_calls_archive)
            OA_CHECK(call.arguments[1].offset == c.game_palette);
        if (call.called == flame_load_calls_grow) {
            const auto group = call.result.buffer - flame_load_small;
            OA_CHECK(group >= 0 && group < 3);
            if (group >= 0 && group < 3) {
                ++grown[group];
                OA_CHECK(call.arguments[2].offset == 4 * grown[group]);
            }
        }
    }
    const oa::kingdoms::KingdomsDamageFlamePool pools[]{table.small, table.medium, table.large};
    const int32_t sizes[]{c.small_count_after, c.medium_count_after, c.large_count_after};
    unsigned start = 1;
    for (unsigned i = 0; i < 3; ++i) {
        OA_CHECK(pools[i].count == sizes[i]);
        OA_CHECK(grown[i] == static_cast<unsigned>(sizes[i]));
        OA_CHECK(pools[i].entries == (sizes[i] ? start : 0u));
        for (int32_t j = 0; j < sizes[i]; ++j, ++start) {
            OA_CHECK(table.sequences != nullptr);
            if (!table.sequences || pools[i].count != sizes[i])
                return;
            const auto reference = table.sequences[start - 1].sequence;
            OA_CHECK(reference == expected[i][j].sequence);
            const auto* sequence = cache.sequence(reference);
            OA_CHECK(
                sequence && sequence->frames.size() == 1 &&
                sequence->frames[0].palette_handle == c.game_palette
            );
        }
    }
    OA_CHECK((table.sequences != nullptr) == (start > 1));
}

void compare(const MatchEmittersCase& c, const oa::AssetStore& store, const FlameLoadCase& flames) {
    const auto calls = std::span{match_emitters_calls}.subspan(c.first_call, c.call_count);
    OA_CHECK(calls.back().called == match_emitters_calls_flames);
    bool splash = false, smoke = false;
    auto actual = std::make_unique<Records>();
    auto vertices = std::make_unique<std::array<oa::kingdoms::sim::map::TerrainVertex, 2048>>();
    for (const auto& call : calls) {
        if (call.called == match_emitters_calls_pool)
            OA_CHECK(call.arguments[1].offset == 8192);
        if (call.called == match_emitters_calls_release)
            OA_CHECK(call.arguments[0].offset == 0);
        if (call.called != match_emitters_calls_allocate)
            continue;
        if (call.result.buffer == match_emitters_splash) {
            OA_CHECK(call.arguments[0].offset == static_cast<int64_t>(sizeof(actual->splash)));
            splash = true;
        } else if (call.result.buffer == match_emitters_smoke) {
            OA_CHECK(call.arguments[0].offset == static_cast<int64_t>(sizeof(actual->smoke)));
            smoke = true;
        } else if (call.result.buffer == match_emitters_vertices) {
            OA_CHECK(call.arguments[0].offset == static_cast<int64_t>(sizeof(*vertices)));
        } else {
            OA_CHECK(call.result.offset == 0 && call.result.buffer == -1);
        }
    }
    actual->splash = {
        {c.splash_operations, c.splash_allocator, c.splash_head, c.splash_count, c.splash_capacity},
        c.splash_tag,
        {165, 165, 165},
        c.splash_begin,
        c.splash_end,
        c.splash_limit
    };
    actual->smoke = {
        c.smoke_operations, c.smoke_allocator, c.smoke_head, c.smoke_count, c.smoke_capacity
    };
    actual->spots[0].next = c.splash_nodes_words[0];
    actual->spots[0].previous = c.splash_nodes_words[1];
    actual->puffs[0].next = c.smoke_nodes_words[0];
    actual->puffs[0].previous = c.smoke_nodes_words[1];
    auto expected = std::make_unique<Records>(*actual);
    for (const auto& change :
         std::span{match_emitters_changes}.subspan(c.first_change, c.change_count)) {
        void* bytes{};
        switch (change.buffer) {
        case match_emitters_splash:
            bytes = &expected->splash;
            break;
        case match_emitters_smoke:
            bytes = &expected->smoke;
            break;
        case match_emitters_splash_nodes:
            bytes = expected->spots.data();
            break;
        case match_emitters_smoke_nodes:
            bytes = expected->puffs.data();
            break;
        default:
            OA_CHECK(false);
            continue;
        }
        static_cast<uint8_t*>(bytes)[change.offset] = change.value;
    }
    const auto spots = c.slots_tokens[match_emitters_splash_nodes];
    const auto puffs = c.slots_tokens[match_emitters_smoke_nodes];
    actual->spots[0].next = slot(actual->spots, spots, c.splash_nodes_words[0]);
    actual->puffs[0].next = slot(actual->puffs, puffs, c.smoke_nodes_words[0]);
    fx::MatchEmitters records{
        splash ? &actual->splash : nullptr,
        smoke ? &actual->smoke : nullptr,
        {actual->spots, slot(actual->spots, spots, c.splash_free), c.splash_free ? 227u : 0u},
        {actual->puffs, slot(actual->puffs, puffs, c.smoke_free), c.smoke_free ? 204u : 0u},
        *vertices
    };
    fx::SprayState state{c.smoke_link, c.splash_link, {}};
    auto game = std::make_unique<KingdomsGame>();
    game->fx_pcx = flames.game_palette;
    defs::AnimationCache cache;
    fx::create_smoke_and_spray_emitters(state, records, *game, store, cache, c.initial);
    OA_CHECK(c.splash_link_written && c.smoke_link_written);
    OA_CHECK(c.splash_link_after == (splash ? c.slots_tokens[match_emitters_splash] : 0));
    OA_CHECK(c.smoke_link_after == (smoke ? c.slots_tokens[match_emitters_smoke] : 0));
    OA_CHECK(state.splash == (c.splash_link_after ? 1u : 0u));
    OA_CHECK(state.smoke == (c.smoke_link_after ? 2u : 0u));
    OA_CHECK(
        records.spots.free_head ==
        slot(actual->spots, spots, c.splash_free_written ? c.splash_free_after : c.splash_free)
    );
    OA_CHECK(
        records.puffs.free_head ==
        slot(actual->puffs, puffs, c.smoke_free_written ? c.smoke_free_after : c.smoke_free)
    );
    OA_CHECK(records.spots.used == (splash ? 227u : 0u));
    OA_CHECK(records.puffs.used == (smoke ? 204u : 0u));
    resolve(expected->spots, spots);
    resolve(expected->puffs, puffs);
    if (splash) {
        auto& emitter = expected->splash;
        OA_CHECK(emitter.list.calls != 0);
        emitter.list.calls = 2;
        emitter.list.sentinel = slot(expected->spots, spots, emitter.list.sentinel);
        const auto base = c.slots_tokens[match_emitters_vertices];
        OA_CHECK(emitter.vertex_begin == base);
        emitter.vertex_begin -= base - 1;
        emitter.vertex_end -= base - 1;
        emitter.vertex_limit -= base - 1;
    }
    if (smoke) {
        OA_CHECK(expected->smoke.calls != 0);
        expected->smoke.calls = 1;
        expected->smoke.sentinel = slot(expected->puffs, puffs, expected->smoke.sentinel);
    }
    OA_CHECK(std::memcmp(expected.get(), actual.get(), sizeof(Records)) == 0);
    if (splash && !c.splash_free) {
        // Fill every block including the short last block. The next impact
        // must reuse the oldest slot without overwriting the sentinel.
        auto& list = actual->splash.list;
        fx::render_drop_oldest_particles(list, records.spots, list.cap, {}, 1);
        OA_CHECK(records.spots.used == actual->spots.size());
        OA_CHECK(!records.spots.free_head);
        const auto& head = actual->spots[list.sentinel - 1];
        const auto oldest = head.next;
        fx::render_drop_oldest_particles(list, records.spots, 1, {}, 2);
        OA_CHECK(list.count == list.cap);
        OA_CHECK(head.previous == oldest && head.next != oldest);
        auto slot_id = head.next;
        auto previous = list.sentinel;
        for (uint32_t i = 0; i < list.cap; ++i) {
            OA_CHECK(slot_id && slot_id <= actual->spots.size() && slot_id != list.sentinel);
            if (!slot_id || slot_id > actual->spots.size() || slot_id == list.sentinel)
                break;
            const auto& item = actual->spots[slot_id - 1];
            OA_CHECK(item.previous == previous);
            OA_CHECK(item.particle.colour == (i + 1 == list.cap ? 2u : 1u));
            previous = slot_id;
            slot_id = item.next;
        }
        OA_CHECK(previous == oldest && slot_id == list.sentinel);
    }
    compare_flames(flames, state.flames, cache);
    defs::reset(&state.flames);
    OA_CHECK(!state.flames.sequences && state.flames.small.count == 0);
}

void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("damage flames"));
    store.discover(oa::kingdoms_discovery_plan());
    defs::AnimationCache cache;
    defs::FlameTable table{};
    defs::tdf_load_damage_flames(store, cache, 17, table);
    const oa::kingdoms::KingdomsDamageFlamePool pools[]{table.small, table.medium, table.large};
    constexpr const char* names[]{"flame small", "flame medium", "flame large"};
    for (unsigned i = 0; i < 3; ++i) {
        OA_CHECK(pools[i].count == 1 && pools[i].entries == i + 1);
        if (!table.sequences || pools[i].count != 1)
            break;
        const auto* sequence = cache.sequence(table.sequences[i].sequence);
        OA_CHECK(
            sequence && oa::formats::tdf::compare_nocase(sequence->name.c_str(), names[i]) == 0
        );
        OA_CHECK(sequence && !sequence->frames.empty() && sequence->frames[0].palette_handle == 17);
    }
    defs::reset(&table);
}

// clang-format off
enum SmokeTickBuffer : int8_t { smoke_tick_game, smoke_tick_chain, smoke_tick_methods, smoke_tick_nodes };

struct SmokeTickCase {
    const char* name{};
    int32_t game_windx{};
    int32_t game_windz{};
    int32_t game_gravity{};
    oa::test::Ref chain_ops{};
    oa::test::Ref chain_head{};
    uint32_t chain_count{};
    uint32_t methods_step{};
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_last{};
    oa::test::Ref nodes_next1{};
    oa::test::Ref nodes_prev1{};
    int32_t nodes_x1{};
    int32_t nodes_y1{};
    int32_t nodes_z1{};
    int32_t nodes_period1{};
    int32_t nodes_limit1{};
    int32_t nodes_remaining1{};
    int32_t nodes_frame1{};
    oa::test::Ref nodes_next2{};
    oa::test::Ref nodes_prev2{};
    int32_t nodes_x2{};
    int32_t nodes_y2{};
    int32_t nodes_z2{};
    int32_t nodes_period2{};
    int32_t nodes_limit2{};
    int32_t nodes_remaining2{};
    int32_t nodes_frame2{};
    oa::test::Ref world{};
    oa::test::Ref current{};
    oa::test::Ref free{};
    uint8_t result{};
    /// Index into smoke_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into smoke_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SmokeTickCalled : uint8_t { smoke_tick_calls_random };

inline const auto& smoke_tick_cases = reference_file.cases<SmokeTickCase, 9>("smoke_tick");
inline const auto& smoke_tick_changes = reference_file.changes<149>("smoke_tick");
inline const auto& smoke_tick_calls = reference_file.calls<SmokeTickCalled, 1, 8>("smoke_tick");

// clang-format on

void check_smoke_tick(const SmokeTickCase& row) {
    auto game = std::make_unique<KingdomsGame>();
    game->wind_x = row.game_windx;
    game->wind_y = row.game_windz;
    game->gravity = row.game_gravity;
    using Node = fx::ParticleNode<fx::SmokePuff>;
    std::array<Node, 4> nodes{};
    auto slot = [](oa::test::Ref ref) -> oa_ref32 {
        return static_cast<oa_ref32>(ref.offset) / sizeof(Node) + 1u;
    };
    nodes[0].next = slot(row.nodes_first);
    nodes[0].previous = slot(row.nodes_last);
    nodes[1].next = slot(row.nodes_next1);
    nodes[1].previous = slot(row.nodes_prev1);
    nodes[2].next = slot(row.nodes_next2);
    nodes[2].previous = slot(row.nodes_prev2);
    nodes[1].particle = {
        0,
        {row.nodes_x1, row.nodes_y1, row.nodes_z1},
        row.nodes_period1,
        row.nodes_limit1,
        row.nodes_remaining1,
        row.nodes_frame1,
        0
    };
    nodes[2].particle = {
        0,
        {row.nodes_x2, row.nodes_y2, row.nodes_z2},
        row.nodes_period2,
        row.nodes_limit2,
        row.nodes_remaining2,
        row.nodes_frame2,
        0
    };
    fx::ParticleChain chain{};
    chain.count = row.chain_count;
    chain.sentinel = slot(row.chain_head);
    fx::MatchEmitters state{};
    state.smoke = &chain;
    state.puffs = {nodes, slot(row.free), 4};
    auto offsets = [](auto items) {
        for (size_t i = 0; i < 3; ++i) {
            items[i].next = static_cast<oa_ref32>((items[i].next - 1u) * sizeof(Node));
            items[i].previous = static_cast<oa_ref32>((items[i].previous - 1u) * sizeof(Node));
        }
        return items;
    };
    auto expected = offsets(nodes);
    auto final = chain;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = smoke_tick_changes[row.first_change + i];
        auto* data = change.buffer == smoke_tick_nodes ? reinterpret_cast<uint8_t*>(expected.data())
                                                       : reinterpret_cast<uint8_t*>(&final);
        data[change.offset] = change.value;
    }

    struct Draws {
        uint32_t index, end;
    } draws{row.first_call, row.first_call + row.call_count};

    const bool live =
        fx::render_cull_dead_effects(state, *game, &draws, [](void* context) -> int32_t {
            auto& source = *static_cast<Draws*>(context);
            OA_CHECK(source.index < source.end);
            if (source.index >= source.end)
                return 0;
            return static_cast<int32_t>(smoke_tick_calls[source.index++].result.offset);
        });
    OA_CHECK(live == bool(row.result));
    OA_CHECK(draws.index == draws.end);
    const auto result = offsets(nodes);
    OA_CHECK(!std::memcmp(result.data(), expected.data(), sizeof(expected)));
    OA_CHECK(!std::memcmp(&chain, &final, sizeof(final)));
    // Written free-list heads from globals_after in the same nine records.
    constexpr oa_ref32 free_slots[]{4, 4, 4, 4, 2, 3, 2, 3, 4};
    OA_CHECK(state.puffs.free_head == free_slots[&row - smoke_tick_cases]);
}
} // namespace

int main(int argc, char** argv) {
    for (const auto& row : smoke_tick_cases)
        check_smoke_tick(row);
    if (oa::test::game_data_requested(argc, argv)) {
        installed();
    } else {
        const auto& flames = flame_load_cases[5];
        oa::AssetStore shared("empty-flame-directory");
        mount(shared, flames);
        for (const auto& c : match_emitters_cases)
            compare(c, shared, flames);
        for (const auto& c : flame_load_cases) {
            oa::AssetStore store("empty-flame-directory");
            mount(store, c);
            defs::AnimationCache cache;
            defs::FlameTable table{};
            defs::tdf_load_damage_flames(store, cache, c.game_palette, table);
            compare_flames(c, table, cache);
            defs::reset(&table);
        }
    }
    return oa::test::check_exit_status();
}
