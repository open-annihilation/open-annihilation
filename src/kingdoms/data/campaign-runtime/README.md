# Campaign books and the iron plague check

Target `oa-kingdoms-data-campaign-runtime`, header `oa/kingdoms/data/campaign_runtime.hpp`, namespace `oa::kingdoms::data::campaign_runtime`.

Two units. `instance` names no routine. In `progress`, `tdf_load_campaign_directory` (the check for several installed books) awaits the shared campaign file count.

`progress::campaign_has_iron_plague` remembers the first check for both the Iron Plague and IPalt files. The expansion switch can suppress the check. The owner supplies a fresh `ExpansionCache` for each installation and binds the option, path, open and close services in `ExpansionHooks`.

`progress::campaign_free_file_list` releases a player's book list once. Each list has a sentinel, and every name owns one character slot. The owner supplies the slots in `CampaignStore` and keeps the lifetime byte with the set. Release clears each list and the player name but leaves the selected book slot unchanged.

The campaign tables and the mission unit lists live in `src/kingdoms/data/campaign`. The campaign object used by the other game lives in a module only that game calls. This library cannot call it until that code moves where both games can use it. Briefing screens and the campaign dialogue belong to `src/kingdoms/ui/screens/campaign`.

`kingdoms-data-campaign-runtime` checks the combined list of pending names. `kingdoms-data-campaign-runtime-instance` checks that its list is empty and that a call ends the program and names what was called. `kingdoms-data-campaign-runtime-progress` checks release order, shared names, repeated cleanup, file checks and cached answers.
