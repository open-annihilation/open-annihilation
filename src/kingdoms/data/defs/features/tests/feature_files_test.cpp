// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature documents must outlive directory enumeration and the map name pass.
#include "oa/kingdoms/data/defs_features.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace features = oa::kingdoms::data::defs_features;

// clang-format off
// Reference cases, generated: set spnpttxxsv, 8 cases. Do not edit by hand.
enum FeatureOpenBuffer : int8_t { feature_open_list, feature_open_slots, feature_open_docs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureOpenRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FeatureOpenCase {
    uint32_t slots_item[8]{};
    FeatureOpenRef owner{};
    /// Index into feature_open_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FeatureOpenCase feature_open_cases[] = {
    {{0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, 0, 3},
    {{1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, 3, 9},
    {{1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, 12, 8},
    {{1u, 2u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, 20, 13},
    {{1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, 33, 19},
    {{1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, 52, 20},
    {{1u, 2u, 3u, 4u, 5u, 0u, 0u, 0u}, {-1, 0}, 72, 30},
    {{1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u}, {-1, 0}, 102, 46},
};
enum FeatureOpenCalled : uint8_t { feature_open_calls_release, feature_open_calls_destroy, feature_open_calls_allocate, feature_open_calls_scan, feature_open_calls_init, feature_open_calls_read, feature_open_calls_append, feature_open_calls_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FeatureOpenCall {
    FeatureOpenCalled called{};
    uint8_t argument_count{};
    FeatureOpenRef arguments[4]{};
    FeatureOpenRef result{};
};
inline constexpr FeatureOpenCall feature_open_calls[] = {
    {feature_open_calls_allocate, 1, {{-1, 16}}, {feature_open_list, 0}},
    {feature_open_calls_scan, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 16}}, {feature_open_list, 0}},
    {feature_open_calls_scan, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 0}},
    {feature_open_calls_init, 1, {{feature_open_docs, 0}}, {feature_open_docs, 0}},
    {feature_open_calls_read, 3, {{feature_open_docs, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {feature_open_calls_destroy, 1, {{feature_open_docs, 0}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_docs, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 16}}, {feature_open_list, 0}},
    {feature_open_calls_scan, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 0}},
    {feature_open_calls_init, 1, {{feature_open_docs, 0}}, {feature_open_docs, 0}},
    {feature_open_calls_read, 3, {{feature_open_docs, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 16}}, {feature_open_list, 0}},
    {feature_open_calls_scan, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 0}},
    {feature_open_calls_init, 1, {{feature_open_docs, 0}}, {feature_open_docs, 0}},
    {feature_open_calls_read, 3, {{feature_open_docs, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_init, 1, {{feature_open_docs, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_read, 3, {{feature_open_docs, 12}, {-1, 2}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 4}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 16}}, {feature_open_list, 0}},
    {feature_open_calls_scan, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 0}},
    {feature_open_calls_init, 1, {{feature_open_docs, 0}}, {feature_open_docs, 0}},
    {feature_open_calls_read, 3, {{feature_open_docs, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_init, 1, {{feature_open_docs, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_read, 3, {{feature_open_docs, 12}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {feature_open_calls_destroy, 1, {{feature_open_docs, 12}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_docs, 12}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 24}},
    {feature_open_calls_init, 1, {{feature_open_docs, 24}}, {feature_open_docs, 24}},
    {feature_open_calls_read, 3, {{feature_open_docs, 24}, {-1, 3}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 4}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 8}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 16}}, {feature_open_list, 0}},
    {feature_open_calls_scan, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 0}},
    {feature_open_calls_init, 1, {{feature_open_docs, 0}}, {feature_open_docs, 0}},
    {feature_open_calls_read, 3, {{feature_open_docs, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {feature_open_calls_destroy, 1, {{feature_open_docs, 0}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_docs, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_init, 1, {{feature_open_docs, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_read, 3, {{feature_open_docs, 12}, {-1, 2}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 24}},
    {feature_open_calls_init, 1, {{feature_open_docs, 24}}, {feature_open_docs, 24}},
    {feature_open_calls_read, 3, {{feature_open_docs, 24}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {feature_open_calls_destroy, 1, {{feature_open_docs, 24}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_docs, 24}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 4}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 8}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 16}}, {feature_open_list, 0}},
    {feature_open_calls_scan, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 0}},
    {feature_open_calls_init, 1, {{feature_open_docs, 0}}, {feature_open_docs, 0}},
    {feature_open_calls_read, 3, {{feature_open_docs, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {feature_open_calls_destroy, 1, {{feature_open_docs, 0}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_docs, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_init, 1, {{feature_open_docs, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_read, 3, {{feature_open_docs, 12}, {-1, 2}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 24}},
    {feature_open_calls_init, 1, {{feature_open_docs, 24}}, {feature_open_docs, 24}},
    {feature_open_calls_read, 3, {{feature_open_docs, 24}, {-1, 3}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 36}},
    {feature_open_calls_init, 1, {{feature_open_docs, 36}}, {feature_open_docs, 36}},
    {feature_open_calls_read, 3, {{feature_open_docs, 36}, {-1, 4}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 48}},
    {feature_open_calls_init, 1, {{feature_open_docs, 48}}, {feature_open_docs, 48}},
    {feature_open_calls_read, 3, {{feature_open_docs, 48}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {feature_open_calls_destroy, 1, {{feature_open_docs, 48}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_docs, 48}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 4}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 8}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 12}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 16}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 16}}, {feature_open_list, 0}},
    {feature_open_calls_scan, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 0}},
    {feature_open_calls_init, 1, {{feature_open_docs, 0}}, {feature_open_docs, 0}},
    {feature_open_calls_read, 3, {{feature_open_docs, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_init, 1, {{feature_open_docs, 12}}, {feature_open_docs, 12}},
    {feature_open_calls_read, 3, {{feature_open_docs, 12}, {-1, 2}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 24}},
    {feature_open_calls_init, 1, {{feature_open_docs, 24}}, {feature_open_docs, 24}},
    {feature_open_calls_read, 3, {{feature_open_docs, 24}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {feature_open_calls_destroy, 1, {{feature_open_docs, 24}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_docs, 24}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 36}},
    {feature_open_calls_init, 1, {{feature_open_docs, 36}}, {feature_open_docs, 36}},
    {feature_open_calls_read, 3, {{feature_open_docs, 36}, {-1, 4}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 48}},
    {feature_open_calls_init, 1, {{feature_open_docs, 48}}, {feature_open_docs, 48}},
    {feature_open_calls_read, 3, {{feature_open_docs, 48}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {feature_open_calls_destroy, 1, {{feature_open_docs, 48}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_docs, 48}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 60}},
    {feature_open_calls_init, 1, {{feature_open_docs, 60}}, {feature_open_docs, 60}},
    {feature_open_calls_read, 3, {{feature_open_docs, 60}, {-1, 6}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 72}},
    {feature_open_calls_init, 1, {{feature_open_docs, 72}}, {feature_open_docs, 72}},
    {feature_open_calls_read, 3, {{feature_open_docs, 72}, {-1, 7}, {-1, 0}}, {-1, 0}},
    {feature_open_calls_destroy, 1, {{feature_open_docs, 72}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_docs, 72}}, {-1, 0}},
    {feature_open_calls_allocate, 1, {{-1, 12}}, {feature_open_docs, 84}},
    {feature_open_calls_init, 1, {{feature_open_docs, 84}}, {feature_open_docs, 84}},
    {feature_open_calls_read, 3, {{feature_open_docs, 84}, {-1, 8}, {-1, 0}}, {-1, 1}},
    {feature_open_calls_append, 4, {{feature_open_list, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 0}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 4}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 8}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 12}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 16}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 20}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 24}}, {-1, 0}},
    {feature_open_calls_name, 1, {{feature_open_slots, 28}}, {-1, 0}},
    {feature_open_calls_release, 1, {{feature_open_slots, 0}}, {-1, 0}},
};
// End of reference cases spnpttxxsv.
// clang-format on

void add(oa::MutatorLayerSpec& layer, std::string path, const std::string& text) {
    auto& file = layer.entries.emplace_back();
    file.path = std::move(path);
    file.owner = "terrain";
    file.kind = oa::MutatorSourceKind::contents;
    file.contents = std::make_shared<const std::vector<uint8_t>>(text.begin(), text.end());
}

void check_open() {
    features::FeatureFiles files;
    for (const auto& c : feature_open_cases) {
        std::vector<std::string> reads;
        oa::AssetStore store("empty-feature-directory");
        oa::MutatorLayerSpec layer;
        layer.label = "Match";
        add(layer, "features/ignored.txt", "[Skip] { Damage=17; }");
        add(layer, "gamedata/ignored.tdf", "[Skip] { Damage=18; }");
        std::vector<std::string> wanted;
        std::vector<int32_t> accepted;
        const auto calls = std::span{feature_open_calls}.subspan(c.first_call, c.call_count);
        for (const auto& call : calls) {
            if (call.called == feature_open_calls_read) {
                const uint32_t id = static_cast<uint32_t>(call.arguments[1].offset);
                OA_CHECK(id == c.slots_item[wanted.size()]);
                OA_CHECK(call.arguments[2].offset == 0);
                wanted.push_back("features\\map\\" + std::to_string(id) + ".tdf");
                const auto text = "[Tree] { Damage=" + std::to_string(id) + "; }";
                add(layer, wanted.back(), call.result.offset ? text : "");
            }
            if (call.called == feature_open_calls_append) {
                OA_CHECK(call.arguments[2].offset == 1);
                accepted.push_back(static_cast<int32_t>(wanted.size()));
            }
        }
        OA_CHECK(store.mount_mutator_layer(std::move(layer)));
        store.observe_lookups(
            {&reads,
             [](void* context, std::string_view name) {
                 if (name.ends_with(".tdf") || name.ends_with(".txt"))
                     static_cast<std::vector<std::string>*>(context)->emplace_back(name);
             },
             nullptr}
        );
        features::net_list_feature_files(store, files);
        OA_CHECK(reads == wanted);
        OA_CHECK(store.unmount_mutator_layer());
        OA_CHECK(files.documents.size() == accepted.size());
        if (files.documents.size() != accepted.size())
            continue;
        for (std::size_t i = 0; i < accepted.size(); ++i) {
            const auto& doc = files.documents[i];
            OA_CHECK(doc.get()->from_archive);
            auto* section = oa::formats::tdf::find_child(doc.root(), "Tree");
            OA_CHECK(oa::formats::tdf::get_int(section, "Damage", -1) == accepted[i]);
        }
        const char* names[] = {"Tree"};
        features::FeatureTable table;
        const bool loaded = features::load_feature_names(files, names, &table, nullptr);
        OA_CHECK(loaded == !accepted.empty());
        if (loaded && !accepted.empty()) {
            OA_CHECK(table.features.size() == 1);
            OA_CHECK(table.features.at(0).damage == accepted.front());
        } else {
            OA_CHECK(table.features.empty());
        }
    }
}

// clang-format off
// Reference cases, generated: set wwpvktvnkk, 8 cases. Do not edit by hand.
enum FeatureCloseBuffer : int8_t { feature_close_list, feature_close_slots, feature_close_docs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureCloseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FeatureCloseCase {
    FeatureCloseRef list_begin{};
    FeatureCloseRef list_end{};
    FeatureCloseRef list_limit{};
    uint32_t slots_item[8]{};
    FeatureCloseRef owner{};
    /// Index into feature_close_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_close_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FeatureCloseCase feature_close_cases[] = {
    {{-1, 0}, {-1, 0}, {-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {feature_close_list, 0}, 0, 0, 0, 2},
    {{feature_close_slots, 0}, {feature_close_slots, 4}, {feature_close_slots, 32}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {feature_close_list, 0}, 0, 8, 2, 2},
    {{feature_close_slots, 0}, {feature_close_slots, 4}, {feature_close_slots, 32}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {feature_close_list, 0}, 8, 8, 4, 4},
    {{feature_close_slots, 0}, {feature_close_slots, 8}, {feature_close_slots, 32}, {1u, 2u, 0u, 0u, 0u, 0u, 0u, 0u}, {feature_close_list, 0}, 16, 8, 8, 6},
    {{feature_close_slots, 0}, {feature_close_slots, 12}, {feature_close_slots, 32}, {1u, 0u, 3u, 0u, 0u, 0u, 0u, 0u}, {feature_close_list, 0}, 24, 8, 14, 6},
    {{feature_close_slots, 0}, {feature_close_slots, 12}, {feature_close_slots, 32}, {0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u}, {feature_close_list, 0}, 32, 8, 20, 4},
    {{feature_close_slots, 0}, {feature_close_slots, 20}, {feature_close_slots, 32}, {0u, 2u, 3u, 4u, 0u, 0u, 0u, 0u}, {feature_close_list, 0}, 40, 8, 24, 8},
    {{feature_close_slots, 0}, {feature_close_slots, 32}, {feature_close_slots, 32}, {1u, 2u, 0u, 4u, 0u, 6u, 0u, 8u}, {feature_close_list, 0}, 48, 8, 32, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FeatureCloseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FeatureCloseChange feature_close_changes[] = {
    {feature_close_list, 5, 0x00},
    {feature_close_list, 7, 0x00},
    {feature_close_list, 8, 0x00},
    {feature_close_list, 9, 0x00},
    {feature_close_list, 11, 0x00},
    {feature_close_list, 12, 0x00},
    {feature_close_list, 13, 0x00},
    {feature_close_list, 15, 0x00},
    {feature_close_list, 5, 0x00},
    {feature_close_list, 7, 0x00},
    {feature_close_list, 8, 0x00},
    {feature_close_list, 9, 0x00},
    {feature_close_list, 11, 0x00},
    {feature_close_list, 12, 0x00},
    {feature_close_list, 13, 0x00},
    {feature_close_list, 15, 0x00},
    {feature_close_list, 5, 0x00},
    {feature_close_list, 7, 0x00},
    {feature_close_list, 8, 0x00},
    {feature_close_list, 9, 0x00},
    {feature_close_list, 11, 0x00},
    {feature_close_list, 12, 0x00},
    {feature_close_list, 13, 0x00},
    {feature_close_list, 15, 0x00},
    {feature_close_list, 5, 0x00},
    {feature_close_list, 7, 0x00},
    {feature_close_list, 8, 0x00},
    {feature_close_list, 9, 0x00},
    {feature_close_list, 11, 0x00},
    {feature_close_list, 12, 0x00},
    {feature_close_list, 13, 0x00},
    {feature_close_list, 15, 0x00},
    {feature_close_list, 5, 0x00},
    {feature_close_list, 7, 0x00},
    {feature_close_list, 8, 0x00},
    {feature_close_list, 9, 0x00},
    {feature_close_list, 11, 0x00},
    {feature_close_list, 12, 0x00},
    {feature_close_list, 13, 0x00},
    {feature_close_list, 15, 0x00},
    {feature_close_list, 5, 0x00},
    {feature_close_list, 7, 0x00},
    {feature_close_list, 8, 0x00},
    {feature_close_list, 9, 0x00},
    {feature_close_list, 11, 0x00},
    {feature_close_list, 12, 0x00},
    {feature_close_list, 13, 0x00},
    {feature_close_list, 15, 0x00},
    {feature_close_list, 5, 0x00},
    {feature_close_list, 7, 0x00},
    {feature_close_list, 8, 0x00},
    {feature_close_list, 9, 0x00},
    {feature_close_list, 11, 0x00},
    {feature_close_list, 12, 0x00},
    {feature_close_list, 13, 0x00},
    {feature_close_list, 15, 0x00},
};
enum FeatureCloseCalled : uint8_t { feature_close_calls_release, feature_close_calls_destroy };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FeatureCloseCall {
    FeatureCloseCalled called{};
    uint8_t argument_count{};
    FeatureCloseRef arguments[1]{};
    FeatureCloseRef result{};
};
inline constexpr FeatureCloseCall feature_close_calls[] = {
    {feature_close_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_list, 0}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_slots, 0}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_list, 0}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 1}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_slots, 0}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_list, 0}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 1}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 2}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 2}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_slots, 0}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_list, 0}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 1}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 3}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 3}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_slots, 0}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_list, 0}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 2}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 2}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_slots, 0}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_list, 0}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 2}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 2}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 3}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 3}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 4}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 4}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_slots, 0}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_list, 0}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 1}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 2}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 2}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 4}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 4}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 6}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {feature_close_calls_destroy, 1, {{-1, 8}}, {-1, 0}},
    {feature_close_calls_release, 1, {{-1, 8}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_slots, 0}}, {-1, 0}},
    {feature_close_calls_release, 1, {{feature_close_list, 0}}, {-1, 0}},
};
// End of reference cases wwpvktvnkk.
// clang-format on

void check_close() {
    for (const auto& c : feature_close_cases) {
        features::FeatureFiles files;
        const auto count = static_cast<std::size_t>(c.list_end.offset / 4);
        files.documents.reserve(static_cast<std::size_t>(c.list_limit.offset / 4));
        files.documents.resize(count);
        const auto calls = std::span{feature_close_calls}.subspan(c.first_call, c.call_count);
        std::size_t call = 0;
        for (std::size_t i = 0; i < count; ++i) {
            if (c.slots_item[i] == 0)
                continue;
            OA_CHECK(files.documents[i].parse("[Rock] { Damage=42; }"));
            OA_CHECK(calls[call].called == feature_close_calls_destroy);
            OA_CHECK(calls[call].arguments[0].offset == c.slots_item[i]);
            ++call;
            OA_CHECK(calls[call].called == feature_close_calls_release);
            OA_CHECK(calls[call].arguments[0].offset == c.slots_item[i]);
            ++call;
        }
        OA_CHECK(calls[call].called == feature_close_calls_release);
        OA_CHECK(calls[call].arguments[0].buffer == c.list_begin.buffer);
        ++call;
        OA_CHECK(calls[call].called == feature_close_calls_release);
        OA_CHECK(calls[call].arguments[0].buffer == c.owner.buffer);
        OA_CHECK(call + 1 == calls.size());

        features::release_feature_files(files);
        OA_CHECK(files.documents.empty());
        OA_CHECK(files.documents.capacity() == 0);
        for (const auto& change :
             std::span{feature_close_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == feature_close_list);
            OA_CHECK(change.value == 0);
        }
    }
}

} // namespace

int main() {
    check_open();
    check_close();
    return oa::test::check_exit_status();
}
