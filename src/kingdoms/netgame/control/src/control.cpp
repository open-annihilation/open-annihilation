// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Stall timeout, seat drop, host handover, integrity notices and map transfer
// bindings for a Kingdoms network match.

#include "oa/kingdoms/netgame/control.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/sim/core/seats.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <utility>

namespace oa::kingdoms::netgame::control {
namespace {

using namespace sim::core::seats;
constexpr uint8_t k_absent_seat = OA_KINGDOMS_PLAYER_COUNT;
constexpr uint8_t k_empty_team = 4;
constexpr int32_t k_match_phase_playing = 3;
constexpr int32_t k_network_mission = 3;
constexpr int32_t k_drop_report_event = 3;
constexpr uint8_t k_drop_report_routes = 3;
constexpr uint32_t k_absent_id = static_cast<uint32_t>(OA_KINGDOMS_NET_NO_ID);
constexpr const char* k_message_name = "Message";
constexpr const char* k_static_kind = "Static";
constexpr const char* k_reject_format = "%s will be rejected in %d seconds";
constexpr const char* k_mismatch_text = "has modified his executable.  Game integrity breached.";

template <class Function>
Function need(Function fn, const char* name) {
    if (!fn)
        records::not_implemented(name);
    return fn;
}

/// Formats a localized "%s ... %d" template safely without a runtime printf format string.
void format_reject_line(
    std::span<char> out, const char* tmpl, std::string_view name, int32_t value
) {
    char number[16]{};
    std::snprintf(number, sizeof(number), "%d", static_cast<int>(value));
    std::string result(tmpl ? tmpl : k_reject_format);
    if (const auto s = result.find("%s"); s != std::string::npos)
        result.replace(s, 2, name);
    if (const auto d = result.find("%d"); d != std::string::npos)
        result.replace(d, 2, number);
    oa::base::text::copy_terminated(out, result);
}

/// Returns the bounded player name from a packed seat record.
std::string_view seat_name(const KingdomsPlayer& player) noexcept {
    const auto* end = static_cast<const char*>(std::memchr(player.name, '\0', sizeof(player.name)));
    const std::size_t length =
        end ? static_cast<std::size_t>(end - player.name) : sizeof(player.name);
    return {player.name, length};
}

/// Normalizes a game-relative transfer path and rejects traversal or drive letters.
bool normalize_relative_path(std::string_view raw, std::string& normalized) {
    normalized.clear();
    if (raw.empty())
        return false;
    if (raw.find(':') != std::string_view::npos || raw.starts_with('/') || raw.starts_with('\\'))
        return false;
    std::string candidate(raw);
    std::replace(candidate.begin(), candidate.end(), '\\', '/');
    std::size_t pos = 0;
    while (pos < candidate.size()) {
        const auto slash = candidate.find('/', pos);
        const auto end = slash == std::string::npos ? candidate.size() : slash;
        const std::string_view part(candidate.data() + pos, end - pos);
        if (part == "..")
            return false;
        if (!part.empty() && part != ".") {
            if (!normalized.empty())
                normalized.push_back('/');
            normalized.append(part);
        }
        pos = slash == std::string::npos ? candidate.size() : slash + 1;
    }
    return !normalized.empty();
}

/// Reads an entire loose file if it fits within `max_bytes`.
bool read_bounded_file(
    const std::filesystem::path& path, uint32_t max_bytes, std::vector<uint8_t>& out
) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec))
        return false;
    const auto length = std::filesystem::file_size(path, ec);
    if (ec || length > max_bytes)
        return false;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    out.resize(static_cast<std::size_t>(length));
    if (!in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(length))) {
        out.clear();
        return false;
    }
    return true;
}

} // namespace

void net_drop_stalled_player(
    ui::frontend::RejectPlayer& dialog,
    const KingdomsMatchSettings& settings,
    const StallDropHooks& hooks
) {
    const uint32_t selected = dialog.selected;
    KingdomsPlayer* player = need(hooks.find_player, "net_find_player")(hooks.context, selected);
    if (!player)
        return;
    const uint32_t occupied = player->occupied;
    const uint8_t status = player->status;
    if (occupied == 0 || status != status_remote)
        return;

    const int32_t timeout = settings.multi_timeout_secs;
    const uint32_t now = need(hooks.scaled_clock, "video_scale_display_clock")(hooks.context);
    const uint32_t sample = player->clock_sample;
    const int32_t elapsed = static_cast<int32_t>(now - sample);
    const int32_t remaining = static_cast<int32_t>(
        static_cast<uint32_t>(timeout) - static_cast<uint32_t>(elapsed / stall_clock_divisor) +
        static_cast<uint32_t>(stall_grace_seconds)
    );

    KingdomsWindow* widget = need(hooks.find_child, "find_named_child")(
        hooks.context, dialog, k_message_name, k_static_kind
    );
    const char* fmt = need(hooks.lookup_text, "lookup_text")(hooks.context, k_reject_format);
    const std::string_view name = seat_name(*player);
    char line[200]{};
    format_reject_line(line, fmt, name, remaining);
    need(hooks.set_caption, "set_caption")(hooks.context, widget, line, 0);

    if (remaining < 1) {
        const uint32_t target = dialog.selected;
        need(hooks.send_reject, "net_send_reject")(hooks.context, target, stall_reject_reason);
        dialog.window.close = 1;
    }
}

void net_drop_player(
    KingdomsGame& game,
    std::span<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info,
    uint32_t id,
    const DropPlayerHooks& hooks
) {
    KingdomsPlayer* player = need(hooks.find_player, "net_find_player")(hooks.context, id);
    if (!player)
        return;
    const uint32_t occupied = player->occupied;
    const uint8_t status = player->status;
    const uint8_t index = player->index;
    if (occupied == 0 ||
        (status != status_local && status != status_computer && status != status_remote) ||
        index >= k_absent_seat)
        return;

    const std::size_t seat_index = static_cast<std::size_t>(index);
    const uint8_t was_host = info[seat_index].host;

    need(hooks.reset_alliances, "sim_reset_seat_alliances")(hooks.context, 0);
    need(hooks.clear_team, "clear_team")(hooks.context, game.players[seat_index], k_empty_team);
    const uint8_t slot = need(hooks.find_slot, "net_find_player_slot")(hooks.context, id);
    need(hooks.destroy_units, "sim_destroy_player_units")(hooks.context, slot);

    const int32_t phase = game.match_phase;
    if (phase == k_match_phase_playing) {
        const uint32_t still_occupied = player->occupied;
        const uint8_t current_status = player->status;
        if (still_occupied == 0 ||
            (current_status != status_local && current_status != status_computer)) {
            need(hooks.set_status, "set_status")(hooks.context, *player, 0);
            player->occupied = 0;
            player->directplay_id = k_absent_id;
            player->group = 0;
        }
    } else {
        const uint32_t still_occupied = player->occupied;
        const uint8_t current_status = player->status;
        if (still_occupied != 0 &&
            (current_status == status_local || current_status == status_computer)) {
            const uint32_t player_id = player->directplay_id;
            need(hooks.remove_player, "net_remove_player")(hooks.context, player_id);
        }
        need(hooks.set_status, "set_status")(hooks.context, *player, 0);
        player->occupied = 0;
        player->directplay_id = k_absent_id;
        player->group = 0;
        need(hooks.release_colour, "net_release_player_colour")(hooks.context, *player);
    }

    const uint16_t count = game.player_count;
    game.player_count = static_cast<uint16_t>(count - 1u);
    std::memset(player->allied, 0, sizeof(player->allied));

    if (need(hooks.mission_kind, "sim_mission_first_dword")(hooks.context) == k_network_mission)
        need(hooks.submit_report, "net_submit_match_report")(
            hooks.context, k_drop_report_event, k_drop_report_routes
        );

    if (was_host != 0) {
        info[seat_index].host = 0;
        if (game.match_phase == k_match_phase_playing)
            need(hooks.designate_host, "sim_designate_highest_slot")(hooks.context);
    }

    need(hooks.finish_reset, "finish_reset")(hooks.context);
}

std::string_view format_session_notice(
    const KingdomsPlayer& player, bool mismatch, std::span<char> buffer
) noexcept {
    if (buffer.empty())
        return {};
    const std::string_view name = seat_name(player);
    if (mismatch)
        std::snprintf(
            buffer.data(),
            buffer.size(),
            "%.*s %s",
            static_cast<int>(name.size()),
            name.data(),
            k_mismatch_text
        );
    else
        std::snprintf(
            buffer.data(),
            buffer.size(),
            "Player %.*s has disconnected",
            static_cast<int>(name.size()),
            name.data()
        );
    return std::string_view(buffer.data());
}

void poll_stall_timeout(
    StallMonitor& monitor,
    const KingdomsMatchSettings& settings,
    records::Session& session,
    uint32_t scaled_clock,
    const StallUiHooks& ui
) {
    struct Context {
        records::Session* session{};
        const StallUiHooks* ui{};
        uint32_t clock{};
    } ctx{&session, &ui, scaled_clock};

    const ui::frontend::RejectTimeoutHooks clock_hooks{
        .context = &ctx,
        .scaled_clock = [](void* raw) { return static_cast<Context*>(raw)->clock; },
    };
    const ui::frontend::RejectPlayerHooks player_hooks{
        .context = &ctx,
        .text_lock = [](void* raw) -> void* { return raw; },
        .text_acquire = [](void*, void*) {},
        .text_release = [](void*, void*) {},
        .find_window = [](void* raw, const char*, const char*) -> KingdomsWindow* {
            const auto& hooks = *static_cast<Context*>(raw)->ui;
            auto* dialog = need(hooks.find_dialog, "find_reject_dialog")(hooks.context);
            return dialog ? &dialog->window : nullptr;
        },
        .player_slot =
            [](void* raw, int32_t id) {
                return records::net_find_player_slot(
                    *static_cast<Context*>(raw)->session, static_cast<uint32_t>(id)
                );
            },
        .open_dialogue =
            [](void* raw, ui::frontend::RejectDialogue* storage, int32_t id) {
                const auto& hooks = *static_cast<Context*>(raw)->ui;
                auto* dialog = need(hooks.open_dialog, "open_reject_dialog")(
                    hooks.context, static_cast<uint32_t>(id)
                );
                if (dialog && storage)
                    std::memcpy(storage->bytes, dialog, sizeof(*dialog));
            },
    };

    ui::frontend::ui_open_reject_on_timeout(
        settings, session.game, monitor.reject_clock, clock_hooks, player_hooks, monitor.state
    );

    auto* dialog = need(ui.find_dialog, "find_reject_dialog")(ui.context);
    if (!dialog)
        return;
    if (dialog->window.close != 0) {
        need(ui.close_dialog, "close_reject_dialog")(ui.context, *dialog);
        return;
    }

    const StallDropHooks drop_hooks{
        .context = &ctx,
        .find_player = [](void* raw, uint32_t id) -> KingdomsPlayer* {
            auto& s = *static_cast<Context*>(raw)->session;
            const auto slot = records::net_find_player_slot(s, id);
            return slot != OA_KINGDOMS_PLAYER_COUNT ? &s.game.players[slot] : nullptr;
        },
        .scaled_clock = [](void* raw) { return static_cast<Context*>(raw)->clock; },
        .find_child = [](void* raw,
                         ui::frontend::RejectPlayer& dlg,
                         const char* name,
                         const char* kind) -> KingdomsWindow* {
            const auto& hooks = *static_cast<Context*>(raw)->ui;
            return need(hooks.find_child, "find_named_child")(hooks.context, dlg, name, kind);
        },
        .lookup_text = [](void* raw, const char* key) -> const char* {
            const auto& hooks = *static_cast<Context*>(raw)->ui;
            return need(hooks.lookup_text, "lookup_text")(hooks.context, key);
        },
        .set_caption =
            [](void* raw, KingdomsWindow* widget, const char* text, int32_t style) {
                const auto& hooks = *static_cast<Context*>(raw)->ui;
                need(hooks.set_caption, "set_caption")(hooks.context, widget, text, style);
            },
        .send_reject =
            [](void* raw, uint32_t id, uint8_t reason) {
                (void)records::net_send_reject(*static_cast<Context*>(raw)->session, id, reason);
            },
    };

    net_drop_stalled_player(*dialog, settings, drop_hooks);
    if (dialog->window.close != 0)
        need(ui.close_dialog, "close_reject_dialog")(ui.context, *dialog);
}

const MapTransferStore::Slot* MapTransferStore::find_slot(oa_ref32 slot, Mode mode) const noexcept {
    if (slot == 0 || slot > slots_.size())
        return nullptr;
    const auto& entry = slots_[slot - 1];
    return entry.mode == mode ? &entry : nullptr;
}

oa_ref32 MapTransferStore::claim_slot(Slot slot) {
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i].mode == Mode::free) {
            slots_[i] = std::move(slot);
            return static_cast<oa_ref32>(i + 1);
        }
    }
    slots_.push_back(std::move(slot));
    return static_cast<oa_ref32>(slots_.size());
}

void MapTransferStore::configure(
    const oa::AssetStore* assets, std::filesystem::path root, uint32_t max_bytes
) {
    assets_ = assets;
    root_ = std::move(root);
    max_bytes_ = max_bytes;
    offered_.clear();
    slots_.clear();
}

void MapTransferStore::offer(std::string_view path) {
    if (!normalize_relative_path(path, offered_))
        offered_.clear();
}

oa_ref32 MapTransferStore::open_read(const char* name) {
    std::string normalized;
    if (!name || !normalize_relative_path(name, normalized) ||
        !oa::base::text::iequals(normalized, offered_))
        return 0;

    std::vector<uint8_t> loaded;
    bool found = false;
    if (!root_.empty())
        found =
            read_bounded_file(root_ / oa::platform::path_from_utf8(normalized), max_bytes_, loaded);
    // A map package is a loose file, which an installation with a signature key hides.
    if (!found && assets_) {
        if (auto entry = assets_->read_if_present(normalized, oa::LoosePolicy::prefer_loose);
            entry && entry->bytes.size() <= max_bytes_) {
            loaded = std::move(entry->bytes);
            found = true;
        }
    }
    if (!found)
        return 0;

    return claim_slot(Slot{Mode::read, {}, std::move(loaded)});
}

uint32_t MapTransferStore::size(oa_ref32 slot) const noexcept {
    const auto* entry = find_slot(slot, Mode::read);
    return entry ? static_cast<uint32_t>(entry->data.size()) : 0u;
}

uint32_t MapTransferStore::read(oa_ref32 slot, std::span<uint8_t> destination) const noexcept {
    const auto* entry = find_slot(slot, Mode::read);
    if (!entry)
        return 0;
    const std::size_t count = std::min(destination.size(), entry->data.size());
    std::copy_n(entry->data.data(), count, destination.data());
    return static_cast<uint32_t>(count);
}

void MapTransferStore::create_directories(const char* path) const {
    if (root_.empty() || !path)
        return;
    std::string normalized;
    if (!normalize_relative_path(path, normalized))
        return;
    std::error_code ec;
    std::filesystem::create_directories(root_ / oa::platform::path_from_utf8(normalized), ec);
}

oa_ref32 MapTransferStore::open_write(const char* name) {
    if (root_.empty() || !name)
        return 0;
    std::string normalized;
    if (!normalize_relative_path(name, normalized))
        return 0;
    return claim_slot(Slot{Mode::write, root_ / oa::platform::path_from_utf8(normalized), {}});
}

void MapTransferStore::write(oa_ref32 slot, std::span<const uint8_t> bytes) {
    const auto* entry = find_slot(slot, Mode::write);
    if (!entry || bytes.size() > max_bytes_)
        return;
    (void)oa::write_loose_file(entry->target, bytes);
}

void MapTransferStore::close(oa_ref32 slot) noexcept {
    if (slot == 0 || slot > slots_.size())
        return;
    slots_[slot - 1] = {};
}

void bind_map_transfer(
    records::TransferSession& transfer,
    MapTransferStore& store,
    const oa::AssetStore* assets,
    std::filesystem::path download_root
) {
    store.configure(assets, std::move(download_root));
    transfer.max_file_bytes = max_transfer_file_bytes;
    transfer.files = records::TransferHooks{
        .context = &store,
        .open = [](
                    void* raw, const char* name
                ) { return static_cast<MapTransferStore*>(raw)->open_read(name); },
        .size = [](void* raw,
                   oa_ref32 slot) { return static_cast<const MapTransferStore*>(raw)->size(slot); },
        .read = [](
                    void* raw, oa_ref32 slot, std::span<uint8_t> dst
                ) { return static_cast<const MapTransferStore*>(raw)->read(slot, dst); },
        .directories = [](
                           void* raw, const char* dir
                       ) { static_cast<const MapTransferStore*>(raw)->create_directories(dir); },
        .create = [](
                      void* raw, const char* name
                  ) { return static_cast<MapTransferStore*>(raw)->open_write(name); },
        .write = [](
                     void* raw, oa_ref32 slot, std::span<const uint8_t> bytes
                 ) { static_cast<MapTransferStore*>(raw)->write(slot, bytes); },
        .close = [](void* raw, oa_ref32 slot) { static_cast<MapTransferStore*>(raw)->close(slot); },
    };
}

} // namespace oa::kingdoms::netgame::control
