// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/campaign/campaign_file.hpp"
#include "oa/test/check.hpp"

#include <string>

int main() {
    using namespace oa::data::campaign;
    std::string error;
    CampaignFiles files{};
    files.context = &error;
    files.message = [](void* context, const char* text) {
        *static_cast<std::string*>(context) = text;
    };
    CampaignEnv env{&files};
    CampaignFile file{};
    campaign_file_construct(&file, SessionKind::campaign, &env);
    const std::string name(245, 'a');
    OA_CHECK(!campaign_load_file(&file, &env, name.c_str()));
    OA_CHECK(error == "The requested campaign file, camps/" + name + ".TDF, does not exist.");
    OA_CHECK(!campaign_name_if_loaded(&file));
    campaign_file_free(&file);
    return oa::test::check_exit_status();
}
