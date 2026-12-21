// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms battle's live camera: the shared actions, the turned pick,
// and the picture that follows the projection. The match does not store it.
#pragma once

#include "oa/kingdoms/present/live.hpp"

#include "oa/app/shell/ground_picture.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"
#include "oa/kingdoms/sim/core/battle.hpp"
#include "oa/ui/key_bindings/chord.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ostream>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::live {

/// MenuEvent::Kind, in the menu header's order.
inline constexpr int kind_move = 0;
inline constexpr int kind_press = 1;
inline constexpr int kind_release = 2;
inline constexpr int kind_key = 3;
inline constexpr int kind_key_up = 4;
inline constexpr int kind_pad = 5;
inline constexpr int kind_wheel = 6;

/// Automation InputKind, in that header's order.
inline constexpr int input_key_down = 0;
inline constexpr int input_key_up = 1;
inline constexpr int input_text = 2;
inline constexpr int input_pointer_move = 3;
inline constexpr int input_button_down = 4;
inline constexpr int input_button_up = 5;
inline constexpr int input_wheel = 6;
inline constexpr int input_pad_down = 7;
inline constexpr int input_pad_up = 8;
inline constexpr int input_finger_down = 9;
inline constexpr int input_finger_move = 10;
inline constexpr int input_finger_up = 11;

/// Automation pointer buttons, in that header's order.
inline constexpr int button_left = 0;
inline constexpr int button_middle = 1;
inline constexpr int button_right = 2;

/// Held-key scancodes the battle already uses, and the shift key it folds.
inline constexpr int scancode_limit = 512;
inline constexpr int scancode_left_ctrl = 224;
inline constexpr int scancode_right_shift = 229;
inline constexpr int scancode_left_shift = 225;
inline constexpr int scancode_left_alt = 226;
inline constexpr int scancode_right_alt = 230;
inline constexpr int scancode_left_gui = 227;
inline constexpr int scancode_right_ctrl = 228;
inline constexpr int scancode_right_gui = 231;
inline constexpr int32_t shift_key = 0x198;
inline constexpr int32_t control_key = 0x199;

/// Mouse buttons as a chord numbers them.
inline constexpr int chord_left = 1;
inline constexpr int chord_right = 2;
inline constexpr int chord_middle = 3;

/// Map pixels in one cell, and the 16.16 place of a map pixel.
inline constexpr int cell_pixels = 16;
inline constexpr int fixed_shift = 16;
inline constexpr int cell_shift = 20;
inline constexpr int pick_passes = 6;
inline constexpr uint32_t unit_alive = 0x01000000u;
inline constexpr uint16_t plot_obscured = 0x2000;
inline constexpr uint32_t script_hidden = 4;
inline constexpr uint32_t flag_on_radar = 1;
inline constexpr uint32_t flag_on_field = 2;
inline constexpr uint32_t flag_active = 4;
inline constexpr int slot_line_limit = 12;
inline constexpr int no_glide = 0;
inline constexpr int no_recurse = 0;
inline constexpr int32_t hit_yes = 1;
inline constexpr int32_t hit_no = 0;
inline constexpr int32_t control_letter = 305;
inline constexpr int32_t control_shift_letter = 331;
inline constexpr uint16_t feature_none_value = 0xffff;
inline constexpr uint16_t empty_marks = 0;

inline constexpr char pose_reset[] = "Reset view: classic projection.\n";

/// A viewport point.
struct Point {
    int32_t x{};
    int32_t y{};
};

/// A map cell.
struct Cell {
    int32_t x{};
    int32_t z{};
};

/// True when the pose leaves the classic projection. Unlock alone does not.
[[nodiscard]] inline bool camera_turned(const oa::app::GroundLiveCamera& camera) noexcept {
    return oa::app::live_turn(false, &camera);
}

/// True when a stored camera leaves the classic projection. A null camera does not.
[[nodiscard]] inline bool camera_turned(const oa::app::GroundLiveCamera* camera) noexcept {
    if (camera == nullptr)
        return false;
    return oa::app::live_turn(false, camera);
}

/// Inclusive span of a playfield edge.
[[nodiscard]] inline int edge_span(int near_edge, int far_edge) noexcept {
    return far_edge - near_edge + 1;
}

/// Either flag, used where the battle must not write the comparison itself.
[[nodiscard]] inline bool either(bool left, bool right) noexcept {
    return left || right;
}

/// A battle frame after the first accepts a wheel turn and rejects a pad button.
[[nodiscard]] inline bool battle_frame_takes(int kind) noexcept {
    if (kind == kind_pad)
        return false;
    return true;
}

/// True when a battle frame should reject this event.
[[nodiscard]] inline bool frame_rejected(bool accepted, bool taken) noexcept {
    return !accepted || !taken;
}

/// The code keys.tdf is consulted for, or zero when this chord is not a key claim.
/// Alt plus a letter has no keys.tdf code, so the camera action still runs.
/// Wheel and pointer actions are not key claims.
[[nodiscard]] inline int32_t
claim_code(int kind, int32_t key, bool alt, bool shift, bool control) noexcept {
    if (kind != kind_key)
        return 0;
    if (alt && key >= 'a' && key <= 'z')
        return 0;
    if (alt && key >= 'A' && key <= 'Z')
        return 0;
    if (key >= 'a' && key <= 'z') {
        if (control && shift)
            return control_shift_letter + (key - 'a');
        if (control)
            return control_letter + (key - 'a');
        if (shift)
            return key - 'a' + 'A';
        return key;
    }
    return key;
}

/// True when a flag word is set.
[[nodiscard]] inline bool flag_set(int32_t value) noexcept {
    return value != 0;
}

/// True when a pointer is null.
[[nodiscard]] inline bool absent(const void* pointer) noexcept {
    return pointer == nullptr;
}

/// The stored camera, or a classic pose when the battle has no picture.
[[nodiscard]] inline const oa::app::GroundLiveCamera&
camera_or_classic(const oa::app::GroundLiveCamera* camera) noexcept {
    static const oa::app::GroundLiveCamera classic{};
    if (camera == nullptr)
        return classic;
    return *camera;
}

/// A pointer is inside the inclusive playfield.
[[nodiscard]] inline bool
inside_span(int32_t x, int32_t y, int32_t x1, int32_t y1, int32_t x2, int32_t y2) noexcept {
    return x >= x1 && x <= x2 && y >= y1 && y <= y2;
}

/// The picture path is the layered one.
[[nodiscard]] inline bool layered_choice(int path, int layered) noexcept {
    return path == layered;
}

/// Viewport coordinate of a desktop point.
[[nodiscard]] inline int32_t view_offset(int32_t value, int32_t origin) noexcept {
    return value - origin;
}

/// True when a keys.tdf binding claims this looked-up code.
[[nodiscard]] inline bool keys_keep(int32_t code, std::string_view binding) noexcept {
    if (code == 0)
        return false;
    return !binding.empty();
}

/// Prints that a keys.tdf binding kept the key, and declines the camera action.
inline bool tell_keep(std::ostream* report, int32_t code, std::string_view binding) {
    if (report != nullptr)
        *report << "Keys binding keeps " << code << ": " << binding << ".\n";
    return false;
}

/// The key code a headless event carries. A pad button uses its button number.
[[nodiscard]] inline uint32_t
headless_code(int kind, int pad_kind, uint32_t keycode, uint32_t pad) noexcept {
    if (kind == pad_kind || kind == input_pad_up)
        return pad;
    return keycode;
}

/// True when a headless point is not in game space.
[[nodiscard]] inline bool
headless_point_rejected(bool has_point, int space, int game_space) noexcept {
    return has_point && space != game_space;
}

/// The next seat slot.
[[nodiscard]] inline int next_slot(int slot) noexcept {
    return slot + 1;
}

/// True when `slot` is inside the inclusive seat window.
[[nodiscard]] inline bool slot_in_range(int slot, int begin, int end) noexcept {
    return slot >= begin && slot <= end;
}

/// Slot index `begin + index`.
[[nodiscard]] inline int slot_at(int begin, int index) noexcept {
    return begin + index;
}

/// Marks of a plot, or none when the pointer is off a plot.
[[nodiscard]] inline uint16_t marks_or_zero(bool plotted, uint16_t marks) noexcept {
    if (!plotted)
        return empty_marks;
    return marks;
}

/// True when the unit is on the field and still has health.
[[nodiscard]] inline bool unit_is_alive(uint32_t flags, int32_t health) noexcept {
    return (flags & unit_alive) != 0 && health > 0;
}

/// Map cell of a 16.16 horizontal coordinate.
[[nodiscard]] inline int32_t cell_of_fixed(int32_t fixed) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(fixed) >> cell_shift);
}

/// 16.16 place of a map pixel.
[[nodiscard]] inline int32_t fixed_of_pixel(float pixel) noexcept {
    return static_cast<int32_t>(std::lround(pixel * static_cast<float>(1 << fixed_shift)));
}

/// Height byte at a map pixel, or zero off the map. `plot` returns the cell or null.
template <class Plot>
[[nodiscard]] inline int height_at_pixel(Plot plot, int32_t x, int32_t z) noexcept {
    if (x < 0 || z < 0)
        return 0;
    const auto* cell = plot(Cell{x >> 4, z >> 4});
    if (cell == nullptr)
        return 0;
    return cell->height;
}

/// Writes one pose line. Unlocked is 0 or 1.
inline void write_pose(const oa::app::GroundLiveCamera& camera, std::ostream& report) {
    report << "Camera yaw " << camera.yaw_degrees << " pitch " << camera.pitch_degrees << " zoom "
           << camera.zoom << " unlocked " << (camera.unlocked ? 1 : 0) << " focus "
           << camera.focus_dx << ',' << camera.focus_dz << ".\n";
}

/// Writes the pose when it is not the classic projection.
inline bool write_turned_pose(const oa::app::GroundLiveCamera& camera, std::ostream& report) {
    if (!camera_turned(camera))
        return false;
    write_pose(camera, report);
    return true;
}

/// The shared pose stored on the shell camera.
[[nodiscard]] inline Pose pose_of(const oa::app::GroundLiveCamera& camera) noexcept {
    return {
        camera.yaw_degrees,
        camera.pitch_degrees,
        camera.zoom,
        camera.unlocked,
        camera.focus_dx,
        camera.focus_dz
    };
}

/// Copies the pose onto the shell camera the battle draws.
inline void store_pose(oa::app::GroundLiveCamera& camera, const Pose& pose) noexcept {
    camera.yaw_degrees = pose.yaw_degrees;
    camera.pitch_degrees = pose.pitch_degrees;
    camera.unlocked = pose.unlocked;
    camera.zoom = pose.zoom;
    camera.focus_dx = pose.focus_dx;
    camera.focus_dz = pose.focus_dz;
}

/// Prints the refusal once, restores the classic pose, and stops asking for the live picture.
inline void note_refusal(
    oa::app::GroundLiveCamera& camera,
    oa::app::GroundPresenter& presenter,
    bool& told,
    std::ostream* report
) {
    if (told)
        return;
    told = true;
    camera = {};
    presenter.graphics = false;
    if (report == nullptr)
        return;
    *report << refused_message << '\n';
    write_pose(camera, *report);
}

/// One chord of a shared camera action.
struct ResolvedChord {
    std::string_view action{};
    oa::ui::key_bindings::Chord chord{};
    bool parsed{};
};

/// The five camera actions and their default chords. Orbit keeps both buttons.
inline std::array<ResolvedChord, 6> camera_chords() {
    std::array<ResolvedChord, 6> out{};
    const std::string_view ids[] = {
        "pointer.camera-orbit",
        "pointer.camera-orbit",
        "camera.zoom-in",
        "camera.zoom-out",
        "camera.classic-view",
        "camera.unlocked"
    };
    for (std::size_t slot = 0; slot < out.size(); ++slot) {
        out[slot].action = ids[slot];
        const auto* action = oa::data::input_actions::find(ids[slot]);
        if (action == nullptr || action->defaults.empty())
            continue;
        const std::size_t which = slot == 1 && action->defaults.size() > 1 ? 1 : 0;
        oa::ui::key_bindings::ChordError error{};
        const auto chord = oa::ui::key_bindings::parse_chord(action->defaults[which], error);
        if (!chord)
            continue;
        out[slot].chord = *chord;
        out[slot].parsed = true;
    }
    return out;
}

/// Fields the battle input passes in. Pointers are the picture the battle owns.
struct BattleIo {
    oa::app::GroundLiveCamera* camera{};
    bool* orbiting{};
    int32_t* orbit_x{};
    int32_t* orbit_y{};
    bool* told{};
    bool graphics{};
    bool layered{};
    std::ostream* report{};
    int kind{};
    int32_t key{};
    uint16_t scancode{};
    bool alt{};
    bool shift{};
    bool control{};
    bool meta{};
    bool right{};
    bool middle{};
    bool focused{};
    float notches{};
    int32_t x{};
    int32_t y{};
    int32_t play_x1{};
    int32_t play_y1{};
    int32_t play_x2{};
    int32_t play_y2{};
    int32_t view_x{};
    int32_t view_y{};
    /// The active key layout's camera chords. Null reads the catalogue's defaults.
    const std::vector<ResolvedChord>* chords{};
    oa::ui::key_bindings::Platform platform{}; ///< which key Primary means
};

/// The chord event for one battle event. Moves are not buttons, so they do not match an orbit press.
[[nodiscard]] inline oa::ui::key_bindings::InputEvent chord_event(const BattleIo& io) noexcept {
    using oa::ui::key_bindings::InputKind;
    using oa::ui::key_bindings::Modifier;
    oa::ui::key_bindings::InputEvent event{};
    if (io.kind == kind_wheel)
        event.kind = InputKind::wheel;
    else if (io.kind == kind_press || io.kind == kind_release)
        event.kind = InputKind::button;
    else
        event.kind = InputKind::key;
    event.down = io.kind == kind_key || io.kind == kind_press;
    event.scancode = io.scancode;
    event.key_code = static_cast<uint32_t>(io.key);
    if (io.middle)
        event.button = static_cast<uint8_t>(chord_middle);
    else if (io.right)
        event.button = static_cast<uint8_t>(chord_right);
    else
        event.button = static_cast<uint8_t>(chord_left);
    if (io.notches > 0.0F)
        event.wheel_y = 1;
    else if (io.notches < 0.0F)
        event.wheel_y = -1;
    if (io.alt)
        event.modifiers = static_cast<uint8_t>(event.modifiers | Modifier::alt);
    if (io.shift)
        event.modifiers = static_cast<uint8_t>(event.modifiers | Modifier::shift);
    if (io.control)
        event.modifiers = static_cast<uint8_t>(event.modifiers | Modifier::ctrl);
    if (io.meta)
        event.modifiers = static_cast<uint8_t>(event.modifiers | Modifier::meta);
    return event;
}

/// The highest-ranked camera action this event matches, or empty.
[[nodiscard]] inline std::string_view matched_action(const BattleIo& io) {
    if (io.kind != kind_press && io.kind != kind_key && io.kind != kind_wheel)
        return {};
    const auto event = chord_event(io);
    const auto map = oa::ui::key_bindings::KeyboardMap::us();
    std::string_view best{};
    int best_rank = -1;
    const auto consider = [&](const ResolvedChord& chord) {
        if (!chord.parsed || oa::ui::key_bindings::match(chord.chord, event, map, io.platform) ==
                                 oa::ui::key_bindings::Match::none)
            return;
        const int rank = oa::ui::key_bindings::rank(chord.chord);
        if (rank > best_rank) {
            best_rank = rank;
            best = chord.action;
        }
    };
    if (io.chords != nullptr)
        std::for_each(io.chords->begin(), io.chords->end(), consider);
    else
        for (const auto& chord : camera_chords())
            consider(chord);
    return best;
}

/// View-local centre of the playfield.
struct ViewCentre {
    float centre_x{};
    float centre_z{};
    float screen_x{};
    float screen_y{};
    int width{};
    int height{};
};

/// The playfield's centre, in view-local pixels.
[[nodiscard]] inline ViewCentre view_centre(const BattleIo& io) noexcept {
    const int width = edge_span(io.play_x1, io.play_x2);
    const int height = edge_span(io.play_y1, io.play_y2);
    ViewCentre centre{};
    centre.width = width;
    centre.height = height;
    centre.centre_x = static_cast<float>(width) * 0.5F;
    centre.centre_z = static_cast<float>(height) * 0.5F;
    centre.screen_x = centre.centre_x;
    centre.screen_y = centre.centre_z;
    return centre;
}

/// Builds the battle projection. `height_at` reads a map pixel.
template <class Height>
[[nodiscard]] inline bool battle_view_matrix(
    const oa::app::GroundLiveCamera& camera,
    int32_t view_x,
    int32_t view_y,
    int width,
    int height,
    Height height_at,
    oa::app::renderer_live_camera::Matrix& matrix
) {
    if (width <= 0 || height <= 0)
        return false;
    const float centre_x = static_cast<float>(width) * 0.5F;
    const float centre_z = static_cast<float>(height) * 0.5F;
    const int32_t pixel_x = view_x + static_cast<int32_t>(centre_x);
    const int32_t pixel_z = view_y + static_cast<int32_t>(centre_z);
    const float elevation = static_cast<float>(height_at(pixel_x, pixel_z));
    return battle_matrix(
        pose_of(camera), centre_x, centre_z, elevation, centre_x, centre_z, matrix
    );
}

/// Applies one shared camera action. A keys.tdf claim for the same looked-up code wins,
/// except Alt plus a letter, which has no keys.tdf code. `find` returns that binding text.
/// `height_at` reads a map pixel. `sample` records the pointer.
template <class Height, class Find, class Sample>
inline bool take_battle_camera(BattleIo io, Height height_at, Find find, Sample sample) {
    if (io.camera == nullptr || io.orbiting == nullptr || io.orbit_x == nullptr ||
        io.orbit_y == nullptr || io.told == nullptr)
        return false;
    if (io.kind == kind_move && *io.orbiting) {
        const float yaw = static_cast<float>(io.x - *io.orbit_x) *
                          oa::app::renderer_live_camera::orbit_degrees_per_pixel;
        const float pitch = static_cast<float>(io.y - *io.orbit_y) *
                            oa::app::renderer_live_camera::orbit_degrees_per_pixel;
        auto pose = pose_of(*io.camera);
        const auto centre = view_centre(io);
        if (!take_picture_input(
                pose,
                "pointer.camera-orbit",
                yaw,
                pitch,
                0.0F,
                centre.centre_x,
                centre.centre_z,
                0.0F,
                centre.screen_x,
                centre.screen_y,
                0.0F,
                0.0F,
                0.0F,
                io.report
            ))
            return false;
        store_pose(*io.camera, pose);
        *io.orbit_x = io.x;
        *io.orbit_y = io.y;
        sample(Point{io.x, io.y});
        if (io.report != nullptr)
            write_pose(*io.camera, *io.report);
        return true;
    }
    if (io.kind == kind_release && *io.orbiting && !io.right) {
        *io.orbiting = false;
        return true;
    }
    const auto action = matched_action(io);
    if (action.empty())
        return false;
    if (!io.graphics) {
        const Decision decision = choose(true, Support{false});
        if (decision.refused && !*io.told && io.report != nullptr && decision.message != nullptr) {
            *io.told = true;
            *io.report << decision.message << '\n';
        }
        return true;
    }
    if (!io.layered)
        return false;
    if (action == "camera.classic-view" || action == "camera.unlocked") {
        const int32_t code = claim_code(io.kind, io.key, io.alt, io.shift, io.control);
        const auto binding = find(code);
        if (keys_keep(code, binding))
            return tell_keep(io.report, code, binding);
    }
    auto pose = pose_of(*io.camera);
    const auto centre = view_centre(io);
    const float elevation = static_cast<float>(height_at(
        io.view_x + static_cast<int32_t>(centre.centre_x),
        io.view_y + static_cast<int32_t>(centre.centre_z)
    ));
    float world_height = elevation;
    if (action == "camera.zoom-in" || action == "camera.zoom-out") {
        oa::app::renderer_live_camera::Matrix matrix{};
        if (battle_view_matrix(
                *io.camera, io.view_x, io.view_y, centre.width, centre.height, height_at, matrix
            )) {
            float world_x = 0.0F;
            float world_z = 0.0F;
            const float pointer_x = static_cast<float>(io.x - io.play_x1);
            const float pointer_y = static_cast<float>(io.y - io.play_y1);
            for (int pass = 0; pass < pick_passes; ++pass) {
                if (!oa::app::renderer_live_camera::world_at_height(
                        matrix, pointer_x, pointer_y, world_height, world_x, world_z
                    ))
                    break;
                world_height = static_cast<float>(height_at(
                    io.view_x + static_cast<int32_t>(std::lround(world_x)),
                    io.view_y + static_cast<int32_t>(std::lround(world_z))
                ));
            }
        }
    }
    if (action == "pointer.camera-orbit") {
        *io.orbiting = true;
        *io.orbit_x = io.x;
        *io.orbit_y = io.y;
        sample(Point{io.x, io.y});
        return true;
    }
    if (!take_picture_input(
            pose,
            action,
            0.0F,
            0.0F,
            std::fabs(io.notches),
            centre.centre_x,
            centre.centre_z,
            elevation,
            centre.screen_x,
            centre.screen_y,
            static_cast<float>(io.x - io.play_x1),
            static_cast<float>(io.y - io.play_y1),
            world_height,
            io.report
        ))
        return false;
    store_pose(*io.camera, pose);
    // A key has no pointer. Sampling it would park the cursor in the corner.
    if (io.kind != kind_key)
        sample(Point{io.x, io.y});
    if (io.report != nullptr)
        write_pose(*io.camera, *io.report);
    return true;
}

/// Where a turned pick writes the battle pointer.
struct PickWrite {
    int32_t* point_x{};
    int32_t* point_y{};
    int32_t* point_z{};
    int16_t* cell_x{};
    int16_t* cell_z{};
    uint16_t* hover_feature{};
    uint32_t* command_flags{};
    int32_t mouse_x{};
    int32_t mouse_y{};
    int32_t view_x{};
    int32_t view_y{};
    int32_t play_x1{};
    int32_t play_y1{};
    int32_t play_x2{};
    int32_t play_y2{};
    bool inside{};
    bool radar{};
};

/// Unprojects the pointer through the turned camera. Returns false when the classic pick should run.
/// `height_at` reads a map pixel. `feature_at` reads the cell's feature.
template <class Height, class Feature>
inline bool pick_turned(
    const oa::app::GroundLiveCamera& camera, PickWrite write, Height height_at, Feature feature_at
) {
    if (!camera_turned(camera) || !write.inside || write.radar)
        return false;
    if (write.point_x == nullptr || write.point_y == nullptr || write.point_z == nullptr ||
        write.command_flags == nullptr)
        return false;
    const int width = edge_span(write.play_x1, write.play_x2);
    const int height = edge_span(write.play_y1, write.play_y2);
    oa::app::renderer_live_camera::Matrix matrix{};
    if (!battle_view_matrix(camera, write.view_x, write.view_y, width, height, height_at, matrix))
        return false;
    const float pointer_x = static_cast<float>(write.mouse_x - write.play_x1);
    const float pointer_y = static_cast<float>(write.mouse_y - write.play_y1);
    float world_height =
        static_cast<float>(height_at(write.view_x + width / 2, write.view_y + height / 2));
    float world_x = 0.0F;
    float world_z = 0.0F;
    for (int pass = 0; pass < pick_passes; ++pass) {
        if (!oa::app::renderer_live_camera::world_at_height(
                matrix, pointer_x, pointer_y, world_height, world_x, world_z
            ))
            return false;
        world_height = static_cast<float>(height_at(
            write.view_x + static_cast<int32_t>(std::lround(world_x)),
            write.view_y + static_cast<int32_t>(std::lround(world_z))
        ));
    }
    const float map_x = static_cast<float>(write.view_x) + world_x;
    const float map_z = static_cast<float>(write.view_y) + world_z;
    *write.point_x = fixed_of_pixel(map_x);
    *write.point_z = fixed_of_pixel(world_height);
    *write.point_y = fixed_of_pixel(map_z);
    if (write.cell_x != nullptr)
        *write.cell_x = static_cast<int16_t>(cell_of_fixed(*write.point_x));
    if (write.cell_z != nullptr)
        *write.cell_z = static_cast<int16_t>(cell_of_fixed(*write.point_y));
    if (write.hover_feature != nullptr && write.cell_x != nullptr && write.cell_z != nullptr)
        *write.hover_feature = feature_at(Cell{*write.cell_x, *write.cell_z});
    // The command word is not on a word boundary inside the packed match record.
    uint32_t flags = 0;
    flags = oa::app::renderer_live_camera::read_unaligned_u32(write.command_flags);
    flags = (flags & ~flag_on_radar) | flag_on_field | flag_active;
    oa::app::renderer_live_camera::write_unaligned_u32(write.command_flags, flags);
    return true;
}

/// One corner of a unit footprint in model space.
struct Corner {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// True when the viewport point lies in the unit's turned footprint.
/// The four corners are the model's ground rectangle, rotated like the classic quad.
inline bool footprint_hit(
    const oa::app::renderer_live_camera::Matrix& matrix,
    int32_t view_x,
    int32_t view_y,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    int16_t bank,
    int16_t heading,
    int16_t pitch,
    Corner low,
    Corner high,
    int32_t mouse_x,
    int32_t mouse_y,
    bool has_plot,
    uint16_t marks,
    uint32_t script_bits
) {
    using oa::kingdoms::sim::core::battle::AxisAngles;
    using oa::kingdoms::sim::core::battle::AxisVector;
    using oa::kingdoms::sim::core::battle::sim_rotate_vector_three_axes;
    const AxisVector corners[] = {
        {low.x, low.y, low.z},
        {high.x, low.y, low.z},
        {high.x, low.y, high.z},
        {low.x, low.y, high.z}
    };
    const AxisAngles angles{bank, heading, pitch};
    oa::kingdoms::present::core::PicturePoint screen[4]{};
    for (int index = 0; index < 4; ++index) {
        AxisVector rotated{};
        sim_rotate_vector_three_axes(corners[index], rotated, angles);
        const auto wx =
            static_cast<int32_t>(
                (static_cast<uint32_t>(pos_x) + static_cast<uint32_t>(rotated.x)) >> fixed_shift
            ) -
            view_x;
        const auto wy = static_cast<int32_t>(
            (static_cast<uint32_t>(pos_y) + static_cast<uint32_t>(rotated.y)) >> fixed_shift
        );
        const auto wz =
            static_cast<int32_t>(
                (static_cast<uint32_t>(pos_z) - static_cast<uint32_t>(rotated.z)) >> fixed_shift
            ) -
            view_y;
        const auto at = oa::app::renderer_live_camera::screen_point(
            matrix, static_cast<float>(wx), static_cast<float>(wy), static_cast<float>(wz)
        );
        screen[index] = {at[0], at[1]};
    }
    if (!oa::kingdoms::present::core::render_point_in_polygon(screen, 4, mouse_x, mouse_y))
        return false;
    if (!has_plot)
        return true;
    return (marks & plot_obscured) == 0 || (script_bits & script_hidden) == 0;
}

/// The turned footprint test for one battle view. False when the projection cannot be built.
template <class Height>
inline bool footprint_hit_battle(
    const oa::app::GroundLiveCamera& camera,
    int32_t view_x,
    int32_t view_y,
    int width,
    int height,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    int16_t bank,
    int16_t heading,
    int16_t pitch,
    Corner low,
    Corner high,
    int32_t mouse_x,
    int32_t mouse_y,
    bool has_plot,
    uint16_t marks,
    uint32_t script_bits,
    Height height_at
) {
    oa::app::renderer_live_camera::Matrix matrix{};
    if (!battle_view_matrix(camera, view_x, view_y, width, height, height_at, matrix))
        return false;
    return footprint_hit(
        matrix,
        view_x,
        view_y,
        pos_x,
        pos_y,
        pos_z,
        bank,
        heading,
        pitch,
        low,
        high,
        mouse_x,
        mouse_y,
        has_plot,
        marks,
        script_bits
    );
}

/// Replaces the minimap rectangle from the turned view. Returns false when the camera is classic.
template <class Height>
inline bool turn_radar(
    const oa::app::GroundLiveCamera& camera,
    int32_t view_x,
    int32_t view_y,
    int width,
    int height,
    int32_t map_width,
    int32_t map_height,
    int32_t screen_div_x,
    int32_t screen_div_y,
    int32_t panel_x,
    int32_t panel_y,
    int32_t inset_x,
    int32_t inset_y,
    int32_t* camera_x,
    int32_t* camera_y,
    int32_t* camera_width,
    int32_t* camera_height,
    Height height_at
) {
    if (!camera_turned(camera) || camera_x == nullptr || camera_y == nullptr ||
        camera_width == nullptr || camera_height == nullptr)
        return false;
    oa::app::renderer_live_camera::Matrix matrix{};
    if (!battle_view_matrix(camera, view_x, view_y, width, height, height_at, matrix))
        return false;
    oa::app::renderer_live_camera::TerrainBounds bounds{};
    if (!oa::app::renderer_live_camera::visible_terrain_bounds(
            matrix, static_cast<float>(width), static_cast<float>(height), 0.0F, bounds
        ))
        return false;
    using oa::base::geometry::project_view_axis;
    const auto min_x = view_x + static_cast<int32_t>(std::lround(bounds.min_x));
    const auto min_y = view_y + static_cast<int32_t>(std::lround(bounds.min_y));
    const auto span_x = static_cast<int32_t>(std::lround(bounds.max_x - bounds.min_x));
    const auto span_y = static_cast<int32_t>(std::lround(bounds.max_y - bounds.min_y));
    *camera_x = project_view_axis(min_x, map_width, screen_div_x, panel_x, inset_x);
    *camera_y = project_view_axis(min_y, map_height, screen_div_y, panel_y, inset_y);
    *camera_width = project_view_axis(span_x, map_width, screen_div_x, 0);
    *camera_height = project_view_axis(span_y, map_height, screen_div_y, 0);
    return true;
}

/// Replaces a classic edge step with the turned ground step. Returns false to keep the classic step.
template <class Height>
inline bool turned_edge(
    const oa::app::GroundLiveCamera& camera,
    int32_t old_x,
    int32_t old_y,
    int32_t now_x,
    int32_t now_y,
    int width,
    int height,
    int32_t& out_x,
    int32_t& out_y,
    Height height_at
) {
    if (!camera_turned(camera))
        return false;
    if (now_x == old_x && now_y == old_y)
        return false;
    oa::app::renderer_live_camera::Matrix matrix{};
    if (!battle_view_matrix(camera, old_x, old_y, width, height, height_at, matrix))
        return false;
    float world_dx = 0.0F;
    float world_dz = 0.0F;
    if (!oa::app::renderer_live_camera::pan_delta(
            matrix,
            static_cast<float>(now_x - old_x),
            static_cast<float>(now_y - old_y),
            world_dx,
            world_dz
        ))
        return false;
    out_x = old_x + static_cast<int32_t>(std::lround(world_dx));
    out_y = old_y + static_cast<int32_t>(std::lround(world_dz));
    return true;
}

/// One local unit the turned picture can name.
struct ScreenUnit {
    int slot{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    bool alive{};
};

/// A local unit as the screen report names it.
[[nodiscard]] inline ScreenUnit screen_unit(
    int slot, int32_t pos_x, int32_t pos_y, int32_t pos_z, uint32_t flags, int32_t health
) noexcept {
    return {slot, pos_x, pos_y, pos_z, unit_is_alive(flags, health)};
}

/// Prints the screen point and cell of each local unit while the camera is turned.
/// `at` returns the unit at a slot. `begin` and `end` are inclusive.
template <class At, class Height>
inline int report_unit_screens(
    const oa::app::GroundLiveCamera& camera,
    int32_t view_x,
    int32_t view_y,
    int width,
    int height,
    int32_t play_x,
    int32_t play_y,
    std::ostream* report,
    int begin,
    int end,
    At at,
    Height height_at
) {
    if (!camera_turned(camera) || report == nullptr)
        return 0;
    if (begin > end)
        return 0;
    oa::app::renderer_live_camera::Matrix matrix{};
    if (!battle_view_matrix(camera, view_x, view_y, width, height, height_at, matrix))
        return 0;
    int printed = 0;
    for (int slot = begin; slot_in_range(slot, begin, end); slot = next_slot(slot)) {
        const ScreenUnit unit = at(slot);
        if (!unit.alive)
            continue;
        const float wx = static_cast<float>(unit.pos_x >> fixed_shift) - static_cast<float>(view_x);
        const float wy = static_cast<float>(unit.pos_y >> fixed_shift);
        const float wz = static_cast<float>(unit.pos_z >> fixed_shift) - static_cast<float>(view_y);
        const auto at_screen = oa::app::renderer_live_camera::screen_point(matrix, wx, wy, wz);
        const int cell_x = unit.pos_x >> cell_shift;
        const int cell_z = unit.pos_z >> cell_shift;
        *report << "Slot " << unit.slot << " screen " << (at_screen[0] + play_x) << ','
                << (at_screen[1] + play_y) << " cell " << cell_x << ',' << cell_z << '\n';
        ++printed;
        if (printed == slot_line_limit)
            break;
    }
    return printed;
}

/// The order's target cell from the horizontal 16.16 words. point_y is the map z.
inline void write_order_cell(int32_t pos_x, int32_t pos_z, std::ostream* report) {
    if (report == nullptr)
        return;
    *report << "Order target cell " << cell_of_fixed(pos_x) << ',' << cell_of_fixed(pos_z) << '\n';
}

/// One headless device event, as plain fields.
struct HeadlessIn {
    int kind{};
    uint32_t scancode{};
    uint32_t keycode{};
    bool has_point{};
    int32_t x{};
    int32_t y{};
    int button{};
    int clicks{};
    int32_t wheel_y{};
};

/// What the menu event becomes.
struct HeadlessOut {
    int kind{};
    int32_t x{};
    int32_t y{};
    bool has_point{};
    int32_t key{};
    uint16_t scancode{};
    bool system{};
    bool shift{};
    bool primary{};
    bool right{};
    bool middle{};
    bool finger{};
    bool released{};
    bool double_click{};
    bool repeat{};
    float notches{};
    bool accepted{};
    bool failed{};
    const char* problem{};
};

/// Fills a menu event from a headless device event and the keys held so far.
template <class Held>
[[nodiscard]] inline HeadlessOut map_headless(HeadlessIn in, Held& held) {
    HeadlessOut out{};
    out.x = in.x;
    out.y = in.y;
    out.has_point = in.has_point;
    const auto held_at = [&](int scancode) {
        if (scancode >= scancode_limit)
            return false;
        return static_cast<bool>(held[static_cast<std::size_t>(scancode)]);
    };
    if (in.kind == input_key_down || in.kind == input_key_up) {
        if (in.keycode == 0) {
            out.failed = true;
            out.problem = "A key of a run without a window needs its keycode.";
            return out;
        }
        out.kind = in.kind == input_key_down ? kind_key : kind_key_up;
        out.key = static_cast<int32_t>(in.keycode);
        out.scancode = static_cast<uint16_t>(in.scancode);
        out.repeat = out.kind == kind_key && held_at(out.scancode);
        if (in.scancode < static_cast<uint32_t>(scancode_limit))
            held[in.scancode] = out.kind == kind_key;
        out.accepted = true;
    } else if (in.kind == input_wheel) {
        out.kind = kind_wheel;
        out.notches = static_cast<float>(in.wheel_y);
        out.accepted = true;
    } else if (in.kind == input_pad_down || in.kind == input_pad_up) {
        out.kind = kind_pad;
        out.key = static_cast<int32_t>(in.keycode);
        out.released = in.kind == input_pad_up;
        out.accepted = true;
    } else if (in.kind == input_finger_down) {
        out.kind = kind_press;
        out.finger = true;
        out.accepted = true;
    } else if (in.kind == input_finger_up) {
        out.kind = kind_release;
        out.finger = true;
        out.accepted = true;
    } else if (in.kind == input_finger_move) {
        out.kind = kind_move;
        out.finger = true;
        out.accepted = true;
    } else if (in.kind == input_pointer_move) {
        out.kind = kind_move;
        out.accepted = true;
    } else if (in.kind == input_button_down || in.kind == input_button_up) {
        out.kind = in.kind == input_button_down ? kind_press : kind_release;
        out.double_click = in.clicks == 2;
        out.right = in.button == button_right;
        out.middle = in.button == button_middle;
        out.accepted = out.right || out.middle || in.button == button_left;
    }
    if (!out.accepted)
        return out;
    out.system = held_at(scancode_left_alt) || held_at(scancode_right_alt);
    out.shift = held_at(scancode_left_shift) || held_at(scancode_right_shift);
    out.primary = held_at(scancode_left_ctrl) || held_at(scancode_right_ctrl) ||
                  held_at(scancode_left_gui) || held_at(scancode_right_gui);
    return out;
}

/// Writes the mapped event into the menu event the caller owns.
/// An event without a point leaves the caller's pointer where it is.
template <class Menu>
inline bool store_headless(const HeadlessOut& out, Menu& made) {
    made.kind = static_cast<decltype(made.kind)>(out.kind);
    if (out.has_point) {
        made.x = out.x;
        made.y = out.y;
    }
    made.key = out.key;
    made.scancode = out.scancode;
    made.system = out.system;
    made.shift = out.shift;
    made.primary = out.primary;
    made.right = out.right;
    made.middle = out.middle;
    made.finger = out.finger;
    made.released = out.released;
    made.double_click = out.double_click;
    made.repeat = out.repeat;
    made.notches = out.notches;
    return out.accepted;
}

} // namespace oa::kingdoms::present::live
