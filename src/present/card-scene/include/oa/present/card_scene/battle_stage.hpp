// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle as the card draws it, for either game: the sprite pages and
// the card's pages that hold them, the model stage, and the order in which
// a frame's draws are handed to the stages. Its caller owns the executor,
// the targets, the terrain and the frame's place in the window, and hands
// it a frame, a view and its render profile's values; nothing here asks
// which game is played.
#pragma once

#include "oa/present/card.hpp"
#include "oa/present/card/executor.hpp"
#include "oa/present/card_scene/full_fog.hpp"
#include "oa/present/card_scene/materials_stage.hpp"
#include "oa/present/card_scene/runtime_full.hpp"
#include "oa/present/gpu_world/sprite_pages.hpp"
#include "oa/present/gpu_world/terrain_atlas.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace oa::platform::job_pool {
class Pool;
} // namespace oa::platform::job_pool

namespace oa::app::card_scene {

namespace card = oa::present::card;

/// The atlas levels the card holds and draws from: the tile levels 0 to 2,
/// the last of which the zoom floor of one sixth draws
/// (full_terrain::plan_terrain_draw).
inline constexpr uint8_t full_terrain_levels = 3;

/// Side of an ordinary sprite page, in texels, and of the largest page a
/// frame too big for one may have of its own.
inline constexpr uint32_t full_sprite_page_side = 1024;
inline constexpr uint32_t full_largest_sprite_page_side = 2048;
/// Texel memory the sprite pages start a match with: sixteen ordinary pages.
inline constexpr std::size_t full_sprite_page_memory = std::size_t{64} * 1024 * 1024;
/// The most the sprite pages, and each of the model stage's page sets, grow
/// to where one frame's sprites fill them, as far as the caller's growth
/// hooks allow.
inline constexpr std::size_t full_largest_page_memory = std::size_t{512} * 1024 * 1024;

/// The vertices of a frame, by what made them.
struct FullFrameVertices {
    std::size_t total{};   ///< every vertex the frame held
    std::size_t shadows{}; ///< the model stage's shadows
    std::size_t models{};  ///< the units, 3D features, projectiles, debris and fragments
    std::size_t sprites{}; ///< sprites, particle squares and lines
    float zoom{};          ///< the zoom the frame was drawn at
};

/// Returns the texel bytes the pages of an atlas take at the levels the
/// card holds, which a memory guard counts before they are made.
///
/// @param atlas the atlas
/// @return the bytes
[[nodiscard]] uint64_t atlas_page_bytes(const oa::present::gpu_world::TerrainAtlas& atlas) noexcept;

/// Uploads levels 0 to full_terrain_levels - 1 of an atlas's pages as the
/// executor's pages, and lets each page's texels go once the card holds
/// them: the atlas keeps its grid and its pages' sizes and levels, which
/// the builder reads.
///
/// Throws full::CardError when a page cannot be made or filled.
///
/// @param[in,out] executor the executor
/// @param[in,out] atlas the atlas, whose texels are freed
/// @param[out] pages the executor's page for each page of the atlas, in order
/// @param[in,out] bytes the texel bytes uploaded, added to
/// @param what the atlas, for the error
void upload_atlas_pages(
    card::Executor& executor,
    oa::present::gpu_world::TerrainAtlas& atlas,
    std::vector<card::PageHandle>& pages,
    uint64_t& bytes,
    const char* what
);

/// What a caller draws of its own among a frame's draws, at the places the
/// game's picture has it: the other game's water. Every member may be null.
struct SceneHook {
    void* context{};
    /// Tells whether a draw lies on the sea bed, which is drawn before every
    /// other draw of the frame.
    bool (*on_sea_bed)(void* context, const full::WorldDraw& draw){};
    /// Returns where a model draw notes its vertices' heights
    /// (full::ModelFrameInputs::vertex_heights); null for a draw whose
    /// heights nothing reads.
    std::vector<float>* (*vertex_heights)(void* context, const full::WorldDraw& draw){};
    /// Follows a draw, with the frame's vertices and indices as they stood
    /// before it.
    void (*drawn)(
        void* context,
        card::CardFrame& frame,
        const full::WorldDraw& draw,
        std::size_t first_vertex,
        std::size_t first_index
    ){};
    /// Follows the shadows, before the draws from the frame's ground pass on.
    void (*surface)(void* context, card::CardFrame& frame){};
};

/// What a frame's emission reads.
struct StageInputs {
    /// The frame, the view, the sight, the gamma and the game's rules, whose
    /// colours are read for every set the frame names.
    full::SpriteStageInputs sprites;
    full::ModelFrameInputs models; ///< the frame and the models' rules
    float gamma{1.0F};             ///< the display gamma of the pictures' colours
    /// An installed graphics pack's pictures, followed for this frame
    /// (MaterialsStage::follow); null for none.
    MaterialsStage* materials{};
    SceneHook hook{};                     ///< the caller's own draws; empty for none
    oa::platform::job_pool::Pool* pool{}; ///< the drawing threads; null for none
};

/// The pages and stages one game's battle is drawn with.
class BattleStage {
  public:

    /// Makes a stage with empty pages.
    ///
    /// @param executor the executor its pages are made on; it outlives the stage
    explicit BattleStage(card::Executor& executor) noexcept : executor_(executor) {}

    BattleStage(const BattleStage&) = delete;
    BattleStage& operator=(const BattleStage&) = delete;

    /// Begins a frame: the last frame's packed pictures go, what the frame
    /// places stays on the pages until the next one, and the pages grow where
    /// those alone fill them, as far as the hooks allow.
    ///
    /// @param growth what the pages ask before they grow
    /// @param body_detail units far away may be drawn from fewer faces
    void begin_frame(const oa::present::gpu_world::GrowthHooks& growth, bool body_detail);

    /// Emits the frame's draws into the card's frame through the inputs'
    /// view, each to the stage of its kind: what lies on the sea bed, then
    /// the rest of what the frame draws before its ground pass, the models'
    /// shadows, the caller's surface, then everything else in the frame's
    /// order. The pages' changed texels are uploaded before it returns.
    ///
    /// Throws full::CardError when a page cannot be made or filled.
    ///
    /// @param inputs the frame, the view and the rules
    /// @param[in,out] frame the card's frame the batches are appended to
    void emit(StageInputs& inputs, card::CardFrame& frame);

    /// Destroys the card's pages of the stages, as at a match's end.
    void destroy_pages() noexcept;

    /// Forgets the sprite pages' card pages, which went with the executor's
    /// last renderer.
    void forget_card_pages() noexcept;

    /// Empties the sprite pages and forgets what the log said of the match.
    void end_match();

    /// Returns the pages the sprites are placed on.
    ///
    /// @return the pages
    [[nodiscard]] oa::present::gpu_world::SpritePages& sprite_pages() noexcept {
        return sprite_pages_;
    }

    /// Returns the model stage.
    ///
    /// @return the stage
    [[nodiscard]] full::ModelStage& models() noexcept { return models_; }

    /// Returns the model stage.
    ///
    /// @return the stage
    [[nodiscard]] const full::ModelStage& models() const noexcept { return models_; }

    /// Returns what the sprite stage did on the last frame emitted.
    ///
    /// @return its counts
    [[nodiscard]] const full::SpriteStageResult& sprites() const noexcept { return sprites_; }

    /// Returns what the fog of the last frame emitted was drawn with, in a
    /// game that darkens what is out of sight (ExploredLook::darkened).
    ///
    /// @return its counts
    [[nodiscard]] const full_fog::ShroudCounts& shroud() const noexcept { return shroud_; }

    /// Returns the stages' vertices of the last frame emitted, its total and
    /// zoom left at none.
    ///
    /// @return the counts
    [[nodiscard]] const FullFrameVertices& vertices() const noexcept { return vertices_; }

    /// Tells whether the pages left sprites or textures out of a frame in
    /// this match, holding as much as they may.
    ///
    /// @return true once they did
    [[nodiscard]] bool page_memory_full() const noexcept { return page_memory_full_; }

  private:

    /// The card's page that holds a page of the sprite pages.
    struct CardPage {
        card::PageHandle handle{}; ///< none for a page not made
        uint32_t size{};           ///< texels a side it was made with
        /// The sprite page's revision whose texels it holds; 0 for none
        /// uploaded yet, which uploads the whole page.
        uint64_t revision{};
    };

    /// Returns the card's page for a sprite page, making it when the page
    /// is new or has a new size; the page at its old size is destroyed once
    /// the frame has run. None for a page the sprite pages do not hold.
    [[nodiscard]] card::PageHandle card_page(uint32_t page);

    /// Makes a page for one packed picture and fills it now. The page is
    /// retired at the start of the next frame. None for an empty picture.
    [[nodiscard]] card::PageHandle
    packed_page(int32_t width, int32_t height, const card::Texel* texels);

    /// Retires the packed pages of the frame that has run.
    void retire_beam_pages() noexcept;

    /// Gives the model stage the colours of every set the frame's models name.
    ///
    /// @param list the frame
    /// @param profile the game's rules
    /// @param gamma the display gamma
    void set_model_colours(
        const oa::present::scene::Frame& list,
        const oa::present::GameRenderProfile& profile,
        float gamma
    );

    /// Returns the sprite pages' number of a picture's colours, giving the
    /// pages their palette the first time a frame asks. Uses that share one
    /// palette share a number, so that a game with one has its pictures on
    /// the pages once.
    ///
    /// @param use the kind of picture
    /// @param colour_set the game's set of colours for it
    /// @return the pages' colour set
    [[nodiscard]] oa::present::gpu_world::ColourSet
    sprite_colours(oa::present::PictureUse use, uint8_t colour_set);

    /// Emits the fog of a game that darkens what is out of sight.
    ///
    /// @param inputs the frame, whose fog it is, the view and the rules
    /// @param[in,out] frame the card's frame
    void emit_shroud(const full::SpriteStageInputs& inputs, card::CardFrame& frame);

    /// Uploads what the sprite pages changed since the card's pages last
    /// took their texels: a page made this frame whole, another its dirty
    /// rectangle; a page released is destroyed once the frame has run.
    void upload_sprite_pages();

    /// Logs the sprite pages and the model stage's pages growing, and, once
    /// a match, their leaving out what a frame needs past what they may hold.
    void note_page_memory();

    card::Executor& executor_;
    oa::present::gpu_world::SpritePages sprite_pages_{oa::present::gpu_world::Limits{
        full_sprite_page_side,
        full_largest_sprite_page_side,
        full_sprite_page_memory,
        full_largest_page_memory
    }};
    std::vector<uint8_t> tile_texels_; ///< a fading fog tile's texels as the pages hold them
    /// Where each of the sprite pages' colour sets has its palette, by number.
    std::vector<const uint8_t*> sprite_palettes_;

    /// The sets this frame's sprites have asked for.
    struct SpriteColours {
        oa::present::PictureUse use{};
        uint8_t colour_set{};
        oa::present::gpu_world::ColourSet number{};
    };

    std::vector<SpriteColours> frame_colours_;
    const oa::present::GameRenderProfile* profile_{}; ///< the rules of the frame being emitted
    float gamma_{1.0F};                               ///< and its display gamma
    std::vector<CardPage> card_pages_;         ///< the card's pages, by the sprite pages' index
    std::vector<card::PageHandle> beam_pages_; ///< the packed pictures of the frame
    full::ModelStage models_;
    full::SpriteStageResult sprites_{};
    full_fog::ShroudCounts shroud_{};
    FullFrameVertices vertices_{};
    bool overflow_logged_{};    ///< the sprite pages overflowing a frame has been logged
    bool stage_error_logged_{}; ///< a model stage error has been logged
    /// The memory limits of all the pages together, as the log last named
    /// them in this match; 0 before the match's first frame.
    std::size_t logged_page_memory_{};
    bool page_memory_full_{};
    /// The pages' held_refusals counts together when last looked at.
    uint64_t held_refusals_seen_{};
};

} // namespace oa::app::card_scene
