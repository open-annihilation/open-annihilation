// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Applies and undoes USE on a key layout (key_use.hpp).

#include "oa/ui/oa_layer/key_use.hpp"

#include "oa/data/key_library/library.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/oakeys/manifest.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/key_bindings/loader.hpp"
#include "oa/ui/key_editor/text.hpp"
#include "oa/ui/library/text.hpp"

#include <algorithm>
#include <filesystem>
#include <map>
#include <system_error>
#include <utility>

namespace oa::ui::oa_layer {

namespace {

namespace fs = std::filesystem;
namespace key_library = oa::data::key_library;
namespace keys = oa::ui::key_bindings;
namespace kit = oa::ui::kit;
namespace library = oa::ui::library;
namespace settings = oa::ui::engine_settings;
namespace words = oa::ui::key_editor::words;
using oa::data::languages::interface_text;
using Values = std::map<std::string, std::string>;

/// The word a mod's own choice stores to follow the shared one.
constexpr std::string_view follows_shared = "same";

/// Writes one line on the game's keys log.
void log(const KeyEditorHost& host, std::string_view line) {
    if (host.log != nullptr)
        host.log(host.context, line);
}

/// Returns the player's preferences; null when the host keeps none.
Values* preferences_of(const KeyEditorHost& host) {
    return host.engine.preferences != nullptr ? host.engine.preferences(host.engine.context)
                                              : nullptr;
}

/// Returns the settings in effect, or the defaults.
settings::EngineSettings settings_of(const KeyEditorHost& host) {
    const settings::EngineSettings* now = host.engine.settings_in_effect != nullptr
                                              ? host.engine.settings_in_effect(host.engine.context)
                                              : nullptr;
    return now != nullptr ? *now : settings::EngineSettings{};
}

/// Returns the preference a mod's own choice of layout is kept under.
std::string mod_preference(std::string_view mod_id) {
    return std::string(keys::layout_preference) + "." + std::string(mod_id);
}

/// Reads a preference; none when it was not set.
std::optional<std::string> stored(const Values& values, const std::string& name) {
    const auto found = values.find(name);
    return found == values.end() ? std::nullopt : std::optional{found->second};
}

/// Writes a preference, or takes it away.
///
/// @return true when the map changed
bool store(Values& values, const std::string& name, const std::optional<std::string>& value) {
    if (stored(values, name) == value)
        return false;
    if (value)
        values[name] = *value;
    else
        values.erase(name);
    return true;
}

/// Copies the settings a layout's helpers can change, and no other.
void copy_helpers(const settings::EngineSettings& from, settings::EngineSettings& to) {
    to.sticky_modifiers = from.sticky_modifiers;
    to.pointer_keys = from.pointer_keys;
    to.hold_to_confirm = from.hold_to_confirm;
    to.edge_scroll = from.edge_scroll;
    to.order_wheel = from.order_wheel;
}

/// Puts the helper a token names in the settings. A token of the latch and
/// hold lists changes no setting but Hold to confirm.
void turn_on(std::string_view token, settings::EngineSettings& chosen) {
    if (token == "sticky-modifiers")
        chosen.sticky_modifiers = true;
    else if (token == "pointer-keys")
        chosen.pointer_keys = true;
    else if (token == "hold-to-confirm" || token.starts_with("hold-to-confirm:"))
        chosen.hold_to_confirm = true;
    else if (token == "edge-scroll" || token == "edge-scroll:off")
        chosen.edge_scroll = false;
    else if (token == "radial-orders" || token == "radial-orders:hold-right")
        chosen.order_wheel = settings::OrderWheel::hold_right;
    else if (token == "radial-orders:hold-middle")
        chosen.order_wheel = settings::OrderWheel::hold_middle;
}

/// Tells whether two settings hold the same helpers.
bool same_helpers(const settings::EngineSettings& a, const settings::EngineSettings& b) {
    return a.sticky_modifiers == b.sticky_modifiers && a.pointer_keys == b.pointer_keys &&
           a.hold_to_confirm == b.hold_to_confirm && a.edge_scroll == b.edge_scroll &&
           a.order_wheel == b.order_wheel;
}

/// Puts helpers in effect and stores them. Settings under the Library takes
/// them too, so that its Cancel does not put the old ones back.
void change_helpers(const KeyEditorHost& host, const settings::EngineSettings& helpers) {
    if (host.change_settings == nullptr)
        return;
    if (settings::Dialog* open = host.layer != nullptr ? host.layer->settings_dialog() : nullptr) {
        copy_helpers(helpers, open->opened);
        copy_helpers(helpers, open->chosen);
    }
    settings::EngineSettings chosen = settings_of(host);
    copy_helpers(helpers, chosen);
    if (const std::optional<std::string> problem = host.change_settings(host.context, chosen))
        log(host, *problem);
}

/// Copies the own changes of the layout in use onto another that has none.
///
/// @param host the game
/// @param keys_folder the player's Keys folder
/// @param source the layout in use
/// @param target the layout USE names
/// @return true when the target's own folder is new
bool keep_own_changes(
    const KeyEditorHost& host,
    const fs::path& keys_folder,
    const std::string& source,
    const std::string& target
) {
    std::error_code failed;
    if (source == target || !keys::safe_layout_id(target) ||
        fs::exists(keys_folder / key_library::own_folder_name(target), failed) || failed)
        return false;
    const key_library::Listing listing = key_library::list_installed(keys_folder);
    const key_library::Installed* own = key_library::find_own(listing, source);
    if (own == nullptr)
        return false;
    oa::formats::oakeys::Manifest manifest = own->manifest;
    manifest.id = key_library::own_folder_name(target);
    std::string error;
    if (key_library::write_own(keys_folder, target, manifest, error))
        return true;
    log(host, error);
    return false;
}

/// Adds the actions the helpers of one kind name to a list of the run's.
///
/// @param[in,out] ids the actions
/// @param question the question's switches
/// @param prefix what the kind's tokens start with
void choose_actions(
    std::vector<std::string>& ids, const library::KeyUse& question, std::string_view prefix
) {
    for (const library::KeyHelperSwitch& one : question.helpers) {
        if (!one.on || !one.token.starts_with(prefix) || one.token.size() == prefix.size())
            continue;
        std::string id = one.token.substr(prefix.size());
        if (std::ranges::find(ids, id) == ids.end())
            ids.push_back(std::move(id));
    }
}

/// Reads the layouts again, with these latch and hold lists for the run.
void load(
    const KeyEditorHost& host,
    const std::vector<std::string>& toggle,
    const std::optional<std::vector<std::string>>& hold
) {
    if (host.load_keys != nullptr)
        host.load_keys(host.context, toggle, hold);
    else if (host.reload_keys != nullptr)
        host.reload_keys(host.context);
}

} // namespace

KeyUseUndo apply_key_use(
    const KeyEditorHost& host,
    const library::KeyUseResult& used,
    const library::KeyUse& question,
    std::string_view played_mod_id
) {
    KeyUseUndo undo;
    const keys::KeyResolver* resolver =
        host.resolver != nullptr ? host.resolver(host.context) : nullptr;
    Values* values = preferences_of(host);
    if (resolver == nullptr || values == nullptr || host.keys_folder == nullptr)
        return undo;
    const std::string layout_id = library::is_built_in_layout(used.layout)
                                      ? std::string(keys::builtin_layout_id)
                                      : used.layout.key;
    const std::string shared_name(keys::layout_preference);
    const std::string mod_name = mod_preference(played_mod_id);
    undo.applied = true;
    undo.mod_id = std::string(played_mod_id);
    undo.layout_before = stored(*values, shared_name);
    if (!played_mod_id.empty())
        undo.mod_layout_before = stored(*values, mod_name);
    undo.settings_before = settings_of(host);
    undo.toggle_before = resolver->toggle();
    undo.hold_before = resolver->hold_to_confirm();

    // Aside, and a new layout that already has its own file, write nothing.
    // The old own folder stays either way.
    if (used.keep) {
        std::string source = undo.mod_layout_before.value_or("");
        if (source.empty() || source == follows_shared)
            source = undo.layout_before.value_or("");
        if (source.empty() || source == follows_shared)
            source = keys::builtin_layout_id;
        if (keep_own_changes(host, host.keys_folder(host.context), source, layout_id))
            undo.created_own = layout_id;
    }

    // A helper left off leaves its setting as it is.
    settings::EngineSettings helpers = undo.settings_before;
    for (const library::KeyHelperSwitch& one : question.helpers)
        if (one.on)
            turn_on(one.token, helpers);
    if (!same_helpers(helpers, undo.settings_before)) {
        undo.settings_changed = true;
        change_helpers(host, helpers);
    }

    // Every game writes the shared preference and drops this mod's override,
    // which would still win. Only with the mod writes that override alone.
    const bool for_mod = used.for_mod && !played_mod_id.empty();
    bool changed = store(*values, for_mod ? mod_name : shared_name, layout_id);
    if (!for_mod && !played_mod_id.empty())
        changed = store(*values, mod_name, std::nullopt) || changed;
    if (changed && host.save_preferences != nullptr)
        host.save_preferences(host.context, true);

    // A latch left off is not written into a new own folder. The run keeps
    // the lists it had, with the ones left on.
    std::vector<std::string> toggle = undo.toggle_before;
    choose_actions(toggle, question, "toggle:");
    std::optional<std::vector<std::string>> hold = undo.hold_before;
    if (hold)
        choose_actions(*hold, question, "hold-to-confirm:");
    load(host, toggle, hold);
    if (host.show_layout != nullptr)
        host.show_layout(
            host.context, played_mod_id, for_mod ? std::string_view(layout_id) : follows_shared
        );
    return undo;
}

void undo_key_use(const KeyEditorHost& host, const KeyUseUndo& undo) {
    Values* values = preferences_of(host);
    if (!undo.applied || values == nullptr)
        return;
    bool changed = store(*values, std::string(keys::layout_preference), undo.layout_before);
    if (!undo.mod_id.empty())
        changed = store(*values, mod_preference(undo.mod_id), undo.mod_layout_before) || changed;
    if (changed && host.save_preferences != nullptr)
        host.save_preferences(host.context, true);
    if (undo.settings_changed)
        change_helpers(host, undo.settings_before);

    // Only a folder USE made goes; the player's own changes anywhere else stay.
    if (!undo.created_own.empty() && host.keys_folder != nullptr) {
        std::error_code failed;
        fs::remove_all(
            host.keys_folder(host.context) / key_library::own_folder_name(undo.created_own), failed
        );
        if (failed)
            log(host, failed.message());
    }
    load(host, undo.toggle_before, undo.hold_before);
    if (host.show_layout != nullptr)
        host.show_layout(
            host.context,
            undo.mod_id,
            undo.mod_layout_before ? std::string_view(*undo.mod_layout_before) : follows_shared
        );
}

kit::Question key_use_notice(const library::Library& shown, const library::KeyUseResult& used) {
    const library::Entry* named = library::find_entry(shown, used.layout);
    kit::Question told;
    told.title = std::string(interface_text(words::keys));
    kit::Paragraph line;
    line.text = oa::ui::key_editor::fill(
        interface_text(used.for_mod ? words::using_with_mod : words::using_everywhere),
        {{"layout", named != nullptr ? std::string(library::entry_name(*named)) : used.layout.key},
         {"mod", shown.key_use.mod_name}}
    );
    told.paragraphs.push_back(std::move(line));
    told.buttons = {
        {std::string(interface_text(words::ok)), true, "ok"},
        {std::string(interface_text(words::undo)), false, "undo"}
    };
    told.primary_button = 0;
    told.cancel_button = 0;
    return told;
}

} // namespace oa::ui::oa_layer
