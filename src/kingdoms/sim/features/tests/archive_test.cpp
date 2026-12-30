// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved features and their definition order.
#include "oa/kingdoms/sim/features/archive.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;
using namespace oa::data::save_bank;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/features/tests/cases/archive_test.txt"
};

enum FeatureSaveBuffer : int8_t {
    feature_save_game,
    feature_save_file,
    feature_save_plots,
    feature_save_defs,
    feature_save_anim,
    feature_save_names
};

struct FeatureSaveCase {
    const char* name{};
    oa::test::Ref account{};
    oa::test::Ref game_animations{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    uint16_t plots_cell0[3]{};
    uint16_t plots_cell1[3]{};
    uint16_t plots_cell2[3]{};
    uint16_t plots_cell3[3]{};
    uint8_t defs_first[5]{};
    uint32_t defs_flags{};
    uint8_t defs_second[5]{};
    uint32_t defs_other{};
    uint32_t defs_burn{};
    uint32_t defs_die{};
    uint8_t defs_suffix[123]{};
    uint8_t defs_caption{};
    uint16_t anim_frame{};
    uint32_t anim_sequence{};
    uint16_t anim_damage{};
    uint8_t anim_wait{};
    uint8_t anim_allow{};
    int32_t anim_pos[3]{};
    uint16_t anim_angles[3]{};
    uint16_t anim_amount{};
    oa::test::Ref match{};
    /// Index into feature_save_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_save_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureSaveCalled : uint8_t {
    feature_save_calls_open,
    feature_save_calls_select,
    feature_save_calls_length,
    feature_save_calls_seek,
    feature_save_calls_reserve,
    feature_save_calls_release,
    feature_save_calls_write,
    feature_save_calls_count
};

inline const auto& feature_save_cases = reference_file.cases<FeatureSaveCase, 14>("feature_save");
inline const auto& feature_save_changes = reference_file.changes<233>("feature_save");
inline const auto& feature_save_calls =
    reference_file.calls<FeatureSaveCalled, 3, 216>("feature_save");

enum FeatureLoadBuffer : int8_t {
    feature_load_game,
    feature_load_file,
    feature_load_plots,
    feature_load_defs,
    feature_load_anim,
    feature_load_names
};

struct FeatureLoadCase {
    const char* name{};
    oa::test::Ref account{};
    oa::test::Ref game_animations{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    uint16_t plots_cell0[3]{};
    uint16_t plots_cell1[3]{};
    uint16_t plots_cell2[3]{};
    uint16_t plots_cell3[3]{};
    uint8_t defs_first[5]{};
    uint32_t defs_flags{};
    uint8_t defs_second[5]{};
    uint32_t defs_other{};
    uint32_t defs_burn{};
    uint32_t defs_die{};
    uint16_t anim_frame{};
    uint32_t anim_sequence{};
    uint16_t anim_damage{};
    uint8_t anim_wait{};
    uint8_t anim_allow{};
    int32_t anim_pos[3]{};
    uint16_t anim_angles[3]{};
    uint16_t anim_amount{};
    oa::test::Ref match{};
    /// Index into feature_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureLoadCalled : uint8_t {
    feature_load_calls_open,
    feature_load_calls_select,
    feature_load_calls_length,
    feature_load_calls_seek,
    feature_load_calls_reserve,
    feature_load_calls_release,
    feature_load_calls_catalog,
    feature_load_calls_link,
    feature_load_calls_close,
    feature_load_calls_count,
    feature_load_calls_read,
    feature_load_calls_place,
    feature_load_calls_burn,
    feature_load_calls_apply,
    feature_load_calls_ensure
};

using FeatureLoadCall = oa::test::Call<FeatureLoadCalled, 5>;

inline const auto& feature_load_cases = reference_file.cases<FeatureLoadCase, 14>("feature_load");
inline const auto& feature_load_changes = reference_file.changes<37>("feature_load");
inline const auto& feature_load_calls =
    reference_file.calls<FeatureLoadCalled, 5, 241>("feature_load");

/// Contents of the list writes, in call order.
constexpr uint8_t writes[][26] = {
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 0, 0, 1, 0, 92, 0, 89, 1, 0, 0, 248, 255, 255, 255, 77, 0, 0, 0, 4, 0, 99, 0, 0, 128},
    {0, 0, 1, 0, 0, 0, 83, 0, 1, 176},
    {1, 0, 0, 0, 0, 0, 83, 0, 1, 177},
    {1, 0, 1, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 1, 0, 0, 0, 83, 0, 1, 162},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 0, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 13, 255},
    {1, 0, 0, 0, 1, 0, 92, 0, 89, 1, 0, 0, 248, 255, 255, 255, 77, 0, 0, 0, 4, 0, 99, 0, 0, 128},
    {0, 0, 1, 0, 0, 0, 83, 0, 1, 176},
    {1, 0, 0, 0, 0, 0, 3, 1},
    {0, 0, 1, 0, 0, 0, 1, 3},
    {1, 0, 1, 0, 0, 0, 7, 129},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 1, 0, 0, 0, 83, 0, 254, 2},
    {1, 0, 0, 0, 0, 0, 83, 0, 1, 240},
    {1, 0, 1, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 0, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 3, 255},
    {1, 0, 0, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 0, 0, 1, 0, 92, 0, 89, 1, 0, 0, 248, 255, 255, 255, 77, 0, 0, 0, 4, 0, 99, 0, 0, 128},
    {0, 0, 1, 0, 0, 0, 83, 0, 1, 176},
};
constexpr const char* keys[] = {
    "Number of Normal Features", "Number of 3D Features", "Number of Animating Features"
};
constexpr const char* lists[] = {"Normal Features", "3D Features", "Animating Features"};

struct Match {
    KingdomsGame game{};
    KingdomsFeature defs[3]{};
    FeatureAnimation anims[2]{};
    map::MapPlot plots[4]{};
    FeatureObjects objects{game, plots, defs, anims};
    Bank bank{};
    SavedFeatureName names[3]{};
    bool catalog{};
    bool linked{};
    bool loaded{};
    bool placed{};
    oa_ref32 sequence{};
    oa::formats::gaf::Sequence frames{};
    uint8_t action{};

    template <class Case>
    explicit Match(const Case& c) {
        OA_CHECK(bank_reset(&bank));
        game.map_tiles_x = static_cast<int32_t>(c.game_width);
        game.map_tiles_y = static_cast<int32_t>(c.game_height);
        game.feature_def_count = static_cast<int32_t>(c.game_count);
        game.feature_index = -1;
        game.feature_slot = -1;
        std::memcpy(defs[0].name, c.defs_first, 5);
        std::memcpy(defs[1].name, c.defs_second, 5);
        if constexpr (requires { c.defs_suffix; }) {
            std::memcpy(defs[1].name + 5, c.defs_suffix, 123);
            defs[1].description[0] = static_cast<char>(c.defs_caption);
        }
        defs[0].flags = c.defs_flags;
        defs[1].flags = c.defs_other;
        defs[0].seq_name_burn = c.defs_burn;
        defs[0].seq_name_die = c.defs_die;
        size_t i{};
        for (auto* row : {c.plots_cell0, c.plots_cell1, c.plots_cell2, c.plots_cell3}) {
            auto& plot = plots[i++];
            plot.feature = row[0];
            plot.back_z = static_cast<uint8_t>(row[1]);
            plot.back_x = static_cast<uint8_t>(row[1] >> 8);
            plot.marks = row[2];
        }
        auto& a = anims[0];
        a.next = a.prev = -1;
        a.model = c.anim_frame;
        a.pos_y = static_cast<int32_t>(c.anim_sequence);
        a.damage = c.anim_damage;
        a.burn_timer = c.anim_wait;
        a.allow = c.anim_allow;
        auto& b = anims[1];
        b.pos_x = c.anim_pos[0];
        b.pos_y = c.anim_pos[1];
        b.pos_z = c.anim_pos[2];
        b.angle_xy = static_cast<int16_t>(c.anim_angles[0]);
        b.angle_xz = static_cast<int16_t>(c.anim_angles[1]);
        b.angle_yz = static_cast<int16_t>(c.anim_angles[2]);
        b.damage = c.anim_amount;
    }

    ~Match() { bank_destroy(&bank); }

    static Match& self(void* p) { return *static_cast<Match*>(p); }

    static void open(void* p) { self(p).catalog = true; }

    static void close(void* p) {
        OA_CHECK(self(p).linked);
        self(p).catalog = false;
    }

    static oa_ref32 select(void* p, const KingdomsFeature&) {
        OA_CHECK(self(p).catalog);
        self(p).linked = true;
        return 1;
    }

    static int32_t read(void*, oa_ref32, std::span<char> text, const char*, const char*) {
        text[0] = 0;
        return 0;
    }

    static uint16_t load(void* p, const char* name) {
        OA_CHECK(self(p).catalog && !self(p).linked);
        OA_CHECK(std::string_view(name) == "Stone");
        self(p).loaded = true;
        return 65535;
    }

    static void stamp(void* p, uint32_t cell, uint32_t) {
        OA_CHECK(!self(p).catalog && self(p).linked && cell == 1);
        self(p).placed = true;
    }

    static oa_ref32 create(void*, oa_ref32, oa_ref32) { return 1; }

    static void bounds(void*, oa_ref32, const FeatureBounds&) {}

    static const oa::formats::gaf::Sequence* resolve(void* p, oa_ref32 sequence) {
        self(p).sequence = sequence;
        self(p).frames.frames.resize(1);
        return &self(p).frames;
    }

    static void announce(void* p, uint32_t, const FeatureEvent& event) {
        OA_CHECK(event.x == 1 && event.y == 0);
        self(p).action = event.action;
    }
};

void save() {
    size_t write{};
    for (const auto& c : feature_save_cases) {
        Match m{c};
        int32_t offsets[3]{};
        if (std::string_view(c.name) == "append to existing list") {
            bank_open_account(&m.bank, "Features");
            bank_open_blob_name(&m.bank, lists[0]);
            const uint8_t prefix[8] = {1, 0, 0, 0, 0, 0, 31, 0};
            bank_blob_write(&m.bank, prefix, 8);
            bank_blob_seek(&m.bank, 0);
            offsets[0] = 8;
        }
        // A full last name ends exactly where the spare entry begins.
        std::memset(m.names[2].text, 0x5a, 128);
        const auto spare = m.names[2];
        m.objects.definitions = m.objects.definitions.first(2);
        net_list_feature_types(m.bank, m.objects, std::span{m.names}.first(2));
        OA_CHECK(std::memcmp(&m.names[2], &spare, 128) == 0);
        OA_CHECK(bank_open_account(&m.bank, "Features"));
        OA_CHECK(bank_open_blob_name(&m.bank, "Feature Type Names"));
        bank_blob_seek(&m.bank, 0);
        uint8_t names[256]{};
        uint8_t expected[256]{};
        for (const auto& d :
             std::span{feature_save_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(d.buffer == feature_save_names);
            expected[d.offset] = d.value;
        }
        OA_CHECK(bank_blob_read(&m.bank, names, 256) == 256);
        OA_CHECK(std::memcmp(expected, names, 256) == 0);
        size_t key{};
        for (const auto& call : std::span{feature_save_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == feature_save_calls_count) {
                OA_CHECK(bank_get_int(&m.bank, keys[key], -1) == call.arguments[2].offset);
                ++key;
            }
            if (call.called != feature_save_calls_write ||
                call.arguments[1].buffer == feature_save_names)
                continue;
            const auto n = static_cast<uint32_t>(call.arguments[2].offset);
            const size_t index = n == 8 ? 0 : n == 26 ? 1 : 2;
            OA_CHECK(bank_open_blob_name(&m.bank, lists[index]));
            bank_blob_seek(&m.bank, offsets[index]);
            uint8_t data[26]{};
            OA_CHECK(bank_blob_read(&m.bank, data, n) == n);
            OA_CHECK(std::memcmp(writes[write++], data, n) == 0);
            offsets[index] += static_cast<int32_t>(n);
        }
        OA_CHECK(key == 3);
        for (size_t i = 0; i < 3; ++i) {
            bank_open_blob_name(&m.bank, lists[i]);
            OA_CHECK(bank_blob_size(&m.bank) == offsets[i]);
        }
    }
    OA_CHECK(write == std::size(writes));
}

void load() {
    for (const auto& c : feature_load_cases) {
        Match m{c};
        bank_open_account(&m.bank, "Features");
        const std::string_view name{c.name};
        const size_t order[] = {0, 2, 1};
        size_t section{};
        bool placed{};
        bool ensured{};
        const FeatureLoadCall* action{};
        for (const auto& call : std::span{feature_load_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == feature_load_calls_count) {
                if (name != "absent list counts")
                    bank_set_int(
                        &m.bank, keys[order[section]], static_cast<int32_t>(call.result.offset)
                    );
                else
                    OA_CHECK(call.result.offset == 0 && call.arguments[2].offset == 0);
                ++section;
            } else if (call.called == feature_load_calls_read) {
                const auto n = static_cast<uint32_t>(call.result.offset);
                if (!section) {
                    char strings[256]{};
                    if (name == "inactive name") {
                        std::memcpy(strings, "tree", 4);
                        std::memcpy(strings + 128, "Stone", 5);
                    } else if (name == "duplicate definition") {
                        std::memcpy(strings, "tree", 4);
                        std::memcpy(strings + 128, "tree", 4);
                    } else if (name == "reordered") {
                        std::memcpy(strings, "rock", 4);
                        std::memcpy(strings + 128, "tree", 4);
                    } else if (name == "missing") {
                        std::memcpy(strings, "Stone", 5);
                    } else {
                        std::memcpy(strings, "TREE", 4);
                    }
                    bank_open_blob_name(&m.bank, "Feature Type Names");
                    OA_CHECK(bank_blob_write(&m.bank, strings, n) == n);
                    bank_blob_seek(&m.bank, 0);
                } else {
                    uint8_t record[26] = {1, 0, 0, 0,  0, 0, 54, 0,  11, 0, 0, 0, 22,
                                          0, 0, 0, 33, 0, 0, 0,  12, 0,  4, 0, 5, 0};
                    if (name == "high damage")
                        record[7] = 229;
                    if (section == 2) {
                        record[8] = 71;
                        record[9] = name == "animated" ? 144 : name == "dying" ? 145 : 146;
                    }
                    bank_open_blob_name(&m.bank, lists[order[section - 1]]);
                    OA_CHECK(bank_blob_write(&m.bank, record, n) == n);
                }
            } else if (call.called == feature_load_calls_place) {
                placed = true;
                OA_CHECK(call.arguments[0].offset == 14 && call.arguments[4].offset == 10);
            } else if (call.called == feature_load_calls_apply) {
                action = &call;
            } else if (call.called == feature_load_calls_ensure) {
                ensured = true;
            }
        }
        uint16_t pending[2]{}, indices[2]{};
        uint8_t progress{};
        uint32_t random{};
        FeatureTable table{m.game, m.defs, &m, m.load};
        FeatureEvents events{m.objects, random, 0, &m};
        events.sequence = m.resolve;
        events.broadcast = m.announce;
        m.objects.hooks = {&m, m.stamp, m.create, m.bounds};
        FeatureRestore restore{
            table, progress, m.names, indices, pending, {&m, m.select, m.read}, m.open, m.close
        };
        if (name == "absent list counts") {
            // A stale list can outlive the count that made it visible.
            const SavedFeature unused{1, 0, 0, 54};
            bank_open_blob_name(&m.bank, "Normal Features");
            bank_blob_write(&m.bank, &unused, 8);
            bank_blob_seek(&m.bank, 0);
        }
        bank_open_account(&m.bank, "Other");
        m.objects.definitions = {};
        net_describe_feature_counts(m.bank, events, restore);
        OA_CHECK(m.objects.definitions.data() == m.defs);
        OA_CHECK(m.placed == placed && m.loaded == ensured && !m.catalog && m.linked);
        if (placed)
            OA_CHECK(m.plots[1].metal == 10 && m.plots[1].feature == 0);
        const auto& a = m.anims[0];
        if (action) {
            OA_CHECK(
                a.cell_x == action->arguments[0].offset && a.cell_z == action->arguments[1].offset
            );
            OA_CHECK(
                (a.allow & 2) != 0 ? action->arguments[2].offset == 1
                                   : action->arguments[2].offset == 0
            );
        }
        if (name == "model") {
            OA_CHECK(a.pos_x == 11 && a.pos_y == 22 && a.pos_z == 33);
            OA_CHECK(a.angle_xy == 12 && a.angle_xz == 4 && a.angle_yz == 5);
        }
        if (name == "reclaimed")
            OA_CHECK((a.allow & 2) == 2);
        if (name == "animated")
            OA_CHECK(m.action == 2 && m.sequence == 123);
        if (name == "dying")
            OA_CHECK(m.action == 0 && m.sequence == 321);
        // Both temporary arrays share a buffer in these cases. Only the
        // first word per saved name belongs to the final index list.
        const size_t index_bytes =
            name == "reordered" || name == "duplicate definition" || name == "inactive name" ? 4
                                                                                             : 2;
        for (const auto& d :
             std::span{feature_load_changes}.subspan(c.first_change, c.change_count)) {
            const auto bytes =
                d.buffer == feature_load_anim    ? std::as_bytes(std::span{m.anims}).data()
                : d.buffer == feature_load_plots ? std::as_bytes(std::span{m.plots}).data()
                : d.offset < index_bytes         ? std::as_bytes(std::span{indices}).data()
                                                 : std::as_bytes(std::span{m.names}).data();
            OA_CHECK(std::to_integer<uint8_t>(bytes[d.offset]) == d.value);
        }
    }
}

/// Every index below the missing word is usable. Repeating a saved
/// name uses the same loaded definition even in the last available slot.
void check_full_index_list() {
    Match m{feature_load_cases[0]};
    constexpr size_t count = 65535;
    auto names = std::make_unique<SavedFeatureName[]>(count);
    auto indices = std::make_unique<uint16_t[]>(count);
    for (size_t i = 0; i < count; ++i)
        std::memcpy(names[i].text, "TREE", 4);
    indices[count - 1] = 65535;
    bank_open_account(&m.bank, "Features");
    bank_open_blob_name(&m.bank, "Feature Type Names");
    constexpr uint32_t bytes = 128 * 65535;
    OA_CHECK(bank_blob_write(&m.bank, names.get(), bytes) == bytes);
    bank_blob_seek(&m.bank, 0);
    uint32_t random{};
    uint16_t pending[2]{};
    uint8_t progress{};
    FeatureEvents events{m.objects, random};
    FeatureTable table{m.game, m.defs, &m, m.load};
    FeatureRestore restore{
        table,
        progress,
        {names.get(), count},
        {indices.get(), count},
        pending,
        {&m, m.select, m.read},
        m.open,
        m.close
    };
    net_describe_feature_counts(m.bank, events, restore);
    OA_CHECK(indices[count - 1] == 0 && m.linked && !m.loaded);
}

/// A saved battle fits when its lists do: the names, the definitions its
/// features point at, and the moving features of both kinds together.
void check_fit() {
    Bank bank{};
    OA_CHECK(bank_reset(&bank));
    OA_CHECK(saved_features_fit(bank));
    const auto put = [&](const char* list, const char* count, const auto& rows) {
        bank_open_account(&bank, "Features");
        bank_set_int(&bank, count, static_cast<int32_t>(rows.size()));
        bank_open_blob_name(&bank, list);
        bank_blob_seek(&bank, 0);
        const auto bytes = static_cast<uint32_t>(rows.size() * sizeof rows[0]);
        OA_CHECK(bank_blob_write(&bank, rows.data(), bytes) == bytes);
    };
    const auto names = [&](size_t count) {
        bank_open_account(&bank, "Features");
        bank_open_blob_name(&bank, "Feature Type Names");
        const std::vector<SavedFeatureName> texts(count);
        const auto bytes = static_cast<uint32_t>(count * sizeof texts[0]);
        OA_CHECK(bank_blob_write(&bank, texts.data(), bytes) == bytes);
    };
    names(2);
    std::vector<SavedFeature> still(3);
    still[2].definition = 1;
    put("Normal Features", "Number of Normal Features", still);
    OA_CHECK(saved_features_fit(bank));
    still[2].definition = 2;
    put("Normal Features", "Number of Normal Features", still);
    OA_CHECK(!saved_features_fit(bank));
    still[2].definition = 1;
    still[2].x = 11;
    still[2].z = 7;
    put("Normal Features", "Number of Normal Features", still);
    // The feature stands in the last cell of a map of twelve by eight.
    OA_CHECK(saved_features_fit(bank, 12, 8));
    OA_CHECK(!saved_features_fit(bank, 11, 8));
    OA_CHECK(!saved_features_fit(bank, 12, 7));
    std::vector<SavedModel> models(1);
    put("3D Features", "Number of 3D Features", models);
    std::vector<SavedPicture> pictures(OA_KINGDOMS_FEATURE_ANIM_COUNT - 1);
    put("Animating Features", "Number of Animating Features", pictures);
    OA_CHECK(saved_features_fit(bank));
    pictures.emplace_back();
    put("Animating Features", "Number of Animating Features", pictures);
    OA_CHECK(!saved_features_fit(bank));
    // The count is what the load follows, whatever the list is long.
    bank_set_int(&bank, "Number of Animating Features", 1);
    OA_CHECK(saved_features_fit(bank));
    bank_destroy(&bank);
}

/// Keep the backing arrays intact while restricting the lengths available
/// to the match. The first saved battle has a model in slot one.
void check_limits() {
    Match m{feature_save_cases[0]};
    oa::test::expect_abort([&] {
        net_list_feature_types(m.bank, m.objects, std::span{m.names}.first(1));
    });
    oa::test::expect_abort([&] {
        m.objects.definitions = m.objects.definitions.first(1);
        net_list_feature_types(m.bank, m.objects, m.names);
    });
    oa::test::expect_abort([&] {
        m.objects.animations = m.objects.animations.first(1);
        net_list_feature_types(m.bank, m.objects, m.names);
    });
    oa::test::expect_abort([&] {
        m.objects.plots = m.objects.plots.first(3);
        net_list_feature_types(m.bank, m.objects, m.names);
    });
    uint32_t random{};
    uint16_t indices[2]{}, pending[2]{};
    uint8_t progress{};
    FeatureEvents events{m.objects, random};
    FeatureTable table{m.game, m.defs, &m, m.load};
    FeatureRestore restore{
        table, progress, m.names, indices, pending, {&m, m.select, m.read}, m.open, m.close
    };
    oa::test::expect_abort([&] {
        restore.indices = restore.indices.first(1);
        net_describe_feature_counts(m.bank, events, restore);
    });
    bank_open_account(&m.bank, "Features");
    bank_open_blob_name(&m.bank, "Feature Type Names");
    bank_blob_write(&m.bank, m.names, 256);
    bank_blob_seek(&m.bank, 0);
    oa::test::expect_abort([&] {
        restore.names = restore.names.first(1);
        net_describe_feature_counts(m.bank, events, restore);
    });
    bank_set_int(&m.bank, "Number of Normal Features", 1);
    bank_open_blob_name(&m.bank, "Normal Features");
    for (const SavedFeature invalid : {SavedFeature{2, 0, 0, 0}, SavedFeature{0, 0, 2, 0}}) {
        oa::test::expect_abort([&] {
            bank_blob_write(&m.bank, &invalid, 8);
            m.objects.hooks = {&m, m.stamp, m.create, m.bounds};
            net_describe_feature_counts(m.bank, events, restore);
        });
    }
}
} // namespace

int main() {
    check_limits();
    save();
    load();
    check_full_index_list();
    check_fit();
    return oa::test::check_exit_status();
}
