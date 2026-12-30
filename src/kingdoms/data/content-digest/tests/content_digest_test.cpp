// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A changed or added file changes only its own kind's digest.
#include "oa/kingdoms/data/content_digest.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace digest = oa::kingdoms::data::content_digest;

void add(oa::MutatorLayerSpec& layer, std::string path, const std::string& text) {
    auto& file = layer.entries.emplace_back();
    file.path = std::move(path);
    file.owner = "room-agree";
    file.kind = oa::MutatorSourceKind::contents;
    file.contents = std::make_shared<const std::vector<uint8_t>>(text.begin(), text.end());
}

/// A store whose kinds hold the files below, with the given script text.
/// The two feature files are served in the order rock, then boulder, so a
/// digest that did not sort them by name would read them in that order.
digest::Digests digests_with(
    const std::string& script,
    bool extra_menu,
    const std::function<bool(const std::string&)>& played = {}
) {
    oa::AssetStore store("empty-content-directory");
    oa::MutatorLayerSpec layer;
    layer.label = "Room agree";
    add(layer, "scripts/king.cob", script);
    add(layer, "objects3d/king.3do", "model");
    add(layer, "features/world/rock.tdf", "[Rock] { Damage=4; }");
    add(layer, "features/world/boulder.tdf", "[Boulder] { Damage=9; }");
    add(layer, "guis/main.gui", "menu");
    if (extra_menu)
        add(layer, "guis/extra.gui", "extra menu");
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
    return digest::content_digests(store, played);
}

/// One digest written as hexadecimal, for the pinned values below.
std::string hex_of(const std::array<uint8_t, 32>& digest) {
    const auto text = oa::base::sha256::to_hex(digest);
    return {text.data(), text.size()};
}

} // namespace

int main() {
    const auto base = digests_with("script", false);
    const auto same = digests_with("script", false);
    OA_CHECK(base.kinds == same.kinds);
    OA_CHECK(base.kinds.size() == 4);

    // The shared layer digest of each kind's files, worked out apart from
    // the engine, so two releases that frame the files differently show here.
    OA_CHECK(
        hex_of(base.kinds[0]) == "7c3f2227b50bb708a8ab1ff13bd0e6ed0b0c453a0e19006dc27cee2fce03f8c7"
    );
    OA_CHECK(
        hex_of(base.kinds[1]) == "1d161201edb9b9496a6453f423aa84103e48d6b411c2498e066a428e21c766ea"
    );
    OA_CHECK(
        hex_of(base.kinds[2]) == "9fd8a0b8f9aaaa9e2044998194bff8cb5e10637da8ade9bc6df881ac46ba5e6b"
    );
    OA_CHECK(
        hex_of(base.kinds[3]) == "012ac72c50dc44991309a018a3e845d8461307692b8ef4dd600a8abbef8c95a6"
    );

    // One changed script byte changes only the scripts digest.
    const auto changed = digests_with("scripu", false);
    OA_CHECK(changed.kinds[0] != base.kinds[0]);
    OA_CHECK(changed.kinds[1] == base.kinds[1]);
    OA_CHECK(changed.kinds[2] == base.kinds[2]);
    OA_CHECK(changed.kinds[3] == base.kinds[3]);

    // One added menu file changes only the menus digest.
    const auto added = digests_with("script", true);
    OA_CHECK(added.kinds[0] == base.kinds[0]);
    OA_CHECK(added.kinds[1] == base.kinds[1]);
    OA_CHECK(added.kinds[2] == base.kinds[2]);
    OA_CHECK(added.kinds[3] != base.kinds[3]);

    // A menu the battle does not play is as good as absent. The names come folded.
    const auto without = digests_with("script", true, [](const std::string& path) {
        return path != "guis/extra.gui";
    });
    OA_CHECK(without.kinds == base.kinds);

    OA_CHECK(digest::kind_name(0) == "scripts");
    OA_CHECK(digest::kind_name(1) == "models");
    OA_CHECK(digest::kind_name(2) == "feature definitions");
    OA_CHECK(digest::kind_name(3) == "menus");
    OA_CHECK(digest::kind_name(4).empty());
    return oa::test::check_exit_status();
}
