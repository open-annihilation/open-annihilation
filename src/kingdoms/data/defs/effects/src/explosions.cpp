// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_effects/animations.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_effects.hpp"
#include "oa/kingdoms/data/tdf/folder.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iterator>
#include <utility>
#include <vector>

namespace oa::kingdoms::data::defs_effects {
using data::tdf::FileResult;
using data::tdf::walk_folder;

namespace {
namespace gaf = formats::gaf;

constexpr int32_t full_animation_memory = 65 * 1024 * 1024;
constexpr uint16_t keep_high_flags = 0xff00;

/// Stops loading and identifies the missing match resource.
[[noreturn]] void fail(const char* reason, const char* name) {
    std::fprintf(stderr, "%s: %s\n", reason, name);
    std::abort();
}

/// Retains even frames and doubles their durations, wrapping at 16 bits.
void keep_alternate_frames(gaf::Sequence& sequence) {
    auto& frames = sequence.frames;
    std::size_t kept = 0;
    for (std::size_t index = 0; index < frames.size(); index += 2) {
        if (kept != index)
            frames[kept] = std::move(frames[index]);
        frames[kept].duration = static_cast<uint16_t>(frames[kept].duration * 2);
        ++kept;
    }
    frames.resize(kept);
}

/// Whether two parses of one sequence laid out the same frames and layers.
bool same_frames(const std::vector<gaf::Frame>& kept, const std::vector<gaf::Frame>& decoded) {
    if (kept.size() != decoded.size())
        return false;
    for (std::size_t i = 0; i < kept.size(); ++i) {
        const auto& left = kept[i];
        const auto& right = decoded[i];
        if (left.width != right.width || left.height != right.height ||
            left.pixel_data_offset != right.pixel_data_offset ||
            !same_frames(left.layers, right.layers))
            return false;
    }
    return true;
}

/// Moves a decoded sequence's pixels and coverage into the frames already handed
/// out, leaving every other field of those frames as it is.
void take_pixels(std::vector<gaf::Frame>& kept, std::vector<gaf::Frame>& decoded) {
    for (std::size_t i = 0; i < kept.size(); ++i) {
        kept[i].pixels = std::move(decoded[i].pixels);
        kept[i].coverage = std::move(decoded[i].coverage);
        take_pixels(kept[i].layers, decoded[i].layers);
    }
}

/// Reserves the next distinct byte slot, including after an empty list.
oa_ref32 next_list(const ExplosionClasses& classes) {
    if (!classes.count)
        return sizeof(oa_ref32);
    const auto previous = classes.rows[static_cast<std::size_t>(classes.count - 1)];
    const int32_t children = previous.child_count;
    const auto end =
        uint64_t(previous.sequences) + uint64_t(std::max(1, children)) * sizeof(oa_ref32);
    if (end > UINT32_MAX)
        fail("Explosion sequence list full", "explosions");
    return static_cast<oa_ref32>(end);
}

/// Adds one class in section order and disables repeating on each animation.
void append(
    const AssetStore& store,
    ExplosionClasses& classes,
    AnimationCache& pictures,
    const ExplosionRecord& definition
) {
    if (classes.count >= static_cast<int32_t>(UINT32_MAX / sizeof(KingdomsExplosionClass)))
        fail("Explosion class list full", definition.name);
    const auto slot = static_cast<std::size_t>(classes.count);
    const auto name = static_cast<oa_ref32>(slot + 1);
    const auto list = next_list(classes);
    const auto child_count = definition.fields.child_count;
    const auto length = std::strlen(definition.name) + 1;
    auto text = std::make_unique<char[]>(length);
    std::memcpy(text.get(), definition.name, length);
    auto links = std::make_unique<oa_ref32[]>(static_cast<std::size_t>(child_count));
    auto rows = std::make_unique<KingdomsExplosionClass[]>(slot + 1);
    if (slot)
        std::copy_n(classes.rows.get(), slot, rows.get());
    rows[slot] = {name, child_count, list};
    classes.rows = std::move(rows);
    classes.names.emplace(name, std::move(text));
    auto* values = links.get();
    classes.sequences.emplace(list, std::move(links));
    ++classes.count;
    for (int32_t i = 0; i < child_count; ++i) {
        const auto& child = definition.pictures[i];
        const auto archive = pictures.open_taf(store, child.gaf);
        if (!archive)
            fail("Missing explosion picture", child.gaf);
        const auto ref = pictures.find(archive, child.anim);
        values[i] = ref;
        auto* sequence = pictures.sequence(ref);
        if (!sequence)
            fail("Missing explosion animation", child.anim);
        sequence->repeat_flags &= keep_high_flags;
    }
}

} // namespace

AnimationCache::AnimationCache(bool argb4444, int32_t physical_bytes)
    : argb4444_(argb4444), alternate_(physical_bytes < full_animation_memory) {
}

void AnimationCache::bind_display(void* context, Upload upload) {
    if (!files_.empty() || !upload)
        fail("Invalid animation display", "bind before loading");
    display_ = context;
    upload_ = upload;
}

oa_ref32 AnimationCache::open_gaf(const AssetStore& store, const char* name, oa_ref32 palette) {
    return open(store, std::string("anims/") + name + ".GAF", false, palette);
}

oa_ref32 AnimationCache::open_taf(const AssetStore& store, const char* name) {
    return open(
        store, std::string("anims/") + name + (argb4444_ ? "_4444.TAF" : "_1555.TAF"), true, 0
    );
}

oa_ref32
AnimationCache::open(const AssetStore& store, std::string file, bool truecolour, oa_ref32 palette) {
    for (std::size_t i = 0; i < files_.size(); ++i) {
        if (formats::tdf::compare_nocase(files_[i].name.c_str(), file.c_str()) == 0)
            return static_cast<oa_ref32>(i + 1);
    }
    const auto data = store.read_if_present(file);
    if (!data)
        return 0;
    // A paletted file's pixels wait until a sequence is used; the parse still
    // checks every frame, so a damaged file is refused here as before.
    const auto pixels = truecolour ? gaf::PixelData::decoded : gaf::PixelData::checked;
    auto parsed = gaf::parse(data->bytes, pixels, UINT16_MAX, gaf::Game::kingdoms);
    if (!parsed.ok())
        return 0;
    auto& archive = *parsed.archive;
    if (archive.sequences.empty())
        return 0;
    if (archive.sequences.size() > UINT32_MAX - count_)
        fail("Animation slots full", file.c_str());
    if (!truecolour)
        gaf::bind_palette(archive, palette);
    else if (alternate_)
        keep_alternate_frames(archive.sequences.front());
    const auto first = count_ + 1;
    count_ += static_cast<oa_ref32>(archive.sequences.size());
    File opened{std::move(file), std::move(archive), first};
    if (!truecolour) {
        opened.decoded.assign(opened.archive.sequences.size(), false);
        opened.bytes = std::move(data->bytes);
    }
    files_.push_back(std::move(opened));
    if (truecolour && upload_)
        upload_(display_, files_.back().archive.sequences.front(), argb4444_);
    return static_cast<oa_ref32>(files_.size());
}

oa_ref32 AnimationCache::find(oa_ref32 archive, const char* name) const {
    if (!archive || archive > files_.size())
        return 0;
    const auto& file = files_[archive - 1];
    return defs_find_animation(file.archive, file.first, name);
}

oa_ref32 defs_find_animation(const gaf::Archive& archive, oa_ref32 first, const char* name) {
    const auto& sequences = archive.sequences;
    for (std::size_t i = 0; i < sequences.size(); ++i) {
        if (!formats::tdf::compare_nocase(sequences[i].name.c_str(), name))
            return first + static_cast<oa_ref32>(i);
    }
    return 0;
}

AnimationCache::File& AnimationCache::file_of(oa_ref32 ref) {
    const auto after =
        std::upper_bound(files_.begin(), files_.end(), ref, [](oa_ref32 slot, const File& file) {
            return slot < file.first;
        });
    return *std::prev(after);
}

gaf::Sequence* AnimationCache::sequence(oa_ref32 ref) {
    if (!ref || ref > count_)
        return nullptr;
    auto& file = file_of(ref);
    const auto index = static_cast<std::size_t>(ref - file.first);
    auto& sequence = file.archive.sequences[index];
    if (file.decoded.empty() || file.decoded[index])
        return &sequence;
    auto parsed = gaf::parse_sequence(file.bytes, index, gaf::Game::kingdoms);
    if (!parsed.ok() || !same_frames(sequence.frames, parsed.sequence->frames))
        fail("Unreadable animation", file.name.c_str());
    take_pixels(sequence.frames, parsed.sequence->frames);
    file.decoded[index] = true;
    if (std::all_of(file.decoded.begin(), file.decoded.end(), [](bool done) { return done; })) {
        file.decoded = {};
        file.bytes = {};
    }
    return &sequence;
}

const gaf::Sequence* AnimationCache::sequence_of(const gaf::Frame& frame) const noexcept {
    const std::less<const gaf::Frame*> before;
    for (const File& file : files_)
        for (const gaf::Sequence& sequence : file.archive.sequences) {
            const auto* const first = sequence.frames.data();
            if (!before(&frame, first) && before(&frame, first + sequence.frames.size()))
                return &sequence;
        }
    return nullptr;
}

uint16_t* AnimationCache::repeat_flags(oa_ref32 ref) {
    if (!ref || ref > count_)
        return nullptr;
    auto& file = file_of(ref);
    return &file.archive.sequences[ref - file.first].repeat_flags;
}

uint32_t
tdf_load_explosions(const AssetStore& store, ExplosionClasses& classes, AnimationCache& pictures) {
    uint32_t errors = 0;
    ExplosionTable definitions{};
    walk_folder(
        store,
        "explosions",
        [&](const char* text, uint32_t length) {
            return append_explosions(text, length, &definitions, nullptr);
        },
        [&](const char* path, FileResult result) {
            if (result != FileResult::loaded) {
                std::fprintf(stderr, "Error processing explosion file %s\n", path);
                ++errors;
            } else {
                for (int32_t i = 0; i < definitions.count; ++i)
                    append(store, classes, pictures, definitions.classes[i]);
            }
            reset(&definitions);
        }
    );
    return errors;
}

} // namespace oa::kingdoms::data::defs_effects
