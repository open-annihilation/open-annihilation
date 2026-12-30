// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Explosion choices, shared animation slots and renderer picture selection.
#include "oa/kingdoms/data/defs_effects/animations.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <string>
#include <utility>

namespace {

namespace effects = oa::kingdoms::data::defs_effects;
namespace disk = oa::formats::gaf::on_disk;
using oa::base::bytes::store_le16;
using oa::base::bytes::store_le32;
using oa::kingdoms::oa_ref32;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/data/defs/effects/tests/cases/explosions_test.txt"};

enum ExplosionLoadBuffer : int8_t { explosion_load_list, explosion_load_classes, explosion_load_slots, explosion_load_sequences, explosion_load_source };

struct ExplosionLoadCase {
    uint8_t source_files{};
    int8_t source_classes[3]{};
    uint8_t source_counts[3]{};
    uint8_t source_pictures[8]{};
    int32_t count{};
    oa::test::Ref link{};
    bool count_written{};
    int32_t count_after{};
    /// Index into explosion_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into explosion_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ExplosionLoadCalled : uint8_t { explosion_load_calls_scan, explosion_load_calls_join, explosion_load_calls_path, explosion_load_calls_init, explosion_load_calls_read, explosion_load_calls_class_at, explosion_load_calls_grow, explosion_load_calls_name, explosion_load_calls_copy, explosion_load_calls_children, explosion_load_calls_allocate, explosion_load_calls_child, explosion_load_calls_get, explosion_load_calls_archive, explosion_load_calls_find, explosion_load_calls_root, explosion_load_calls_close, explosion_load_calls_release, explosion_load_calls_drop, explosion_load_calls_free, explosion_load_calls_format, explosion_load_calls_error };

inline const auto& explosion_load_cases = reference_file.cases<ExplosionLoadCase, 10>("explosion_load");
inline const auto& explosion_load_changes = reference_file.changes<124>("explosion_load");
inline const auto& explosion_load_calls = reference_file.calls<ExplosionLoadCalled, 5, 338>("explosion_load");

enum EffectArtBuffer : int8_t { effect_art_game, effect_art_config, effect_art_device, effect_art_table, effect_art_file, effect_art_source, effect_art_loaded, effect_art_frames, effect_art_pixels, effect_art_temporary, effect_art_textures, effect_art_archive, effect_art_sequence };

struct EffectArtCase {
    oa::test::Ref picture{};
    oa::test::Ref game_settings{};
    oa::test::Ref game_temporary{};
    int32_t config_memory{};
    oa::test::Ref device_dispatch{};
    uint16_t source_count{};
    oa::test::Ref source_sequence{};
    uint16_t loaded_frame_count{};
    oa::test::Ref loaded_frame0{};
    uint16_t loaded_duration0{};
    oa::test::Ref loaded_frame1{};
    uint16_t loaded_duration1{};
    oa::test::Ref loaded_frame2{};
    uint16_t loaded_duration2{};
    uint16_t frames_width0{};
    uint16_t frames_height0{};
    oa::test::Ref frames_pixels0{};
    uint16_t frames_width1{};
    uint16_t frames_height1{};
    oa::test::Ref frames_pixels1{};
    uint16_t frames_width2{};
    uint16_t frames_height2{};
    oa::test::Ref frames_pixels2{};
    uint16_t sequence_output{};
    oa::test::Ref world{};
    oa::test::Ref result{};
    /// Index into effect_art_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into effect_art_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EffectArtCalled : uint8_t { effect_art_calls_hold, effect_art_calls_renderer, effect_art_calls_supports, effect_art_calls_open, effect_art_calls_size, effect_art_calls_texture, effect_art_calls_surface, effect_art_calls_allocate, effect_art_calls_free, effect_art_calls_release };

inline const auto& effect_art_cases = reference_file.cases<EffectArtCase, 6>("effect_art");
inline const auto& effect_art_changes = reference_file.changes<126>("effect_art");
inline const auto& effect_art_calls = reference_file.calls<EffectArtCalled, 7, 84>("effect_art");

enum PaletteArtBuffer : int8_t { palette_art_game, palette_art_name, palette_art_archive, palette_art_table, palette_art_nodes };

struct PaletteArtCase {
    oa::test::Ref file{};
    uint32_t palette{};
    uint16_t archive_used{};
    oa::test::Ref archive_binding{};
    uint32_t table_handle{};
    oa::test::Ref world{};
    oa::test::Ref result{};
    /// Index into palette_art_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into palette_art_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PaletteArtCalled : uint8_t { palette_art_calls_open, palette_art_calls_allocate };

inline const auto& palette_art_cases = reference_file.cases<PaletteArtCase, 4>("palette_art");
inline const auto& palette_art_changes = reference_file.changes<21>("palette_art");
inline const auto& palette_art_calls = reference_file.calls<PaletteArtCalled, 3, 10>("palette_art");

enum PictureFindBuffer : int8_t { picture_find_archive, picture_find_key, picture_find_sequences };

struct PictureFindCase {
    oa::test::Ref file{};
    oa::test::Ref name{};
    uint16_t archive_count{};
    uint16_t archive_palette{};
    uint32_t archive_binding{};
    oa::test::Ref archive_links[2]{};
    uint8_t key_letters[10]{};
    oa::test::Ref result{};
    /// Index into picture_find_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PictureFindCalled : uint8_t { picture_find_calls_prepare };

inline const auto& picture_find_cases = reference_file.cases<PictureFindCase, 6>("picture_find");
inline const auto& picture_find_calls = reference_file.calls<PictureFindCalled, 2, 2>("picture_find");

// clang-format on

using Bytes = std::vector<uint8_t>;

/// Adds a single file to the mounted test data.
void add(oa::MutatorLayerSpec& layer, std::string path, Bytes bytes) {
    auto& entry = layer.entries.emplace_back();
    entry.owner = "pictures";
    entry.kind = oa::MutatorSourceKind::contents;
    entry.path = std::move(path);
    entry.contents = std::make_shared<const Bytes>(std::move(bytes));
}

/// Builds one-pixel frames whose low bytes distinguish alternate pictures.
Bytes picture(
    uint8_t format,
    uint16_t sequence_count = 1,
    uint16_t frame_count = 1,
    std::array<uint16_t, 3> durations = {1, 1, 1}
) {
    Bytes bytes(512);
    store_le32(bytes.data(), 0x10100);
    store_le32(bytes.data() + 4, sequence_count);
    for (uint16_t i = 0; i < sequence_count; ++i) {
        const uint32_t offset = 20u + 200u * i;
        store_le32(bytes.data() + 12 + 4 * i, offset);
        auto* header = bytes.data() + offset;
        store_le16(header, frame_count);
        store_le16(header + 2, 0x5555);
        std::memcpy(header + 8, i == 0 ? "Smoke" : "Fire", i == 0 ? 6u : 5u);
        for (uint16_t j = 0; j < frame_count; ++j) {
            const uint32_t frame = offset + 64u + 24u * j;
            const uint32_t pixels = offset + 144u + 2u * j;
            store_le32(header + 40 + 8 * j, frame);
            store_le16(header + 44 + 8 * j, durations[j]);
            store_le16(bytes.data() + frame, 1);
            store_le16(bytes.data() + frame + 2, 1);
            bytes[frame + 9] = format;
            store_le32(bytes.data() + frame + 16, pixels);
            bytes[pixels] = static_cast<uint8_t>(1 + 2 * j);
        }
    }
    return bytes;
}

/// Checks the colour suffix, memory threshold and frame durations.
void compare(const EffectArtCase& c) {
    bool alpha = false;
    uint32_t surfaces = 0;
    for (const auto& call : std::span{effect_art_calls}.subspan(c.first_call, c.call_count)) {
        if (call.called == effect_art_calls_supports)
            alpha = call.result.offset != 0;
        if (call.called == effect_art_calls_surface)
            ++surfaces;
    }
    oa::AssetStore store("empty-picture-folder");
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    const std::array durations{c.loaded_duration0, c.loaded_duration1, c.loaded_duration2};
    add(layer,
        alpha ? "anims/test_4444.TAF" : "anims/test_1555.TAF",
        picture(alpha ? 4 : 5, c.source_count, c.loaded_frame_count, durations));
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
    effects::AnimationCache pictures(alpha, c.config_memory);

    struct Display {
        const oa::formats::gaf::Sequence* sequence{};
        bool mode{};
    } display;

    pictures.bind_display(
        &display, [](void* owner, const oa::formats::gaf::Sequence& loaded, bool argb4444) {
            auto& device = *static_cast<Display*>(owner);
            OA_CHECK(!device.sequence);
            device.sequence = &loaded;
            device.mode = argb4444;
        }
    );
    const auto archive = pictures.open_taf(store, "test");
    OA_CHECK(archive && archive == pictures.open_taf(store, "TEST"));
    const auto* sequence = pictures.sequence(pictures.find(archive, "smoke"));
    OA_CHECK(sequence);
    if (!sequence)
        return;

    std::array<uint8_t, 136> expected{};
    for (const auto& change :
         std::span{effect_art_changes}.subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == effect_art_sequence);
        expected.at(change.offset) = change.value;
    }
    disk::SequenceHeader header{};
    std::memcpy(&header, expected.data(), sizeof header);
    OA_CHECK(sequence->frames.size() == header.frame_count);
    OA_CHECK(display.sequence == sequence);
    OA_CHECK(display.mode == alpha);
    OA_CHECK(sequence->frames.size() == surfaces);
    auto* entries = expected.data() + sizeof header;
    const auto* records = entries + header.frame_count * sizeof(disk::FrameListItem);
    for (std::size_t i = 0; i < sequence->frames.size() && i < header.frame_count; ++i) {
        disk::FrameListItem item{};
        disk::FrameInfo info{};
        std::memcpy(&item, entries + i * sizeof item, sizeof item);
        std::memcpy(&info, records + i * sizeof info, sizeof info);
        const auto& frame = sequence->frames[i];
        OA_CHECK(frame.width == info.width && frame.height == info.height);
        OA_CHECK(frame.duration == item.duration);
        OA_CHECK(frame.format_byte == info.format);
        OA_CHECK(frame.pixels.size() == 2);
        const std::array<uint8_t, 3> loaded_pixels{1, 3, 5};
        const auto source_index = header.frame_count == c.loaded_frame_count ? i : 2 * i;
        OA_CHECK(frame.pixels.at(0) == loaded_pixels.at(source_index));
    }
}

/// Checks that reopening a picture preserves its original palette.
void compare(const PaletteArtCase& c) {
    oa::AssetStore store("empty-palette-folder");
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    const auto& open = palette_art_calls[c.first_call];
    add(layer,
        open.result.buffer == palette_art_archive ? "anims/test.gaf" : "anims/other.gaf",
        picture(0));
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
    effects::AnimationCache pictures;
    if (c.archive_used)
        OA_CHECK(pictures.open_gaf(store, "test", c.table_handle));
    const auto archive = pictures.open_gaf(store, "TEST", c.palette);
    OA_CHECK((archive != 0) == (c.result.buffer == palette_art_archive));
    if (!archive)
        return;
    uint32_t expected = c.table_handle;
    for (const auto& change :
         std::span{palette_art_changes}.subspan(c.first_change, c.change_count)) {
        if (change.buffer == palette_art_table && change.offset < sizeof expected)
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    const auto* sequence = pictures.sequence(pictures.find(archive, "Smoke"));
    OA_CHECK(sequence && sequence->frames.at(0).palette_handle == expected);
}

/// Checks name matching and the palette attached to each selected sequence.
void compare(const PictureFindCase& c) {
    oa::AssetStore store("empty-lookup-folder");
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    add(layer,
        c.archive_palette ? "anims/test.gaf" : "anims/test_1555.taf",
        picture(c.archive_palette ? 0 : 5, c.archive_count));
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
    effects::AnimationCache pictures;
    const auto archive = c.archive_palette ? pictures.open_gaf(store, "test", c.archive_binding)
                                           : pictures.open_taf(store, "test");
    OA_CHECK(archive);
    const auto found = pictures.find(archive, reinterpret_cast<const char*>(c.key_letters));
    OA_CHECK((found != 0) == (c.result.buffer == picture_find_sequences));
    if (!found)
        return;
    OA_CHECK(found == 1 + c.result.offset / 40);
    for (const auto& call : std::span{picture_find_calls}.subspan(c.first_call, c.call_count)) {
        OA_CHECK(call.arguments[0].offset == c.result.offset);
        const auto* sequence = pictures.sequence(found);
        OA_CHECK(sequence && sequence->frames.at(0).palette_handle == call.arguments[1].offset);
        // Each of its frames is found in it again, and a copy of one is not.
        if (!sequence)
            continue;
        for (const auto& frame : sequence->frames)
            OA_CHECK(pictures.sequence_of(frame) == sequence);
        const auto copy = sequence->frames.at(0);
        OA_CHECK(pictures.sequence_of(copy) == nullptr);
    }
}

/// Creates each input file and its required animations.
void mount_classes(oa::AssetStore& store, const ExplosionLoadCase& c) {
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    add(layer, "gamedata/explosions/ignored.txt", {'[', ']', '{', '}'});
    add(layer, "gamedata/explosions/nested/ignored.tdf", {'[', ']', '{', '}'});
    unsigned row = 0;
    unsigned choice = 0;
    unsigned files = 0;
    for (unsigned f = 0; f < c.source_files; ++f) {
        std::string text = c.source_classes[f] < 0 ? "" : " ";
        for (int i = 0; i < c.source_classes[f]; ++i) {
            text += "[Class" + std::to_string(row) + "]{";
            for (unsigned j = 0; j < c.source_counts[row]; ++j) {
                const unsigned number = c.source_pictures[choice++];
                if (number >= files) {
                    add(layer, "anims/picture" + std::to_string(number) + "_1555.taf", picture(5));
                    ++files;
                }
                text += "[" + std::to_string(j) + "]{gaf=picture" + std::to_string(number) +
                        ";anim=Smoke;}";
            }
            ++row;
            text += "}";
        }
        add(layer,
            "gamedata/explosions/" + std::to_string(f) + ".tdf",
            Bytes(text.begin(), text.end()));
    }
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
}

/// Checks class and choice order, reused sequences and cleared repeat flags.
void compare(const ExplosionLoadCase& c) {
    oa::AssetStore store("empty-explosions-folder");
    mount_classes(store, c);
    effects::AnimationCache pictures;
    effects::ExplosionClasses classes;
    const auto errors = effects::tdf_load_explosions(store, classes, pictures);
    oa::kingdoms::KingdomsExplosionClass rows[4]{};
    oa_ref32 slots[3][8]{};
    disk::SequenceHeader sequences[8]{};
    for (auto& entry : sequences)
        entry.repeat_flags = 0x5555;
    for (const auto& change :
         std::span{explosion_load_changes}.subspan(c.first_change, c.change_count)) {
        void* dest = nullptr;
        switch (change.buffer) {
        case explosion_load_classes:
            dest = rows;
            break;
        case explosion_load_slots:
            dest = slots;
            break;
        case explosion_load_sequences:
            dest = &sequences[change.offset / 8];
            static_cast<uint8_t*>(dest)[change.offset % 8] = change.value;
            continue;
        default:
            OA_CHECK(false);
            continue;
        }
        static_cast<uint8_t*>(dest)[change.offset] = change.value;
    }
    uint32_t unreadable = 0;
    unsigned grows = 0;
    unsigned lookups = 0;
    for (const auto& call : std::span{explosion_load_calls}.subspan(c.first_call, c.call_count)) {
        if (call.called == explosion_load_calls_error)
            ++unreadable;
        if (call.called == explosion_load_calls_grow) {
            ++grows;
            OA_CHECK(call.arguments[2].offset == 12 * grows);
        }
        if (call.called == explosion_load_calls_find) {
            OA_CHECK(call.arguments[0].offset == c.source_pictures[lookups] + 1);
            ++lookups;
        }
    }
    OA_CHECK(errors == unreadable);
    OA_CHECK(classes.count == c.count_after);
    OA_CHECK(classes.names.size() == grows && classes.sequences.size() == grows);
    unsigned chosen = 0;
    oa_ref32 first_picture = 0;
    for (unsigned i = 0; i < grows && i < static_cast<unsigned>(classes.count); ++i) {
        const auto row = classes.rows[i];
        const oa_ref32 name = row.name;
        const oa_ref32 list = row.sequences;
        OA_CHECK(row.child_count == rows[i].child_count);
        OA_CHECK("Class" + std::to_string(rows[i].name - 20) == classes.names.at(name).get());
        OA_CHECK((rows[i].sequences - rows[0].sequences) == i * 32);
        const auto& links = classes.sequences.at(list);
        for (int32_t j = 0; j < row.child_count && j < rows[i].child_count; ++j) {
            const auto ref = links[static_cast<std::size_t>(j)];
            if (!chosen)
                first_picture = slots[i][j];
            const auto* animation = pictures.sequence(ref);
            OA_CHECK(animation && animation->name == "Smoke");
            OA_CHECK(ref == 1u + c.source_pictures[chosen]);
            OA_CHECK(slots[i][j] - first_picture == (ref - 1) * 8);
            if (animation)
                OA_CHECK(animation->repeat_flags == sequences[ref - 1].repeat_flags);
            ++chosen;
        }
    }
    OA_CHECK(chosen == lookups);
}

/// Loads every installed explosion with each truecolour format.
void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("explosion classes"));
    store.discover(oa::kingdoms_discovery_plan());
    for (const bool alpha : {false, true}) {
        effects::AnimationCache pictures(alpha);
        effects::ExplosionClasses classes;
        OA_CHECK(effects::tdf_load_explosions(store, classes, pictures) == 0);
        OA_CHECK(classes.count == 31);
        OA_CHECK(effects::find_explosion(classes, nullptr) == -1);
        OA_CHECK(effects::find_explosion(classes, "absent class") == -1);
        const int strike = effects::find_explosion(classes, "FLAMESTRIKE");
        OA_CHECK(strike >= 0 && strike == effects::find_explosion(classes, "flamestrike"));
        for (int32_t i = 0; i < classes.count; ++i) {
            const auto row = classes.rows[static_cast<std::size_t>(i)];
            const oa_ref32 name = row.name;
            OA_CHECK(effects::find_explosion(classes, classes.names.at(name).get()) == i);
            const oa_ref32 list = row.sequences;
            const auto& links = classes.sequences.at(list);
            for (int32_t j = 0; j < row.child_count; ++j) {
                const auto* sequence = pictures.sequence(links[static_cast<std::size_t>(j)]);
                OA_CHECK(sequence && !sequence->frames.empty());
                OA_CHECK(sequence && (sequence->repeat_flags & 255) == 0);
            }
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed();
    else {
        for (const auto& c : effect_art_cases)
            compare(c);
        for (const auto& c : palette_art_cases)
            compare(c);
        for (const auto& c : picture_find_cases)
            compare(c);
        for (const auto& c : explosion_load_cases)
            compare(c);
    }
    return oa::test::check_exit_status();
}
