// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which layouts a run plays with: the command line before the stored ids, a
// mod's stored id before the shared one, the refusals and the fall back to
// the built-in layout, the player's own changes found by their folder's
// name, and the helpers of the chosen layout under the own ones.
#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/loader.hpp"

#include "oa/data/key_library/library.hpp"
#include "oa/formats/oakeys/manifest.hpp"

#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace keys = oa::ui::key_bindings;
namespace library = oa::data::key_library;
namespace oakeys = oa::formats::oakeys;

/// One action of a manifest.
struct Row {
    std::string_view action; ///< the action id
    std::string_view chord;  ///< its one chord, as written
};

/// A layout's manifest.
///
/// @param id the layout's id
/// @param rows its bindings, each on its own line from line 7
/// @return the manifest
oakeys::Manifest manifest_of(std::string id, std::initializer_list<Row> rows) {
    oakeys::Manifest manifest;
    manifest.id = std::move(id);
    manifest.name = manifest.id;
    uint32_t line = 7;
    for (const Row& row : rows) {
        oakeys::BindingEntry entry;
        entry.action = std::string(row.action);
        entry.line = line;
        entry.column = 3;
        entry.chords.push_back({std::string(row.chord), line, 20});
        manifest.bindings.push_back(std::move(entry));
        ++line;
    }
    return manifest;
}

/// One layout as a Keys folder lists it.
///
/// @param folder the folder's name
/// @param manifest its manifest
/// @return the listed layout
library::Installed listed(std::string_view folder, oakeys::Manifest manifest) {
    library::Installed installed;
    installed.folder = std::filesystem::path("Keys") / std::string(folder);
    installed.manifest = std::move(manifest);
    return installed;
}

/// A Keys folder with two layouts and the player's own changes on each.
///
/// @return the listing
library::Listing keys_folder() {
    library::Listing listing;
    listing.layouts.push_back(listed("grid", manifest_of("grid", {{"order.move", "G"}})));
    listing.layouts.push_back(listed("lefty", manifest_of("lefty", {{"order.move", "L"}})));
    listing.layouts.push_back(
        listed("own-lefty", manifest_of("own-lefty", {{"order.stop", "K"}, {"order.guard", "J"}}))
    );
    listing.layouts.push_back(
        listed("own-oa-default", manifest_of("own-oa-default", {{"order.stop", "P"}}))
    );
    return listing;
}

/// The one chord a layout gives an action.
///
/// @param layout the layout, or null
/// @param action the action id
/// @return the chord's text; empty when the layout does not name the action
std::string chord_of(const keys::Layout* layout, std::string_view action) {
    if (layout == nullptr)
        return {};
    for (const keys::LayoutBinding& binding : layout->bindings) {
        if (binding.action == action && binding.chords.size() == 1)
            return keys::chord_text(binding.chords.front());
    }
    return {};
}

/// The address of an optional layout.
///
/// @param layout the optional
/// @return the layout, or null
const keys::Layout* held(const std::optional<keys::Layout>& layout) {
    return layout ? &*layout : nullptr;
}

/// With nothing asked and nothing stored the built-in layout plays, with the
/// player's own changes on it.
void nothing_stored_is_the_built_in_layout() {
    const keys::LoadedKeys bare = keys::load_key_bindings({});
    OA_CHECK(bare.refusal.empty());
    OA_CHECK(bare.base == keys::Base::oa_default);
    OA_CHECK(!bare.chosen.has_value());
    OA_CHECK(bare.base_id == "oa-default");
    OA_CHECK(bare.own_applies);
    OA_CHECK(!bare.own.has_value());
    OA_CHECK(!bare.own_broken);
    OA_CHECK(bare.log.empty());

    const library::Listing listing = keys_folder();
    keys::LoadInput input;
    input.listing = &listing;
    const keys::LoadedKeys loaded = keys::load_key_bindings(input);
    OA_CHECK(!loaded.chosen.has_value());
    OA_CHECK(chord_of(held(loaded.own), "order.stop") == "P");
    OA_CHECK(loaded.own_manifest.has_value());
    OA_CHECK(loaded.log.empty());
}

/// The command line chooses for one run: its layout plays as written, over
/// whatever is stored, and a layout it names that cannot be used is refused.
void the_command_line_comes_first() {
    const library::Listing listing = keys_folder();
    keys::LoadInput input;
    input.listing = &listing;
    input.preferred = "lefty";

    input.reset = true;
    const keys::LoadedKeys reset = keys::load_key_bindings(input);
    OA_CHECK(reset.refusal.empty());
    OA_CHECK(!reset.chosen.has_value());
    OA_CHECK(reset.base_id == "oa-default");
    OA_CHECK(!reset.own_applies);
    OA_CHECK(!reset.own.has_value());

    input.reset = false;
    input.asked = "grid";
    const keys::LoadedKeys asked = keys::load_key_bindings(input);
    OA_CHECK(asked.refusal.empty());
    OA_CHECK(chord_of(held(asked.chosen), "order.move") == "G");
    OA_CHECK(asked.base_id == "grid");
    OA_CHECK(!asked.own_applies);
    OA_CHECK(!asked.own.has_value());

    input.asked = "oa-default";
    const keys::LoadedKeys built_in = keys::load_key_bindings(input);
    OA_CHECK(built_in.refusal.empty());
    OA_CHECK(!built_in.chosen.has_value());

    input.asked = "no-such-layout";
    const keys::LoadedKeys missing = keys::load_key_bindings(input);
    OA_CHECK(missing.refusal == "--keys: no-such-layout: it is not installed");
    OA_CHECK(missing.log == std::vector<std::string>{missing.refusal});
    OA_CHECK(!missing.chosen.has_value());

    // A file the caller opened is used without being installed.
    const oakeys::Manifest opened = manifest_of("from-a-file", {{"order.move", "F"}});
    input.asked = "some/folder/oakeys.yaml";
    input.opened = &opened;
    const keys::LoadedKeys from_file = keys::load_key_bindings(input);
    OA_CHECK(from_file.refusal.empty());
    OA_CHECK(chord_of(held(from_file.chosen), "order.move") == "F");
    OA_CHECK(from_file.base_id == "from-a-file");
    OA_CHECK(!from_file.own_applies);

    const oakeys::Manifest broken = manifest_of("broken", {{"order.move", "Ctrl+"}});
    input.opened = &broken;
    const keys::LoadedKeys refused = keys::load_key_bindings(input);
    OA_CHECK(refused.refusal == "--keys: some/folder/oakeys.yaml: the layout cannot be read");
    OA_CHECK(refused.log.size() == 2);
    if (refused.log.size() == 2) {
        OA_CHECK(refused.log[0].starts_with("oakeys.yaml:7:20: bindings.order.move[0]: "));
        OA_CHECK(refused.log[1] == refused.refusal);
    }
    OA_CHECK(!refused.chosen.has_value());
}

/// A stored id chooses the layout: the played mod's before the shared one. A
/// stored layout that is gone, or does not read, is logged and the built-in
/// layout plays.
void stored_ids_choose_the_layout() {
    library::Listing listing = keys_folder();
    oakeys::Manifest bare = manifest_of("bare", {{"order.move", "B"}});
    bare.base = oakeys::Base::none;
    listing.layouts.push_back(listed("bare", std::move(bare)));
    listing.layouts.push_back(listed("bad", manifest_of("bad", {{"order.move", "Ctrl+"}})));
    keys::LoadInput input;
    input.listing = &listing;

    input.preferred = "lefty";
    const keys::LoadedKeys shared = keys::load_key_bindings(input);
    OA_CHECK(chord_of(held(shared.chosen), "order.move") == "L");
    OA_CHECK(shared.base_id == "lefty");
    OA_CHECK(shared.own_applies);

    input.preferred_for_mod = "grid";
    const keys::LoadedKeys for_mod = keys::load_key_bindings(input);
    OA_CHECK(chord_of(held(for_mod.chosen), "order.move") == "G");

    input.preferred_for_mod = "same";
    const keys::LoadedKeys same = keys::load_key_bindings(input);
    OA_CHECK(chord_of(held(same.chosen), "order.move") == "L");

    input.preferred_for_mod.clear();
    for (const std::string_view built_in : {"", "oa-default", "same"}) {
        input.preferred = std::string(built_in);
        const keys::LoadedKeys loaded = keys::load_key_bindings(input);
        OA_CHECK(!loaded.chosen.has_value());
        OA_CHECK(loaded.base_id == "oa-default");
        OA_CHECK(loaded.log.empty());
    }

    input.preferred = "bare";
    const keys::LoadedKeys no_base = keys::load_key_bindings(input);
    OA_CHECK(no_base.base == keys::Base::none);
    OA_CHECK(chord_of(held(no_base.chosen), "order.move") == "B");

    input.preferred = "gone";
    const keys::LoadedKeys gone = keys::load_key_bindings(input);
    OA_CHECK(gone.refusal.empty());
    OA_CHECK(!gone.chosen.has_value());
    OA_CHECK(gone.base_id == "oa-default");
    OA_CHECK(
        gone.log == std::vector<std::string>{"layout gone is not installed; using oa-default"}
    );
    // The built-in layout's own changes then apply.
    OA_CHECK(chord_of(held(gone.own), "order.stop") == "P");

    input.preferred = "bad";
    const keys::LoadedKeys bad = keys::load_key_bindings(input);
    OA_CHECK(bad.refusal.empty());
    OA_CHECK(!bad.chosen.has_value());
    OA_CHECK(bad.base_id == "oa-default");
    OA_CHECK(bad.log.size() == 2);
    if (bad.log.size() == 2)
        OA_CHECK(bad.log[1] == "layout bad cannot be read; using oa-default");
}

/// The player's own changes are the listed layout in the folder named for
/// the layout in use, whatever id its manifest states. A folder of that name
/// the listing left out, and own changes that do not parse, are broken.
void own_changes_are_found_by_their_folder() {
    library::Listing listing = keys_folder();
    keys::LoadInput input;
    input.listing = &listing;
    input.preferred = "lefty";
    const keys::LoadedKeys lefty = keys::load_key_bindings(input);
    OA_CHECK(chord_of(held(lefty.own), "order.stop") == "K");
    OA_CHECK(chord_of(held(lefty.own), "order.guard") == "J");
    OA_CHECK(!lefty.own_broken);

    // The folder's name decides, not the id its manifest states.
    listing.layouts[2].manifest.id = "renamed";
    const keys::LoadedKeys renamed = keys::load_key_bindings(input);
    OA_CHECK(chord_of(held(renamed.own), "order.stop") == "K");

    input.preferred = "grid";
    const keys::LoadedKeys none = keys::load_key_bindings(input);
    OA_CHECK(!none.own.has_value());
    OA_CHECK(!none.own_manifest.has_value());
    OA_CHECK(!none.own_broken);

    listing.problems.push_back("own-grid: oakeys.yaml: it cannot be read");
    listing.problems.push_back("own-grid-two: oakeys.yaml: it cannot be read");
    const keys::LoadedKeys left_out = keys::load_key_bindings(input);
    OA_CHECK(left_out.own_broken);
    OA_CHECK(!left_out.own.has_value());
    OA_CHECK(left_out.log == std::vector<std::string>{"own-grid: oakeys.yaml: it cannot be read"});

    listing.layouts.push_back(listed("own-bad", manifest_of("own-bad", {{"order.stop", "Ctrl+"}})));
    listing.layouts.push_back(listed("bad", manifest_of("bad", {{"order.move", "B"}})));
    input.preferred = "bad";
    const keys::LoadedKeys unparsed = keys::load_key_bindings(input);
    OA_CHECK(chord_of(held(unparsed.chosen), "order.move") == "B");
    OA_CHECK(unparsed.own_broken);
    OA_CHECK(unparsed.own_manifest.has_value());
    OA_CHECK(!unparsed.own.has_value());
    OA_CHECK(unparsed.log.size() == 1);
}

/// The actions that latch and those that need a hold are the chosen
/// layout's, replaced by the own changes' where those set them.
void own_helpers_replace_the_layouts() {
    library::Listing listing = keys_folder();
    listing.layouts[1].manifest.helpers.toggle = std::vector<std::string>{"game.status-strip"};
    listing.layouts[1].manifest.helpers.hold_to_confirm = std::vector<std::string>{};
    keys::LoadInput input;
    input.listing = &listing;
    input.preferred = "lefty";
    const keys::LoadedKeys chosen = keys::load_key_bindings(input);
    OA_CHECK(chosen.toggle == std::vector<std::string>{"game.status-strip"});
    OA_CHECK(chosen.hold_to_confirm.has_value() && chosen.hold_to_confirm->empty());

    listing.layouts[2].manifest.helpers.toggle = std::vector<std::string>{"order.queue-modifier"};
    listing.layouts[2].manifest.helpers.hold_to_confirm =
        std::vector<std::string>{"order.self-destruct"};
    const keys::LoadedKeys own = keys::load_key_bindings(input);
    OA_CHECK(own.toggle == std::vector<std::string>{"order.queue-modifier"});
    OA_CHECK(
        own.hold_to_confirm ==
        std::optional<std::vector<std::string>>{std::vector<std::string>{"order.self-destruct"}}
    );

    // One run plays the layout as written: the own helpers stay out.
    input.asked = "lefty";
    const keys::LoadedKeys one_run = keys::load_key_bindings(input);
    OA_CHECK(one_run.toggle == std::vector<std::string>{"game.status-strip"});

    // With no layout chosen nothing latches and every confirmable action holds.
    const keys::LoadedKeys bare = keys::load_key_bindings({});
    OA_CHECK(bare.toggle.empty());
    OA_CHECK(!bare.hold_to_confirm.has_value());
}

/// An id is safe as a folder of Keys when it is one plain segment that is
/// not an own folder's name.
void ids_that_can_name_a_folder() {
    OA_CHECK(keys::safe_layout_id("lefty"));
    OA_CHECK(keys::safe_layout_id("oa-default"));
    OA_CHECK(!keys::safe_layout_id(""));
    OA_CHECK(!keys::safe_layout_id("."));
    OA_CHECK(!keys::safe_layout_id(".."));
    OA_CHECK(!keys::safe_layout_id("own-lefty"));
    OA_CHECK(!keys::safe_layout_id("a/b"));
    OA_CHECK(!keys::safe_layout_id("a\\b"));
    OA_CHECK(!keys::safe_layout_id("c:lefty"));
}

} // namespace

int main() {
    nothing_stored_is_the_built_in_layout();
    the_command_line_comes_first();
    stored_ids_choose_the_layout();
    own_changes_are_found_by_their_folder();
    own_helpers_replace_the_layouts();
    ids_that_can_name_a_folder();
    return oa::test::check_exit_status();
}
