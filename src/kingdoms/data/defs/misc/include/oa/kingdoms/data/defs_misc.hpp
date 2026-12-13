// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms definitions that belong to no other group: when a god may appear,
// the colour the renderer treats as clear, the music the menus play, the
// commands bound to keys, and the sentences shown before the game data loads.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::data::defs_misc {

/// Timing taken from a gods definition. When `window_open` is false the three
/// numbers were not kept: the file was missing, it had no timing section, or a
/// number was negative. A closed window uses the built-in appearance rule.
struct GodSchedule {
    bool window_open{};
    float game_chance{};       ///< share of multiplayer games that summon a god
    int32_t earliest_second{}; ///< first second a god may appear
    int32_t latest_second{};   ///< second after the last second a god may appear
};

/// Colour index the renderer treats as clear.
struct RenderSettings {
    bool listed{};                ///< a render section was present
    int32_t transparent_color{}; ///< palette index; 0 until a render section sets it
};

/// Track numbers the menus play, in the order written. The list lives in a
/// 32-byte field, so `tracks` holds at most 31 numbers and the game writes a
/// zero after them. Zeros inside `tracks` are numbers the file named.
struct InterfaceMusic {
    bool listed{}; ///< an interface-music section was present
    std::vector<uint8_t> tracks;
};

/// One key the command file can name, and the command text it set.
///
/// `command_set` is false when the file omits the name or leaves it empty.
/// The built-in command for that key then stays.
struct KeyBinding {
    int32_t code{};
    std::string_view name;
    bool command_set{};
    std::string command;
};

/// Commands read from a keys file. `section_present` is false when the file
/// has no custom-keys section; every binding then keeps its built-in command.
struct KeyCommands {
    bool section_present{};
    std::vector<KeyBinding> bindings;
};

/// A sentence shown before the game data has loaded.
enum class EarlyNotice : uint8_t {
    graphics_version, ///< the graphics library is the wrong version
    install_error,    ///< the installation is incomplete
    disc_missing,     ///< the game disc is not in a drive
    data_missing,     ///< game data files are missing
};

/// One early sentence. `from_file` is false when the file, the section or the
/// language is missing, and `text` is then the built-in English sentence.
struct EarlyMessage {
    bool from_file{};
    std::string text;
};

/// Reads god timing from a gods definition.
///
/// Minutes become seconds, truncated toward zero, and the low 32 bits are
/// kept. A chance below zero, or a
/// scaled time below zero, closes the window and stores none of the three.
/// An empty text is a missing file and closes the window.
///
/// @param text the definition, or empty when there is no file
/// @param[out] schedule the timing; unchanged when the text cannot be read
/// @return false when the text is not a definition
[[nodiscard]] bool read_god_schedule(std::string_view text, GodSchedule* schedule);

/// The second at which a god appears, or zero when this game has none.
///
/// A draw is one result of the game's random source, in the range the source
/// returns. Products are divided by 32768, truncated toward zero. The chance
/// is widened to double before it is multiplied by 10000, and that product is
/// compared with the scaled draw as a double. An open
/// window spends one draw on the chance and, only when the game is god-based,
/// a second draw inside the window. A closed window spends one draw and, only
/// when that draw selects the built-in case, a second draw in a 30 minute window.
///
/// @param schedule timing from read_god_schedule
/// @param draws draws still available, consumed from the front
/// @param[out] draws_used how many draws were consumed; may be null
/// @param[out] second the stored delay; unchanged when draws run out
/// @return false when the rule needs a draw `draws` does not hold
[[nodiscard]] bool god_appearance_second(
    const GodSchedule& schedule,
    std::span<const int32_t> draws,
    uint32_t* draws_used,
    int16_t* second
);

/// Reads the clear colour from a render definition.
///
/// An empty text or a text with no render section leaves `listed` false and
/// the colour at 0. A section with no colour field stores 5.
///
/// @param text the definition, or empty when there is no file
/// @param[out] settings the colour; unchanged when the text cannot be read
/// @return false when the text is not a definition
[[nodiscard]] bool read_render_settings(std::string_view text, RenderSettings* settings);

/// Reads menu music tracks from an interface definition.
///
/// The track list is split on spaces, commas, semicolons, tabs and line
/// breaks, and each piece is read as a whole number stored in one byte.
/// At most 255 characters of the field are kept, and at most 31 numbers are
/// stored. An empty text or a text with no music section leaves `listed` false.
///
/// @param text the definition, or empty when there is no file
/// @param[out] music the tracks; unchanged when the text cannot be read
/// @return false when the text is not a definition
[[nodiscard]] bool read_interface_music(std::string_view text, InterfaceMusic* music);

/// Reads key commands from a keys definition.
///
/// Only names the game already has a key for are kept, in the order the game
/// walks them. A value is kept to 499 characters. An empty value leaves the
/// built-in command. An empty text is a missing file: the section is absent.
///
/// @param text the definition, or empty when there is no file
/// @param[out] commands the commands; unchanged when the text cannot be read
/// @return false when the text is not a definition
[[nodiscard]] bool read_key_commands(std::string_view text, KeyCommands* commands);

/// Reads one early sentence for a language name.
///
/// The name is matched ignoring ASCII case. A missing file, section or
/// language stores the built-in English sentence for that notice. A language
/// line that is present and empty is kept as an empty sentence.
///
/// @param text the definition, or empty when there is no file
/// @param notice which sentence
/// @param language language name, such as "english"
/// @param[out] message the sentence; unchanged when the text cannot be read
/// @return false when the text is not a definition
[[nodiscard]] bool read_early_message(
    std::string_view text, EarlyNotice notice, std::string_view language, EarlyMessage* message
);

} // namespace oa::kingdoms::data::defs_misc
