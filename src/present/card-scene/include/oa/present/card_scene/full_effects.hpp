// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Optional world effects between Full's GPU draw and its interface overlays.
#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace oa::app::full_effects {

/// Reusable upload of the processed battlefield, released before its renderer.
struct Upload {
    SDL_Texture* texture{}; ///< RGBA streaming texture
    int width{};            ///< allocated columns
    int height{};           ///< allocated rows
    /// Releases the reusable upload texture.
    ~Upload();
    Upload() = default;
    Upload(const Upload&) = delete;
    Upload& operator=(const Upload&) = delete;
    /// Releases the texture and its recorded dimensions.
    void reset() noexcept;
};

/// Mutable RGBA pixels and their mapping to battlefield layout coordinates.
struct Pixels {
    std::span<uint8_t> bytes;
    uint32_t width{};
    uint32_t height{};
    uint32_t pitch{};
    float origin_x{}; ///< battlefield coordinate of the first output pixel
    float origin_y{};
    float scale_x{1}; ///< output pixels per battlefield layout pixel
    float scale_y{1};
    int row_offset{}; ///< cropped rows relative to the complete battlefield readback
};

/// What a pass needs of the world the card drew.
enum class Pass : uint8_t {
    /// The world's own pixels, which heat distortion moves: they are read
    /// back, processed and drawn back in place. The readback waits for the
    /// card to finish drawing the world, supersampled or not.
    world,
    /// Light alone, which only adds to the world: `process` paints it over
    /// opaque black and the card adds the result to the world, which is
    /// never read back. Adding is exact: a channel the processor would have
    /// raised by whole steps, clamped at 255, is raised by the same steps.
    light,
};

/// Reads and processes only the battlefield, restoring window and target state.
///
/// A failure leaves the world as the card drew it: nothing is drawn over it
/// unless the processed pixels were uploaded whole.
///
/// @param renderer renderer holding the completed world
/// @param upload reusable output texture
/// @param battlefield window layout rectangle, excluding interface strips
/// @param moved_target zoomed-out world target, or null for the window
/// @param moved_factor target pixels per layout pixel; the target has a one-pixel border
/// @param process compositor called before the processed pixels are uploaded
/// @param effect_bounds optional affected rectangle in battlefield coordinates, including sampling margin
/// @param fits the memory guard, asked for the bytes the readback and its
///        conversion, or the light pass's layer, and a grown upload hold
///        together before any is made; empty allows every size
/// @param final_target the texture the window's frame is presented into, or null for the window
/// @param pass whether the world is read back and drawn back, or only added to
/// @return empty on success, otherwise the SDL failure or the guard's refusal
std::string compose(
    SDL_Renderer* renderer,
    Upload& upload,
    const SDL_Rect& battlefield,
    SDL_Texture* moved_target,
    uint32_t moved_factor,
    const std::function<void(const Pixels&)>& process,
    const SDL_FRect* effect_bounds = nullptr,
    const std::function<bool(uint64_t bytes)>& fits = {},
    SDL_Texture* final_target = nullptr,
    Pass pass = Pass::world
);

/// The effects of a frame as triangles, in the pixels of the target they are
/// drawn into.
struct CardMesh {
    /// Rows of the battlefield whose texture coordinates are moved along
    /// the row, drawn in place of it from a copy the target's size.
    std::vector<SDL_Vertex> heat{};
    std::vector<int> heat_indices{};
    /// Quads of the falloff picture (falloff_share) in the lights' colours,
    /// added to the battlefield.
    std::vector<SDL_Vertex> lights{};
    std::vector<int> light_indices{};

    /// Empties it, keeping its memory.
    void clear() noexcept;
};

/// The part of a target the effects are drawn over, and how its pixels lie
/// over the battlefield's layout pixels.
struct Place {
    SDL_Rect area{};  ///< target pixels
    float origin_x{}; ///< battlefield coordinate of the area's first pixel
    float origin_y{};
    float scale_x{1}; ///< target pixels per battlefield layout pixel
    float scale_y{1};
    int target_width{}; ///< the whole target's size
    int target_height{};
    /// The pixels the battlefield covers any of: the area, and the one more
    /// at each edge that falls inside a pixel.
    SDL_Rect covered{};
};

/// Finds where the battlefield lies in the target it is drawn into, in the
/// logical presentation and scale the renderer has now.
///
/// @param renderer the renderer, its target the window's or the final one's
/// @param battlefield window layout rectangle, excluding interface strips
/// @param moved_target zoomed-out world target, or null for the window
/// @param moved_factor target pixels per layout pixel; the target has a one-pixel border
/// @param[out] place where it lies
/// @return empty on success, otherwise the SDL failure
std::string find_place(
    SDL_Renderer* renderer,
    const SDL_Rect& battlefield,
    SDL_Texture* moved_target,
    uint32_t moved_factor,
    Place& place
);

/// The light and the heat drawn by the card: the battlefield is never read
/// back, and nothing the size of it is uploaded. Any renderer that draws
/// textured triangles into a target takes it; it needs no shader of its own.
class CardEffects {
  public:

    CardEffects() = default;
    /// Releases the textures.
    ~CardEffects();
    CardEffects(const CardEffects&) = delete;
    CardEffects& operator=(const CardEffects&) = delete;

    /// Releases the textures.
    void reset() noexcept;

    /// Forgets the textures of a renderer that was destroyed with them.
    void forget() noexcept;

    /// Says whether a renderer draws the effects: one on a graphics card.
    /// SDL's software renderer leaves them to compose(), which the
    /// processor draws faster.
    ///
    /// @param renderer the renderer
    /// @return true where it does
    [[nodiscard]] static bool draws_with(SDL_Renderer* renderer) noexcept;

    /// Gives the texture to draw a frame's world into where heat will move
    /// its pixels, in place of the final target, whose size and logical
    /// presentation it takes. draw() then puts the world on the final target.
    ///
    /// @param renderer the renderer
    /// @param battlefield window layout rectangle, excluding interface strips
    /// @param final_target the texture the window's frame is presented into, or null for the window
    /// @param fits the memory guard, asked for the bytes of a texture made
    ///        or grown; empty allows every size
    /// @return the texture; null where there is no room for one
    SDL_Texture* begin_world(
        SDL_Renderer* renderer,
        const SDL_Rect& battlefield,
        SDL_Texture* final_target,
        const std::function<bool(uint64_t bytes)>& fits = {}
    );

    /// Draws the effects, restoring window and target state. Where the
    /// world was drawn into begin_world()'s texture, the final target is
    /// the renderer's target afterwards.
    ///
    /// @param renderer renderer holding the completed world
    /// @param battlefield window layout rectangle, excluding interface strips
    /// @param moved_target zoomed-out world target, or null for the window
    /// @param moved_factor target pixels per layout pixel
    /// @param lay_out fills the mesh for the place it is given
    /// @param fits the memory guard, asked for the bytes of a texture made
    ///        or grown; empty allows every size
    /// @param final_target the texture the window's frame is presented into, or null for the window
    /// @param world_drawn the world is in begin_world()'s texture, not yet on the final target
    /// @return empty on success, otherwise the SDL failure or the guard's refusal
    std::string draw(
        SDL_Renderer* renderer,
        const SDL_Rect& battlefield,
        SDL_Texture* moved_target,
        uint32_t moved_factor,
        const std::function<void(const Place&, CardMesh&)>& lay_out,
        const std::function<bool(uint64_t bytes)>& fits,
        SDL_Texture* final_target,
        bool world_drawn
    );

  private:

    /// Keeps the texture the battlefield is drawn into, made afresh when its size changes.
    ///
    /// @param renderer the card's renderer
    /// @param width pixels across
    /// @param height pixels down
    /// @param fits whether a texture of that many bytes may be made
    /// @return false when there is no such texture
    bool hold_world(
        SDL_Renderer* renderer,
        int width,
        int height,
        const std::function<bool(uint64_t bytes)>& fits
    );
    /// Keeps the lights' picture, made once.
    ///
    /// @param renderer the card's renderer
    /// @return false when it cannot be made
    bool hold_falloff(SDL_Renderer* renderer);

    SDL_Texture* world_{};   ///< the battlefield as the card drew it
    SDL_Texture* falloff_{}; ///< the lights' picture
    int world_width_{};
    int world_height_{};
    CardMesh mesh_;
};

/// The share of its energy a light gives at a point of its reach.
///
/// @param x distance from its centre in its radii
/// @param y distance from its centre in its radii
/// @return 1 at the centre, 0 from the edge outwards
[[nodiscard]] float falloff_share(float x, float y) noexcept;

/// Counts the times the battlefield was read back since the program began
/// (compose(), Pass::world), which a frame drawn by a graphics card never
/// does for its light and heat.
///
/// @return the count
[[nodiscard]] uint64_t world_reads() noexcept;

} // namespace oa::app::full_effects
