// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pictures an installed graphics pack gives one battle on the card, in
// place of the game's own: a unit's textures, a sprite's frames and the
// map's ground. Each is asked for by the name the game's files give the
// picture it stands in for, which the frame's draws and the terrain source
// carry. A name no pack holds has none, and the stage that asked draws the
// game's own.
//
// The pictures come from the lookup bound for the frame
// (gpu_world::bound_drawing_replacements), and a unit's are lit by the sun
// bound with it, as the turned views light them.
#pragma once

#include "oa/present/card.hpp"
#include "oa/present/card/executor.hpp"
#include "oa/present/card_scene/full_terrain.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/present/scene/terrain_source.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::card_scene {

namespace card = oa::present::card;

/// Who wears a face: what the colours of a picture that mixes in its owner's
/// depend on.
struct FaceWearer {
    uint8_t colour_set{}; ///< MeshDraw::colour_set
    uint8_t team{};       ///< MeshDraw::team
};

/// The pack's pictures of one battle.
class MaterialsStage {
  public:

    MaterialsStage() = default;
    MaterialsStage(const MaterialsStage&) = delete;
    MaterialsStage& operator=(const MaterialsStage&) = delete;

    /// Follows the lookup and the sun bound for the frame about to be drawn.
    /// Where either is not the last frame's, every picture given before is
    /// forgotten, so the pages that hold them must be emptied too.
    ///
    /// @param profile the game's rules, which outlive the frame
    /// @return true where the pictures given before are gone
    [[nodiscard]] bool follow(const oa::present::GameRenderProfile& profile);

    /// Returns the picture that covers a face in place of the game's texture.
    /// Any thread that gathers the frame's draws may ask.
    ///
    /// @param texture the texture's name, as the model names it
    /// @param frame the running frame of an animated texture; 0 for another
    /// @param wearer the unit's colours
    /// @return the picture, which keeps its address until `follow` forgets
    ///     it; null where no pack gives one that a page holds
    [[nodiscard]] const oa::present::scene::ColourPicture*
    face(std::string_view texture, int32_t frame, FaceWearer wearer);

    /// Returns the picture drawn in place of a sprite's, over the box and the
    /// hotspot of the sprite's own.
    ///
    /// @param name the sprite's sequence and frame; null for one without a name
    /// @return the picture, rgba8; one of no width where no pack gives any
    [[nodiscard]] static oa::present::materials::Picture
    sprite(const oa::present::scene::PictureName* name);

    /// Makes the card's pages of the picture that covers the map in place of
    /// its tiles, unless they are made. A picture that is not the map's size
    /// at one to four texels a map pixel, or that the machine has no room
    /// for, is left out, and the map keeps its tiles.
    ///
    /// Throws full::CardError when a page cannot be made or filled.
    ///
    /// @param[in,out] executor the executor
    /// @param terrain the map, whose name the picture is asked for by
    /// @param texture_limit the longest edge of a card's page; 0 for no limit known
    /// @param fits whether the machine has room for more bytes; null for always
    /// @param context handed to `fits`
    /// @return true where the ground is drawn with append_ground
    [[nodiscard]] bool ensure_ground(
        card::Executor& executor,
        const oa::present::scene::TerrainSource& terrain,
        uint32_t texture_limit,
        bool (*fits)(void* context, std::size_t bytes),
        void* context
    );

    /// Appends the quads of the ground's picture that the view shows.
    ///
    /// @param[in,out] frame the frame
    /// @param view the view
    /// @param target the target the quads are drawn into; none for the window
    /// @param scissor the pixels of the target the draw may write; null for all
    /// @return quads appended
    uint32_t append_ground(
        card::CardFrame& frame,
        const full_terrain::TerrainView& view,
        card::TargetHandle target,
        const card::Rect* scissor
    ) const;

    /// Gives back the ground's pages and forgets every picture, as at a
    /// match's end.
    ///
    /// @param[in,out] executor the executor the pages were made on
    void close(card::Executor& executor) noexcept;

  private:

    /// One picture given for a name, or the answer that there is none.
    struct Face {
        int32_t frame{};
        /// Whose colours it holds; 0 for a picture every unit shares.
        uint32_t wearer{};
        std::vector<uint8_t> texels{};
        oa::present::scene::ColourPicture picture{};
    };

    /// The pictures given for one texture. Each stays at its address.
    struct Texture {
        std::vector<std::unique_ptr<Face>> faces{};
        /// The surface reads the wearer's colours, so each wearer has a
        /// picture of its own.
        bool worn{};
    };

    /// Returns a texture's picture that was given before.
    [[nodiscard]] static const Face* known(const Texture& texture, int32_t frame, uint32_t wearer);

    /// Fills a face's picture from the bound lookup.
    void fill(Face& face, std::string_view texture, FaceWearer wearer) const;

    const oa::present::GameRenderProfile* profile_{};
    uint64_t lookup_{}; ///< the serial of the lookup followed; 0 for none
    oa::present::materials::MapLight light_{};
    std::shared_mutex guard_;
    std::map<std::string, Texture, std::less<>> textures_;

    uint64_t ground_map_{}; ///< the TerrainSource::revision looked at; 0 for none
    oa::present::gpu_world::TerrainPicturePlan ground_{};
    std::vector<card::PageHandle> ground_pages_;
};

} // namespace oa::app::card_scene
