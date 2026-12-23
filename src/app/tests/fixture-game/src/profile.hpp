// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rules the shared drawing code reads the fixture by, and its model as
// that code draws it.
#pragma once

#include "assets.hpp"

#include "oa/present/drawing/cursor.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace oa::fixture_game {

/// How often the shared code and the fixture asked for a rule. The check
/// fails when a rule is never read.
struct RuleReads {
    uint32_t colours{}; ///< GameRenderProfile::colours
    uint32_t teams{};   ///< GameRenderProfile::team_sequence
    uint32_t cursors{}; ///< CursorSet::frame
    uint32_t radar{};   ///< MinimapSource::picture
};

/// The fixture's render profile and what it points at. It stays where it was
/// made: the records keep its address.
class Profile {
  public:

    /// Fills the records and readies the model.
    ///
    /// @param assets the pictures; they outlive the profile
    explicit Profile(Assets& assets);

    Profile(const Profile&) = delete;
    Profile& operator=(const Profile&) = delete;

    /// @return the game's rules
    [[nodiscard]] const oa::present::GameRenderProfile& rules() const noexcept { return rules_; }

    /// @return the tower, its top a picture for each team
    [[nodiscard]] const oa::present::scene::MeshModel& tower() const noexcept { return tower_; }

    /// @return the tower's one piece
    [[nodiscard]] const oa::present::scene::MeshPiece& piece() const noexcept { return piece_; }

    /// @return how often each rule was read
    [[nodiscard]] const RuleReads& reads() const noexcept { return reads_; }

  private:

    /// Gives each face of the tower its colour or its teams' pictures.
    void bind_tower();

    Assets& assets_;
    RuleReads reads_{};
    oa::present::GameRenderProfile rules_{};
    oa::present::scene::TerrainSource terrain_{};
    oa::present::scene::MinimapSource minimap_{};
    oa::present::CursorSet cursors_{};
    std::array<oa::present::scene::FacePicture, team_count> emblems_{};
    std::vector<oa::present::scene::MeshFace> faces_{};
    oa::present::scene::MeshObject object_{};
    oa::present::scene::MeshModel tower_{};
    oa::present::scene::MeshPiece piece_{};
};

} // namespace oa::fixture_game
