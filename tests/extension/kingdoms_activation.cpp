// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms extension beside a Total Annihilation extension. The Kingdoms
// extension is called only while its own list is running. Activating Total
// Annihilation does not call it.

#include "oa/app/extension_list.hpp"
#include "oa/kingdoms/app/extension_list.hpp"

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

const oa::kingdoms::app::WarRoomHooks kWarRoom{
    .context = &probe,
    .enter = [](void* context, const char**) {
        ++static_cast<KingdomsProbe*>(context)->online;
        return oa::kingdoms::app::OnlineEntry::taken;
    },
};

void init_kingdoms(oa::kingdoms::app::Extension* table) {
    table->context = &probe;
    table->war_room = &kWarRoom;
}

/// Offers the War Room entry to the War Room of a list.
///
/// @param list Kingdoms' list
/// @return what the entry did
oa::kingdoms::app::WarRoomEntryResult enter(const oa::kingdoms::app::ExtensionList& list) {
    const auto* war_room = list.table().war_room;
    return oa::kingdoms::app::offer_war_room(
        war_room != nullptr ? *war_room : oa::kingdoms::app::WarRoomHooks{}
    );
}

void ta_screens(void*, ScreenRegistry*) {
    ++ta_calls;
}

void init_ta(Extension* table) {
    table->register_screens = ta_screens;
}

const oa::kingdoms::app::RegisteredExtension kKingdoms[] = {
    {"kingdoms-probe", init_kingdoms},
};

const RegisteredExtension<Extension> kTotala[] = {
    {"ta-probe", init_ta},
};

} // namespace

int main() {
    probe = {};
    ta_calls = 0;

    oa::kingdoms::app::ExtensionList kingdoms(kKingdoms, false);
    ExtensionList<Extension> totala(kTotala, true);
    OA_CHECK(totala.running());
    OA_CHECK(!kingdoms.running());
    const Extension& combined = totala.table();
    OA_CHECK(combined.register_screens != nullptr);
    combined.register_screens(combined.context, nullptr);
    OA_CHECK(ta_calls == 1);
    OA_CHECK(probe.online == 0);
    OA_CHECK(!enter(kingdoms).opened);
    OA_CHECK(probe.online == 0);

    kingdoms.activate();
    const auto opened = enter(kingdoms);
    OA_CHECK(opened.opened);
    OA_CHECK(opened.notice == nullptr);
    OA_CHECK(probe.online == 1);
    OA_CHECK(ta_calls == 1);

    kingdoms.deactivate();
    OA_CHECK(!enter(kingdoms).opened);
    OA_CHECK(std::strcmp(enter(kingdoms).notice, "The War Room is not in this build.") == 0);
    OA_CHECK(probe.online == 1);
    combined.register_screens(combined.context, nullptr);
    OA_CHECK(ta_calls == 2);
    OA_CHECK(probe.online == 1);
    return oa::test::check_exit_status();
}
