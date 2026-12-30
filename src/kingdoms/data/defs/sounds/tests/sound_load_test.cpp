// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mounted sound classes and the sample registry during a muted start.
#include "oa/kingdoms/data/defs_sounds.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace sounds = oa::kingdoms::data::defs_sounds;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/data/defs/sounds/tests/cases/sound_load_test.txt"};

enum SoundLoadBuffer : int8_t { sound_load_game, sound_load_list, sound_load_rows, sound_load_pools, sound_load_ids, sound_load_weights, sound_load_key, sound_load_value, sound_load_knobs };

struct SoundLoadCase {
    uint32_t game_count{};
    uint32_t game_handle{};
    uint8_t game_key{};
    uint32_t list_slots[3]{};
    uint8_t knobs_prioritized{};
    uint8_t knobs_defer{};
    uint8_t knobs_choices{};
    uint8_t knobs_files{};
    oa::test::Ref game_ref{};
    uint8_t disabled{};
    uint32_t count{};
    oa::test::Ref classes{};
    bool disabled_written{};
    uint8_t disabled_after{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into sound_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sound_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SoundLoadCalled : uint8_t { sound_load_calls_scan, sound_load_calls_join, sound_load_calls_path, sound_load_calls_init, sound_load_calls_read, sound_load_calls_class_at, sound_load_calls_prioritized, sound_load_calls_grow, sound_load_calls_name, sound_load_calls_copy, sound_load_calls_child_count, sound_load_calls_claim, sound_load_calls_child_at, sound_load_calls_choices, sound_load_calls_alloc, sound_load_calls_key, sound_load_calls_value, sound_load_calls_defer, sound_load_calls_leave, sound_load_calls_close, sound_load_calls_release, sound_load_calls_drop, sound_load_calls_free };

inline const auto& sound_load_cases = reference_file.cases<SoundLoadCase, 11>("sound_load");
inline const auto& sound_load_changes = reference_file.changes<281>("sound_load");
inline const auto& sound_load_calls = reference_file.calls<SoundLoadCalled, 5, 353>("sound_load");

// clang-format on

// Decode the reference's three separately allocated arrays. Pointer values
// describe presence only. The engine owns names and choices directly.
struct ClassRow {
    uint32_t name{};
    int32_t children{};
    uint32_t pools{};
};

struct PoolRow {
    int32_t count{};
    float total{};
    uint32_t name{};
    uint32_t weights{};
    uint32_t choices{};
};

struct Choice {
    uint32_t deferred{};
    uint32_t id{};
};

struct IdArray {
    int32_t count{};
    Choice slots[4]{};
};

static_assert(sizeof(ClassRow) == 12 && sizeof(PoolRow) == 20 && sizeof(IdArray) == 36);

void add(oa::MutatorLayerSpec& layer, std::string path, const std::string& text) {
    auto& file = layer.entries.emplace_back();
    file.path = std::move(path);
    file.owner = "sounds";
    file.kind = oa::MutatorSourceKind::contents;
    file.contents = std::make_shared<const std::vector<uint8_t>>(text.begin(), text.end());
}

void compare(const SoundLoadCase& c) {
    oa::AssetStore store("empty-sound-directory");
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    add(layer, "gamedata/soundclasses/ignored.txt", "[skip]{}");
    add(layer, "gamedata/soundclasses/nested/ignored.tdf", "[skip]{}");
    std::vector<std::string> accepted;
    unsigned index = 0;
    for (const auto& call : std::span{sound_load_calls}.subspan(c.first_call, c.call_count)) {
        if (call.called != sound_load_calls_read)
            continue;
        OA_CHECK(call.result.offset == c.list_slots[index]);
        const auto number = std::to_string(index++);
        std::string text;
        if (call.result.offset) {
            accepted.push_back("Class" + number);
            text = "[" + accepted.back() + "]{prioritized=" + std::to_string(c.knobs_prioritized) +
                   ";[play]{";
            for (unsigned j = 0; j < c.knobs_choices; ++j)
                text += c.knobs_prioritized ? "Beep=0.625;" : "k" + std::to_string(j) + "=Beep;";
            text += "}}";
        }
        add(layer, "gamedata/soundclasses/" + number + ".tdf", text);
    }
    OA_CHECK(index == c.knobs_files);
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));

    oa::kingdoms::KingdomsGame game{};
    game.sound_count = static_cast<int32_t>(c.game_count);
    game.sound_handle[0] = c.game_handle;
    game.sound_key[0][0] = static_cast<char>(c.game_key);
    auto expected = game;
    ClassRow rows[4]{};
    PoolRow pools[4]{};
    IdArray ids[3]{};
    float weights[3][4]{};
    for (const auto& change :
         std::span{sound_load_changes}.subspan(c.first_change, c.change_count)) {
        void* out = nullptr;
        switch (change.buffer) {
        case sound_load_game:
            out = &expected;
            break;
        case sound_load_rows:
            out = rows;
            break;
        case sound_load_pools:
            out = pools;
            break;
        case sound_load_ids:
            out = ids;
            break;
        case sound_load_weights:
            out = weights;
            break;
        default:
            OA_CHECK(false);
            continue;
        }
        static_cast<uint8_t*>(out)[change.offset] = change.value;
    }
    sounds::SoundClassTable table;
    sounds::load_sound_classes(
        store,
        table,
        {.game = game, .defer_sounds = c.knobs_defer != 0, .disabled = c.disabled != 0}
    );
    OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    OA_CHECK(table.count == static_cast<int32_t>(c.count_after));
    OA_CHECK(table.count == static_cast<int32_t>(accepted.size()));
    for (int32_t i = 0; i < table.count && i < static_cast<int32_t>(accepted.size()); ++i) {
        const auto& row = table.classes[i];
        OA_CHECK(accepted[static_cast<std::size_t>(i)] == row.name);
        OA_CHECK(row.pool_count == rows[i].children);
        if (!row.pool_count)
            continue;
        const auto& pool = row.pools[0];
        OA_CHECK(std::strcmp(pool.name, "play") == 0);
        OA_CHECK(pool.count == pools[i].count);
        OA_CHECK(pool.count == ids[i].count);
        OA_CHECK(pool.weight_total == pools[i].total);
        for (int32_t j = 0; j < pool.count && j < ids[i].count; ++j) {
            const auto& choice = pool.choices[j];
            OA_CHECK(choice.weight == weights[i][j]);
            OA_CHECK(choice.sound_id == ids[i].slots[j].id);
            OA_CHECK((choice.deferred_name != nullptr) == (ids[i].slots[j].deferred != 0));
            if (choice.deferred_name)
                OA_CHECK(std::strcmp(choice.deferred_name, "Beep") == 0);
        }
    }
    sounds::reset(&table);
}

} // namespace

int main() {
    for (const auto& sample : sound_load_cases)
        compare(sample);
    return oa::test::check_exit_status();
}
