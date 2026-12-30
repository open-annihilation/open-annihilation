// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks renderer updates, effect palettes, marker vertices and statistics.
#include "oa/kingdoms/present/core/renderer_resources.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/core/tests/cases/renderer_resources_test.txt"};

enum CopyBuffer : int8_t { copy_effect, copy_source, copy_device };

struct CopyCase {
    oa::test::Ref effect_arg{};
    oa::test::Ref source_arg{};
    uint32_t effect_start{};
    uint32_t effect_mid{};
    uint32_t effect_last{};
    uint32_t effect_handle{};
    uint32_t source_start{};
    uint32_t source_mid{};
    uint32_t source_last{};
    oa::test::Ref result{};
    /// Index into copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CopyCalled : uint8_t { copy_calls_renderer, copy_calls_lock, copy_calls_unlock, copy_calls_create };

inline const auto& copy_cases = reference_file.cases<CopyCase, 1>("copy");
inline const auto& copy_changes = reference_file.changes<14>("copy");
inline const auto& copy_calls = reference_file.calls<CopyCalled, 2, 5>("copy");

struct CountsCase {
    uint8_t enabled{};
    int32_t min_x{};
    int32_t min_y{};
    int32_t max_x{};
    int32_t max_y{};
    int32_t polys{};
    int32_t shadows{};
    int32_t total_x{};
    int32_t total_y{};
    int32_t most_polys{};
    int32_t most_shadows{};
    int32_t textures{};
    int32_t most_textures{};
    int32_t bytes{};
    int32_t most_bytes{};
    int32_t changed{};
    int32_t most_changed{};
    int32_t changed_bytes{};
    int32_t most_changed_bytes{};
    bool min_x_written{};
    int32_t min_x_after{};
    bool min_y_written{};
    int32_t min_y_after{};
    bool max_x_written{};
    int32_t max_x_after{};
    bool max_y_written{};
    int32_t max_y_after{};
    bool polys_written{};
    int32_t polys_after{};
    bool shadows_written{};
    int32_t shadows_after{};
    bool total_x_written{};
    int32_t total_x_after{};
    bool total_y_written{};
    int32_t total_y_after{};
    bool most_polys_written{};
    int32_t most_polys_after{};
    bool most_shadows_written{};
    int32_t most_shadows_after{};
    bool changed_written{};
    int32_t changed_after{};
    bool most_changed_written{};
    int32_t most_changed_after{};
    bool changed_bytes_written{};
    int32_t changed_bytes_after{};
    bool most_changed_bytes_written{};
    int32_t most_changed_bytes_after{};
    /// Index into counts_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CountsCalled : uint8_t { counts_calls_font, counts_calls_lock, counts_calls_unlock, counts_calls_line };

inline const auto& counts_cases = reference_file.cases<CountsCase, 5>("counts");
inline const auto& counts_calls = reference_file.calls<CountsCalled, 6, 44>("counts");

enum MarkerBuffer : int8_t { marker_game, marker_device };

struct MarkerCase {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    int32_t alpha{};
    uint32_t game_texture{};
    oa::test::Ref world{};
    /// Index into marker_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MarkerCalled : uint8_t { marker_calls_renderer, marker_calls_lock, marker_calls_unlock, marker_calls_query, marker_calls_mode, marker_calls_quad, marker_calls_state, marker_calls_fan };

inline const auto& marker_cases = reference_file.cases<MarkerCase, 5>("marker");
inline const auto& marker_calls = reference_file.calls<MarkerCalled, 4, 50>("marker");

enum SettingsBuffer : int8_t { settings_display };

struct SettingsCase {
    uint32_t display_key{};
    /// Index into settings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into settings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SettingsCalled : uint8_t { settings_calls_open, settings_calls_find, settings_calls_read, settings_calls_display };

inline const auto& settings_cases = reference_file.cases<SettingsCase, 4>("settings");
inline const auto& settings_changes = reference_file.changes<2>("settings");
inline const auto& settings_calls = reference_file.calls<SettingsCalled, 3, 11>("settings");

enum PieceReleaseBuffer : int8_t { piece_release_piece, piece_release_game, piece_release_device };

struct PieceReleaseCase {
    oa::test::Ref piece_arg{};
    uint32_t piece_user{};
    uint32_t piece_resource{};
    uint32_t piece_state{};
    uint32_t game_cache{};
    oa::test::Ref world{};
    /// Index into piece_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into piece_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PieceReleaseCalled : uint8_t { piece_release_calls_detach, piece_release_calls_renderer, piece_release_calls_lock, piece_release_calls_unlock, piece_release_calls_release };

inline const auto& piece_release_cases = reference_file.cases<PieceReleaseCase, 4>("piece_release");
inline const auto& piece_release_changes = reference_file.changes<18>("piece_release");
inline const auto& piece_release_calls = reference_file.calls<PieceReleaseCalled, 2, 12>("piece_release");

// clang-format on

constexpr const char* overlay_lines[] = {
    "Polys rendered : 1 ( 0 shadow ) ( max 48x72, min 12x-19, avg -50x27 )",
    "Max polys rendered : 3 ( 3 shadow )",
    "Current textures : 65 ( 321 bytes )",
    "Changed textures : 3 ( 42 bytes )",
    "Max textures : 84 ( 766 bytes )",
    "Max changed textures : 4 ( 100 bytes )",
    "Polys rendered : 0 ( 9 shadow ) ( max -1x-1, min -1x-1, avg 0x0 )",
    "Max polys rendered : 3 ( 9 shadow )",
    "Current textures : 65 ( 321 bytes )",
    "Changed textures : 1 ( 7812 bytes )",
    "Max textures : 84 ( 766 bytes )",
    "Max changed textures : 4 ( 7812 bytes )",
    "Polys rendered : 7 ( 2 shadow ) ( max 48x72, min 12x-19, avg -7x3 )",
    "Max polys rendered : 7 ( 3 shadow )",
    "Current textures : 65 ( 321 bytes )",
    "Changed textures : 17 ( 34 bytes )",
    "Max textures : 84 ( 766 bytes )",
    "Max changed textures : 17 ( 100 bytes )",
    "Polys rendered : 3 ( 3 shadow ) ( max 48x72, min 12x-19, avg -16x9 )",
    "Max polys rendered : 3 ( 3 shadow )",
    "Current textures : 65 ( 321 bytes )",
    "Changed textures : 4 ( 100 bytes )",
    "Max textures : 84 ( 766 bytes )",
    "Max changed textures : 4 ( 100 bytes )",
};

// The marker positions and diffuse colours in drawing order.
struct Corner {
    float x{};
    float y{};
    uint32_t colour{};
};

constexpr Corner corners[] = {
    {16.0f, -28.0f, 0x00ffffffu},
    {23.0f, -28.0f, 0x00ffffffu},
    {23.0f, -11.0f, 0x9dffffffu},
    {16.0f, -11.0f, 0x00ffffffu},
    {23.0f, -28.0f, 0x00ffffffu},
    {30.0f, -28.0f, 0x00ffffffu},
    {30.0f, -11.0f, 0x00ffffffu},
    {23.0f, -11.0f, 0x9dffffffu},
    {23.0f, -11.0f, 0x9dffffffu},
    {30.0f, -11.0f, 0x00ffffffu},
    {30.0f, 6.0f, 0x00ffffffu},
    {23.0f, 6.0f, 0x00ffffffu},
    {16.0f, -11.0f, 0x00ffffffu},
    {23.0f, -11.0f, 0x9dffffffu},
    {23.0f, 6.0f, 0x00ffffffu},
    {16.0f, 6.0f, 0x00ffffffu},
    {23.0f, -11.0f, 0x7fffffffu},
    {36.0f, -11.0f, 0x00ffffffu},
    {34.0499992f, 3.22313309f, 0x00ffffffu},
    {28.8500004f, 13.1117725f, 0x00ffffffu},
    {23.0f, 16.0f, 0x00ffffffu},
    {17.1499996f, 13.1117725f, 0x00ffffffu},
    {11.9499998f, 3.22313309f, 0x00ffffffu},
    {10.0f, -11.0f, 0x00ffffffu},
    {11.9499998f, -25.2231331f, 0x00ffffffu},
    {17.1499996f, -35.1117706f, 0x00ffffffu},
    {23.0f, -38.0f, 0x00ffffffu},
    {28.8500004f, -35.1117706f, 0x00ffffffu},
    {34.0499992f, -25.2231331f, 0x00ffffffu},
    {36.0f, -11.0f, 0x00ffffffu},
    {2.14748365e+09f, 2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, 2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0xffffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, 2.14748365e+09f, 0x00ffffffu},
    {-2.14748365e+09f, 2.14748365e+09f, 0x00ffffffu},
    {-2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0xffffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0xffffffffu},
    {-2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {-2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0xffffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {0.0f, 0.0f, 0x00ffffffu},
    {1.0f, 0.0f, 0x00ffffffu},
    {0.850000024f, 0.526782691f, 0x00ffffffu},
    {0.449999988f, 0.893028617f, 0x00ffffffu},
    {0.0f, 1.0f, 0x00ffffffu},
    {-0.449999988f, 0.893028617f, 0x00ffffffu},
    {-0.850000024f, 0.526782691f, 0x00ffffffu},
    {-1.0f, 0.0f, 0x00ffffffu},
    {-0.850000024f, -0.526782691f, 0x00ffffffu},
    {-0.449999988f, -0.893028617f, 0x00ffffffu},
    {0.0f, -1.0f, 0x00ffffffu},
    {0.449999988f, -0.893028617f, 0x00ffffffu},
    {0.850000024f, -0.526782691f, 0x00ffffffu},
    {1.0f, 0.0f, 0x00ffffffu},
    {17931312.0f, -19234568.0f, 0x4fffffffu},
    {35388104.0f, -19234568.0f, 0x00ffffffu},
    {32769584.0f, -8763948.0f, 0x00ffffffu},
    {25786868.0f, -1484245.0f, 0x00ffffffu},
    {17931312.0f, 641976.0f, 0x00ffffffu},
    {10075758.0f, -1484245.0f, 0x00ffffffu},
    {3093042.0f, -8763948.0f, 0x00ffffffu},
    {474524.0f, -19234568.0f, 0x00ffffffu},
    {3093042.0f, -29705186.0f, 0x00ffffffu},
    {10075758.0f, -36984888.0f, 0x00ffffffu},
    {17931312.0f, -39111112.0f, 0x00ffffffu},
    {25786868.0f, -36984888.0f, 0x00ffffffu},
    {32769584.0f, -29705186.0f, 0x00ffffffu},
    {35388104.0f, -19234568.0f, 0x00ffffffu},
};

template <class T, class C>
auto changes(const T& c, const C* data) {
    return std::span(data + c.first_change, c.change_count);
}

template <class T, class C>
auto calls(const T& c, const C* data) {
    return std::span(data + c.first_call, c.call_count);
}

struct Device {
    std::vector<std::string> events{};
    std::vector<uint32_t> handles{};
    std::vector<uint16_t> samples{};
    std::vector<MarkerVertex> vertices{};
    std::vector<std::pair<int32_t, int32_t>> states{};
    std::array<uint32_t, 256> colours{};
    uint32_t prior_handle{};
    uint32_t result{};
    int32_t capability{};
    int32_t mode{};
    int32_t primitive{};
    PictureCache* cache{};
    PictureCache at_unlock{};

    static Device& self(void* context) { return *static_cast<Device*>(context); }

    PictureHooks hooks() {
        PictureHooks api{};
        api.context = this;
        api.lock = [](void* p) { self(p).events.emplace_back("lock"); };
        api.unlock = [](void* p) {
            auto& d = self(p);
            d.events.emplace_back("unlock");
            if (d.cache)
                d.at_unlock = *d.cache;
        };
        api.upload = [](void* p,
                        int32_t kind,
                        int32_t width,
                        int32_t height,
                        const uint16_t* pixels,
                        uint32_t flags,
                        oa_ref32 palette) {
            auto& d = self(p);
            d.events.emplace_back("upload");
            OA_CHECK(kind == 2 && width == 3 && height == 2 && flags == 0 && palette == 0);
            d.samples.assign(pixels, pixels + width * height);
            return d.result;
        };
        api.release = [](void* p, oa_ref32& handle) {
            self(p).events.emplace_back("release");
            self(p).handles.push_back(handle);
            handle = 0;
        };
        api.create_palette = [](void* p, const KingdomsEffect& effect) {
            auto& d = self(p);
            d.events.emplace_back("create");
            d.prior_handle = effect.palette_handle;
            std::memcpy(d.colours.data(), effect.palette, sizeof effect.palette);
            return d.result;
        };
        api.release_palette = [](void* p, KingdomsEffect& effect) {
            self(p).events.emplace_back("release");
            const uint32_t handle = effect.palette_handle;
            self(p).handles.push_back(handle);
            effect.palette_handle = 0;
        };
        api.refresh = [](void* p, oa_ref32 handle) {
            self(p).events.emplace_back("refresh");
            self(p).handles.push_back(handle);
        };
        api.query = [](void* p, int32_t what) {
            self(p).events.emplace_back("query");
            OA_CHECK(what == 4);
            return self(p).capability;
        };
        api.mode = [](void* p, int32_t value) {
            self(p).events.emplace_back("mode");
            self(p).mode = value;
        };
        api.quad = [](void* p, oa_ref32 handle, std::span<const MarkerVertex, 4> quad) {
            auto& d = self(p);
            d.events.emplace_back("quad");
            d.handles.push_back(handle);
            d.vertices.insert(d.vertices.end(), quad.begin(), quad.end());
        };
        api.state = [](void* p, int32_t key, int32_t value) {
            self(p).events.emplace_back("state");
            self(p).states.emplace_back(key, value);
        };
        api.fan = [](void* p, int32_t primitive, std::span<const MarkerVertex> fan) {
            auto& d = self(p);
            d.events.emplace_back("fan");
            d.primitive = primitive;
            d.vertices.assign(fan.begin(), fan.end());
        };
        return api;
    }
};

template <class Case, class Change, class Call, class Draw>
void check_palette(const Case& c, const Change* edits, const Call* steps, Draw draw) {
    KingdomsEffect effect{};
    effect.palette[0] = c.effect_start;
    effect.palette[97] = c.effect_mid;
    effect.palette[255] = c.effect_last;
    effect.palette_handle = c.effect_handle;
    auto expected = effect;
    auto* bytes = reinterpret_cast<uint8_t*>(&expected) + offsetof(KingdomsEffect, palette);
    for (const auto& change : changes(c, edits))
        bytes[change.offset] = change.value;
    Device device;
    std::vector<std::string> events;
    for (const auto& call : calls(c, steps)) {
        switch (call.called) {
        case copy_calls_lock:
            events.emplace_back("lock");
            break;
        case copy_calls_create:
            device.result = static_cast<uint32_t>(call.result.offset);
            events.emplace_back("create");
            break;
        case copy_calls_unlock:
            events.emplace_back("unlock");
            break;
        default:
            break;
        }
    }
    draw(effect, device.hooks());
    OA_CHECK(std::memcmp(&expected, &effect, sizeof effect) == 0);
    OA_CHECK(device.events == events);
    OA_CHECK(device.handles.empty());
    if (device.result)
        OA_CHECK(device.prior_handle == c.effect_handle);
    if (device.result)
        OA_CHECK(
            std::memcmp(device.colours.data(), expected.palette, sizeof expected.palette) == 0
        );
}

void check_palettes() {
    for (const auto& c : copy_cases)
        check_palette(
            c, copy_changes, copy_calls, [&](KingdomsEffect& effect, const PictureHooks& hooks) {
                std::array<uint32_t, 257> colours{};
                colours[0] = c.source_start;
                colours[97] = c.source_mid;
                colours[255] = c.source_last;
                OA_CHECK(
                    &render_copy_palette_256(
                        effect, std::span<const uint32_t, 256>(colours.data(), 256), hooks
                    ) == &effect
                );
            }
        );
}

void check_surfaces() {
    using namespace sim::core::cache;
    for (const auto& c : piece_release_cases) {
        sim::script::calls::PieceSurface piece{};
        piece.picture = c.piece_user;
        piece.resource = c.piece_resource;
        piece.uploaded_pixels = c.piece_state;
        auto expected = piece;
        for (const auto& change : changes(c, piece_release_changes))
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        Device device;
        std::vector<std::string> events;
        std::vector<uint32_t> handles;
        bool detach = false;
        for (const auto& call : calls(c, piece_release_calls)) {
            switch (call.called) {
            case piece_release_calls_detach:
                detach = true;
                break;
            case piece_release_calls_lock:
                events.emplace_back("lock");
                break;
            case piece_release_calls_unlock:
                events.emplace_back("unlock");
                break;
            case piece_release_calls_release:
                events.emplace_back("release");
                handles.push_back(c.piece_resource);
                break;
            default:
                break;
            }
        }
        CacheBlock blocks[] = {{37, 8}, {538, 8}, {37, 8}};
        ObjectCache cache{24, reinterpret_cast<uint8_t*>(blocks)};
        render_release_surface(piece, c.game_cache ? &cache : nullptr, 37, device.hooks());
        OA_CHECK(std::memcmp(&expected, &piece, sizeof piece) == 0);
        OA_CHECK(blocks[0].owner == (detach ? 0u : 37u));
        OA_CHECK(blocks[1].owner == 538);
        OA_CHECK(blocks[2].owner == (detach ? 0u : 37u));
        OA_CHECK(device.events == events);
        OA_CHECK(device.handles == handles);
    }
}

void check_marker() {
    size_t at = 0;
    for (const auto& c : marker_cases) {
        Device device;
        std::vector<std::string> events;
        std::vector<uint32_t> textures;
        std::vector<std::pair<int32_t, int32_t>> states;
        size_t count = 0;
        int32_t mode = 0, primitive = 0;
        for (const auto& call : calls(c, marker_calls)) {
            switch (call.called) {
            case marker_calls_lock:
                events.emplace_back("lock");
                break;
            case marker_calls_unlock:
                events.emplace_back("unlock");
                break;
            case marker_calls_query:
                events.emplace_back("query");
                device.capability = static_cast<int32_t>(call.result.offset);
                break;
            case marker_calls_state:
                events.emplace_back("state");
                states.emplace_back(
                    static_cast<int32_t>(call.arguments[1].offset),
                    static_cast<int32_t>(call.arguments[2].offset)
                );
                break;
            case marker_calls_mode:
                events.emplace_back("mode");
                mode = static_cast<int32_t>(call.arguments[1].offset);
                break;
            case marker_calls_quad:
                events.emplace_back("quad");
                textures.push_back(static_cast<uint32_t>(call.arguments[1].offset));
                count += 4;
                break;
            case marker_calls_fan:
                events.emplace_back("fan");
                primitive = static_cast<int32_t>(call.arguments[1].offset);
                count = static_cast<size_t>(call.arguments[3].offset);
                break;
            default:
                break;
            }
        }
        render_draw_alpha_marker(
            c.x,
            c.y,
            c.width,
            c.height,
            static_cast<uint32_t>(c.alpha),
            c.game_texture,
            device.hooks()
        );
        OA_CHECK(device.events == events);
        OA_CHECK(device.handles == textures);
        OA_CHECK(device.mode == mode && device.primitive == primitive);
        OA_CHECK(device.states == states);
        OA_CHECK(device.vertices.size() == count);
        for (size_t i = 0; i < std::min(count, device.vertices.size()); ++i) {
            const auto& v = device.vertices[i];
            const auto& expected = corners[at + i];
            const float x = v.x, y = v.y;
            OA_CHECK(x == expected.x);
            OA_CHECK(y == expected.y);
            OA_CHECK(v.colour == expected.colour);
            OA_CHECK(v.z == 0 && v.specular == 0 && v.rhw == 1 && v.u == 0 && v.v == 0);
        }
        at += count;
    }
    OA_CHECK(at == std::size(corners));
}

struct Overlay {
    std::vector<std::string> events{};
    std::vector<std::string> text{};
    std::vector<int32_t> rows{};
    int font{};

    CountFontHooks hooks() {
        return {
            this,
            [](void* p) -> void* {
                auto& out = *static_cast<Overlay*>(p);
                out.events.emplace_back("lock");
                return &out.font;
            },
            [](void* p,
               void* font,
               int32_t x,
               int32_t y,
               const char* text,
               int32_t colour,
               uint32_t style) {
                auto& out = *static_cast<Overlay*>(p);
                OA_CHECK(font == &out.font);
                OA_CHECK(x == 5 && colour == -1 && style == 512);
                out.events.emplace_back("line");
                out.rows.push_back(y);
                out.text.emplace_back(text);
            },
            [](void* p) { static_cast<Overlay*>(p)->events.emplace_back("unlock"); }
        };
    }
};

void check_overlay() {
    size_t at = 0;
    for (const auto& c : counts_cases) {
        Overlay out;
        std::vector<std::string> events, text;
        std::vector<int32_t> rows;
        for (const auto& call : calls(c, counts_calls)) {
            switch (call.called) {
            case counts_calls_lock:
                events.emplace_back("lock");
                break;
            case counts_calls_unlock:
                events.emplace_back("unlock");
                break;
            case counts_calls_line:
                events.emplace_back("line");
                rows.push_back(static_cast<int32_t>(call.arguments[2].offset));
                text.emplace_back(overlay_lines[at++]);
                break;
            default:
                break;
            }
        }
        TextureCounts stats{
            c.min_x,
            c.min_y,
            c.max_x,
            c.max_y,
            c.polys,
            c.shadows,
            c.total_x,
            c.total_y,
            c.most_polys,
            c.most_shadows,
            c.textures,
            c.most_textures,
            c.bytes,
            c.most_bytes,
            c.changed,
            c.most_changed,
            c.changed_bytes,
            c.most_changed_bytes
        };
        render_log_texture_counts(stats, c.enabled != 0, out.hooks());
        OA_CHECK(out.events == events);
        OA_CHECK(out.rows == rows);
        OA_CHECK(out.text == text);
        OA_CHECK(stats.min_x == (c.min_x_written ? c.min_x_after : c.min_x));
        OA_CHECK(stats.min_y == (c.min_y_written ? c.min_y_after : c.min_y));
        OA_CHECK(stats.max_x == (c.max_x_written ? c.max_x_after : c.max_x));
        OA_CHECK(stats.max_y == (c.max_y_written ? c.max_y_after : c.max_y));
        OA_CHECK(stats.polys == (c.polys_written ? c.polys_after : c.polys));
        OA_CHECK(stats.shadows == (c.shadows_written ? c.shadows_after : c.shadows));
        OA_CHECK(stats.total_x == (c.total_x_written ? c.total_x_after : c.total_x));
        OA_CHECK(stats.total_y == (c.total_y_written ? c.total_y_after : c.total_y));
        OA_CHECK(stats.most_polys == (c.most_polys_written ? c.most_polys_after : c.most_polys));
        OA_CHECK(
            stats.most_shadows == (c.most_shadows_written ? c.most_shadows_after : c.most_shadows)
        );
        OA_CHECK(stats.changed == (c.changed_written ? c.changed_after : c.changed));
        OA_CHECK(
            stats.most_changed == (c.most_changed_written ? c.most_changed_after : c.most_changed)
        );
        OA_CHECK(
            stats.changed_bytes ==
            (c.changed_bytes_written ? c.changed_bytes_after : c.changed_bytes)
        );
        OA_CHECK(
            stats.most_changed_bytes ==
            (c.most_changed_bytes_written ? c.most_changed_bytes_after : c.most_changed_bytes)
        );
        OA_CHECK(stats.textures == c.textures && stats.most_textures == c.most_textures);
        OA_CHECK(stats.bytes == c.bytes && stats.most_bytes == c.most_bytes);
    }
    OA_CHECK(at == std::size(overlay_lines));
}

struct Files {
    std::string path{};
    std::string loaded{};
    PictureSurface surface{};
    ImageColour* palette{};

    PictureFileHooks hooks() {
        return {
            this,
            [](void* p, const char* directory, const char* name, const char* extension) {
                auto& f = *static_cast<Files*>(p);
                const std::string file(name);
                f.path = std::string(directory) + "\\" + file.substr(0, file.rfind('.')) + "." +
                         extension;
                return f.path;
            },
            [](void* p, const char* path, ImageColour* palette) {
                auto& f = *static_cast<Files*>(p);
                f.loaded = path;
                f.palette = palette;
                return &f.surface;
            }
        };
    }
};

void check_files(const std::filesystem::path& root) {
    for (const auto& c : settings_cases) {
        const auto sequence = calls(c, settings_calls);
        const auto directory = root / "gamedata";
        std::filesystem::create_directories(directory);
        if (sequence.front().result.offset) {
            std::ofstream file(directory / "Render.TDF");
            if (sequence[1].result.offset == 0)
                file << "[OTHER]{transparentcolor=36;}";
            else if (sequence[2].result.offset == 5)
                file << "[RENDERINFO]{}";
            else
                file << "[RENDERINFO]{transparentcolor=36;}";
        }
        Files files;
        oa::AssetStore assets(root);
        auto actual = static_cast<int32_t>(c.display_key);
        int32_t expected = actual;
        for (const auto& change : changes(c, settings_changes))
            reinterpret_cast<uint8_t*>(&expected)[change.offset - 68] = change.value;
        render_read_renderinfo(assets, actual, files.hooks());
        OA_CHECK(files.path == "gamedata\\Render.TDF");
        OA_CHECK(actual == expected);
        // An empty file also lacks the requested section.
        if (sequence.size() == 2 && sequence[1].result.offset == 0) {
            std::ofstream(directory / "Render.TDF").close();
            oa::AssetStore empty(root);
            actual = static_cast<int32_t>(c.display_key);
            render_read_renderinfo(empty, actual, files.hooks());
            OA_CHECK(actual == expected);
        }
    }
}
} // namespace

void check_renderer_resources() {
    check_palettes();
    check_surfaces();
    check_marker();
    check_overlay();
    const auto root = oa::test::make_scratch_directory("picture-cache");
    check_files(root);
    std::filesystem::remove_all(root);
}
