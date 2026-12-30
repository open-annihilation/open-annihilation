// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::data::defs_effects {

/// Returns the first matching slot in the file, ignoring ASCII case.
/// @param archive decoded file
/// @param first nonzero slot belonging to its first sequence
/// @param name terminated picture name
/// @return sequence slot or zero on a miss
[[nodiscard]] oa_ref32
defs_find_animation(const formats::gaf::Archive& archive, oa_ref32 first, const char* name);

/// Match pictures. A file and its sequences keep their one-based slots
/// until the match ends. The first palette bound to a file stays in use.
///
/// A paletted file keeps its bytes and each sequence's frame records; a
/// sequence's pixels are decoded the first time `sequence` hands it out and
/// kept from then on. A map's feature files hold many pictures, most of them
/// for collapses and burning that are never drawn, so a match keeps only the
/// pictures it uses. Truecolour files are decoded whole when they are opened.
class AnimationCache {
  public:

    /// Starts an empty cache for the active renderer.
    /// @param argb4444 true when the renderer uses four bits of alpha
    /// @param physical_bytes signed memory size in bytes for frame selection
    explicit AnimationCache(bool argb4444 = false, int32_t physical_bytes = INT32_MAX);

    /// Receives the retained frames once per newly opened truecolour archive.
    using Upload = void (*)(void*, const formats::gaf::Sequence&, bool argb4444);

    /// Attaches the match device before opening any archives. Data readers
    /// can use the decoded frames without allocating display resources.
    /// @param context display owning the textures
    /// @param upload creates bindings for the first sequence in the file
    void bind_display(void* context, Upload upload);

    /// Opens a paletted animation in the match cache.
    /// @param store mounted game data
    /// @param name file stem under anims
    /// @param palette handle of the colour map for the frames
    /// @return archive slot, or zero if the file could not be read
    [[nodiscard]] oa_ref32 open_gaf(const AssetStore& store, const char* name, oa_ref32 palette);

    /// Opens a truecolour animation in the match cache.
    /// @param store mounted game data
    /// @param name file stem without the colour suffix
    /// @return archive slot, or zero if the file could not be read
    /// @quirk Below 65 MiB only alternate frames are kept with doubled durations.
    [[nodiscard]] oa_ref32 open_taf(const AssetStore& store, const char* name);

    /// Finds the first matching sequence, ignoring case.
    /// @param archive slot returned when opening the file
    /// @param name animation name
    /// @return sequence slot, or zero if absent
    [[nodiscard]] oa_ref32 find(oa_ref32 archive, const char* name) const;

    /// Looks up the cached animation, including all its decoded frames.
    /// A paletted sequence's pixels are decoded here the first time.
    /// @param ref sequence slot
    /// @return the sequence, or null for an invalid slot
    [[nodiscard]] formats::gaf::Sequence* sequence(oa_ref32 ref);

    /// Finds the animation that holds a frame. A layer of a frame is in none.
    /// @param frame a frame of a sequence this cache returned
    /// @return the sequence, or null for any other frame
    [[nodiscard]] const formats::gaf::Sequence*
    sequence_of(const formats::gaf::Frame& frame) const noexcept;

    /// Looks up an animation's repeat flags without decoding its pixels.
    /// @param ref sequence slot
    /// @return the sequence's flags, or null for an invalid slot
    [[nodiscard]] uint16_t* repeat_flags(oa_ref32 ref);

  private:

    struct File {
        std::string name;
        formats::gaf::Archive archive;
        oa_ref32 first{};
        /// The file as read, while a sequence's pixels are still to decode.
        std::vector<uint8_t> bytes{};
        /// Which sequences already hold their pixels, in file order. Empty
        /// once every sequence does.
        std::vector<bool> decoded{};
    };

    /// Finds the file that holds a sequence slot.
    /// @param ref a valid sequence slot
    /// @return the file
    [[nodiscard]] File& file_of(oa_ref32 ref);

    /// Opens an animation or reuses its previous slot.
    /// @param store mounted game data
    /// @param file complete path
    /// @param truecolour whether the file uses 16-bit pixels
    /// @param palette colour map for an indexed animation
    /// @return archive slot or zero on failure
    [[nodiscard]] oa_ref32
    open(const AssetStore& store, std::string file, bool truecolour, oa_ref32 palette);

    void* display_{};
    Upload upload_{};
    bool argb4444_{};
    bool alternate_{};
    std::vector<File> files_;
    oa_ref32 count_{};
};

/// Each class owns its name and a separately allocated sequence list.
/// Name slots count classes from one. Sequence slots count bytes in the
/// owned lists, leaving room for one slot even when a class is empty.
struct ExplosionClasses {
    int32_t count{};
    std::unique_ptr<KingdomsExplosionClass[]> rows{};
    std::map<oa_ref32, std::unique_ptr<char[]>> names{};
    std::map<oa_ref32, std::unique_ptr<oa_ref32[]>> sequences{};
};

/// Finds the first loaded class with the supplied name, ignoring ASCII case.
/// @param classes match explosion choices
/// @param name terminated class name from a spell
/// @return zero-based class index or -1 when absent
[[nodiscard]] int find_explosion(const ExplosionClasses& classes, const char* name) noexcept;

/// Appends mounted explosion definitions and resolves all their animations.
/// An unreadable definition is reported and the next file is still loaded.
///
/// @param store mounted game data
/// @param[in,out] classes retained choices in loading order
/// @param[in,out] pictures shared match animations
/// @return number of unreadable definition files
[[nodiscard]] uint32_t
tdf_load_explosions(const AssetStore& store, ExplosionClasses& classes, AnimationCache& pictures);

} // namespace oa::kingdoms::data::defs_effects
