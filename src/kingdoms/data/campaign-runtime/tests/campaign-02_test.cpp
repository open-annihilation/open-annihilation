// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign book cleanup, file probes and their remembered answers.

#include "oa/kingdoms/data/campaign_runtime.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string_view>
#include <type_traits>

namespace {

using namespace oa::kingdoms::data::campaign_runtime::progress;
using oa::kingdoms::KingdomsStringObject;
using oa::kingdoms::oa_ref32;

// Reference cases, generated: set gpphmxpxsq, 7 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExpansionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExpansionCase {
    const char* name{};
    uint8_t checked{};
    uint8_t available{};
    uint8_t disabled{};
    uint8_t result{};
    bool checked_written{};
    uint8_t checked_after{};
    bool available_written{};
    uint8_t available_after{};
    bool disabled_written{};
    uint8_t disabled_after{};
    /// Index into expansion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ExpansionCase expansion_cases[] = {
    {"both files", 0u, 77u, 0u, 1u, true, 1u, true, 1u, false, 0, 0, 4},
    {"missing alternate", 0u, 77u, 0u, 0u, true, 1u, true, 0u, false, 0, 4, 3},
    {"missing book", 0u, 77u, 0u, 0u, true, 1u, true, 0u, false, 0, 7, 1},
    {"disabled", 0u, 77u, 128u, 0u, true, 1u, true, 0u, false, 0, 8, 0},
    {"cached true", 1u, 1u, 1u, 1u, false, 0, false, 0, false, 0, 8, 0},
    {"cached false", 1u, 0u, 0u, 0u, false, 0, false, 0, false, 0, 8, 0},
    {"cached byte", 128u, 255u, 0u, 255u, false, 0, false, 0, false, 0, 8, 0},
};

enum ExpansionCalled : uint8_t { expansion_calls_open, expansion_calls_close };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExpansionCall {
    ExpansionCalled called{};
    uint8_t argument_count{};
    ExpansionRef arguments[1]{};
    ExpansionRef result{};
};

inline constexpr ExpansionCall expansion_calls[] = {
    {expansion_calls_open, 1, {{-2, 0}}, {-1, 256}},
    {expansion_calls_close, 1, {{-1, 256}}, {-1, 0}},
    {expansion_calls_open, 1, {{-2, 0}}, {-1, 513}},
    {expansion_calls_close, 1, {{-1, 513}}, {-1, 0}},
    {expansion_calls_open, 1, {{-2, 0}}, {-1, 257}},
    {expansion_calls_close, 1, {{-1, 257}}, {-1, 0}},
    {expansion_calls_open, 1, {{-2, 0}}, {-1, 0}},
    {expansion_calls_open, 1, {{-2, 0}}, {-1, 0}},
};

// End of reference cases gpphmxpxsq.
// Reference cases, generated: set jytxwswrwj, 3 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProbeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProbeCase {
    const char* name{};
    uint8_t checked{};
    uint8_t available{};
    uint8_t result{};
    bool checked_written{};
    uint8_t checked_after{};
    bool available_written{};
    uint8_t available_after{};
    /// Index into probe_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProbeCase probe_cases[] = {
    {"paths before open", 0u, 77u, 1u, true, 1u, true, 1u, 0, 7},
    {"switch byte", 0u, 77u, 0u, true, 1u, true, 0u, 7, 1},
    {"cached", 1u, 77u, 77u, false, 0, false, 0, 8, 0},
};

enum ProbeCalled : uint8_t {
    probe_calls_disabled,
    probe_calls_path,
    probe_calls_open,
    probe_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProbeCall {
    ProbeCalled called{};
    uint8_t argument_count{};
    ProbeRef arguments[5]{};
    ProbeRef result{};
};

inline constexpr ProbeCall probe_calls[] = {
    {probe_calls_disabled, 0, {}, {-1, 256}},
    {probe_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {probe_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {probe_calls_open, 1, {{-2, 0}}, {-1, 515}},
    {probe_calls_close, 1, {{-1, 515}}, {-1, 0}},
    {probe_calls_open, 1, {{-2, 0}}, {-1, 777}},
    {probe_calls_close, 1, {{-1, 777}}, {-1, 0}},
    {probe_calls_disabled, 0, {}, {-1, 257}},
};

// End of reference cases jytxwswrwj.
// Reference cases, generated: set tsnjsgwpwv, 7 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t {
    release_head,
    release_first,
    release_second,
    release_missions,
    release_empty,
    release_mission,
    release_entries,
    release_entry,
    release_player,
    release_title,
    release_chapter,
    release_a,
    release_b,
    release_c,
    release_d
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    const char* name{};
    ReleaseRef head_next{};
    ReleaseRef head_previous{};
    ReleaseRef first_next{};
    ReleaseRef first_previous{};
    ReleaseRef first_title{};
    ReleaseRef first_missions{};
    uint32_t first_count{};
    uint32_t first_length0{};
    uint32_t first_capacity0{};
    ReleaseRef second_next{};
    ReleaseRef second_previous{};
    ReleaseRef second_missions{};
    ReleaseRef missions_next{};
    ReleaseRef missions_previous{};
    ReleaseRef empty_next{};
    ReleaseRef empty_previous{};
    ReleaseRef mission_next{};
    ReleaseRef mission_previous{};
    ReleaseRef mission_title{};
    ReleaseRef mission_entries{};
    uint32_t mission_count{};
    uint32_t mission_length0{};
    uint32_t mission_capacity0{};
    ReleaseRef entries_next{};
    ReleaseRef entries_previous{};
    ReleaseRef entry_next{};
    ReleaseRef entry_previous{};
    ReleaseRef entry_text0{};
    ReleaseRef entry_text1{};
    ReleaseRef entry_text2{};
    ReleaseRef entry_text3{};
    uint32_t entry_length0{};
    uint32_t entry_capacity0{};
    uint32_t entry_length1{};
    uint32_t entry_capacity1{};
    uint32_t entry_length2{};
    uint32_t entry_capacity2{};
    uint32_t entry_length3{};
    uint32_t entry_capacity3{};
    uint8_t player_shares{};
    uint8_t title_shares{};
    uint8_t chapter_shares{};
    uint8_t a_shares{};
    uint8_t b_shares{};
    uint8_t c_shares{};
    uint8_t d_shares{};
    uint8_t flags{};
    ReleaseRef characters{};
    uint32_t length{};
    uint32_t capacity{};
    ReleaseRef sentinel{};
    uint32_t count{};
    uint32_t current{};
    bool flags_written{};
    uint8_t flags_after{};
    bool length_written{};
    uint32_t length_after{};
    bool capacity_written{};
    uint32_t capacity_after{};
    bool count_written{};
    uint32_t count_after{};
    bool current_written{};
    uint32_t current_after{};
    /// Index into release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {"already released",
     {release_head, 0},
     {release_head, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     129u,
     {release_player, 1},
     5u,
     15u,
     {release_head, 0},
     7u,
     19u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     0,
     0,
     0},
    {"no player",
     {release_head, 0},
     {release_head, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {-1, 0},
     5u,
     15u,
     {release_head, 0},
     9u,
     19u,
     true,
     129u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     false,
     0,
     0,
     0,
     0,
     1},
    {"sole owner",
     {release_head, 0},
     {release_head, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {release_player, 1},
     5u,
     15u,
     {release_head, 0},
     0u,
     19u,
     true,
     129u,
     true,
     0u,
     true,
     0u,
     false,
     0,
     false,
     0,
     0,
     0,
     1,
     2},
    {"unshared",
     {release_head, 0},
     {release_head, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     255u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {release_player, 1},
     5u,
     15u,
     {release_head, 0},
     0u,
     19u,
     true,
     129u,
     true,
     0u,
     true,
     0u,
     false,
     0,
     false,
     0,
     0,
     0,
     3,
     2},
    {"one other owner",
     {release_head, 0},
     {release_head, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {release_player, 1},
     5u,
     15u,
     {release_head, 0},
     0u,
     19u,
     true,
     129u,
     true,
     0u,
     true,
     0u,
     false,
     0,
     false,
     0,
     0,
     1,
     5,
     1},
    {"many owners",
     {release_head, 0},
     {release_head, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     254u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {release_player, 1},
     5u,
     15u,
     {release_head, 0},
     0u,
     19u,
     true,
     129u,
     true,
     0u,
     true,
     0u,
     false,
     0,
     false,
     0,
     1,
     1,
     6,
     1},
    {"two books",
     {release_first, 0},
     {release_second, 0},
     {release_second, 0},
     {release_head, 0},
     {release_title, 1},
     {release_missions, 0},
     1u,
     4u,
     9u,
     {release_head, 0},
     {release_first, 0},
     {release_empty, 0},
     {release_mission, 0},
     {release_mission, 0},
     {release_empty, 0},
     {release_empty, 0},
     {release_missions, 0},
     {release_missions, 0},
     {release_chapter, 1},
     {release_entries, 0},
     1u,
     4u,
     9u,
     {release_entry, 0},
     {release_entry, 0},
     {release_entries, 0},
     {release_entries, 0},
     {release_a, 1},
     {release_b, 1},
     {release_c, 1},
     {release_d, 1},
     4u,
     9u,
     4u,
     9u,
     4u,
     9u,
     4u,
     9u,
     2u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     2u,
     {release_player, 1},
     5u,
     15u,
     {release_head, 0},
     2u,
     19u,
     true,
     3u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     false,
     0,
     2,
     46,
     7,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseChange release_changes[] = {
    {release_player, 0, 0x00},   {release_player, 0, 0xfd},   {release_head, 1, 0x10},
    {release_head, 5, 0x10},     {release_first, 12, 0x00},   {release_first, 13, 0x00},
    {release_first, 15, 0x00},   {release_first, 16, 0x00},   {release_first, 20, 0x00},
    {release_first, 29, 0x00},   {release_first, 31, 0x00},   {release_first, 32, 0x00},
    {release_second, 5, 0x10},   {release_second, 29, 0x00},  {release_second, 31, 0x00},
    {release_missions, 1, 0x13}, {release_missions, 5, 0x13}, {release_mission, 12, 0x00},
    {release_mission, 13, 0x00}, {release_mission, 15, 0x00}, {release_mission, 16, 0x00},
    {release_mission, 20, 0x00}, {release_mission, 33, 0x00}, {release_mission, 35, 0x00},
    {release_mission, 36, 0x00}, {release_entries, 1, 0x16},  {release_entries, 5, 0x16},
    {release_entry, 12, 0x00},   {release_entry, 13, 0x00},   {release_entry, 15, 0x00},
    {release_entry, 16, 0x00},   {release_entry, 20, 0x00},   {release_entry, 28, 0x00},
    {release_entry, 29, 0x00},   {release_entry, 31, 0x00},   {release_entry, 32, 0x00},
    {release_entry, 36, 0x00},   {release_entry, 44, 0x00},   {release_entry, 45, 0x00},
    {release_entry, 47, 0x00},   {release_entry, 48, 0x00},   {release_entry, 52, 0x00},
    {release_entry, 60, 0x00},   {release_entry, 61, 0x00},   {release_entry, 63, 0x00},
    {release_entry, 64, 0x00},   {release_entry, 68, 0x00},   {release_player, 0, 0x01},
};

enum ReleaseCalled : uint8_t { release_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[1]{};
    ReleaseRef result{};
};

inline constexpr ReleaseCall release_calls[] = {
    {release_calls_free, 1, {{release_head, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_head, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_player, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_head, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_player, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_head, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_head, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_d, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_c, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_b, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_a, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_entry, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_entries, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_chapter, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_mission, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_missions, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_title, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_first, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_empty, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_second, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_head, 0}}, {-1, 0}},
};
// End of reference cases tsnjsgwpwv.

struct Files {
    ExpansionCache cache{};
    uint8_t disabled{};
    std::span<const ExpansionCall> files{};
    std::span<const ProbeCall> probes{};
    unsigned builds{};
    unsigned opens{};

    const ProbeCall& next(ProbeCalled kind, int count) {
        OA_CHECK(!probes.empty());
        if (probes.empty())
            std::abort();
        const auto& call = probes.front();
        probes = probes.subspan(1);
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == count);
        return call;
    }

    static uint8_t option(void* context) {
        auto& f = *static_cast<Files*>(context);
        OA_CHECK(f.cache.checked == 1);
        OA_CHECK(f.cache.available == 77);
        return f.probes.empty()
                   ? f.disabled
                   : static_cast<uint8_t>(f.next(probe_calls_disabled, 0).result.offset);
    }

    static void path(
        void* context,
        const char* variant,
        std::span<char> out,
        const char* directory,
        const char* stem,
        const char* extension
    ) {
        auto& f = *static_cast<Files*>(context);
        if (!f.probes.empty()) {
            const auto& call = f.next(probe_calls_path, 5);
            OA_CHECK(call.arguments[0].offset == 0 && variant == nullptr);
            OA_CHECK(call.arguments[1].buffer == -2 && out.size() == 256);
            OA_CHECK(call.arguments[2].buffer == -3 && std::string_view(directory) == "camps");
            OA_CHECK(
                call.arguments[3].buffer == -3 &&
                std::string_view(stem) == (f.builds ? "IPalt" : "the iron plague")
            );
            OA_CHECK(call.arguments[4].buffer == -3 && std::string_view(extension) == "tdf");
        }
        ++f.builds;
        std::snprintf(out.data(), out.size(), "%s\\%s.%s", directory, stem, extension);
    }

    static oa_ref32 open(void* context, const char* name) {
        auto& f = *static_cast<Files*>(context);
        OA_CHECK(f.builds == 2);
        OA_CHECK(
            std::string_view(name) == (f.opens ? "camps\\IPalt.tdf" : "camps\\the iron plague.tdf")
        );
        ++f.opens;
        if (!f.probes.empty()) {
            const auto& call = f.next(probe_calls_open, 1);
            OA_CHECK(call.arguments[0].buffer == -2);
            return static_cast<oa_ref32>(call.result.offset);
        }
        OA_CHECK(!f.files.empty());
        if (f.files.empty())
            return 0;
        const auto& call = f.files.front();
        f.files = f.files.subspan(1);
        OA_CHECK(call.called == expansion_calls_open && call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == -2);
        return static_cast<oa_ref32>(call.result.offset);
    }

    static void close(void* context, oa_ref32 file) {
        auto& f = *static_cast<Files*>(context);
        OA_CHECK(f.cache.available == 77);
        if (!f.probes.empty()) {
            OA_CHECK(f.next(probe_calls_close, 1).arguments[0].offset == file);
        } else {
            OA_CHECK(!f.files.empty());
            if (f.files.empty())
                return;
            const auto& call = f.files.front();
            f.files = f.files.subspan(1);
            OA_CHECK(call.called == expansion_calls_close && call.argument_count == 1);
            OA_CHECK(call.arguments[0].offset == file);
        }
    }

    template <typename Case>
    void check(const Case& c) {
        cache = {c.checked, c.available};
        const ExpansionHooks hooks{this, option, path, open, close};
        OA_CHECK(campaign_has_iron_plague(cache, hooks) == c.result);
        OA_CHECK(cache.checked == (c.checked_written ? c.checked_after : c.checked));
        OA_CHECK(cache.available == (c.available_written ? c.available_after : c.available));
        OA_CHECK(files.empty() && probes.empty());
        OA_CHECK(builds == (opens ? 2u : 0u));
        OA_CHECK(campaign_has_iron_plague(cache, {}) == c.result);
    }
};

void test_expansion() {
    for (const auto& c : expansion_cases) {
        Files f{};
        f.disabled = c.disabled;
        f.files = std::span(expansion_calls).subspan(c.first_call, c.call_count);
        f.check(c);
        OA_CHECK(f.disabled == (c.disabled_written ? c.disabled_after : c.disabled));
    }
    for (const auto& c : probe_cases) {
        Files f{};
        f.probes = std::span(probe_calls).subspan(c.first_call, c.call_count);
        f.check(c);
    }
}

constexpr size_t buffers = release_d + 1;
using Image = std::array<uint8_t, 72>;

/// Observe the bytes while the allocation is still live.
struct Allocation {
    void* block{};
    size_t size{};
    Image before{};
    Image after{};
};

struct Allocations {
    Allocation blocks[buffers]{};
    size_t order[buffers]{};
    size_t count{};
    const CampaignBooks* set{};
    const uint8_t* flags{};
    uint8_t lifetime{};
    uint32_t books_left[buffers]{};

    void capture(void* block) {
        for (size_t i = 0; i < buffers; ++i) {
            auto& a = blocks[i];
            if (a.block == block) {
                if (!count)
                    lifetime = *flags;
                books_left[i] = set->books.count;
                order[count++] = i;
                std::memcpy(a.after.data(), block, a.size);
                a.block = nullptr;
                break;
            }
        }
    }

    template <typename T>
    T* make(ReleaseBuffer index, T value) {
        T* p = ::new (::operator new(sizeof(T))) T(value);
        auto& a = blocks[index];
        a.block = p;
        a.size = sizeof(T);
        std::memcpy(a.before.data(), p, a.size);
        return p;
    }

    ~Allocations() {
        for (auto& a : blocks)
            ::operator delete(a.block);
    }
};

Allocations* watching{};

oa_ref32 slot(ReleaseRef ref) {
    return static_cast<oa_ref32>(ref.buffer + 1);
}

KingdomsStringObject text(ReleaseRef ref, uint32_t length, uint32_t capacity) {
    return {0, {}, slot(ref), length, capacity};
}

/// Expand the fixture's compact slots to the corresponding buffer tokens
/// before comparing byte changes. Each text begins after its share byte.
oa_ref32 token(oa_ref32 id) {
    if (!id)
        return 0;
    const auto index = id - 1;
    constexpr oa_ref32 first_buffer = 0x38001000u;
    constexpr oa_ref32 stride = 256;
    return first_buffer + stride * index + (index >= release_player ? 1u : 0u);
}

template <typename T>
Image bytes_of(const Image& image) {
    T node{};
    std::memcpy(&node, image.data(), sizeof node);
    node.links.next = token(node.links.next);
    node.links.previous = token(node.links.previous);
    if constexpr (std::is_same_v<T, EntryNode>) {
        for (auto& t : node.texts)
            t.characters = token(t.characters);
    } else {
        node.name.characters = token(node.name.characters);
        if constexpr (std::is_same_v<T, BookNode>)
            node.missions.sentinel = token(node.missions.sentinel);
        else
            node.entries.sentinel = token(node.entries.sentinel);
    }
    Image out{};
    std::memcpy(out.data(), &node, sizeof node);
    return out;
}

Image buffer_bytes(size_t index, const Image& image) {
    if (index <= release_second)
        return bytes_of<BookNode>(image);
    if (index <= release_mission)
        return bytes_of<MissionNode>(image);
    if (index <= release_entry)
        return bytes_of<EntryNode>(image);
    return image;
}

void test_release(const ReleaseCase& c) {
    Allocations memory{};
    BookNode* books[buffers + 1]{};
    MissionNode* missions[buffers + 1]{};
    EntryNode* entries[buffers + 1]{};
    char* characters[buffers + 1]{};
    CampaignStore store{books, missions, entries, characters};
    books[release_head + 1] =
        memory.make(release_head, BookNode{{slot(c.head_next), slot(c.head_previous)}});
    books[release_first + 1] = memory.make(
        release_first,
        BookNode{
            {slot(c.first_next), slot(c.first_previous)},
            text(c.first_title, c.first_length0, c.first_capacity0),
            {{}, slot(c.first_missions), c.first_count}
        }
    );
    books[release_second + 1] = memory.make(
        release_second,
        BookNode{
            {slot(c.second_next), slot(c.second_previous)}, {}, {{}, slot(c.second_missions), 0}
        }
    );
    missions[release_missions + 1] = memory.make(
        release_missions, MissionNode{{slot(c.missions_next), slot(c.missions_previous)}}
    );
    missions[release_empty + 1] =
        memory.make(release_empty, MissionNode{{slot(c.empty_next), slot(c.empty_previous)}});
    missions[release_mission + 1] = memory.make(
        release_mission,
        MissionNode{
            {slot(c.mission_next), slot(c.mission_previous)},
            text(c.mission_title, c.mission_length0, c.mission_capacity0),
            0,
            {{}, slot(c.mission_entries), c.mission_count}
        }
    );
    entries[release_entries + 1] =
        memory.make(release_entries, EntryNode{{slot(c.entries_next), slot(c.entries_previous)}});
    entries[release_entry + 1] = memory.make(
        release_entry,
        EntryNode{
            {slot(c.entry_next), slot(c.entry_previous)},
            {text(c.entry_text0, c.entry_length0, c.entry_capacity0),
             text(c.entry_text1, c.entry_length1, c.entry_capacity1),
             text(c.entry_text2, c.entry_length2, c.entry_capacity2),
             text(c.entry_text3, c.entry_length3, c.entry_capacity3)}
        }
    );
    const uint8_t shares[]{
        c.player_shares,
        c.title_shares,
        c.chapter_shares,
        c.a_shares,
        c.b_shares,
        c.c_shares,
        c.d_shares
    };
    for (size_t i = 0; i < std::size(shares); ++i) {
        const auto index = static_cast<ReleaseBuffer>(release_player + i);
        auto* block = memory.make(index, std::array<uint8_t, 32>{shares[i]});
        characters[index + 1] = reinterpret_cast<char*>(block->data() + 1);
    }

    uint8_t flags = c.flags;
    CampaignBooks set{
        text(c.characters, c.length, c.capacity), {{}, slot(c.sentinel), c.count}, c.current
    };
    set.player.lead = 87;
    set.books.header[0] = 71;
    memory.set = &set;
    memory.flags = &flags;
    watching = &memory;
    campaign_free_file_list(flags, set, store);
    watching = nullptr;
    OA_CHECK(flags == (c.flags_written ? c.flags_after : c.flags));
    OA_CHECK(set.books.sentinel == (c.flags_written ? 0 : slot(c.sentinel)));
    OA_CHECK(set.books.count == (c.count_written ? c.count_after : c.count));
    OA_CHECK(set.current == (c.current_written ? c.current_after : c.current));
    OA_CHECK(set.player.characters == (c.flags_written ? 0 : slot(c.characters)));
    OA_CHECK(set.player.length == (c.length_written ? c.length_after : c.length));
    OA_CHECK(set.player.capacity == (c.capacity_written ? c.capacity_after : c.capacity));
    OA_CHECK(set.player.lead == 87 && set.books.header[0] == 71);
    OA_CHECK(memory.count == c.call_count);
    if (memory.count)
        OA_CHECK(memory.lifetime == c.flags_after);
    if (c.first_missions.buffer >= 0) {
        // Each removal drops the count after the book itself is freed.
        OA_CHECK(memory.books_left[release_first] == 2);
        OA_CHECK(memory.books_left[release_second] == 1);
        OA_CHECK(memory.books_left[release_head] == 0);
    }
    for (size_t i = 0; i < c.call_count; ++i) {
        const auto& call = release_calls[c.first_call + i];
        OA_CHECK(call.called == release_calls_free && call.argument_count == 1);
        OA_CHECK(call.arguments[0].offset == 0);
        OA_CHECK(memory.order[i] == static_cast<size_t>(call.arguments[0].buffer));
    }
    for (size_t i = 0; i < buffers; ++i) {
        auto& a = memory.blocks[i];
        auto expected = buffer_bytes(i, a.before);
        for (const auto& change :
             std::span(release_changes).subspan(c.first_change, c.change_count))
            if (static_cast<size_t>(change.buffer) == i)
                expected[change.offset] = change.value;
        if (a.block)
            std::memcpy(a.after.data(), a.block, a.size);
        OA_CHECK(buffer_bytes(i, a.after) == expected);
        if (i <= release_second)
            OA_CHECK(books[i + 1] == a.block);
        else if (i <= release_mission)
            OA_CHECK(missions[i + 1] == a.block);
        else if (i <= release_entry)
            OA_CHECK(entries[i + 1] == a.block);
        else if (!a.block || (i == release_player && c.flags_written && c.characters.buffer >= 0))
            OA_CHECK(characters[i + 1] == nullptr);
    }
    const auto before = set;
    campaign_free_file_list(flags, set, {});
    OA_CHECK(std::memcmp(&before, &set, sizeof set) == 0);
}

} // namespace

void* operator new(std::size_t size) {
    if (void* p = std::malloc(size ? size : 1))
        return p;
    throw std::bad_alloc();
}

void operator delete(void* p) noexcept {
    if (p && watching)
        watching->capture(p);
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
    ::operator delete(p);
}

int main() {
    const auto pending = not_implemented_routines();
    OA_CHECK(pending.size() == 1 && pending.front() == "tdf_load_campaign_directory");
    test_expansion();
    for (const auto& c : release_cases)
        test_release(c);
    return oa::test::check_exit_status();
}
