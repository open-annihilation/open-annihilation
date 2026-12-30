// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "match_terrain.hpp"

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"

#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace oa::kingdoms::app {

/// Leaves software blending and colour keys unchanged for hardware render properties.
/// @param backend current display
/// @param selector property number
/// @param value requested setting
void software_render_property(
    KingdomsSoftwareBackend& backend, int32_t selector, int32_t value
) noexcept;

/// @param source decoded or checked frame in a loaded archive
/// @return the picture header before its pixel and device references are installed
[[nodiscard]] present::core::Picture frame_header(const formats::gaf::Frame& source);

/// Renderer operations on the active display. All use draw.context.
struct RadarRenderer {
    present::core::HandlerDrawHooks draw{};
    decltype(ui::hud::RadarSetup::set_key) set_key{};
    /// Binds the selected pixel reference with the match's palette.
    oa_ref32 (*texture)(
        void*,
        oa_ref32 backend,
        int32_t format,
        int32_t width,
        int32_t height,
        oa_ref32 pixels,
        oa_ref32 palette,
        const present::core::PictureAccess&
    ){};
    decltype(ui::hud::RadarDisplay::upload) upload{};
    /// Display blend table used by composite marker pictures.
    const uint8_t* alpha{};
    /// Display preference to show all units.
    bool reveal{};
};

/// Holds the terrain planes, the radar image references and the indexed blip frames.
/// The renderer, terrain and radar widget live until the last picture release.
class MatchRadar {
  public:

    /// Creates the picture store for one match.
    MatchRadar();
    MatchRadar(const MatchRadar&) = delete;
    MatchRadar& operator=(const MatchRadar&) = delete;

    /// Connects the panel to the current renderer and terrain.
    /// @param renderer active device operations
    /// @param terrain loaded tile set for the match
    void connect(const RadarRenderer& renderer, const KingdomsTerrainTileSet& terrain);

    /// @return whether the full draw and upload operations are available
    [[nodiscard]] bool ready() const noexcept;

    /// @return the terrain and blip picture store
    [[nodiscard]] present::core::PictureAccess access() const noexcept;

    /// @return the draw and storage operations used to resize and release the panel
    [[nodiscard]] const ui::hud::RadarSetup& setup() const noexcept;

    /// @return the picture store and frame lookup for contact markers
    [[nodiscard]] ui::hud::RadarMarkers markers() const noexcept;

    /// Creates a map picture in the same store used for drawing.
    /// @param name allocation label
    /// @param width columns in pixels
    /// @param height rows
    /// @return the owned plane and its slot, or an empty result on failure
    [[nodiscard]] TerrainPicture allocate(const char* name, uint32_t width, uint32_t height);

    /// Opens one checked blip archive and keeps its encoded rows available.
    /// @param bytes file contents
    /// @return the archive slot or zero when the archive cannot be read
    [[nodiscard]] oa_ref32 open_blips(std::vector<uint8_t> bytes);

    /// @return the loaded archive for sequence name lookup
    [[nodiscard]] const formats::gaf::Archive& blips() const noexcept;

    /// The palette index of a player's dot: the middle of its ordinary blip.
    /// @param colour the player's colour number
    /// @return the index, or none when the archive holds no such blip
    [[nodiscard]] std::optional<uint8_t> dot_index(uint8_t colour) const noexcept;

  private:

    struct Block {
        const void* pointer{};
        std::size_t bytes{};
    };

    struct Marker {
        present::core::Picture picture{};
        std::vector<oa_ref32> children{};
    };

    struct Free {
        /// Releases a picture owned by the radar.
        /// @param picture allocated picture block
        void operator()(present::core::Picture* picture) const noexcept;
    };

    /// Gives a live block its reference in the match's address space.
    oa_ref32 refer(const void* pointer, std::size_t bytes = 0);
    /// Resolves a nonzero slot.
    const Block& block(oa_ref32 slot) const;
    /// Forms the picture tree over the archive's checked frame data.
    const present::core::Picture& frame(const formats::gaf::Frame& source);

    std::vector<Block> blocks_{};
    // Each textured face looks up its picture. Keep slot order in blocks_.
    std::unordered_map<const void*, oa_ref32> slots_{};
    std::vector<std::unique_ptr<present::core::Picture, Free>> planes_{};
    std::vector<uint8_t> encoded_{};
    std::vector<std::optional<uint8_t>> dots_{}; ///< by player colour
    formats::gaf::Archive archive_{};
    std::deque<Marker> pictures_{};
    std::vector<std::vector<const present::core::Picture*>> sequences_{};
    const KingdomsTerrainTileSet* tiles_{};
    RadarRenderer renderer_{};
    ui::hud::RadarSetup setup_{};
    present::core::CursorDisplay palette_{};
    present::core::CursorHooks cursor_{};
};

} // namespace oa::kingdoms::app
