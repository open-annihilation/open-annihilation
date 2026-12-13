// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Kingdoms options kept in memory. A caller that saves them writes the same
// names into the engine's preferences file. The fallback for each option is
// the value the caller's record already holds.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace oa::kingdoms::platform {

/// Language played when InterfaceOptions\\Language is missing or empty.
inline constexpr std::string_view default_language = "english";

/// UseHardwareCursor when RendererOptions has no such value.
inline constexpr bool default_hardware_cursor = false;

/// Inclusive range of VisualOptions\\UnitRedrawPct.
inline constexpr int32_t unit_redraw_minimum = 0;
inline constexpr int32_t unit_redraw_maximum = 101;

/// Inclusive range of VisualOptions\\UnitScale and VisualOptions\\ShadowScale.
inline constexpr int32_t model_scale_minimum = 0;
inline constexpr int32_t model_scale_maximum = 3;

/// How a named option is read.
enum class OptionKind : uint8_t {
    flag,   ///< clamped from 0 to 1; zero is no
    ranged, ///< a dword kept inside low..high
    side,   ///< clamped from 0 to 7, then 7 when the result is above 3
    exact,  ///< a dword kept as stored
};

/// One option: its section, its name, its kind, and its inclusive range.
///
/// `low` and `high` apply to a ranged option and to a side choice. A flag
/// uses 0 and 1. An exact dword ignores them.
struct OptionSpec {
    std::string_view section;
    std::string_view name;
    OptionKind kind{OptionKind::exact};
    int32_t low{0};
    int32_t high{0};
};

/// Game, visual and renderer options, with the range each one keeps.
///
/// The seven game flags, the two side choices, MonarchDeath, MultiTimeOutSecs
/// and FavoriteUnitsPerPlayer come from the game-options record. The screen
/// size, the visual flags and the three visual ranges come from the visual
/// record, and UseHardwareCursor from the renderer record.
inline constexpr OptionSpec option_rules[] = {
    {"GameOptions", "RandomStartLocations", OptionKind::flag, 0, 1},
    {"GameOptions", "MappingOn", OptionKind::flag, 0, 1},
    {"GameOptions", "LosOn", OptionKind::flag, 0, 1},
    {"GameOptions", "CanDropPlayer", OptionKind::flag, 0, 1},
    {"GameOptions", "AllowCheating", OptionKind::flag, 0, 1},
    {"GameOptions", "DisableMapScript", OptionKind::flag, 0, 1},
    {"GameOptions", "CrusadesBalance", OptionKind::flag, 0, 1},
    {"GameOptions", "Side", OptionKind::side, 0, 7},
    {"GameOptions", "EnemySide", OptionKind::side, 0, 7},
    {"GameOptions", "MonarchDeath", OptionKind::ranged, 0, 1},
    {"GameOptions", "MultiTimeOutSecs", OptionKind::ranged, 30, 150},
    {"GameOptions", "FavoriteUnitsPerPlayer", OptionKind::ranged, 20, 500},
    {"VisualOptions", "InGameScreenWidth", OptionKind::exact, 0, 0},
    {"VisualOptions", "InGameScreenHeight", OptionKind::exact, 0, 0},
    {"VisualOptions", "DisplayDamageBars", OptionKind::flag, 0, 1},
    {"VisualOptions", "AntiAlias", OptionKind::flag, 0, 1},
    {"VisualOptions", "DrawShadows", OptionKind::flag, 0, 1},
    {"VisualOptions", "DoShading", OptionKind::flag, 0, 1},
    {"VisualOptions", "PixelSamplingRate", OptionKind::flag, 0, 1},
    {"VisualOptions", "MinimizeOnDeactivate", OptionKind::flag, 0, 1},
    {"VisualOptions", "BiLinearFilter", OptionKind::flag, 0, 1},
    {"VisualOptions", "ScaleAll", OptionKind::flag, 0, 1},
    {"VisualOptions", "UnitScale", OptionKind::ranged, model_scale_minimum, model_scale_maximum},
    {"VisualOptions", "ShadowScale", OptionKind::ranged, model_scale_minimum, model_scale_maximum},
    {"VisualOptions",
     "UnitRedrawPct",
     OptionKind::ranged,
     unit_redraw_minimum,
     unit_redraw_maximum},
    {"RendererOptions", "UseHardwareCursor", OptionKind::flag, 0, 1},
};

/// Returns the language a stored name plays as.
///
/// An empty name plays as default_language. Any other name is kept, including
/// its letters' case.
///
/// @param stored the stored name; empty when the option is missing
/// @return the name to play
[[nodiscard]] std::string language_name(std::string_view stored);

/// Returns a dword option clamped with signed compares, or the fallback when it is missing.
///
/// The stored bits are read as a signed value. A value below `low` becomes
/// `low`. A value above `high` becomes `high`. A missing value is `fallback`
/// and is not clamped.
///
/// @param stored the stored bits; nullopt when the option is missing
/// @param low the least value kept, read as signed
/// @param high the greatest value kept, read as signed
/// @param fallback the value used when `stored` is nullopt
/// @return the value to play, as unsigned bits
[[nodiscard]] uint32_t clamped_option(
    std::optional<uint32_t> stored, uint32_t low, uint32_t high, uint32_t fallback
) noexcept;

/// Kingdoms options, keyed by section and name, as in InterfaceOptions\\Language.
class Options {
  public:

    /// Stores a text option.
    ///
    /// @param section the group, such as InterfaceOptions; empty names the root
    /// @param name the option
    /// @param value the text stored
    void set_text(std::string_view section, std::string_view name, std::string value);

    /// Returns a stored text option.
    ///
    /// @param section the group
    /// @param name the option
    /// @return the text, or nullopt when it was never stored
    [[nodiscard]] std::optional<std::string>
    text(std::string_view section, std::string_view name) const;

    /// Stores a dword option.
    ///
    /// @param section the group
    /// @param name the option
    /// @param value the value stored
    void set_dword(std::string_view section, std::string_view name, uint32_t value);

    /// Returns a dword option, or `fallback` when it is missing or not a whole dword.
    ///
    /// @param section the group
    /// @param name the option
    /// @param fallback the value used when the option is missing
    /// @return the stored value or `fallback`
    [[nodiscard]] uint32_t
    dword(std::string_view section, std::string_view name, uint32_t fallback) const;

    /// Returns the stored bits of a dword, when they are a whole dword.
    ///
    /// @param section the group
    /// @param name the option
    /// @return the bits, or nullopt when the option is missing or not a whole dword
    [[nodiscard]] std::optional<uint32_t>
    stored_dword(std::string_view section, std::string_view name) const;

    /// Returns a dword option through clamped_option.
    ///
    /// @param section the group
    /// @param name the option
    /// @param low the least value kept
    /// @param high the greatest value kept
    /// @param fallback the value used when the option is missing or not a whole dword
    /// @return the clamped value
    [[nodiscard]] uint32_t clamped_dword(
        std::string_view section,
        std::string_view name,
        uint32_t low,
        uint32_t high,
        uint32_t fallback
    ) const;

    /// Stores a yes/no option as 1 or 0.
    ///
    /// @param section the group
    /// @param name the option
    /// @param value true stores 1
    void set_flag(std::string_view section, std::string_view name, bool value);

    /// Returns a yes/no option.
    ///
    /// A stored value is clamped from 0 to 1 with signed compares, and zero is
    /// no. A missing option, or one that is not a whole dword, is `fallback`.
    ///
    /// @param section the group
    /// @param name the option
    /// @param fallback the value used when the option is missing
    /// @return the flag
    [[nodiscard]] bool flag(std::string_view section, std::string_view name, bool fallback) const;

    /// Returns the language option, or default_language when it is missing or empty.
    ///
    /// @return the name to play
    [[nodiscard]] std::string language() const;

    /// Copies the options into preference entries.
    ///
    /// Each key is `section\\name`, or `name` when the section is empty. The
    /// map is suitable for the engine's preferences file.
    ///
    /// @return the entries
    [[nodiscard]] std::map<std::string, std::string> preference_entries() const;

    /// Replaces these options with preference entries from preference_entries.
    ///
    /// @param entries the entries; keys without a backslash use an empty section
    void restore(const std::map<std::string, std::string>& entries);

  private:

    /// Joins a section and a name into one preference key.
    ///
    /// @param section the group; empty leaves the name alone
    /// @param name the option
    /// @return `section\\name`, or `name` when the section is empty
    [[nodiscard]] static std::string key_of(std::string_view section, std::string_view name);

    std::map<std::string, std::string> values_{};
};

/// Returns the value `spec` plays, using `fallback` when the option is missing.
///
/// A flag is 1 or 0. A side choice above 3, including a fallback above 3, is 7.
/// An exact dword is the stored bits. `fallback` is the caller's own value and
/// is not clamped, except for that side-choice step.
///
/// @param options the stored options
/// @param spec the name, kind and range
/// @param fallback the record's current value
/// @return the value to store back into the record
[[nodiscard]] int32_t
option_value(const Options& options, const OptionSpec& spec, int32_t fallback);

} // namespace oa::kingdoms::platform
