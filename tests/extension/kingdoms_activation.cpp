// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms extension beside a Total Annihilation extension. The Kingdoms
// extension is called only while its own list is running. Activating Total
// Annihilation does not call it.

#include "oa/app/extension_list.hpp"
#include "oa/kingdoms/app/extension.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>

namespace {

using namespace oa::app;

struct KingdomsProbe {
    int online{0};
};

KingdomsProbe probe;
int ta_calls = 0;

oa::kingdoms::app::OnlineEntry kingdoms_online(void*, const char**) {
    ++probe.online;
    return oa::kingdoms::app::OnlineEntry::taken;
}

void init_kingdoms(oa::kingdoms::app::Extension* table) {
    table->context = &probe;
    table->online_entry = kingdoms_online;
}

void ta_screens(void*, ScreenRegistry*) {
    ++ta_calls;
}

void init_ta(Extension* table) {
    table->register_screens = ta_screens;
}

const oa::kingdoms::app::RegisteredExtension kKingdoms[] = {
    {"kingdoms-probe", init_kingdoms, nullptr},
};

const RegisteredExtension kTotala[] = {
    {"ta-probe", init_ta, ExtensionGame::totala, nullptr, nullptr},
};

} // namespace

int main() {
    probe = {};
    ta_calls = 0;

    oa::kingdoms::app::ExtensionList kingdoms(kKingdoms, false);
    ExtensionList totala(kTotala, ExtensionGame::totala);
    OA_CHECK(totala.active(ExtensionGame::totala));
    OA_CHECK(!kingdoms.running());
    const Extension& combined = totala.combined();
    OA_CHECK(combined.register_screens != nullptr);
    combined.register_screens(combined.context, nullptr);
    OA_CHECK(ta_calls == 1);
    OA_CHECK(probe.online == 0);
    OA_CHECK(!oa::kingdoms::app::offer_war_room(kingdoms.table()).opened);
    OA_CHECK(probe.online == 0);

    kingdoms.activate();
    const auto opened = oa::kingdoms::app::offer_war_room(kingdoms.table());
    OA_CHECK(opened.opened);
    OA_CHECK(opened.notice == nullptr);
    OA_CHECK(probe.online == 1);
    OA_CHECK(ta_calls == 1);

    kingdoms.deactivate();
    OA_CHECK(!oa::kingdoms::app::offer_war_room(kingdoms.table()).opened);
    OA_CHECK(
        std::strcmp(
            oa::kingdoms::app::offer_war_room(kingdoms.table()).notice,
            "The War Room is not in this build."
        ) == 0
    );
    OA_CHECK(probe.online == 1);
    combined.register_screens(combined.context, nullptr);
    OA_CHECK(ta_calls == 2);
    OA_CHECK(probe.online == 1);
    return oa::test::check_exit_status();
}
