// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_skirmish.hpp"

namespace oa::kingdoms::ui::screens_skirmish {

using formats::gui::Widget;

bool load_screen(const AssetStore& store, std::string_view name, Widget& root) {
    const auto file = store.read_if_present("guis/" + std::string(name) + ".gui");
    if (!file)
        return false;
    auto parsed = formats::gui::parse(
        {reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()}
    );
    if (!parsed.ok() || parsed.value->roots.size() != 1)
        return false;
    root = std::move(parsed.value->roots.front());
    return true;
}

} // namespace oa::kingdoms::ui::screens_skirmish
