// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared campaign Kingdoms players join together: the Darien territory
// map and its data. The module reads the territory definition, the allegiance
// pictures, the house crests and the side shields from the installation,
// paints the territory map in each owner's colours, and applies the answers
// and events the service sends: owners, activity, crests, status, recon, map
// information, history and what each side still needs.
#pragma once

#include "oa/boneyards/service.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::formats::fnt {
struct Font;
}

namespace oa::boneyards::kingdoms_crusades {

/// Owner of a territory, as the painted map and the owner letters use it.
enum class Owner : int32_t {
    contested = 0, ///< no side holds the territory
    honor = 1,     ///< the Order of Honor holds the territory
    terror = 2,    ///< the Council of Terror holds the territory
};

/// A rectangle of a painted frame: the left, right, top and bottom edges.
/// The fields before `left` belong to the frame that owns the rectangle.
struct FrameRect {
    int32_t before_left[3]{}; ///< frame fields ahead of the rectangle
    int32_t left{};           ///< left edge
    int32_t right{};          ///< right edge
    int32_t top{};            ///< top edge
    int32_t bottom{};         ///< bottom edge
};

/// Returns the rectangle value a corner mode asks for, along the x axis.
///
/// Modes 0 and 2 return the left edge; modes 1 and 3 return the width
/// (right minus left); every other mode returns 0.
///
/// @param rect rectangle read
/// @param mode corner mode
/// @return the left edge, the width, or 0
[[nodiscard]] int32_t crusades_rect_x_or_width(const FrameRect& rect, int32_t mode) noexcept;

/// Returns the rectangle value a corner mode asks for, along the y axis.
///
/// Modes 0 and 1 return the top edge; modes 2 and 3 return the height
/// (bottom minus top); every other mode returns 0.
///
/// @param rect rectangle read
/// @param mode corner mode
/// @return the top edge, the height, or 0
[[nodiscard]] int32_t crusades_rect_y_or_height(const FrameRect& rect, int32_t mode) noexcept;

/// A picture of 16-bit colours: the high bit set, then five bits a channel.
struct ColourPicture {
    int32_t width{};                ///< width in pixels
    int32_t height{};               ///< height in pixels
    std::vector<uint16_t> pixels{}; ///< one colour per pixel, row first
};

/// What a crest is made of. Each part is a place in one of the crest
/// pictures, or the place of a colour.
struct Crest {
    int32_t kind{};        ///< 0 a house's crest; 1 or 2 a knight's standard
    int32_t icon{};        ///< picture on the shield
    int32_t icon_colour{}; ///< colour of that picture
    int32_t shape{};       ///< shape of the shield
    int32_t primary{};     ///< first colour of the shield
    int32_t secondary{};   ///< second colour of the shield
    friend bool operator==(const Crest&, const Crest&) = default;
};

/// One house of a territory: its name, its crest and the crest's picture.
struct HouseStanding {
    std::string name{};      ///< house name; empty until an answer names it
    Crest crest{};           ///< the crest an answer gave
    ColourPicture picture{}; ///< the crest, painted; empty until an answer gives one
};

/// One territory of the Darien map.
struct Territory {
    int32_t terr_id{};                   ///< chat area id that names the territory
    std::string name{};                  ///< territory name
    std::string description{};           ///< briefing text of the territory
    std::string terrain{};               ///< terrain kind named by the definition
    std::string native_race{};           ///< race the definition calls native
    int32_t native_icon{};               ///< native icon index
    int32_t fire_x{};                    ///< fire anchor, x in map pixels
    int32_t fire_y{};                    ///< fire anchor, y in map pixels
    int32_t fire_step{5};                ///< ticks between frames of a fire, from 5 to 15
    int32_t text_x{};                    ///< text anchor, x in map pixels
    int32_t text_y{};                    ///< text anchor, y in map pixels
    Owner owner{Owner::contested};       ///< side that holds the territory
    int32_t games_forming{};             ///< battles forming, from the status answer
    int32_t battles_in_progress{};       ///< battles running, from the status answer
    int32_t players_chatting{};          ///< players chatting, from the status answer
    int32_t contested_minutes{};         ///< minutes contested, from the status answer
    std::string contest_line{};          ///< how long contested, as the map shows it
    std::string contest_duration{};      ///< how long contested, as the details show it
    std::string map_name{};              ///< map name, from the status or map answer
    std::string map_type{};              ///< map type, from the status answer
    std::string map_script{};            ///< map script, from the map answer
    int32_t influence{};                 ///< influence, from the recon answer
    int32_t traffic{};                   ///< traffic, from the recon answer
    int32_t victory_points{};            ///< victory points, from the recon answer
    int32_t honor_momentum{};            ///< Honor letters of the momentum text
    int32_t terror_momentum{};           ///< Terror letters of the momentum text
    std::string momentum_line{};         ///< momentum line; empty when tied
    HouseStanding honor_houses[3]{};     ///< leading Honor houses, from the recon answer
    HouseStanding terror_houses[3]{};    ///< leading Terror houses, from the recon answer
    std::optional<bool> on_death{};      ///< commander-death rule, from the map answer
    std::optional<bool> map_revealed{};  ///< whether the map is revealed, from the map answer
    std::optional<bool> line_of_sight{}; ///< line-of-sight rule, from the map answer
    std::string honor_races{};           ///< races Honor may play, from the map answer
    std::string terror_races{};          ///< races Terror may play, from the map answer
    Owner past_owner[3]{};               ///< side of each past owner, from the history answer
    HouseStanding past_house[3]{};       ///< house of each past owner, from the history answer
    int32_t conquest_count{};            ///< conquest count, from the history answer
    int32_t activity_side{};             ///< side ahead while contested, as the activity gives it
    int32_t activity_count{};            ///< strength of the activity while contested, 0 to 15
    float activity_scale{};              ///< size of the activity while contested, 0 to 1
    Crest crest{};                       ///< crest of the holder, from the crests answer
};

/// A territory a side still needs to win the war.
struct NeededTerritory {
    int32_t index{}; ///< place of the territory in the map
    /// The side that needs it; contested when both do.
    Owner side{Owner::contested};
    friend bool operator==(const NeededTerritory&, const NeededTerritory&) = default;
};

/// The Darien territory map: its world fields and its territories, in
/// ascending territory id order.
struct DarienMap {
    std::string name{};                    ///< world name
    int32_t width{};                       ///< world width named by the definition
    int32_t height{};                      ///< world height named by the definition
    int32_t parcel_count{};                ///< parcels named by the definition
    int32_t border_count{};                ///< borders named by the definition
    std::vector<Territory> territories{};  ///< territories, ascending by terr_id
    bool entered{};                        ///< true while the player is in the Crusades
    bool owners_known{};                   ///< true once the service has told who holds what
    std::string darien_id{};               ///< which war this is, from the entry confirmation
    bool war_over{};                       ///< true once an event ended the war
    bool honor_won{};                      ///< true when Honor won the war that ended
    bool war_begun{};                      ///< true once an event began a war
    std::string event_line{};              ///< sentence of the last event that has one
    std::vector<NeededTerritory> needed{}; ///< territories the sides still need
    std::vector<int32_t> mini_fires{};     ///< indices of up to five busiest contests
};

/// Result of reading a Darien definition.
struct DarienParse {
    bool ok{};           ///< true when the definition was read whole
    DarienMap map{};     ///< the map read; empty when reading failed early
    std::string error{}; ///< what was wrong; empty when ok
};

/// Reads a Darien definition file through the shared record reader: one
/// world record, then one parcel record per territory.
///
/// A text anchor of 0 takes the fire anchor's value. Territories come out
/// in ascending territory id order, however the file orders them.
///
/// @param path the definition file's path
/// @return the parse result
[[nodiscard]] DarienParse load_darien_definition(const std::string& path);

/// Finds a territory by its territory id.
///
/// @param map map searched
/// @param terr_id territory id asked for
/// @return index of the territory, or -1 when the map holds none
[[nodiscard]] int find_territory(const DarienMap& map, int32_t terr_id) noexcept;

/// Reads the next territory id of a list the overview's answer holds:
/// hexadecimal numbers, one space between two.
///
/// @quirk The walk goes past one space after each number, so the number after
/// a space too many is read twice.
///
/// @param[in,out] list text read from, moved to the next number
/// @param[out] terr_id the id read
/// @return false at the list's end, or at a word that is no number
[[nodiscard]] bool next_listed_id(const char** list, int32_t* terr_id);

/// Orders territories by territory id, as unsigned values.
///
/// @param first first territory
/// @param second second territory
/// @return true when first's id is below second's
[[nodiscard]] bool territory_id_less(const Territory& first, const Territory& second) noexcept;

/// Finds a contested territory, going on from a place in the map and round to
/// it again: the first with a lively activity (a count above 2, else above 1),
/// else the first of any.
///
/// @param map map searched
/// @param from index the search begins at, below the number of territories
/// @return index of the territory, or -1 when no territory is contested
[[nodiscard]] int contested_territory(const DarienMap& map, int from) noexcept;

/// Chooses the territory the map opens on.
///
/// That is the one the player saw last. When the map holds no such territory
/// it is the contested one found from the first on, else the first.
///
/// @param map map searched
/// @param last_terr_id territory id the player saw last, or 0
/// @return index of the territory; 0 in an empty map
[[nodiscard]] int opening_territory(const DarienMap& map, int32_t last_terr_id) noexcept;

/// An indexed picture: palette colours and one palette index per pixel.
struct IndexedPicture {
    int32_t width{};               ///< picture width in pixels
    int32_t height{};              ///< picture height in pixels
    uint8_t palette[256][3]{};     ///< red, green, blue per palette entry
    int32_t palette_entries{};     ///< palette entries the file held
    std::vector<uint8_t> pixels{}; ///< one palette index per pixel, row first
};

/// Converts one palette colour to the painted map's 16-bit colour.
///
/// The high bit is always set; each channel keeps its top five bits.
///
/// @param red red channel, 0 to 255
/// @param green green channel, 0 to 255
/// @param blue blue channel, 0 to 255
/// @return the 16-bit colour
[[nodiscard]] uint16_t picture_colour16(uint8_t red, uint8_t green, uint8_t blue) noexcept;

/// The four allegiance pictures of the territory map.
struct AllegiancePictures {
    IndexedPicture borders{};   ///< territory borders and interiors
    IndexedPicture contested{}; ///< colours of a contested territory
    IndexedPicture honor{};     ///< colours of an Honor territory
    IndexedPicture terror{};    ///< colours of a Terror territory
};

/// What PaintedMap::territories holds where no territory was painted.
inline constexpr uint16_t kNoTerritory = 0x7fff;

/// The painted territory map, and which territory lies where.
struct PaintedMap : ColourPicture {
    /// Places of the painted territories in the map, for every second pixel
    /// of every second row: pixel (x, y) is at (y / 2 * width) / 2 + x / 2.
    std::vector<uint16_t> territories{};
};

/// One run of joined pixels of a row.
struct MapRun {
    int32_t y{};     ///< the row
    int32_t left{};  ///< the first column
    int32_t right{}; ///< the column past the last one
    friend bool operator==(const MapRun&, const MapRun&) = default;
};

/// How a walk over a map's pixels goes from one run to the next.
struct RunWalk {
    int32_t width{};   ///< columns of the map
    int32_t height{};  ///< rows of the map
    int32_t down_to{}; ///< the walk goes down to no row from this one on
    bool slants{};     ///< goes up and down one column left of each run too
};

/// Finds every pixel joined to a point, in whole runs.
///
/// From each run the walk goes up and down at every column of it.
///
/// @param walk the map's size and the walk's bounds
/// @param x column the walk starts at
/// @param y row the walk starts at
/// @param inside tells whether the pixel at a place, counted row first, belongs
/// @return the runs, the first one the point's; none when the point does not belong
[[nodiscard]] std::vector<MapRun> joined_runs(
    const RunWalk& walk, int32_t x, int32_t y, const std::function<bool(std::size_t)>& inside
);

/// Paints one territory's interior from a point inside it.
///
/// Every interior pixel reached takes the colour the side's picture has at
/// the same place, and the territory's place is noted beside it. The fill
/// goes along whole runs; from each run it goes up and down at every pixel,
/// and also one pixel to the left of the run.
///
/// @param[in,out] painted map painted on
/// @param side picture of the owner's colours, of the map's size
/// @param x column the fill starts at
/// @param y row the fill starts at
/// @param territory place of the territory in the map
/// @return false when the point is off the map or not interior
bool fill_territory(
    PaintedMap* painted, const IndexedPicture& side, int32_t x, int32_t y, uint16_t territory
);

/// Paints the territory map from the allegiance pictures.
///
/// The borders picture supplies the frame and the territory interiors;
/// each territory's interior takes the colours of its owner's picture at
/// the same pixels, filled from the territory's fire anchor: the contested
/// territories first, then Honor's, then Terror's.
///
/// @param map territory map (owners read from it)
/// @param pictures allegiance pictures, all of one size
/// @return the painted map; empty when the pictures disagree in size
[[nodiscard]] PaintedMap
paint_territory_map(const DarienMap& map, const AllegiancePictures& pictures);

/// One picture set of the crests: its frames and the colours they draw with.
struct CrestSheet {
    /// One frame: an indexed picture and the point it is placed by.
    struct Frame {
        int32_t width{};               ///< width in pixels
        int32_t height{};              ///< height in pixels
        int32_t origin_x{};            ///< column placed on the crest's middle
        int32_t origin_y{};            ///< row placed on the crest's middle
        std::vector<uint8_t> pixels{}; ///< one palette index per pixel, row first
    };

    std::vector<Frame> frames{}; ///< the frames, in file order
    uint8_t palette[256][3]{};   ///< red, green, blue per palette entry
};

/// The map's markers and territory lettering. The strategic points use
/// Owner order, with contested for a point needed by both sides.
struct MarkerPictures {
    /// Sequence names indexed by activity level.
    static constexpr std::string_view levels[] = {
        "Activity Mod", "Activity High", "Activity Maximum"
    };

    std::array<CrestSheet, 3> activity{};                 ///< fires by activity level, lowest first
    CrestSheet mini_fire{};                               ///< the small map's fires
    std::array<CrestSheet, 3> strategic{};                ///< points needed to win the war
    std::array<CrestSheet, 3> strategic_jr{};             ///< the same points on the small map
    CrestSheet attack{};                                  ///< highlight at the selected territory
    std::shared_ptr<const oa::formats::fnt::Font> font{}; ///< territory names
    std::shared_ptr<const oa::formats::fnt::Font> help_font{}; ///< news of a change of hands
};

/// Inclusive edges in the marker's own coordinates.
struct MarkerClip {
    int32_t left{};
    int32_t top{};
    int32_t right{32};
    int32_t bottom{32};
    friend bool operator==(const MarkerClip&, const MarkerClip&) = default;
};

/// Draws a map marker or a standard in its own colours. Entry 9 is clear.
///
/// @param[in,out] picture picture drawn on
/// @param frame frame to draw
/// @param palette colours of the frame's sheet
/// @param x column of the box's left edge in the picture
/// @param y row of the box's top edge in the picture
/// @param row row of the frame origin in the box, at column 15
/// @param clip part of the box to draw, in pixels
void gui_compose_temp_surface(
    ColourPicture* picture,
    const CrestSheet::Frame& frame,
    const uint8_t (&palette)[256][3],
    int32_t x,
    int32_t y,
    int32_t row,
    const MarkerClip& clip
);

/// The pictures crests are made of.
struct CrestPictures {
    CrestSheet shadows{};        ///< shadow under each shield shape
    CrestSheet primary{};        ///< first colour of each shield shape
    CrestSheet secondary{};      ///< second colour of each shield shape
    CrestSheet icons{};          ///< pictures on the shields
    CrestSheet standards{};      ///< standards of knights without a house
    std::vector<int32_t> lift{}; ///< rows each shield shape is moved up
};

/// Columns and rows of a painted crest.
inline constexpr int32_t kCrestWidth = 32;
inline constexpr int32_t kCrestHeight = 34;

/// Splits the number an answer gives for a crest into its parts.
///
/// @param number crest number of a recon or history answer
/// @return the parts
[[nodiscard]] Crest crest_from_number(uint32_t number) noexcept;

/// Draws one layer of a crest.
///
/// Palette entry 9 is clear. The entries from 16 to 31 are moved on by
/// sixteen for each colour, and no entry past them is drawn.
///
/// @param[in,out] picture crest drawn on, kCrestWidth by kCrestHeight
/// @param frame frame drawn
/// @param palette colours of the frame's sheet
/// @param colour place of the layer's colour
/// @param lift rows the layer is moved up
void draw_crest_layer(
    ColourPicture* picture,
    const CrestSheet::Frame& frame,
    const uint8_t (&palette)[256][3],
    int32_t colour,
    int32_t lift
);

/// Paints a crest over the colour that stands for clear, magenta with its
/// high bit off.
///
/// @param pictures crest pictures
/// @param crest crest painted
/// @return the picture; only the clear colour when a part names no picture
[[nodiscard]] ColourPicture paint_crest(const CrestPictures& pictures, const Crest& crest);

/// Everything the territory map shows, held together.
struct CrusadesData {
    DarienMap map{};                ///< territory definition and answers so far
    AllegiancePictures pictures{};  ///< allegiance pictures
    PaintedMap painted{};           ///< painted map, current for the owners
    CrestPictures crests{};         ///< pictures the house crests are made of
    MarkerPictures markers{};       ///< fires, strategic points, names and selection
    CrestSheet map_frame{};         ///< frame of the map window on the small map
    IndexedPicture scale_mask{};    ///< picture laid over the capture scale's flames
    IndexedPicture honor_shield{};  ///< shield of the Order of Honor
    IndexedPicture terror_shield{}; ///< shield of the Council of Terror
    /// Owner of each territory where a replay starts, as one letter in territory-id
    /// order: C contested, H Honor, T Terror. The replay's first file changes them.
    std::string opening_owners{};
};

/// Loads the territory definition and every picture of the map from an
/// installation and paints the map.
///
/// The definition, the allegiance pictures and the side shields are files of
/// `Boneyards/Metagame` (the same names in lower case are tried second); the
/// crest pictures are the installation's `Anims/BYC_*.gaf`, and the capture
/// scale's mask is `Anims/spectralHL.png`. The replays' opening owners are
/// `Boneyards/Metagame/PreInit.jje`. A shield, crest, mask or list of owners
/// that is missing stays empty and does not stop the map.
///
/// @param install_dir installation folder
/// @param[out] data loaded data; untouched when loading fails
/// @param[out] error what could not be read; may be null
/// @return false when the definition or an allegiance picture cannot be read
[[nodiscard]] bool load_crusades_data(
    const std::string& install_dir, CrusadesData* data, std::string* error = nullptr
);

/// Loads the same files as an open Boneyards session reads them.
///
/// Those of `Boneyards/Metagame` are opened through Rover: the player's copy,
/// then the game's files with the selected mod's over them, then the
/// expansion's. The crest pictures and the mask come from `files`.
///
/// @param files the files of the game being played
/// @param[out] data loaded data; untouched when loading fails
/// @param[out] error what could not be read; may be null
/// @return false when the definition or an allegiance picture cannot be read
[[nodiscard]] bool
load_crusades_data(const oa::AssetStore& files, CrusadesData* data, std::string* error = nullptr);

/// Applies one answer or event of the Crusades service to the held data.
///
/// The owner letters (`terr_allegiance`) repaint the map when an owner
/// changed, and the crests of a recon or history answer are painted. An
/// answer about a territory the map does not hold changes nothing.
///
/// @param[in,out] data data updated
/// @param answer answer or event applied
/// @return false when the command is not one of the Crusades', or names no
///     territory of the map
bool apply_answer(CrusadesData* data, const ServiceAnswer& answer);

} // namespace oa::boneyards::kingdoms_crusades
