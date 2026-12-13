# A Kingdoms campaign while a mission is played

Target `oa-kingdoms-data-campaign-runtime`, header `oa/kingdoms/data/campaign_runtime.hpp`, namespace `oa::kingdoms::data::campaign_runtime`.

Two units. `instance` is the campaign while a mission is played. No routine of that unit is named. `progress` is the campaign files, the check for the iron plague campaign, and the result at the end of a mission. Four routines are named and not implemented: `tdf_load_campaign_directory`, `campaign_free_file_list`, `tdf_load_campaign_outcome`, and `campaign_has_iron_plague`.

`campaign_has_iron_plague` answers whether that campaign can be opened. `campaign_free_file_list` releases the campaign file list once, when the program exits. The other two are named only. A call prints `not implemented:` and the name, then ends the program.

The campaign tables and the mission unit lists live in `src/kingdoms/data/campaign`. The other game's campaign object lives in a module of that game's tier. Its constructor clears different fields, and this library cannot call it until that code moves where both games can use it. Briefing screens belong to `src/kingdoms/ui/screens/campaign`. The campaign dialogue belongs to `src/kingdoms/ui/campaign`.

`kingdoms-data-campaign-runtime` prints the four names and checks that they are the two units' lists joined. `kingdoms-data-campaign-runtime-instance` checks that its list is empty and that a call ends the program and names what was called. `kingdoms-data-campaign-runtime-progress` checks the four names and that calling each one ends the program and names it.
