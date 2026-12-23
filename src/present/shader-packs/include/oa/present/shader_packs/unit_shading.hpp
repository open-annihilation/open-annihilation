// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The unit shaders installed for the game in play, which one draws each
// unit, and the block of inputs it is handed. The inputs are read from the
// unit as it is drawn and are never written back. Full 3D binds the set
// while it draws; nothing else binds one, so Software and Hardware 2D
// never shade a unit.

#include "oa/present/shader_packs.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oa::present::shader_packs {

/// Ticks a hit keeps a unit's damage countdown above zero: oa_damage runs
/// from 1 at the hit to 0 over these, eight seconds at 30 ticks a second.
inline constexpr uint32_t damage_countdown_ticks = 0xf0;
/// Simulation ticks in a second, which oa_time counts in.
inline constexpr float ticks_per_second = 30.0F;

/// What a unit shader is handed about the unit it draws.
struct UnitInputs {
    float health{};                     ///< health over maximum, 0 to 1
    float build{};                      ///< build progress, 0 to 1; 1 once finished
    float damage{};                     ///< 1 at a hit, falling to 0 over eight seconds
    float time{};                       ///< seconds of match time; still while paused
    bool cloaked{};                     ///< drawn cloaked
    uint32_t veterancy{};               ///< veterancy level under the match's rules
    std::array<float, 3> team_colour{}; ///< the owner's colour, red, green, blue, 0 to 1
    uint32_t side{};                    ///< name_number of the unit type's side
    uint32_t unit_name{};               ///< name_number of the unit type's name
    uint32_t tags{};                    ///< bit n set when the type holds the shader's tag n
};

/// Words of the unit block, std140: team colour (four floats), health,
/// build, damage, time, cloaked, veterancy, side, unit name, tags, and
/// three words left zero.
inline constexpr std::size_t unit_block_words = 16;
using UnitBlock = std::array<uint32_t, unit_block_words>;

/// Packs the inputs as the unit block the stage reads.
///
/// @param inputs the inputs
/// @return the block's words
[[nodiscard]] UnitBlock unit_block(const UnitInputs& inputs) noexcept;

/// Whether a unit shader of that kind draws a unit with these inputs.
///
/// @param draws the shader's manifest `draws`
/// @param inputs the unit's inputs
/// @return true when it draws the unit
[[nodiscard]] bool draws_unit(Draws draws, const UnitInputs& inputs) noexcept;

/// What a game says of one unit as it is drawn, for its shader's inputs.
/// Each game fills it from its own unit record.
struct UnitState {
    uint16_t type_index{};       ///< the unit's type, an index of the set's types
    int32_t health{};            ///< its health, out of its type's maximum
    float build_remaining{};     ///< 1 just begun, 0 finished
    uint32_t damage_countdown{}; ///< ticks left of a hit's countdown, from damage_countdown_ticks
    uint16_t kills{};            ///< its kills, which the veterancy rule turns into a level
    bool cloaked{};              ///< drawn cloaked
    /// Its veteran level, in a game whose units carry one; none takes the
    /// set's rule for `kills`.
    std::optional<uint32_t> veterancy{};
};

/// What the set says of one unit type.
struct TypeFacts {
    uint32_t side{};       ///< name_number of its side
    uint32_t unit_name{};  ///< name_number of its name
    uint32_t max_health{}; ///< its maximum health; 0 for a type with none
};

/// What a match says of its unit types, as a game gives them to the set.
struct TypeSource {
    const void* context{};
    /// Tells one match's types from another's: the set reads them again when
    /// either number, or `count`, changes.
    const void* types{};
    uint64_t revision{};
    uint32_t count{}; ///< the types, numbered as UnitState::type_index
    /// Says what a type is.
    TypeFacts (*facts)(const void* context, uint32_t type){};
    /// Tells whether a type is in the category a shader's tag names.
    bool (*tagged)(const void* context, uint32_t type, const char* tag){};
};

/// A shader installed from a pack, with the pack's order.
struct InstalledShader {
    std::string pack_id{}; ///< the pack's id, which log lines name
    int32_t priority{};    ///< the pack's priority
    uint32_t order{};      ///< the pack's install order; later is larger
    Shader shader{};
};

/// Where a shader stands with the renderer.
enum class ShaderState : uint8_t {
    untried, ///< not compiled yet: draws nothing
    ready,   ///< compiled: draws the units it chooses
    failed,  ///< refused by the compiler: draws nothing, units keep their own look
};

/// A unit a shader draws: which shader, and its block.
struct Choice {
    uint32_t shader{}; ///< index in UnitShading::shaders()
    UnitBlock block{};
};

/// The unit shaders of the game in play.
///
/// The rule for several: one shader draws a unit. It is the first ready
/// shader, highest pack priority first and, among equal priorities, the
/// pack installed later first, whose `draws` takes the unit. The others are
/// not run on it.
class UnitShading {
  public:

    /// The veterancy level of a unit type at a count of kills, under the
    /// match's rules.
    using VeterancyLevel = uint32_t (*)(const void* context, uint16_t type_index, uint16_t kills);

    UnitShading() = default;
    UnitShading(const UnitShading&) = delete;
    UnitShading& operator=(const UnitShading&) = delete;

    /// Takes the installed shaders, each untried, in the order of the rule
    /// above.
    ///
    /// @param shaders the shaders, in any order
    void set_shaders(std::vector<InstalledShader> shaders);

    /// The shaders in the order of the rule.
    ///
    /// @return the shaders
    [[nodiscard]] std::span<const InstalledShader> shaders() const noexcept;

    /// A shader's state.
    ///
    /// @param shader its index
    /// @return its state; failed past the end
    [[nodiscard]] ShaderState state(std::size_t shader) const noexcept;

    /// Sets a shader's state; the renderer does once it has compiled it.
    ///
    /// @param shader its index; past the end changes nothing
    /// @param state its new state
    void set_state(std::size_t shader, ShaderState state) noexcept;

    /// Takes what the match's unit types say: each type's facts, and for
    /// each type and shader whether the type holds each of the shader's
    /// tags.
    ///
    /// @param facts by type index
    /// @param tag_words by type index, then by shader: bit n for tag n
    /// @param veterancy the level of a type's kills; null gives level 0
    /// @param veterancy_context handed to `veterancy`
    void set_types(
        std::vector<TypeFacts> facts,
        std::vector<uint32_t> tag_words,
        VeterancyLevel veterancy,
        const void* veterancy_context
    );

    /// Reads what a match says of its unit types: set_types, with each
    /// type's facts and the tags of every shader installed.
    ///
    /// @param source the types
    /// @param veterancy the level of a type's kills; null gives level 0
    /// @param veterancy_context handed to `veterancy`
    void
    read_types(const TypeSource& source, VeterancyLevel veterancy, const void* veterancy_context);

    /// The inputs a unit gives a shader.
    ///
    /// @param unit the unit drawn
    /// @param shader the shader, which decides the tags word
    /// @param team_colour the owner's colour, red, green and blue bytes
    /// @param tick the match's tick
    /// @return the inputs
    [[nodiscard]] UnitInputs inputs(
        const UnitState& unit, std::size_t shader, std::array<uint8_t, 3> team_colour, uint32_t tick
    ) const noexcept;

    /// The shader that draws a unit, by the rule above, and its block.
    ///
    /// @param unit the unit drawn
    /// @param team_colour the owner's colour
    /// @param tick the match's tick
    /// @return the choice, or none when no ready shader draws it
    [[nodiscard]] std::optional<Choice>
    choose(const UnitState& unit, std::array<uint8_t, 3> team_colour, uint32_t tick) const noexcept;

    /// Whether any ready shader draws a unit, for the planners that keep
    /// such a unit on its full path as they keep a cloaked one.
    ///
    /// @param unit the unit
    /// @return true when a ready shader draws it
    [[nodiscard]] bool draws(const UnitState& unit) const noexcept;

  private:

    std::vector<InstalledShader> shaders_{};
    std::unique_ptr<std::atomic<uint8_t>[]> states_{};
    std::vector<TypeFacts> facts_{};
    std::vector<uint32_t> tag_words_{};
    VeterancyLevel veterancy_{};
    const void* veterancy_context_{};
};

/// Binds the set Full 3D draws with; null binds none.
///
/// @param shading the set; the caller keeps it alive while it is bound
void bind_unit_shading(UnitShading* shading) noexcept;

/// The bound set.
///
/// @return the set, or null when none is bound
[[nodiscard]] UnitShading* bound_unit_shading() noexcept;

/// Whether the bound set draws a unit with a shader.
///
/// @param unit the unit
/// @return false when no set is bound or no ready shader draws it
[[nodiscard]] bool drawn_by_pack_shader(const UnitState& unit) noexcept;

} // namespace oa::present::shader_packs
