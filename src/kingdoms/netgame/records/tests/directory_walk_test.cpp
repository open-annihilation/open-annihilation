// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Directory matches, counts and the order of files in a Kingdoms search.

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

// Keep the long wildcard patterns intact in the case table.
// clang-format off

inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/netgame/records/tests/cases/directory_walk_test.txt"};

enum WildcardBuffer : int8_t { wildcard_candidate, wildcard_pattern };

struct WildcardCase {
    const char* name{};
    oa::test::Ref candidate_arg{};
    oa::test::Ref pattern_arg{};
    uint8_t candidate_chars[11]{};
    int32_t result{};
};

inline const auto& wildcard_cases = reference_file.cases<WildcardCase, 18>("wildcard");


enum CountNormalBuffer : int8_t { count_normal_pattern, count_normal_cursor, count_normal_cursor_rows };

struct CountNormalCase {
    const char* name{};
    oa::test::Ref pattern_arg{};
    int32_t directories{};
    int32_t result{};
    /// Index into count_normal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CountNormalCalled : uint8_t { count_normal_calls_normal, count_normal_calls_loose, count_normal_calls_close };

inline const auto& count_normal_cases = reference_file.cases<CountNormalCase, 2>("count_normal");
inline const auto& count_normal_calls = reference_file.calls<CountNormalCalled, 2, 4>("count_normal");


enum CountLooseBuffer : int8_t { count_loose_pattern, count_loose_cursor, count_loose_cursor_rows };

struct CountLooseCase {
    const char* name{};
    oa::test::Ref pattern_arg{};
    int32_t directories{};
    int32_t result{};
    /// Index into count_loose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CountLooseCalled : uint8_t { count_loose_calls_normal, count_loose_calls_loose, count_loose_calls_close };

inline const auto& count_loose_cases = reference_file.cases<CountLooseCase, 2>("count_loose");
inline const auto& count_loose_calls = reference_file.calls<CountLooseCalled, 2, 4>("count_loose");


enum CountEntriesBuffer : int8_t { count_entries_pattern, count_entries_cursor, count_entries_cursor_rows };

struct CountEntriesCase {
    const char* name{};
    oa::test::Ref pattern_arg{};
    int32_t directories{};
    int32_t mode{};
    int32_t result{};
    /// Index into count_entries_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CountEntriesCalled : uint8_t { count_entries_calls_normal, count_entries_calls_loose, count_entries_calls_close };

inline const auto& count_entries_cases = reference_file.cases<CountEntriesCase, 4>("count_entries");
inline const auto& count_entries_calls = reference_file.calls<CountEntriesCalled, 2, 7>("count_entries");


enum ListNormalBuffer : int8_t { list_normal_pattern, list_normal_names, list_normal_names_slots, list_normal_cursor, list_normal_cursor_rows, list_normal_strings };

struct ListNormalCase {
    const char* name{};
    oa::test::Ref pattern_arg{};
    oa::test::Ref names_arg{};
    /// Index into list_normal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_normal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListNormalCalled : uint8_t { list_normal_calls_normal, list_normal_calls_loose, list_normal_calls_close, list_normal_calls_string_space };

inline const auto& list_normal_cases = reference_file.cases<ListNormalCase, 2>("list_normal");
inline const auto& list_normal_changes = reference_file.changes<24>("list_normal");
inline const auto& list_normal_calls = reference_file.calls<ListNormalCalled, 2, 6>("list_normal");


enum ListLooseBuffer : int8_t { list_loose_pattern, list_loose_names, list_loose_names_slots, list_loose_cursor, list_loose_cursor_rows, list_loose_strings };

struct ListLooseCase {
    const char* name{};
    oa::test::Ref pattern_arg{};
    oa::test::Ref names_arg{};
    /// Index into list_loose_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_loose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListLooseCalled : uint8_t { list_loose_calls_normal, list_loose_calls_loose, list_loose_calls_close, list_loose_calls_string_space };

inline const auto& list_loose_cases = reference_file.cases<ListLooseCase, 2>("list_loose");
inline const auto& list_loose_changes = reference_file.changes<24>("list_loose");
inline const auto& list_loose_calls = reference_file.calls<ListLooseCalled, 2, 6>("list_loose");


enum WalkTreeBuffer : int8_t { walk_tree_root, walk_tree_pattern, walk_tree_names, walk_tree_names_slots, walk_tree_cursor, walk_tree_cursor_rows, walk_tree_child, walk_tree_child_rows, walk_tree_strings };

struct WalkTreeCase {
    const char* name{};
    oa::test::Ref root_arg{};
    oa::test::Ref pattern_arg{};
    oa::test::Ref names_arg{};
    /// Index into walk_tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_tree_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WalkTreeCalled : uint8_t { walk_tree_calls_allocate, walk_tree_calls_key, walk_tree_calls_collect, walk_tree_calls_release, walk_tree_calls_close, walk_tree_calls_string_space };

inline const auto& walk_tree_cases = reference_file.cases<WalkTreeCase, 3>("walk_tree");
inline const auto& walk_tree_changes = reference_file.changes<94>("walk_tree");
inline const auto& walk_tree_calls = reference_file.calls<WalkTreeCalled, 3, 30>("walk_tree");


enum TreeMatchBuffer : int8_t { tree_match_pattern, tree_match_files, tree_match_files_slots, tree_match_folders, tree_match_folders_slots, tree_match_tree, tree_match_branch, tree_match_leaf, tree_match_dir_name, tree_match_file_name, tree_match_strings };

struct TreeMatchCase {
    const char* name{};
    oa::test::Ref pattern_arg{};
    oa::test::Ref files_arg{};
    oa::test::Ref folders_arg{};
    oa::test::Ref tree_arg{};
    uint32_t tree_child_count{};
    uint32_t tree_file_count{};
    uint32_t branch_count{};
    /// Index into tree_match_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into tree_match_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TreeMatchCalled : uint8_t { tree_match_calls_string_space };

inline const auto& tree_match_cases = reference_file.cases<TreeMatchCase, 3>("tree_match");
inline const auto& tree_match_changes = reference_file.changes<15>("tree_match");
inline const auto& tree_match_calls = reference_file.calls<TreeMatchCalled, 1, 2>("tree_match");


enum FirstNormalBuffer : int8_t { first_normal_pattern, first_normal_cursor, first_normal_cursor_rows, first_normal_record };

struct FirstNormalCase {
    const char* name{};
    oa::test::Ref pattern_arg{};
    oa::test::Ref record_arg{};
    oa::test::Ref result{};
    /// Index into first_normal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FirstNormalCalled : uint8_t { first_normal_calls_allocate, first_normal_calls_key, first_normal_calls_collect, first_normal_calls_release };

inline const auto& first_normal_cases = reference_file.cases<FirstNormalCase, 2>("first_normal");
inline const auto& first_normal_calls = reference_file.calls<FirstNormalCalled, 3, 10>("first_normal");


enum FirstLooseBuffer : int8_t { first_loose_pattern, first_loose_cursor, first_loose_cursor_rows, first_loose_record };

struct FirstLooseCase {
    const char* name{};
    oa::test::Ref pattern_arg{};
    oa::test::Ref record_arg{};
    oa::test::Ref result{};
    /// Index into first_loose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FirstLooseCalled : uint8_t { first_loose_calls_allocate, first_loose_calls_key, first_loose_calls_collect, first_loose_calls_release };

inline const auto& first_loose_cases = reference_file.cases<FirstLooseCase, 2>("first_loose");
inline const auto& first_loose_calls = reference_file.calls<FirstLooseCalled, 3, 6>("first_loose");


enum EntryAvailableBuffer : int8_t { entry_available_cursor, entry_available_cursor_rows, entry_available_record };

struct EntryAvailableCase {
    const char* name{};
    oa::test::Ref cursor_arg{};
    oa::test::Ref record_arg{};
    uint8_t result{};
};

inline const auto& entry_available_cases = reference_file.cases<EntryAvailableCase, 2>("entry_available");


enum NextAvailableBuffer : int8_t { next_available_cursor, next_available_cursor_rows, next_available_record };

struct NextAvailableCase {
    const char* name{};
    oa::test::Ref cursor_arg{};
    oa::test::Ref record_arg{};
    int32_t result{};
};

inline const auto& next_available_cases = reference_file.cases<NextAvailableCase, 2>("next_available");



// clang-format on

namespace fs = std::filesystem;

/// Checks the pattern in each case name against its candidate, including the state limit.
void check_patterns() {
    constexpr std::string_view prefix = "pattern ";
    for (const auto& sample : wildcard_cases) {
        const std::string_view pattern(sample.name);
        const auto* candidate = reinterpret_cast<const char*>(sample.candidate_chars);
        const auto matches = oa::match_wildcard(candidate, pattern.substr(prefix.size()));
        OA_CHECK(static_cast<int32_t>(matches) == sample.result);
    }
}

/// Collects the names in allocation order, including nested searches.
std::vector<std::string>
recorded_names(const auto& sample, const auto& changes, const auto& calls, auto string_space) {
    std::array<char, 256> bytes{};
    for (const auto& change : std::span(changes).subspan(sample.first_change, sample.change_count))
        bytes.at(change.offset) = static_cast<char>(change.value);

    std::vector<std::string> names;
    for (const auto& call : std::span(calls).subspan(sample.first_call, sample.call_count)) {
        if (call.called != string_space)
            continue;
        // Each string starts with its reference count and ends with a zero.
        const auto start = static_cast<std::size_t>(call.result.offset);
        const auto size = static_cast<std::size_t>(call.arguments[0].offset);
        constexpr auto count_bytes = sizeof(uint32_t);
        names.emplace_back(bytes.data() + start + count_bytes, size - count_bytes - 1);
    }
    return names;
}

/// Checks whether a search finds a first entry and which loose-file rule it uses.
void check_first(
    const oa::AssetStore& store,
    const auto& sample,
    const auto& calls,
    auto collect,
    oa::LoosePolicy policy
) {
    const auto entries = store.find(sample.name, oa::FindScope{.loose = policy});
    OA_CHECK(entries.empty() == (sample.result.offset == UINT32_MAX));
    for (const auto& call : std::span(calls).subspan(sample.first_call, sample.call_count)) {
        if (call.called == collect)
            OA_CHECK(
                (policy == oa::LoosePolicy::skip_when_keyed) == (call.arguments[2].offset != 0)
            );
    }
}

/// Checks the first slot and the end of a one-file listing.
void check_positions(const oa::AssetStore& store) {
    std::size_t index = 0;
    for (const auto& sample : entry_available_cases) {
        const auto entries = store.find(sample.name);
        OA_CHECK((index < entries.size()) == (sample.result != 0));
        ++index;
    }
    index = 0;
    for (const auto& sample : next_available_cases) {
        const auto entries = store.find(sample.name);
        OA_CHECK((index < entries.size()) == (sample.result == 0));
        ++index;
    }
}

/// Checks the count and whether the find returned a handle in the requested mode.
void check_count(
    const oa::AssetStore& store,
    const oa::AssetStore& keyed,
    const auto& sample,
    const auto& calls,
    auto loose_open
) {
    OA_CHECK(store.count_entries(sample.name, sample.directories != 0) == sample.result);
    const auto& first = calls[sample.first_call];
    const bool loose = first.called == loose_open;
    oa::FindScope scope{};
    scope.loose = loose ? oa::LoosePolicy::prefer_loose : oa::LoosePolicy::skip_when_keyed;
    const auto entries = (loose ? keyed : store).find(sample.name, scope);
    OA_CHECK(entries.empty() == (first.result.offset == UINT32_MAX));
}

/// Takes just the file names from a search in the requested scope.
std::vector<std::string>
file_names(const oa::AssetStore& store, const char* pattern, oa::LoosePolicy loose) {
    oa::FindScope scope{};
    scope.loose = loose;
    std::vector<std::string> names;
    for (const auto& entry : store.find(pattern, scope))
        if (!entry.directory)
            names.push_back(entry.name);
    return names;
}

/// Checks the two search modes, including a loose file whose name begins with a dot.
void check_lists(const oa::AssetStore& store, const oa::AssetStore& keyed) {
    for (const auto& sample : list_normal_cases) {
        const auto expected = recorded_names(
            sample, list_normal_changes, list_normal_calls, list_normal_calls_string_space
        );
        OA_CHECK(file_names(store, sample.name, oa::LoosePolicy::skip_when_keyed) == expected);
    }
    for (const auto& sample : list_loose_cases) {
        const auto expected = recorded_names(
            sample, list_loose_changes, list_loose_calls, list_loose_calls_string_space
        );
        OA_CHECK(file_names(keyed, sample.name, oa::LoosePolicy::prefer_loose) == expected);
    }
}

/// Checks search order and the spelling of the paths, including the recursive step.
void check_paths(oa::AssetStore& store) {
    std::vector<std::string> lookups;
    store.observe_lookups({&lookups, [](void* context, std::string_view name) {
                               static_cast<std::vector<std::string>*>(context)->emplace_back(name);
                           }});
    for (const auto& sample : walk_tree_cases) {
        lookups.clear();
        const auto expected = recorded_names(
            sample, walk_tree_changes, walk_tree_calls, walk_tree_calls_string_space
        );
        OA_CHECK(store.scan_recursive("maps", sample.name) == expected);
        OA_CHECK((lookups == std::vector<std::string>{"maps\\*", "maps\\Group\\*"}));
    }
    store.observe_lookups({});
}

/// Checks a single archive's directory, case-insensitive child lookup and whole-name wildcards.
void check_archive(const fs::path& root) {
    const oa::HpiWriteFile files[] = {{"Group/Leaf.TAP", {1}, 0}};
    const auto bytes = oa::write_hpi(files);
    const auto path = root / "tree.hpi";
    std::ofstream(path, std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    oa::AssetStore store(root);
    (void)store.discover(oa::kingdoms_discovery_plan());
    store.mount(path);
    for (const auto& sample : tree_match_cases) {
        std::vector<std::string> names;
        for (const auto& entry : store.find(sample.name, oa::FindScope{0, false}))
            names.push_back(entry.name);
        OA_CHECK(
            names == recorded_names(
                         sample, tree_match_changes, tree_match_calls, tree_match_calls_string_space
                     )
        );
    }
}

/// Builds a loose tree, then activates the key for a second view of it.
void check_searches(const fs::path& root) {
    const auto maps = root / "maps";
    fs::create_directories(maps / "Group");
    std::ofstream(maps / ".hidden") << "ab";
    std::ofstream(maps / "Alpha.tap") << "abc";
    std::ofstream(maps / "z.txt") << "abcd";
    std::ofstream(maps / "Group" / "Leaf.TAP") << "a";
    oa::AssetStore store(root);
    (void)store.discover(oa::kingdoms_discovery_plan());
    check_paths(store);

    constexpr char key[] = "\x30\x0c\x02\x01\x17\x02\x01\x0b\x02\x01\x02\x02\x01\x08";
    std::ofstream(root / "Kingdoms.key", std::ios::binary).write(key, sizeof key - 1);
    oa::AssetStore keyed(root);
    (void)keyed.discover(oa::kingdoms_discovery_plan());
    check_positions(store);
    for (const auto& sample : first_normal_cases)
        check_first(
            keyed,
            sample,
            first_normal_calls,
            first_normal_calls_collect,
            oa::LoosePolicy::skip_when_keyed
        );
    for (const auto& sample : first_loose_cases)
        check_first(
            keyed,
            sample,
            first_loose_calls,
            first_loose_calls_collect,
            oa::LoosePolicy::prefer_loose
        );
    for (const auto& sample : count_normal_cases)
        check_count(store, keyed, sample, count_normal_calls, count_normal_calls_loose);
    for (const auto& sample : count_loose_cases)
        check_count(store, keyed, sample, count_loose_calls, count_loose_calls_loose);
    for (const auto& sample : count_entries_cases)
        check_count(store, keyed, sample, count_entries_calls, count_entries_calls_loose);
    check_lists(store, keyed);
}

} // namespace

int main() {
    check_patterns();
    const auto root = oa::test::make_scratch_directory("kingdoms-directory");
    check_searches(root);
    check_archive(root);
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
