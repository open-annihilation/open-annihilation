// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>
#include <iosfwd>
#include <span>
#include <vector>

namespace oa::app {

/// A pixel viewport inside the submitted tiles, at the top left of a desktop.
struct GroundWindow {
    uint32_t x{}, y{};          ///< camera relative to the first tile
    uint32_t width{}, height{}; ///< world clip
    uint32_t screen_width{}, screen_height{};
    /// Screen pixels in ARGB, opaque over the desktop, transparent over the world.
    std::span<const uint32_t> overlay{};
};

/// Posed vertex relative to the viewport, with texture coordinates in texels.
struct GroundVertex {
    float x{}, elevation{}, z{}, u{}, v{};
};

/// A clipped picture or a texture with its posed triangle list.
struct GroundMaterial {
    int32_t left{}, top{}, foot{}, elevation{};
    uint32_t width{}, height{};
    /// Tightly packed ARGB with zero alpha outside the silhouette and sight.
    std::vector<uint32_t> pixels{};
    /// Empty for a picture with a projected foot.
    std::vector<GroundVertex> triangles{};
};

/// Screen-sized art attached to a world point in map pixels. The picture
/// keeps its classic offset from the point and stays level as the view turns.
struct GroundLabel {
    int32_t x{}, elevation{}, z{};
    GroundMaterial picture{};
};

/// Ordered, keyed draws on the classic card or a separate list for live depth.
struct GroundLayers {
    std::vector<GroundMaterial>* standing{};
    std::vector<GroundLabel>* labels{}; ///< live labels above the depth pass
    void* context{};
    /// Composite one clipped cutout over the current display and finish its writes.
    void (*place)(void*, const GroundMaterial&){};
};

/// A whole-tile crop or a complete desktop. The game owns the samples through the draw.
struct GroundView {
    /// Maximum width or height of the terrain page and its output surface in pixels.
    static constexpr uint32_t texture_limit = 2048;
    /// The game's software drawing state.
    void* context{};
    /// Draw the crop into packed opaque XRGB pixels. Required.
    void (*software)(void*, std::span<uint32_t>){};
    /// Widen a packed terrain sample to opaque XRGB. Required with tiles.
    uint32_t (*colour)(uint16_t){};
    /// Row-major pointers to tightly packed 32 by 32 tiles. Empty for a desktop texture.
    std::span<const uint16_t* const> tiles{};
    uint32_t width{};  ///< crop width in pixels
    uint32_t height{}; ///< crop height in pixels
    uint32_t left{};   ///< first map pixel across
    uint32_t top{};    ///< first map pixel down
    /// Map elevations, one per 16 by 16 cell.
    std::span<const uint8_t> heights{};
    uint32_t columns{}; ///< cells in a map row
    /// Null presents the whole picture without a separate overlay.
    const GroundWindow* window{};
    /// Apply frozen world operations to card readback before the desktop. Null for bare ground.
    /// On a turn, return standing pictures separately for depth testing.
    void (*finish)(void*, std::span<uint32_t>, GroundLayers){};
};

/// Automatic and Software draw straight to the game's packed desktop.
/// A texture uploads the finished desktop. Only a layered presentation
/// needs the world commands and a separate overlay.
enum class GroundPath { automatic, software, texture, layered };

/// A synchronous terrain picture requested by the application.
struct GroundPresenter {
    /// The application's drawing options.
    void* context{};
    /// Draw into packed opaque XRGB and report the path. Null keeps the game's own surface.
    void (*draw)(void*, const GroundView&, std::span<uint32_t>, std::ostream&){};
    bool turned{}; ///< the caller also needs world geometry
    /// Queries the current menu choice. Null always uses the supplied draw function.
    GroundPath (*selected)(void*){};

    /// Selects the drawing path before drawing the world.
    /// @return the game's default when the shell supplies no draw function
    [[nodiscard]] GroundPath path() const {
        if (!draw)
            return GroundPath::automatic;
        return selected ? selected(context) : GroundPath::layered;
    }
};

} // namespace oa::app
