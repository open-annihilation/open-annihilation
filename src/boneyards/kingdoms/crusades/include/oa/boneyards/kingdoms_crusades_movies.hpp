// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Crusades' turn movie, war replays and end-of-war screen.
//
// A replay is a series of movie files the war's server holds; the viewer
// plays it over a small territory map. The turn movie and the end-of-war
// screen run a timed script of items: lines of text that drift and fade,
// the two sides' shields, black boxes that fade the lines in and out, a
// black fade over the screen, a dark veil over the map and a red flash at
// the screen's edges. The three screens are dialogues the War Room session
// shows over the War Room.
#pragma once

#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::boneyards::kingdoms_crusades_movies {

/// One change of a territory in a replay: the frame it takes its new owner.
struct MovieEvent {
    int32_t frame{};                                                     ///< frame of the change
    int32_t terr_id{};                                                   ///< territory that changes
    kingdoms_crusades::Owner owner{kingdoms_crusades::Owner::contested}; ///< its new owner
    friend bool operator==(const MovieEvent&, const MovieEvent&) = default;
};

/// A replay read so far: the frame it starts on, the frame past its last
/// change, who holds every territory when it starts, and each change of
/// every file read, in file order.
struct MovieScript {
    int32_t first_frame{}; ///< frame the replay starts on
    int32_t frame_count{}; ///< frames from the first to the end
    /// Owner of each territory when the replay starts, in map order.
    std::vector<kingdoms_crusades::Owner> initial{};
    std::vector<MovieEvent> events{}; ///< changes, in file order
};

/// What reading one replay file found.
struct MovieFileRead {
    bool more{}; ///< true when the series asks for the next file
};

/// Reads one file of a replay into the script.
///
/// A file starts with a frame in hexadecimal; the first file's sets both
/// ends of the replay. One letter follows per territory, in territory-id
/// order (C contested, H Honor, T Terror; another letter changes nothing);
/// only the first file's letters set the starting owners. The changes
/// follow, one per line: the frame in hexadecimal, the territory id, the
/// new owner's letter and a number nobody reads. A change of a territory
/// the map lacks is dropped; a change past the end moves the end to its
/// frame plus one. A change at frame 0 ends the series. When the file ends
/// on a change at another frame, or on a line that is no change, the next
/// file is asked for; a file whose first frame is 0 holds no changes.
///
/// @param bytes the file's bytes
/// @param map the map the replay plays over; ascending by territory id
/// @param first_file true for the series' first file; it resets the script
/// @param[in,out] script the replay read so far
/// @return what the file asks for next
MovieFileRead read_movie_file(
    std::span<const uint8_t> bytes,
    const kingdoms_crusades::DarienMap& map,
    bool first_file,
    MovieScript* script
);

/// The address one replay file is downloaded from: the war's id followed
/// by the file's number and ".frd".
///
/// @param darien_id which war; may be empty
/// @param index replay file number, from 0
/// @return the address, for example "70.frd" for war "7" and file 0
[[nodiscard]] std::string replay_address(std::string_view darien_id, int32_t index);

/// The line the player reads while one replay file downloads.
///
/// @param index replay file number, from 0
/// @return the line, for example "Downloading Darien0..."
[[nodiscard]] std::string replay_download_line(int32_t index);

/// The line the player reads when a later replay file cannot be fetched.
inline constexpr const char* kMovieDownloadFailed = "HTTP Error: Please try again later";

/// Restores the cells one fill marked, writing the interior mark back over
/// the filled mark across the connected run.
///
/// The fill paints a run of interior cells (1) as filled (a newline, 10);
/// this writes 1 back over the run the point lies in and over the runs of
/// the rows above and below that touch it, so the next fill can fill the
/// territory again. A point on no filled cell changes nothing.
///
/// @param grid cells, row first, width by height
/// @param width columns of the grid
/// @param height rows of the grid
/// @param x column of the point, inside the grid
/// @param y row of the point, inside the grid
/// @return true when the point lay on a filled cell
bool restore_movie_marks(
    std::span<uint8_t> grid, int32_t width, int32_t height, int32_t x, int32_t y
);

/// A territory map drawn small: each side's picture shrunk to the map's
/// size, and the territories filled from the picture of their owner.
class MovieMap {
  public:

    /// Shrinks the side pictures and paints every territory's owner: Honor
    /// everywhere first, then each territory another side holds, in map
    /// order.
    ///
    /// @param map the territories and their owners
    /// @param pictures the borders and the three side pictures
    /// @param width columns of the small map
    /// @param height rows of the small map
    void paint(
        const kingdoms_crusades::DarienMap& map,
        const kingdoms_crusades::AllegiancePictures& pictures,
        int32_t width,
        int32_t height
    );

    /// Fills one territory from its new owner's picture.
    ///
    /// @param index place of the territory in the map
    /// @param owner its new owner
    void fill(std::size_t index, kingdoms_crusades::Owner owner);

    /// Returns the map's columns.
    [[nodiscard]] int32_t width() const noexcept;
    /// Returns the map's rows.
    [[nodiscard]] int32_t height() const noexcept;
    /// Returns the map's samples, row first.
    [[nodiscard]] std::span<const uint16_t> samples() const noexcept;

  private:

    const kingdoms_crusades::AllegiancePictures* source_{};
    int32_t width_{};
    int32_t height_{};
    int32_t grid_width_{};
    int32_t grid_height_{};
    std::vector<uint8_t> grid_{};
    std::array<std::vector<uint16_t>, 3> sides_{};
    std::vector<uint16_t> samples_{};
    std::vector<std::array<int32_t, 2>> anchors_{};
};

/// Shrinks a picture by averaging: each sample of the small picture is the
/// mean of a block of the picture's colours, five bits a channel.
///
/// @param picture the picture
/// @param width columns of the small picture
/// @param height rows of the small picture
/// @return the samples, row first
[[nodiscard]] std::vector<uint16_t> shrink_movie_picture(
    const kingdoms_crusades::IndexedPicture& picture, int32_t width, int32_t height
);

/// Where a replay stands while it plays.
enum class MovieState : int32_t {
    stopped = 0, ///< at the first frame, not playing
    playing = 1, ///< advancing
    paused = 2,  ///< held on one frame
};

/// One replay playing: its script, its frame and whether it moves.
class MoviePlayback {
  public:

    /// Creates an empty playback, stopped before any replay.
    MoviePlayback() = default;

    /// Starts a replay from its first frame, stopped.
    ///
    /// @param script the replay; kept by the playback
    void load(MovieScript script);

    /// Takes a script grown by a later file, keeping the place and state.
    ///
    /// @param script the replay with the later file's changes
    void extend(MovieScript script);

    /// Starts or resumes playing from the frame showing.
    void play() noexcept;

    /// Holds the frame showing.
    void pause() noexcept;

    /// Goes back to the first frame and stops.
    void stop() noexcept;

    /// Moves to a frame without changing whether the replay is playing.
    ///
    /// @param frame frames from the first; clamped into the replay
    void seek(int32_t frame) noexcept;

    /// Advances while playing, by the larger of half a frame and a
    /// thousandth of the replay's length. The place runs on past the end, so a
    /// later file's changes that it has passed are not played.
    void tick() noexcept;

    /// Returns where the replay stands, in frames from its first frame.
    /// While it plays this can be past the last one.
    [[nodiscard]] double position() const noexcept;

    /// Returns where the replay stands.
    [[nodiscard]] MovieState state() const noexcept;

    /// Returns the frame showing.
    [[nodiscard]] int32_t frame() const noexcept;

    /// Returns how many frames the replay runs.
    [[nodiscard]] int32_t frame_count() const noexcept;

    /// Returns the replay playing.
    [[nodiscard]] const MovieScript& script() const noexcept;

  private:

    MovieScript script_{};
    double position_{};
    MovieState state_{MovieState::stopped};
};

/// One corner of a quad the movie screens draw: its place on the screen,
/// its colour (opacity in the top byte) and its place in the picture.
struct MovieVertex {
    float x{};         ///< column on the screen
    float y{};         ///< row on the screen
    float z{};         ///< depth; always 0
    float rhw{};       ///< reciprocal depth; 1, or 0 in the flash's quads
    uint32_t colour{}; ///< opacity in the top byte, then red, green, blue
    uint32_t unused{}; ///< a field the screens leave as it was
    float u{};         ///< column in the picture, 0 to 1
    float v{};         ///< row in the picture, 0 to 1
};

/// One request the movie screens make of the display, in order.
struct MovieDraw {
    /// What the request is.
    enum class Kind : int32_t {
        mode,    ///< chooses how the next quads mix: value is 4, 6, 7 or 8
        state,   ///< sets a display state: value and second
        plain,   ///< a quad of a picture of one colour: value names it
        picture, ///< a quad of a picture: value names it
    };

    Kind kind{Kind::mode};                ///< what the request is
    int32_t value{};                      ///< mode, state, or picture
    int32_t second{};                     ///< the state's value
    std::array<MovieVertex, 4> corners{}; ///< the quad's corners
};

/// Pictures the movie screens draw from, by the number MovieDraw names.
enum MoviePicture : int32_t {
    movie_picture_black = 1, ///< one black sample
    movie_picture_red = 2,   ///< one red sample
    /// First of each shield's four pieces: record n's piece k is
    /// movie_picture_shield + 4 * n + k.
    movie_picture_shield = 16,
};

/// One line of text the screens move and fade: which label shows it, how
/// long it lives, how long it waits before moving, where it is and how
/// far it moves each time its life passes a whole unit.
struct MovieLine {
    int32_t control{}; ///< label: 1 Text1, 2 Text2, 3 Text3
    float life{};      ///< time left; 0 hides the line
    float delay{};     ///< time left before it moves
    float x{};         ///< column of the label
    float y{};         ///< row of the label
    float dx{};        ///< columns it moves per unit of life
    float dy{};        ///< rows it moves per unit of life
};

/// Where a label stands: its place and width.
struct MovieLabel {
    int32_t x{};      ///< column
    int32_t y{};      ///< row
    int32_t width{};  ///< columns
    int32_t height{}; ///< rows
};

/// One drawing of a label, at the place a line put it.
struct MovieLabelDraw {
    int32_t control{};  ///< label: 1 Text1, 2 Text2, 3 Text3
    MovieLabel label{}; ///< where it stands when drawn
};

/// Ages the lines: each loses the step from its life and its wait (never
/// below 0); a line whose life passes a whole unit, and whose wait has
/// ended, moves by its steps, to no further than column or row 900 going
/// right or down and -500 going left or up.
///
/// @param lines the lines, in the order they were added
/// @param step time passed
void advance_movie_lines(std::span<MovieLine> lines, float step);

/// Ages the lines, then places and draws the label of each living line:
/// Text1 narrows to reach no further than the screen's right edge, Text2
/// and Text3 always reach it; the label then moves to the line's place,
/// kept inside the panel, or with no panel kept five pixels on the screen.
///
/// @param lines the lines, in the order they were added
/// @param step time passed
/// @param[in,out] labels Text1, Text2 and Text3 as they stand
/// @param panel the panel's place and size; null when the labels have none
/// @return each drawing, in order
std::vector<MovieLabelDraw> draw_movie_lines(
    std::span<MovieLine> lines,
    float step,
    std::array<MovieLabel, 3>& labels,
    const MovieLabel* panel
);

/// A side's shield, or a black box, the screens move and fade.
struct MovieShield {
    int32_t picture{-1}; ///< shield picture: 0 Honor, 1 Terror; -1 a black box
    float life{};        ///< time left; 0 hides it
    float x{};           ///< column
    float y{};           ///< row
    float dx{};          ///< columns it moves per unit of life
    float dy{};          ///< rows it moves per unit of life
    float opacity{};     ///< 0 to 255
    float change{};      ///< opacity change per unit of life
    int32_t width{};     ///< box columns
    int32_t height{};    ///< box rows
};

/// Ages the shields and boxes: each loses the step from its life; one whose
/// life passes a whole unit changes its opacity (kept from 0 to 255) and
/// moves as a line does.
///
/// @param shields the shields and boxes, in the order they were added
/// @param step time passed
void advance_movie_shields(std::span<MovieShield> shields, float step);

/// Ages the shields and boxes, then draws each living one: a box as a black
/// quad of its opacity (opaque at 255), a shield as its four pieces at its
/// opacity; a shield at exactly 255 or at 0 draws nothing.
///
/// @param shields the shields and boxes, in the order they were added
/// @param step time passed
/// @return the requests, in order
std::vector<MovieDraw> draw_movie_shields(std::span<MovieShield> shields, float step);

/// The dark veil over the turn movie's map: a grid of cell corners, each an
/// opacity of black, that lifts, holds and falls back.
struct MovieVeil {
    int32_t x{};                 ///< column of the first cell
    int32_t y{};                 ///< row of the first cell
    int32_t columns{};           ///< cells across
    int32_t rows{};              ///< cells down
    int32_t mode{};              ///< 0 hold, 1 shimmer, 2 lift, 3 fall back
    std::vector<uint8_t> grid{}; ///< corner opacities, `columns` to a row
    int32_t amplitude{4};        ///< the shimmer's size
    float level{255};            ///< opacity the veil moves to
};

/// Makes the veil over a map: every corner dark.
///
/// @param x column of the first cell
/// @param y row of the first cell
/// @param columns cells across
/// @param rows cells down
/// @return the veil
[[nodiscard]] MovieVeil make_movie_veil(int32_t x, int32_t y, int32_t columns, int32_t rows);

/// Moves the veil one frame, then draws each cell of 16 by 16 pixels that
/// is not wholly clear, its corners' opacities blending across it.
///
/// @param[in,out] veil the veil
/// @param random a number from 0 to below the amplitude, for each corner the
///        shimmer moves; unused in the other modes, and null holds the
///        shimmer still (the turn movie never shimmers)
/// @return the requests, in order
std::vector<MovieDraw> draw_movie_veil(MovieVeil& veil, int32_t (*random)(int32_t limit));

/// The red flash at the screen's edges when territories fall.
struct MovieFlash {
    float strength{};  ///< 1 when struck, fading by 0.05 each frame
    float width{25};   ///< pixels the flash reaches in from each edge
    uint32_t colour{}; ///< the edges' opacity, in the top byte
};

/// Fades the flash one frame, then draws its eight quads around the
/// screen's edges, opaque at the edge and clear inside, while it shows.
///
/// @param[in,out] flash the flash
/// @param screen_width columns of the screen
/// @param screen_height rows of the screen
/// @return the requests, in order
std::vector<MovieDraw>
draw_movie_flash(MovieFlash& flash, int32_t screen_width, int32_t screen_height);

/// The time the movie screens advance in one frame at a frame rate.
///
/// @param frames_per_second frames drawn each second; 0 or less counts as 1
/// @return 10.5 divided by the rate, kept from 0.1 to 1
[[nodiscard]] float movie_step(double frames_per_second) noexcept;

/// The Crusades' movie screens, in the order they opened.
///
/// The turn movie (bymetamovie) runs the war's opening over the territory
/// map and closes at its end; the replay viewer (bymovieviewerdialogue)
/// plays the war's replay with Play, Pause, Stop and its slider; the
/// end-of-war screen runs on the turn movie's panel without its map, then
/// opens the replay. The session's service downloads each replay file; its arrival is handed to
/// on_file_arrived.
class MovieDialogues final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    /// Creates the dialogues with none open.
    MovieDialogues();
    /// Closes any screen open.
    ~MovieDialogues() override;
    MovieDialogues(const MovieDialogues&) = delete;
    MovieDialogues& operator=(const MovieDialogues&) = delete;

    /// Binds the service that downloads replays, and closes any screen open.
    ///
    /// @param service the open session's service; null when the session ends
    void bind(const BoneyardsService* service);

    /// Opens the turn movie over the territory map and starts it.
    ///
    /// @param data territory map and its pictures
    /// @return false when the map holds no territories
    [[nodiscard]] bool open_turn_movie(const kingdoms_crusades::CrusadesData& data);

    /// Opens the end-of-war screen for a war that ended.
    ///
    /// @param data territory map and its pictures
    /// @return false when the war has not ended
    [[nodiscard]] bool open_end_of_war(const kingdoms_crusades::CrusadesData& data);

    /// Opens the war's replay and asks for its first file when the war has
    /// an address. Ok closes the viewer even while the file is on the way.
    ///
    /// @param data territory map and its pictures
    /// @return false when the map holds no territories
    [[nodiscard]] bool open_replay(const kingdoms_crusades::CrusadesData& data);

    /// Takes a download the service finished, as file_arrived reports it.
    ///
    /// @param url address fetched
    /// @param path file it was saved to
    /// @param status kFetchFailed when it did not arrive
    void on_file_arrived(const char* url, const char* path, int32_t status);

    /// Advances the screen in front by the time since the last call.
    ///
    /// @param clock_ms the session's clock, in milliseconds
    void pump(uint64_t clock_ms);

    /// Returns the screen in front, by its panel's name; empty when none is open.
    [[nodiscard]] std::string_view screen() const override;

    /// Fills a panel the screens have just loaded.
    ///
    /// @param panel the screen's controls
    /// @param files the installed game files
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Puts what changed since the last refresh in the panel.
    ///
    /// @param panel the screen showing
    /// @param files the installed game files
    /// @return true when something on the screen changed
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Tells whether a screen under the one in front stays open.
    ///
    /// @param screen a screen shown before
    /// @return false for a movie screen, which closes as the next one opens
    [[nodiscard]] bool holds(std::string_view screen) const override;

    /// Acts on a control the player pressed.
    ///
    /// @param panel the screen showing
    /// @param control the control's name
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;

    /// Closes the screen in front without sending anything. The end-of-war
    /// screen stays: it plays to its end.
    void dismiss() override;

    /// Returns what the player is to read in a message box, once.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;

    /// Leaves the replay when the player acknowledges a failed first download, or
    /// that the war that ended has none.
    void agree() override;

    /// Takes the request to leave the Crusades for the public War Room.
    ///
    /// @return true once after Cancel or either acknowledgement agree() takes
    [[nodiscard]] bool war_room_wanted();

    /// Takes the request to open the Crusades' map again.
    ///
    /// @return true once after the replay's Ok
    [[nodiscard]] bool map_wanted();

    /// Learns whether the next war has begun. Until then Ok does nothing in
    /// the replay that follows a war's end.
    ///
    /// @param map the territory map after the service's last answer
    void follow_war(const kingdoms_crusades::DarienMap& map);

    /// Returns the picture that covers the War Room behind the replay viewer.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueIcon backdrop() const override;

    /// Tells whether the pointer is out of sight, as it is during the end-of-war screen.
    [[nodiscard]] bool pointer_hidden() const override;

    /// Returns the characters an entry takes; the movie screens have none.
    ///
    /// @param control the entry's name
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;

    /// Returns whether an entry shows asterisks; none does here.
    ///
    /// @param control the entry's name
    [[nodiscard]] bool masked(std::string_view control) const override;

    /// Returns the pictures of the frame showing, kept until it changes.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;

    /// Returns the replay slider's range and place.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;

    /// Moves the replay to the slider's frame.
    ///
    /// @param position frames from the first
    void scroll_to(int32_t position) override;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::boneyards::kingdoms_crusades_movies
