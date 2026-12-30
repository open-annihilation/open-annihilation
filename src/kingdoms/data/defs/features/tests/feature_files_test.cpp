// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature documents must outlive directory enumeration and the map name pass.
#include "oa/kingdoms/data/defs_features.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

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
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/data/defs/features/tests/cases/feature_files_test.txt"};

enum FeatureOpenBuffer : int8_t { feature_open_list, feature_open_slots, feature_open_docs };

struct FeatureOpenCase {
    uint32_t slots_item[8]{};
    oa::test::Ref owner{};
    /// Index into feature_open_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureOpenCalled : uint8_t { feature_open_calls_release, feature_open_calls_destroy, feature_open_calls_allocate, feature_open_calls_scan, feature_open_calls_init, feature_open_calls_read, feature_open_calls_append, feature_open_calls_name };

inline const auto& feature_open_cases = reference_file.cases<FeatureOpenCase, 8>("feature_open");
inline const auto& feature_open_calls = reference_file.calls<FeatureOpenCalled, 4, 148>("feature_open");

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
enum FeatureCloseBuffer : int8_t { feature_close_list, feature_close_slots, feature_close_docs };

struct FeatureCloseCase {
    oa::test::Ref list_begin{};
    oa::test::Ref list_end{};
    oa::test::Ref list_limit{};
    uint32_t slots_item[8]{};
    oa::test::Ref owner{};
    /// Index into feature_close_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_close_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureCloseCalled : uint8_t { feature_close_calls_release, feature_close_calls_destroy };

inline const auto& feature_close_cases = reference_file.cases<FeatureCloseCase, 8>("feature_close");
inline const auto& feature_close_changes = reference_file.changes<56>("feature_close");
inline const auto& feature_close_calls = reference_file.calls<FeatureCloseCalled, 1, 44>("feature_close");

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
