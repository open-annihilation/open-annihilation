// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms hosts the shared map browser over the room's own map index.
// The grid, the filters and the cards are the shared screen. This file
// fills the cards, returns a choice to the room, and queues a pack the
// catalogues offer.

#include "runtime_map_browser.hpp"

#include "runtime_brain_lab.hpp"
#include "runtime_calls.hpp"
#include "runtime_map_picture.hpp"

#include "oa/app/content/map_packs.hpp"
#include "oa/app/package_install/oamap.hpp"
#include "oa/data/catalogue/catalogue.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/url.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/map_browser/screen.hpp"
#include "oa/ui/map_previews/map_previews.hpp"

#include <algorithm>
#include <cstring>
#include <map>
#include <exception>
#include <filesystem>
#include <fstream>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {

namespace mb = oa::ui::map_browser;
namespace previews = oa::ui::map_previews;
namespace packs = oa::app;
namespace content = oa::app::content;
namespace fs = std::filesystem;
namespace setup = runtime_calls::setup;
using runtime_calls::iron_plague_installed;
using runtime_calls::list_room_maps;
using runtime_calls::packages_folder;
using runtime_calls::refresh_room_maps;

constexpr int32_t kPreviewSide = 128;
constexpr int32_t kDecodesAFrame = 4;

/// Why a card that needs an expansion stays grey, in the player's language.
std::string unfit_words(const packs::MapListVerdict& verdict) {
    using oa::data::languages::interface_text;
    if (verdict.block == packs::MapListBlock::needs_expansion) {
        // The two sentences the interface lists, joined with a space.
        std::string sentence = oa::app::fill_map_message(
            std::string(interface_text("Needs {name}, which is off.")),
            {{"name", interface_text(verdict.name)}}
        );
        sentence.push_back(' ');
        sentence.append(interface_text("Turn it on in the Library."));
        return sentence;
    }
    return packs::map_list_explanation(verdict, oa::platform::kingdoms().name);
}

/// The same expansion check the room's pack list uses, without opening a map.
packs::MapListVerdict pack_verdict(const packs::PackMap& map, bool expansion) {
    const auto& game = oa::platform::kingdoms();
    std::vector<std::string> enabled;
    if (expansion)
        enabled.emplace_back(game.expansions.front().id);
    return packs::map_list_verdict(
        map.supported_games,
        map.required_expansions,
        game.id,
        enabled,
        {},
        packs::ListedFit::unlisted,
        {},
        {}
    );
}

/// One catalogue map the browser can download.
struct Offered {
    std::string card{};     ///< the map's name, `stem@pack-id`
    std::string registry{}; ///< the registry id
    std::string key{};      ///< the package id
};

/// The picture grid over a Kingdoms room.
class MapBrowserScreen final : public oa::ui::oa_layer::LayerScreen {
  public:

    MapBrowserScreen(Runtime& runtime, oa::ui::oa_layer::OaLayer& layer, MapBrowserOffers offers)
        : runtime_(runtime), layer_(layer), offers_(offers), pictures_(offers.pictures),
          previews_(256, kPreviewSide), for_lab_(runtime_calls::brain_lab_setup_open(runtime)) {
        model_.opener = for_lab_           ? mb::Browser::Opener::brain_lab
                        : runtime_.in_room ? mb::Browser::Opener::battle_room
                                           : mb::Browser::Opener::skirmish;
        rebuild();
        picture_host_.context = this;
        picture_host_.read_map = read_terrain;
        picture_host_.read_file = read_pack_file;
        picture_host_.online_bytes = read_online;
        picture_hooks_.context = this;
        picture_hooks_.ask = ask_picture;
        picture_hooks_.failed = picture_failed;
    }

    [[nodiscard]] std::string_view name() const override { return mb::screen_name; }

    [[nodiscard]] oa::ui::oa_layer::LayerPlacement
    placement(const oa::ui::oa_layer::LayerView& placed_on) const override {
        if (placed_on.match || !room_open())
            return {};
        const oa::ui::kit::Point size = mb::window_size(placed_on.frame);
        return oa::ui::oa_layer::centred_placement(placed_on, size.x, size.y);
    }

    [[nodiscard]] bool modal() const override { return true; }

    [[nodiscard]] bool backdrop() const override { return true; }

    void lay_out(const oa::ui::oa_layer::LayerView& placed_on) override {
        frame_ = placed_on.frame;
        laid_out_ = true;
        relayout();
    }

    void draw(const oa::ui::kit::Canvas& canvas) const override {
        mb::draw_browser(canvas, list_, mb::window_size(frame_));
    }

    oa::ui::oa_layer::LayerAnswer pointer(
        oa::app::ScreenInputKind kind, uint8_t button, oa::ui::kit::Point at, int32_t finger_reach
    ) override {
        mb::PointerKind moved = mb::PointerKind::move;
        if (kind == oa::app::ScreenInputKind::pointer_down)
            moved = mb::PointerKind::down;
        else if (kind == oa::app::ScreenInputKind::pointer_up)
            moved = mb::PointerKind::up;
        else if (kind != oa::app::ScreenInputKind::pointer_move)
            return oa::ui::oa_layer::LayerAnswer::none;
        return act(mb::browser_pointer(model_, state_, list_, moved, button, at, finger_reach));
    }

    oa::ui::oa_layer::LayerAnswer key(oa::ui::kit::Key pressed, uint32_t) override {
        return act(mb::browser_key(model_, state_, list_, pressed));
    }

    oa::ui::oa_layer::LayerAnswer pad_action(oa::ui::pad_controls::Action action) override {
        if (action != oa::ui::pad_controls::Action::library_search)
            return oa::ui::oa_layer::LayerAnswer::pass;
        return act(mb::browser_find(state_, list_));
    }

    oa::ui::oa_layer::LayerAnswer pad_stick(float notches) override {
        return act(mb::browser_wheel(model_, state_, list_, notches));
    }

    oa::ui::oa_layer::LayerAnswer wheel(oa::ui::kit::Point, float notches) override {
        return act(mb::browser_wheel(model_, state_, list_, notches));
    }

    oa::ui::oa_layer::LayerAnswer text(std::string_view utf8) override {
        return act(mb::browser_text(model_, state_, list_, utf8));
    }

    [[nodiscard]] std::optional<oa::ui::kit::Rect> text_field() const override {
        return mb::focused_field(state_, list_);
    }

    [[nodiscard]] oa::ui::kit::DisplayList display_list() const override { return list_; }

    [[nodiscard]] oa::ui::kit::Interaction interaction() const override {
        return state_.interaction;
    }

    oa::ui::oa_layer::LayerAnswer tick() override {
        if (!room_open() || close_after_)
            return oa::ui::oa_layer::LayerAnswer::close;
        const bool moved = follow_download();
        if (close_after_)
            return oa::ui::oa_layer::LayerAnswer::close;
        own_asked_.clear();
        previews_.new_frame();
        const std::size_t before = pictures_shown();
        relayout();
        pump_own_maps();
        previews_.pump(picture_host_, kDecodesAFrame);
        relayout();
        if (moved || pictures_shown() != before)
            ++revision_;
        return moved || pictures_shown() != before ? oa::ui::oa_layer::LayerAnswer::redraw
                                                   : oa::ui::oa_layer::LayerAnswer::none;
    }

    [[nodiscard]] uint64_t revision() const override { return revision_; }

    void close(bool) override {}

  private:

    /// The room or its map list is still the one this browser was opened on.
    [[nodiscard]] bool room_open() const {
        if (runtime_.match || runtime_.showing_battle || runtime_.war_room_launch_active)
            return false;
        if (for_lab_)
            return runtime_calls::brain_lab_setup_open(runtime_);
        if (runtime_.lan && runtime_.lan->stage() >= LanStage::starting)
            return false;
        if (runtime_.skirmish && runtime_.in_setup) {
            const auto page = runtime_.skirmish->page();
            if (page == setup::Page::room || page == setup::Page::choose_map ||
                page == setup::Page::view_map)
                return true;
        }
        return runtime_.in_room && runtime_.lan && runtime_.lan->stage() < LanStage::starting;
    }

    /// The map the room already has, so the grid opens on it.
    [[nodiscard]] std::string current_map() const {
        if (for_lab_)
            return runtime_calls::brain_lab_map(runtime_);
        if (runtime_.in_room && runtime_.lan)
            return std::string(runtime_.lan->host_info().map_name);
        if (runtime_.setup_battle)
            return runtime_.setup_battle->map;
        return {};
    }

    void rebuild() {
        preview_files_.clear();
        offered_.clear();
        picture_registry_.clear();
        std::vector<mb::MapCard> game_cards;
        std::vector<mb::MapCard> installed;
        std::vector<mb::MapCard> online;
        try {
            game_cards = base_cards();
            installed = pack_cards();
            online = catalogue_cards();
        } catch (const std::exception& error) {
            model_.error = error.what();
        }
        model_.cards =
            mb::merge_cards(std::move(game_cards), {}, std::move(installed), std::move(online));
        mb::apply_filters(model_);
        select_named(current_map());
        reveal_ = true;
    }

    void select_named(std::string_view map_name) {
        model_.selected.reset();
        if (map_name.empty())
            return;
        for (const std::size_t index : model_.shown) {
            if (index < model_.cards.size() && model_.cards[index].name == map_name) {
                model_.selected = index;
                reveal_ = true;
                return;
            }
        }
    }

    [[nodiscard]] std::vector<mb::MapCard> base_cards() const {
        std::vector<mb::MapCard> cards;
        if (!runtime_.store)
            return cards;
        const auto names = setup::map_names(
            *runtime_.store, !runtime_.in_room, runtime_.played_side(), runtime_.user_folder, {}
        );
        cards.reserve(names.size());
        for (const auto& name : names) {
            if (name.empty())
                continue;
            mb::MapCard card;
            card.name = name;
            card.title = name;
            card.source_name = std::string(oa::platform::kingdoms().name);
            card.preview_key = name;
            card.origin = mb::MapCard::Origin::game;
            card.base_fit = mb::MapCard::Fit::fits;
            const MapFileFacts facts = map_file_facts(*runtime_.store, name, runtime_.user_folder);
            card.size = facts.size;
            const mb::BaseMapPlayers players = mb::base_map_players(facts.numplayers, facts.starts);
            if (players.players > 0) {
                card.players = players.players;
                card.player_counts = players.counts;
            }
            cards.push_back(std::move(card));
        }
        return cards;
    }

    [[nodiscard]] std::vector<mb::MapCard> pack_cards() {
        std::vector<mb::MapCard> cards;
        const auto packages = packages_folder(runtime_);
        if (packages.empty())
            return cards;
        const bool expansion = iron_plague_installed(runtime_);
        const packs::MapPacks installed(
            packages / std::string(oa::app::package_install::oamap::maps_folder_name)
        );
        for (const auto& map : installed.maps()) {
            const auto verdict = pack_verdict(map, expansion);
            if (verdict.block != packs::MapListBlock::ask_files &&
                verdict.block != packs::MapListBlock::needs_expansion)
                continue;
            mb::MapCard card;
            card.name = map.name;
            card.title = map.title.empty() ? map.stem : map.title;
            card.pack_name = map.pack_name;
            card.pack_version = map.pack_version;
            card.registry_name = map.registry;
            card.size = map.size;
            card.players = map.players;
            if (map.players > 0)
                card.player_counts.push_back(map.players);
            card.origin = mb::MapCard::Origin::installed;
            if (!map.preview.empty()) {
                card.preview_key = oa::platform::path_to_utf8(map.preview);
                preview_files_.push_back({card.name, map.preview});
            }
            if (verdict.block == packs::MapListBlock::needs_expansion) {
                card.base_fit = mb::MapCard::Fit::does_not_fit;
                card.fit_reason = unfit_words(verdict);
            } else {
                card.base_fit = mb::MapCard::Fit::fits;
            }
            cards.push_back(std::move(card));
        }
        return cards;
    }

    [[nodiscard]] std::vector<mb::MapCard> catalogue_cards() {
        std::vector<mb::MapCard> cards;
        if (offers_.running == nullptr || offers_.snapshot == nullptr ||
            !offers_.running(offers_.context))
            return cards;
        const auto snapshot = offers_.snapshot(offers_.context);
        if (!snapshot)
            return cards;
        const auto& game = oa::platform::kingdoms();
        std::vector<std::string> enabled;
        if (iron_plague_installed(runtime_))
            enabled.emplace_back(game.expansions.front().id);
        for (const auto& entry : snapshot->entries) {
            const auto* package = entry.package;
            if (package == nullptr || package->kind != oa::data::catalogue::Kind::oamap)
                continue;
            if (!content::package_listed_for(*package, game.id))
                continue;
            for (const auto& map : package->maps) {
                const auto verdict = packs::catalogue_map_verdict(
                    package->supported_games,
                    package->required_expansions,
                    map.compatible,
                    game.id,
                    enabled,
                    {},
                    false
                );
                if (verdict.block == packs::MapListBlock::other_game)
                    continue;
                mb::MapCard card;
                card.name = map.map;
                card.title = map.name.empty() ? map.stem : map.name;
                card.pack_name = package->name;
                card.pack_version = package->version;
                card.registry_name = entry.registry;
                if (map.width > 0 && map.height > 0)
                    card.size = std::to_string(map.width) + "x" + std::to_string(map.height);
                card.players = map.players;
                if (map.players > 0)
                    card.player_counts.push_back(map.players);
                card.download_bytes = package->size;
                card.origin = mb::MapCard::Origin::online;
                const content::RegistryView* registry = nullptr;
                for (const content::RegistryView& candidate : snapshot->registries)
                    if (candidate.registry.descriptor.id == entry.registry)
                        registry = &candidate;
                if (!map.preview.empty() && registry != nullptr && registry->served_from)
                    if (const std::optional<oa::formats::url::Url> resolved =
                            oa::formats::url::resolve_reference(
                                *registry->served_from, map.preview
                            ))
                        if (const std::string address = oa::formats::url::url_text(*resolved);
                            content::picture_digest(address)) {
                            card.preview_key = address;
                            picture_registry_[address] = entry.registry;
                        }
                if (verdict.block == packs::MapListBlock::needs_expansion ||
                    verdict.block == packs::MapListBlock::unfit) {
                    card.base_fit = mb::MapCard::Fit::does_not_fit;
                    card.fit_reason = unfit_words(verdict);
                } else if (verdict.block == packs::MapListBlock::ask_files) {
                    card.base_fit = mb::MapCard::Fit::unknown;
                } else {
                    card.base_fit = mb::MapCard::Fit::fits;
                }
                offered_.push_back({card.name, entry.registry, package->id});
                cards.push_back(std::move(card));
            }
        }
        return cards;
    }

    void relayout() {
        if (!laid_out_)
            return;
        const oa::ui::kit::Fonts* fonts = layer_.screen_fonts();
        if (fonts == nullptr)
            return;
        list_ = mb::browser_layout(model_, state_, frame_, *fonts, picture_hooks_);
        if (!reveal_)
            return;
        reveal_ = false;
        if (mb::reveal_selected(model_, state_, list_).redraw)
            list_ = mb::browser_layout(model_, state_, frame_, *fonts, picture_hooks_);
    }

    [[nodiscard]] std::size_t pictures_shown() const {
        std::size_t count = 0;
        if (!laid_out_ || layer_.screen_fonts() == nullptr)
            return count;
        const auto shown = mb::cards_in_view(model_, state_, frame_, *layer_.screen_fonts());
        for (const std::size_t index : shown) {
            if (index >= model_.cards.size())
                continue;
            if (ask_picture(const_cast<MapBrowserScreen*>(this), model_.cards[index]))
                ++count;
        }
        return count;
    }

    oa::ui::oa_layer::LayerAnswer act(mb::ScreenResult result) {
        if (result.action == mb::BrowserAction::cancel)
            return oa::ui::oa_layer::LayerAnswer::close;
        if (result.action == mb::BrowserAction::choose) {
            if (choose_selected())
                return oa::ui::oa_layer::LayerAnswer::close;
            result.redraw = true;
        }
        if (!result.redraw)
            return oa::ui::oa_layer::LayerAnswer::none;
        ++revision_;
        relayout();
        return oa::ui::oa_layer::LayerAnswer::redraw;
    }

    /// Selects the card in the room, or starts its download. Closes on a selection.
    bool choose_selected() {
        const mb::PrimaryAction action = mb::primary_action(model_);
        if (!action.enabled || !model_.selected || *model_.selected >= model_.cards.size())
            return false;
        const mb::MapCard& card = model_.cards[*model_.selected];
        if (card.origin == mb::MapCard::Origin::online)
            return queue_pack(card);
        return give_to_room(card.name);
    }

    bool queue_pack(const mb::MapCard& card) {
        const auto offered = std::ranges::find_if(offered_, [&](const Offered& item) {
            return item.card == card.name;
        });
        if (offered == offered_.end() || offers_.queue == nullptr || offers_.running == nullptr ||
            !offers_.running(offers_.context)) {
            model_.error = "The catalogues are not open, so this pack cannot be downloaded.";
            return false;
        }
        std::string why;
        if (!offers_.queue(offers_.context, offered->registry, offered->key, &why)) {
            model_.error = why.empty() ? "The pack could not be queued." : why;
            return false;
        }
        model_.downloading = card.name;
        model_.progress = 0;
        model_.error.clear();
        queued_key_ = offered->key;
        return false;
    }

    /// Puts an installed map on the room. A guest does not change the host's map.
    bool give_to_room(const std::string& map_name) {
        if (for_lab_) {
            runtime_calls::choose_brain_lab_map(runtime_, map_name);
            return true;
        }
        if (runtime_.in_room && runtime_.lan) {
            if (!runtime_.lan->may_choose_map()) {
                model_.error = "Only the host can select the map before play.";
                return false;
            }
            if (!list_room_maps(runtime_) ||
                std::ranges::find(runtime_.room_maps, map_name) == runtime_.room_maps.end()) {
                model_.error = "The selected map is not available in this room.";
                return false;
            }
            runtime_.lan->set_maps(runtime_.room_maps);
            model_.error = runtime_.lan->choose_map(map_name);
            return model_.error.empty();
        }
        if (!runtime_.skirmish || !runtime_.setup_battle || !runtime_.store)
            return false;
        const auto packages = packages_folder(runtime_);
        const bool expansion = iron_plague_installed(runtime_);
        // The room keeps this callback after the browser closes, so it names
        // the runtime, not the screen.
        Runtime& runtime = runtime_;
        runtime.skirmish->set_pack_maps(
            pack_maps(packages, expansion), [&runtime, packages, expansion](std::string_view name) {
                return select_pack_map(*runtime.store, packages, name, expansion);
            }
        );
        if (!runtime_.skirmish->open(setup::Page::room, map_name) ||
            runtime_.setup_battle->map != map_name) {
            model_.error = "That map is not in this room.";
            return false;
        }
        if (runtime_.frame)
            refresh_room_maps(runtime_);
        return true;
    }

    /// Follows a queued pack. A finished one is selected as an installed map.
    bool follow_download() {
        if (!model_.downloading || offers_.downloads == nullptr)
            return false;
        const auto views = offers_.downloads(offers_.context);
        const content::DownloadView* mine = nullptr;
        for (const auto& view : views) {
            if (view.target.key == queued_key_)
                mine = &view;
        }
        if (mine == nullptr)
            return false;
        if (mine->target.size > 0) {
            model_.progress = std::min(
                1.F, static_cast<float>(mine->done) / static_cast<float>(mine->target.size)
            );
        }
        if (mine->state == content::DownloadState::failed ||
            mine->state == content::DownloadState::cancelled) {
            model_.error = content::failure_message(*mine, oa::data::languages::interface_text);
            model_.downloading.reset();
            return true;
        }
        if (mine->state != content::DownloadState::done)
            return true;
        const std::string chosen = *model_.downloading;
        model_.downloading.reset();
        model_.progress = 1;
        offered_.clear();
        preview_files_.clear();
        rebuild();
        select_named(chosen);
        if (model_.selected && give_to_room(chosen)) {
            close_after_ = true;
            return true;
        }
        model_.error = "The pack installed, and its map is not in this room yet.";
        return true;
    }

    /// A game map's overview, fitted into the card. Empty when it has none.
    static previews::Thumbnail fitted(const oa::ui::library::MapPicture& picture) {
        previews::Thumbnail out;
        if (picture.width == 0 || picture.height == 0 || picture.rgba.empty())
            return out;
        const uint32_t longest = std::max(picture.width, picture.height);
        const uint32_t side = static_cast<uint32_t>(kPreviewSide);
        out.width = static_cast<int32_t>(std::max(1U, picture.width * side / longest));
        out.height = static_cast<int32_t>(std::max(1U, picture.height * side / longest));
        out.rgba.resize(
            static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) * 4
        );
        for (int32_t y = 0; y < out.height; ++y) {
            const uint32_t from_y =
                static_cast<uint32_t>(y) * picture.height / static_cast<uint32_t>(out.height);
            for (int32_t x = 0; x < out.width; ++x) {
                const uint32_t from_x =
                    static_cast<uint32_t>(x) * picture.width / static_cast<uint32_t>(out.width);
                const std::size_t from =
                    (static_cast<std::size_t>(from_y) * picture.width + from_x) * 4;
                const std::size_t to =
                    (static_cast<std::size_t>(y) * static_cast<std::size_t>(out.width) +
                     static_cast<std::size_t>(x)) *
                    4;
                if (from + 4 <= picture.rgba.size())
                    std::copy_n(picture.rgba.data() + from, 4, out.rgba.data() + to);
            }
        }
        return out;
    }

    /// Reads a few of this frame's game maps, the ones just asked for first.
    void pump_own_maps() {
        int32_t left = kDecodesAFrame;
        for (auto asked = own_asked_.rbegin(); asked != own_asked_.rend() && left > 0; ++asked) {
            if (own_maps_.contains(*asked))
                continue;
            OwnMap kept;
            if (runtime_.store == nullptr) {
                kept.failed = true;
            } else {
                const oa::ui::library::MapPicture picture = read_map_picture(
                    *runtime_.store, *asked, runtime_.played_side(), runtime_.user_folder
                );
                kept.picture = fitted(picture);
                kept.failed = kept.picture.rgba.empty();
            }
            own_maps_.emplace(*asked, std::move(kept));
            --left;
        }
    }

    static const previews::Thumbnail* ask_picture(void* context, const mb::MapCard& card) {
        auto& self = *static_cast<MapBrowserScreen*>(context);
        if (card.preview_key.empty() && card.origin != mb::MapCard::Origin::game &&
            card.origin != mb::MapCard::Origin::mod)
            return nullptr;
        const std::string key = card.preview_key.empty() ? card.name : card.preview_key;
        if (card.origin == mb::MapCard::Origin::game || card.origin == mb::MapCard::Origin::mod) {
            self.own_asked_.push_back(key);
            const auto found = self.own_maps_.find(key);
            if (found == self.own_maps_.end() || found->second.failed ||
                found->second.picture.rgba.empty())
                return nullptr;
            return &found->second.picture;
        }
        previews::PreviewRequest request;
        request.key = key;
        request.map = card.name;
        if (card.origin == mb::MapCard::Origin::installed) {
            request.source = previews::PreviewSource::pack;
            const auto file = std::ranges::find_if(self.preview_files_, [&](const auto& item) {
                return item.first == card.name;
            });
            if (file != self.preview_files_.end())
                request.file = file->second;
        } else {
            request.source = previews::PreviewSource::online;
        }
        return self.previews_.ask(request);
    }

    static bool picture_failed(void* context, const mb::MapCard& card) {
        auto& self = *static_cast<MapBrowserScreen*>(context);
        const std::string key = card.preview_key.empty() ? card.name : card.preview_key;
        if (card.origin == mb::MapCard::Origin::game || card.origin == mb::MapCard::Origin::mod) {
            const auto found = self.own_maps_.find(key);
            return found != self.own_maps_.end() && found->second.failed;
        }
        if (self.previews_.failed(key))
            return true;
        if (card.origin != mb::MapCard::Origin::online)
            return false;
        const auto registry = self.picture_registry_.find(card.preview_key);
        return registry == self.picture_registry_.end() || self.pictures_ == nullptr ||
               self.pictures_->refused(registry->second, card.preview_key);
    }

    static bool
    read_terrain(void* context, const char* path, uint32_t offset, void* out, uint32_t size) {
        auto& self = *static_cast<MapBrowserScreen*>(context);
        if (self.runtime_.store == nullptr || path == nullptr || out == nullptr)
            return false;
        try {
            const auto data = self.runtime_.store->read_if_present(path);
            if (!data || data->bytes.size() < static_cast<std::size_t>(offset) + size)
                return false;
            std::memcpy(out, data->bytes.data() + offset, size);
            return true;
        } catch (const std::exception&) {
            return false;
        }
    }

    static bool read_pack_file(void*, const fs::path& file, std::vector<uint8_t>* out) {
        std::error_code error;
        if (out == nullptr || file.empty() || !fs::is_regular_file(file, error))
            return false;
        const auto bytes = fs::file_size(file, error);
        if (error || bytes == 0 || bytes > previews::most_picture_bytes)
            return false;
        std::ifstream in(file, std::ios::binary);
        out->resize(static_cast<std::size_t>(bytes));
        in.read(reinterpret_cast<char*>(out->data()), static_cast<std::streamsize>(out->size()));
        return static_cast<std::size_t>(in.gcount()) == out->size();
    }

    static bool read_online(void* context, const std::string& address, std::vector<uint8_t>* out) {
        auto& self = *static_cast<MapBrowserScreen*>(context);
        const auto registry = self.picture_registry_.find(address);
        if (registry == self.picture_registry_.end() || out == nullptr || self.pictures_ == nullptr)
            return false;
        if (std::optional<std::vector<uint8_t>> bytes =
                self.pictures_->take_bytes(registry->second, address)) {
            *out = std::move(*bytes);
            return true;
        }
        // Asked again: a picture already taken is read from the folder, and
        // one the cache refused is not fetched.
        self.pictures_->request(registry->second, address);
        return false;
    }

    /// One game map's overview, once read.
    struct OwnMap {
        previews::Thumbnail picture{}; ///< fitted into the card
        bool failed{};                 ///< the map has no overview
    };

    Runtime& runtime_;
    oa::ui::oa_layer::OaLayer& layer_;
    MapBrowserOffers offers_;
    content::PictureCache* pictures_{};
    mb::Browser model_{};
    mb::ScreenState state_{};
    mb::PreviewHooks picture_hooks_{};
    previews::PreviewHost picture_host_{};
    previews::PreviewCache previews_;
    bool for_lab_{}; ///< it chooses the map of Brain Lab's setup, not a room's
    oa::ui::kit::DisplayList list_{};
    oa::ui::kit::Frame frame_{};
    std::vector<std::pair<std::string, fs::path>> preview_files_{};
    std::vector<Offered> offered_{};
    std::map<std::string, std::string> picture_registry_{}; ///< each online picture's registry
    std::map<std::string, OwnMap> own_maps_{};              ///< game maps already read
    std::vector<std::string> own_asked_{};                  ///< game maps asked for this frame
    std::string queued_key_{};
    uint64_t revision_{1};
    bool laid_out_{};
    bool reveal_{};
    bool close_after_{};
};

} // namespace

std::unique_ptr<oa::ui::oa_layer::LayerScreen>
make_map_browser(Runtime& runtime, oa::ui::oa_layer::OaLayer& layer, MapBrowserOffers offers) {
    return std::make_unique<MapBrowserScreen>(runtime, layer, offers);
}

} // namespace oa::kingdoms::app
