// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The enhanced Kingdoms models against the installed game. For every model
// of the graphics pack OA_KINGDOMS_ENHANCED_MODELS names: each piece of the
// installed original has its node, each piece the unit's installed script
// names is among them, the model a match draws has the original's pieces,
// links and offsets, and at three moments of that script the match's own pose
// of it puts, turns and hides every piece as the unit's own live model has
// it. A piece the pack leaves to the player's own model holds that model's
// points and faces.
#include "model_game.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/cob.hpp"
#include "oa/formats/gltf.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/formats/zip.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/scene.hpp"
#include "oa/kingdoms/sim/script/program.hpp"
#include "oa/kingdoms/sim/script/unit_host.hpp"
#include "oa/platform/system.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/materials/installed_pack.hpp"
#include "oa/present/model_binding.hpp"
#include "oa/present/model_binding/replacements.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

namespace binding = oa::present::model_binding;
namespace materials = oa::present::materials;
namespace objects3d = oa::formats::objects3d;
namespace vm = oa::sim::script_vm;
namespace zip = oa::formats::zip;
namespace frame = oa::present::scene;
namespace script = oa::kingdoms::sim::script;
using namespace oa::kingdoms;
namespace model = present::model;
using app::test::Game;
using oa::base::text::iequals;

/// The variable that names the built pack, a `.oagfx` file.
constexpr const char* pack_variable = "OA_KINGDOMS_ENHANCED_MODELS";
/// The models the pack replaces: the eight lodestones, the Sacred Fire, the
/// Death Totem and the Heart of Thesh.
constexpr std::size_t pack_model_count = 11;
/// The eleven originals, by the names the game's archive gives them.
constexpr std::array<std::string_view, pack_model_count> pack_models{
    "objects3d/aralode.3do",
    "objects3d/aramana.3do",
    "objects3d/npcthesh.3do",
    "objects3d/tarlode.3do",
    "objects3d/tarmana.3do",
    "objects3d/verlode.3do",
    "objects3d/vermana.3do",
    "objects3d/zonfire.3do",
    "objects3d/zonglyph.3do",
    "objects3d/zonlode.3do",
    "objects3d/zonmana.3do",
};
/// The Death Totem, whose turning star stays the player's own piece.
constexpr std::string_view death_totem = "objects3d/zonglyph.3do";
/// The star's piece.
constexpr std::string_view star_piece = "spinner";
/// Scheduler ticks in a second of a Kingdoms match.
constexpr int32_t ticks_per_second = 30;
/// A binary angle of a quarter turn, the heading the aimed moment asks for.
constexpr int32_t quarter_turn = 16384;
/// The way the unit faces, so that its whole model is turned too.
constexpr uint16_t unit_heading = 0x1800;
/// The most a posed point may lie from where the piece's place and turn put
/// it, in the model's units: a sixty-fourth of a map pixel, for the rounding
/// of the points the place and turn are read from.
constexpr double rounding = 1024.0;

/// Reads a whole file, or nothing when it cannot be opened.
std::vector<uint8_t> file_bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// A folder under the system's temporary one, removed with the object.
struct Scratch {
    std::filesystem::path folder{};

    Scratch() {
        folder = std::filesystem::temp_directory_path() /
                 ("oa-enhanced-models-" + std::to_string(std::random_device{}()));
        std::filesystem::create_directories(folder);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
    }
};

/// Unpacks the pack's archive as an install leaves it: every file under
/// `Graphics/<the file's stem>`.
///
/// @param archive the `.oagfx` file's bytes
/// @param folder the pack's own folder, made here
/// @return true when every entry was written
bool unpack(std::span<const uint8_t> archive, const std::filesystem::path& folder) {
    zip::CentralDirectory directory;
    zip::ZipError error;
    if (!zip::read_directory(archive, directory, error)) {
        std::fprintf(stderr, "the pack: %s\n", zip::zip_status_message(error.status));
        return false;
    }
    for (const auto& entry : directory.entries) {
        if (entry.directory)
            continue;
        std::vector<uint8_t> bytes;
        if (!zip::name_is_safe(entry.name) || !zip::read_entry(archive, entry, bytes, error)) {
            std::fprintf(stderr, "the pack: %s cannot be read\n", entry.name.c_str());
            return false;
        }
        const auto target = folder / std::filesystem::path(entry.name);
        std::filesystem::create_directories(target.parent_path());
        std::ofstream out(target, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        if (!out)
            return false;
    }
    return true;
}

/// The instruction bindings of a unit with no match around it: its sounds
/// go nowhere.
vm::MachineHooks quiet_commands() {
    vm::MachineHooks hooks;
    hooks.play_sound = [](void*, uint32_t, int32_t) { return 0; };
    hooks.piece_and_string = [](void*, uint32_t, uint32_t) {};
    hooks.piece_query = [](void*, uint32_t) { return 0; };
    return hooks;
}

/// One unit of the game's with its own live model, moved by its installed
/// script through the host a match gives it. Its effects go nowhere.
struct LiveUnit {
    Game& game;
    model::LoadedGeometry& geometry;
    KingdomsUnitDef definition{};
    KingdomsUnit unit{};
    uint32_t random_state{1};
    std::unique_ptr<model::ModelState> state{};
    script::UnitHost host;
    char title[32]{};
    script::program::ScriptOwner owner;

    /// @param from the installed game
    /// @param own the unit's own model
    /// @param name the unit's name
    /// @param image the unit's script, which outlives this
    LiveUnit(
        Game& from,
        model::LoadedGeometry& own,
        const std::string& name,
        const oa::formats::cob::CobProgram& image
    )
        : game(from), geometry(own), host(unit, services()),
          owner(
              script::program::cob_init_script_owner(
                  name.c_str(), title, host, ticks_per_second, host.hooks()
              )
          ) {
        unit.flags = OA_KINGDOMS_UNIT_STRUCTURE;
        unit.heading = unit_heading;
        unit.script_machine = 1;
        const std::vector<std::string_view> names(
            image.piece_names.begin(), image.piece_names.end()
        );
        script::program::cob_alloc_script_state(owner, &image);
        state = model::render_build_unit_object_state(
            1, geometry.root, {1, unit, definition, names}, nullptr, geometry.pieces()
        );
    }

    LiveUnit(const LiveUnit&) = delete;
    LiveUnit& operator=(const LiveUnit&) = delete;

    /// Turns the unit's own model as a match does before it draws the unit.
    void pose() { model::render_build_object_rotation(*state, unit, geometry.pieces()); }

  private:

    script::HostServices services() {
        script::HostServices match{};
        match.context = this;
        match.model = [](void* context, oa_ref32) -> script::HostModel {
            auto& live = *static_cast<LiveUnit*>(context)->state;
            return {live.object, live.pieces};
        };
        match.world = [](void* context, KingdomsUnit&) {
            auto& live = *static_cast<LiveUnit*>(context);
            script::values::ValueWorld world{};
            world.grid.game = live.game.game.get();
            world.grid.definitions = &live.definition;
            world.grid.definition_count = 1;
            world.grid.random_state = &live.random_state;
            world.veteran_level = [](void*, const KingdomsUnit&) { return 0; };
            return world;
        };
        match.emit = [](void*, KingdomsUnit&, uint32_t, int32_t) {};
        match.explode = [](void*, KingdomsUnit&, uint32_t, int32_t) {};
        match.commands = quiet_commands();
        return match;
    }
};

/// A model's pieces and points as a match puts them in the frame it records.
struct Recorded {
    std::vector<frame::MeshPiece> pieces{};
    std::vector<frame::FixedPoint> points{};
};

using Vector = std::array<double, 3>;

Vector between(const Vector& from, const Vector& to) {
    return {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
}

double dot(const Vector& a, const Vector& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Vector cross(const Vector& a, const Vector& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

template <class Point>
Vector vector_of(const Point& point) {
    return {double(point.x), double(point.y), double(point.z)};
}

/// Three points of a piece that do not lie on a line, by their places in it.
using Corners = std::array<std::size_t, 3>;

/// Returns the axes three points span: along the first two, across the face
/// they make, and square to both.
std::array<Vector, 3> axes_of(const Vector& a, const Vector& b, const Vector& c) {
    const auto unit = [](const Vector& along) {
        const double length = std::sqrt(dot(along, along));
        return Vector{along[0] / length, along[1] / length, along[2] / length};
    };
    const Vector first = unit(between(a, b));
    const Vector normal = unit(cross(first, between(a, c)));
    return {first, normal, cross(normal, first)};
}

/// Finds the three points of a piece that tell its place and turn best: the
/// one furthest from the first, and the one furthest from their line.
///
/// @param points the piece's points as loaded
/// @return their places in the piece, or nothing where all lie on a line
std::optional<Corners> corners_of(std::span<const Vector> points) {
    constexpr double least = 65536.0 / 4;
    Corners chosen{};
    double furthest = 0;
    for (std::size_t at = 1; at < points.size(); ++at) {
        const auto along = between(points[0], points[at]);
        if (dot(along, along) > furthest) {
            furthest = dot(along, along);
            chosen[1] = at;
        }
    }
    if (furthest < least * least)
        return std::nullopt;
    const auto line = between(points[0], points[chosen[1]]);
    double widest = 0;
    for (std::size_t at = 1; at < points.size(); ++at) {
        const auto off = cross(line, between(points[0], points[at]));
        const double width = std::sqrt(dot(off, off) / furthest);
        if (width > widest) {
            widest = width;
            chosen[2] = at;
        }
    }
    if (widest < least)
        return std::nullopt;
    return chosen;
}

/// Tells how far the points of a pack's piece lie from where the unit's own
/// piece would carry them. The own piece's place and turn are read from its
/// posed points, so nothing but the two poses the match made is compared.
///
/// @param own_rest the own piece's points as loaded
/// @param own_posed the same points as posed
/// @param rest the pack's piece's points as loaded
/// @param posed the same points as posed
/// @param corners three points of the own piece
/// @return the largest difference along an axis, in the model's units
double strays(
    std::span<const Vector> own_rest,
    std::span<const Vector> own_posed,
    std::span<const Vector> rest,
    std::span<const Vector> posed,
    const Corners& corners
) {
    const auto [a, b, c] = corners;
    const auto before = axes_of(own_rest[a], own_rest[b], own_rest[c]);
    const auto after = axes_of(own_posed[a], own_posed[b], own_posed[c]);
    double furthest = 0;
    for (std::size_t at = 0; at < rest.size(); ++at) {
        const auto from = between(own_rest[a], rest[at]);
        for (std::size_t along = 0; along < 3; ++along) {
            double wanted = own_posed[a][along];
            for (std::size_t axis = 0; axis < 3; ++axis)
                wanted += dot(from, before[axis]) * after[axis][along];
            furthest = std::max(furthest, std::abs(wanted - posed[at][along]));
        }
    }
    return furthest;
}

template <class Points>
std::vector<Vector> vectors_of(const Points& points) {
    std::vector<Vector> out;
    for (const auto& point : points)
        out.push_back(vector_of(point));
    return out;
}

/// Tells whether two pieces hold the same points and the same faces.
bool same_piece(const objects3d::Object& left, const objects3d::Object& right) {
    const auto same_point = [](const objects3d::FixedVector3& a, const objects3d::FixedVector3& b) {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    };
    const auto same_face = [](const objects3d::Primitive& a, const objects3d::Primitive& b) {
        return a.vertex_indices == b.vertex_indices && a.texture_name == b.texture_name &&
               a.color_index == b.color_index && a.is_colored == b.is_colored;
    };
    return std::equal(
               left.vertices.begin(),
               left.vertices.end(),
               right.vertices.begin(),
               right.vertices.end(),
               same_point
           ) &&
           std::equal(
               left.primitives.begin(),
               left.primitives.end(),
               right.primitives.begin(),
               right.primitives.end(),
               same_face
           );
}

/// One moment of a unit's script: the call that leads to it, and how long
/// the script then runs.
struct Moment {
    const char* name{};
    /// The script started for this moment; null starts none.
    const char* call{};
    std::vector<int32_t> arguments{};
    uint32_t ticks{};
};

/// The game's files and the pack's, read once.
struct Installed {
    Game game{"the enhanced Kingdoms models"};
    std::unique_ptr<materials::Lookup> lookup{};
    materials::InstalledPack pack{};
    binding::Replacements replacements{};
};

/// Reads one of the game's files, or nothing when the game has none.
std::vector<uint8_t> game_file(const Installed& installed, const std::string& name) {
    try {
        return installed.game.store.read(name).bytes;
    } catch (const std::exception& problem) {
        std::fprintf(stderr, "%s: %s\n", name.c_str(), problem.what());
        return {};
    }
}

/// What the moments of all the models showed, so that a check of nothing is
/// told from a check that passed.
struct Seen {
    std::size_t hidden{}; ///< pieces a script had hidden
    std::size_t moved{};  ///< pieces that stood elsewhere than a moment before
};

/// Holds the pose a match makes of a pack's model to the unit's own live
/// model at one moment of its script.
///
/// @param where the model and the moment, for the lines printed
/// @param unit the unit, posed
/// @param drawn the pack's model, readied for the match
/// @param[in,out] pose the unit's pose of it, kept from moment to moment
/// @param[in,out] seen counts the pieces found hidden
/// @return the pack's model as recorded for the frame
Recorded checks_one_moment(
    const std::string& where,
    LiveUnit& unit,
    model::DrawnGeometry& drawn,
    std::unique_ptr<model::DrawnPose>& pose,
    Seen& seen
) {
    Recorded own;
    Recorded made;
    model::pose_mesh(model::ModelView(*unit.state), unit.geometry, own.pieces, own.points);
    model::pose_mesh(*unit.state, drawn, 0, pose, made.pieces, made.points);
    OA_CHECK(made.pieces.size() == own.pieces.size());
    if (made.pieces.size() != own.pieces.size())
        return made;
    const auto hooks = unit.geometry.pieces();
    std::size_t hidden = 0;
    std::size_t measured = 0;
    double furthest = 0;
    for (std::size_t at = 0; at < own.pieces.size(); ++at) {
        const auto& theirs = own.pieces[at];
        const auto& ours = made.pieces[at];
        const auto& live = unit.state->pieces[at];
        const auto& node = hooks.node(hooks.context, live.model);
        const std::string_view name = hooks.name(hooks.context, node.name);
        const auto& centre = pose->state.pieces[at].centre;
        const bool shown_alike = ours.object == theirs.object && ours.flags == theirs.flags;
        const bool placed_alike =
            centre.x == live.centre.x && centre.y == live.centre.y && centre.z == live.centre.z;
        double stray = 0;
        const auto posed = vectors_of(ours.points);
        const auto rest = vectors_of(drawn.points.at(live.model));
        OA_CHECK(posed.size() == rest.size());
        if (!posed.empty() && posed.size() == rest.size()) {
            std::vector<Vector> own_rest;
            if (node.vertex_count > 0)
                own_rest = vectors_of(
                    std::span(
                        hooks.vertices(hooks.context, node.vertices),
                        static_cast<std::size_t>(node.vertex_count)
                    )
                );
            // A piece the pack draws has a face of the original's to read
            // its turn from.
            const auto corners = corners_of(own_rest);
            OA_CHECK(corners.has_value() && theirs.points.size() == own_rest.size());
            if (corners && theirs.points.size() == own_rest.size()) {
                stray = strays(own_rest, vectors_of(theirs.points), rest, posed, *corners);
                ++measured;
            }
        }
        if (!shown_alike || !placed_alike || stray > rounding)
            std::fprintf(
                stderr,
                "%s: the piece %.*s is not as the unit's own: %s, %s, points off by %.3f pixels\n",
                where.c_str(),
                static_cast<int>(name.size()),
                name.data(),
                shown_alike ? "shown alike" : "shown otherwise",
                placed_alike ? "placed alike" : "placed elsewhere",
                stray / 65536.0
            );
        OA_CHECK(shown_alike);
        OA_CHECK(placed_alike);
        OA_CHECK(stray <= rounding);
        furthest = std::max(furthest, stray);
        hidden += (ours.flags & frame::piece_visible) == 0;
    }
    OA_CHECK(measured > 0);
    seen.hidden += hidden;
    std::printf(
        "%s: the match's pose has %zu pieces as the unit's own model, %zu hidden, %zu measured by "
        "their points, at most %.4f pixels off\n",
        where.c_str(),
        made.pieces.size(),
        hidden,
        measured,
        furthest / 65536.0
    );
    return made;
}

/// Checks one model of the pack against the installed original and its
/// unit's installed script.
///
/// @param[in,out] installed the game's files, the pack and the replacements
/// @param archive_name the model's name in the game's archive, `objects3d/NAME.3do`
/// @param[in,out] seen counts what the script's moments showed
void checks_one_model(Installed& installed, const std::string& archive_name, Seen& seen) {
    const std::string unit = std::filesystem::path(archive_name).stem().string();
    auto& geometry = installed.game.load(unit);
    const objects3d::Model& shipped = *geometry.source.model;

    // Each piece of the installed original has its node.
    const materials::ResolvedModel resolved = installed.lookup->model(archive_name, {});
    OA_CHECK(resolved.enhanced);
    OA_CHECK(resolved.pack_id == installed.pack.id);
    const auto document =
        oa::formats::gltf::load_binary(resolved.bytes, oa::formats::gltf::Detail::surfaces);
    OA_CHECK(document.ok());
    if (!resolved.enhanced || !document.ok())
        return;
    std::vector<std::string_view> piece_names;
    for (const auto& object : shipped.objects)
        piece_names.push_back(object.name);
    const binding::BindResult bound = binding::bind(piece_names, *document.value);
    if (!bound.accepted)
        std::fprintf(stderr, "%s: %s\n", archive_name.c_str(), bound.message.c_str());
    OA_CHECK(bound.accepted);

    // Each piece the unit's installed script names is among them.
    const auto script_bytes = game_file(installed, "scripts/" + unit + ".cob");
    const auto program = script::program::cob_load_script_blob(script_bytes);
    OA_CHECK(program.ok());
    if (!program.ok())
        return;
    const auto& image = *program.value;
    OA_CHECK(!image.piece_names.empty());
    for (const auto& name : image.piece_names) {
        const bool has_node = std::any_of(
            document.value->nodes.begin(),
            document.value->nodes.end(),
            [&](const oa::formats::gltf::Node& node) { return iequals(node.name, name); }
        );
        if (!has_node)
            std::fprintf(
                stderr,
                "%s: the script's piece %s has no node\n",
                archive_name.c_str(),
                name.c_str()
            );
        OA_CHECK(has_node);
    }

    // The model a match draws: found, read and bound as a match does it.
    const auto drawn = installed.replacements.find(
        installed.lookup.get(), archive_name, shipped, installed.game.profile.rules
    );
    OA_CHECK(drawn != nullptr);
    if (drawn == nullptr)
        return;
    OA_CHECK(drawn->objects.size() == shipped.objects.size());
    if (drawn->objects.size() != shipped.objects.size())
        return;
    std::size_t faces = 0;
    for (std::size_t index = 0; index < shipped.objects.size(); ++index) {
        const auto& ours = drawn->objects[index];
        const auto& theirs = shipped.objects[index];
        OA_CHECK(ours.name == theirs.name);
        OA_CHECK(ours.parent == theirs.parent);
        OA_CHECK(ours.first_child == theirs.first_child);
        OA_CHECK(ours.next_sibling == theirs.next_sibling);
        OA_CHECK(ours.offset_from_parent.x == theirs.offset_from_parent.x);
        OA_CHECK(ours.offset_from_parent.y == theirs.offset_from_parent.y);
        OA_CHECK(ours.offset_from_parent.z == theirs.offset_from_parent.z);
        faces += ours.primitives.size();
    }
    // The pack's model is more than the original's flat pictures.
    OA_CHECK(faces >= 100);

    // A piece the pack leaves to the player's own model is that model's.
    std::vector<std::size_t> kept;
    for (const auto& name : resolved.kept_pieces) {
        const auto found = std::find_if(
            shipped.objects.begin(), shipped.objects.end(), [&](const objects3d::Object& object) {
                return iequals(object.name, name);
            }
        );
        OA_CHECK(found != shipped.objects.end());
        if (found == shipped.objects.end())
            continue;
        const auto index = static_cast<std::size_t>(found - shipped.objects.begin());
        kept.push_back(index);
        OA_CHECK(!found->primitives.empty());
        OA_CHECK(same_piece(drawn->objects[index], *found));
    }

    // The Death Totem's star is such a piece, and no other model has one.
    if (archive_name == death_totem) {
        OA_CHECK(kept.size() == 1);
        OA_CHECK(kept.size() == 1 && iequals(shipped.objects[kept[0]].name, star_piece));
    } else {
        OA_CHECK(kept.empty());
    }

    // Three moments of the script: made, a while on, and after its last
    // call: the weapon aimed where the unit has one, else the unit killed.
    std::vector<const char*> script_names;
    for (const auto& entry : image.scripts)
        script_names.push_back(entry.name.c_str());
    const bool aims = vm::find_script(script_names, "AimWeapon") >= 0;
    const std::array<Moment, 3> moments{{
        {"made", "Create", {}, 0},
        {"three seconds on", nullptr, {}, 3 * ticks_per_second},
        aims ? Moment{"aimed", "AimWeapon", {quarter_turn, 0}, ticks_per_second / 2}
             : Moment{"killed", "Killed", {100, 0}, ticks_per_second / 2},
    }};
    auto& readied = model::prepare_mesh_model(
        installed.game.cache, geometry.root, drawn, 0, installed.replacements
    );
    LiveUnit live(installed.game, geometry, unit, image);
    auto& machine = live.owner.machine;
    OA_CHECK(!machine.program_error());
    // One pose, as a unit keeps one: each moment has to change it.
    std::unique_ptr<model::DrawnPose> pose;
    std::vector<std::vector<Vector>> before;
    for (const auto& moment : moments) {
        if (moment.call != nullptr) {
            const int32_t index = vm::find_script(script_names, moment.call);
            OA_CHECK(index >= 0);
            if (index < 0)
                return;
            OA_CHECK(machine.start(static_cast<uint32_t>(index), moment.arguments).ok());
            OA_CHECK(machine.tick(0).ok());
        }
        for (uint32_t tick = 0; tick < moment.ticks; ++tick)
            OA_CHECK(machine.tick(1).ok());
        live.pose();
        const auto made =
            checks_one_moment(archive_name + ", " + moment.name, live, readied, pose, seen);
        std::vector<std::vector<Vector>> after;
        for (const auto& piece : made.pieces)
            after.push_back(vectors_of(piece.points));
        for (std::size_t at = 0; at < after.size(); ++at) {
            const std::size_t object = made.pieces[at].object;
            const bool moved = !before.empty() && after[at] != before[at];
            seen.moved += moved;
            if (std::find(kept.begin(), kept.end(), object) == kept.end())
                continue;
            // A kept piece shows, its points are the unit's own to the last
            // bit, and the call that aims it turns them.
            const auto* own = live.state->points.at(live.state->pieces[at].vertices).get();
            OA_CHECK(!after[at].empty());
            OA_CHECK((made.pieces[at].flags & frame::piece_visible) != 0);
            OA_CHECK(after[at] == vectors_of(std::span(own, after[at].size())));
            if (moment.call != nullptr && !before.empty())
                OA_CHECK(moved);
        }
        before = std::move(after);
    }
    OA_CHECK(machine.script_faults().empty());
    OA_CHECK(aims == (archive_name == death_totem));
    std::printf(
        "%s: pack %s %s, %zu pieces bound, %zu named by the script, %zu kept, %zu faces\n",
        archive_name.c_str(),
        installed.pack.id.c_str(),
        installed.pack.version.c_str(),
        shipped.objects.size(),
        image.piece_names.size(),
        kept.size(),
        faces
    );
}

} // namespace

int main() {
    const auto named = oa::platform::environment_value(pack_variable);
    if (!named || named->empty())
        oa::test::skip_test(
            "the enhanced Kingdoms models", "OA_KINGDOMS_ENHANCED_MODELS names no graphics pack"
        );
    const std::filesystem::path pack_file = *named;
    const std::vector<uint8_t> archive = file_bytes(pack_file);
    OA_CHECK(!archive.empty());
    const Scratch scratch;
    const auto graphics = scratch.folder / "Graphics";
    OA_CHECK(unpack(archive, graphics / pack_file.stem()));

    Installed installed;
    auto packs = materials::installed_packs(graphics, "kingdoms");
    OA_CHECK(packs.size() == 1);
    if (packs.size() == 1) {
        if (!packs[0].refused.empty())
            std::fprintf(stderr, "the pack: %s\n", packs[0].refused.c_str());
        OA_CHECK(packs[0].refused.empty());
        OA_CHECK(packs[0].for_this_game);
        auto listed = packs[0].models;
        std::sort(listed.begin(), listed.end());
        OA_CHECK(std::equal(listed.begin(), listed.end(), pack_models.begin(), pack_models.end()));
        installed.pack = packs[0];
        std::vector<std::string> notes;
        installed.lookup = materials::lookup_from_packs(std::move(packs), {}, "kingdoms", &notes);
        for (const auto& note : notes)
            std::fprintf(stderr, "%s\n", note.c_str());
        OA_CHECK(notes.empty());
        OA_CHECK(installed.lookup != nullptr);
        if (installed.lookup != nullptr) {
            OA_CHECK(installed.lookup->model_count() == pack_model_count);
            Seen seen;
            for (const auto& model : installed.pack.models)
                checks_one_model(installed, model, seen);
            std::printf(
                "over all the models: %zu pieces hidden and %zu moved\n", seen.hidden, seen.moved
            );
            OA_CHECK(seen.hidden > 0);
            OA_CHECK(seen.moved > 0);
        }
    }
    return oa::test::check_exit_status();
}
