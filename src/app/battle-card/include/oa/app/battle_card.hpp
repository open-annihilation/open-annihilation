// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle seen from above as the graphics card draws it, for every game:
// the shared card scene, fed the planned frame, the game's render profile and
// the map's terrain, into one picture of the battle's own size. A game's
// window shows that picture under its panels, or reads it back into a frame of
// its own; a run with no window reads it back.
#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace oa::present {
struct GameRenderProfile;

namespace scene {
struct Frame;
} // namespace scene
} // namespace oa::present

namespace oa::app {

class RendererHost;
struct LivePictureHooks;

/// One battle picture for the card.
struct CardView {
    /// The recorded battlefield; one without draws shows the ground alone.
    const oa::present::scene::Frame* frame{};
    /// The game's rules, whose terrain is the map's.
    const oa::present::GameRenderProfile* profile{};
    /// A number that changes with the match, whose ground and pictures the
    /// card holds until it does. Above 0.
    uint64_t match{};
    int32_t width{};       ///< the picture's width, the battle's own
    int32_t height{};      ///< the picture's height, the battle's own
    int32_t view_width{};  ///< the battlefield's width, from the left edge
    int32_t view_height{}; ///< the battlefield's height, from the top edge
    float zoom{1};         ///< its pixels to a map pixel
    /// The samples along each axis of a pixel the Enhanced anti-aliasing row
    /// asks the card to draw the battlefield with: 1 for none.
    uint32_t supersample{1};
    /// The map pixel at the battlefield's left edge, below 0 where black lies
    /// before the map. The frame may have been recorded from another.
    int32_t camera_x{};
    int32_t camera_y{}; ///< the map pixel at the battlefield's top edge
    /// The battlefield's picture where something else drew it, an opaque XRGB
    /// pixel for each of view_width by view_height: it is laid down as it is
    /// and the frame is not drawn.
    std::span<const uint32_t> drawn{};
    /// The table that drew the battlefield's picture and left it on the card,
    /// which gives it to the renderer; null where `drawn` or the frame is the
    /// picture.
    const LivePictureHooks* kept{};
    /// The samples along each axis of a pixel `drawn` or `kept` was reduced from.
    uint32_t drawn_supersample{1};
};

/// Why the card drew no picture.
enum class CardStop : uint8_t {
    none,          ///< it drew one
    call,          ///< a call the card's driver was given failed
    function_test, ///< the card lacks something the scene needs
    memory,        ///< the machine has no room for the battle's pictures
    refused,       ///< the frame was refused before anything was drawn
};

/// What drawing one picture came to.
struct CardResult {
    CardStop stop{CardStop::none};
    std::string reason{}; ///< why; a failed call's text starts with the call
    /// Why a picture left on the card (CardView::kept) had to be read back
    /// and sent to the renderer; empty where it was not.
    std::string read_back{};
};

/// What the card drew of the last picture.
struct CardCounts {
    uint32_t terrain{}; ///< quads of ground
    uint32_t sprites{}; ///< pictures
    uint64_t meshes{};  ///< units, map models and shots
    uint64_t shadows{}; ///< shadows of models
    uint32_t shroud{};  ///< quads and tiles of the shroud
    /// The samples along each axis of a pixel the battlefield was drawn
    /// with and reduced from; 1 for a picture drawn straight.
    uint32_t supersample{1};
};

/// Asks whether the machine has room for more pictures on the card, and says
/// what came of asking.
struct CardMemory {
    void* context{};
    /// Tells whether `bytes` more may be taken. Null: always.
    bool (*fits)(void* context, uint64_t bytes){};
    /// Takes a line for the graphics log, without its prefix or its line end:
    /// the samples a pixel in use, and what kept them under those asked for.
    /// Null: nothing is said.
    void (*say)(void* context, const std::string& line){};
};

/// The card, the scene's pages on it and the battle's picture.
class BattleCard {
  public:

    /// Makes a card with no renderer (open).
    BattleCard();
    BattleCard(const BattleCard&) = delete;
    BattleCard& operator=(const BattleCard&) = delete;

    /// Closes the card (close).
    ~BattleCard();

    /// Takes a renderer and tests that it can draw the scene
    /// (oa::app::card_scene::run_full_function_test).
    ///
    /// @param renderer the renderer; it must outlive the card or its close
    /// @param texture_limit the largest texture edge it makes; 0 for no limit
    /// @param software the renderer is SDL's software renderer
    /// @param memory what is asked before the card takes more memory
    /// @return CardStop::none once the card can draw
    [[nodiscard]] CardResult
    open(SDL_Renderer* renderer, uint32_t texture_limit, bool software, CardMemory memory);

    /// Takes SDL's software renderer over a surface of its own, for a run
    /// with no window.
    ///
    /// @return CardStop::none once the card can draw
    [[nodiscard]] CardResult open_offscreen();

    /// Tells whether the card has a renderer that passed the test.
    ///
    /// @return true between open and close
    [[nodiscard]] bool is_open() const noexcept;

    /// Draws one picture. The ground is laid out on the card at a match's
    /// first picture.
    ///
    /// @param view the frame, the rules and the camera
    /// @return CardStop::none when `picture` holds the view
    [[nodiscard]] CardResult draw(const CardView& view);

    /// Returns the last picture drawn.
    ///
    /// @return its texture, the card's own; null before one was drawn
    [[nodiscard]] SDL_Texture* picture() const noexcept;

    /// Returns what the last picture was drawn from.
    ///
    /// @return its counts
    [[nodiscard]] const CardCounts& counts() const noexcept;

    /// Reads the last picture back.
    ///
    /// @param[out] pixels one opaque XRGB pixel for each of the picture's
    /// @return empty on success, otherwise the call that failed
    [[nodiscard]] std::string read_back(std::span<uint32_t> pixels);

    /// Gives back everything taken from the renderer, which may go afterwards.
    void close() noexcept;

    /// Forgets the model frames the card has drawn, so the next picture reads
    /// the team textures again. The colours stay.
    void drop_model_frames() noexcept;

  private:

    struct Parts;
    std::unique_ptr<Parts> parts_;
};

/// The card a battle is drawn on: the window's, or a windowless run's own.
/// Without `ready` there is none, and Software draws.
struct CardPort {
    void* context{};
    /// Tells whether the card may draw the next frame (Window::card_ready).
    bool (*ready)(void* context){};
    /// Tells the window, before `ready`, whether the next battle is seen
    /// turned, so that it presents through the device the turned view draws
    /// on (Window::Parts::follow_card). Null: nothing presents.
    void (*follow)(void* context, bool turned){};
    /// Draws a battle (Window::draw_card), and counts what it drew.
    CardResult (*draw)(void* context, const CardView& view, CardCounts& counts){};
    /// Reads the last picture back (BattleCard::read_back); false once it is
    /// gone.
    bool (*read_back)(void* context, std::span<uint32_t> pixels){};
    /// Gives the window's renderer, whose device a turned view shares. Null:
    /// none.
    RendererHost* (*host)(void* context){};
    std::string_view name{}; ///< what the report calls the card
    /// Forgets model frames already drawn (BattleCard::drop_model_frames).
    /// Null: the card has none.
    void (*drop_models)(void* context){};
};

/// Gives a windowless run its card, opened when a battle first asks for it.
/// A card that cannot be opened there is an error: no player is waiting for
/// Software to take over, and a check must not pass on another picture.
///
/// @param card the card, which outlives the port
/// @return the port
[[nodiscard]] CardPort offscreen_port(BattleCard& card) noexcept;

/// What the report calls the texture through_texture draws with.
inline constexpr std::string_view windowless_texture_name = "SDL software texture";

/// Draws a picture through the texture the window shows a frame with, on
/// SDL's software renderer, and reads it back. Throws std::runtime_error when
/// a call fails.
///
/// @param pixels the picture, opaque XRGB
/// @param width its width
/// @param height its height
/// @return the picture the renderer made
[[nodiscard]] std::vector<uint32_t>
through_texture(std::span<const uint32_t> pixels, int32_t width, int32_t height);

/// Writes the line that names the card scene and what it drew.
///
/// @param report where the line goes
/// @param view the picture
/// @param counts what the card drew of it
void report_card(std::ostream& report, const CardView& view, const CardCounts& counts);

} // namespace oa::app
