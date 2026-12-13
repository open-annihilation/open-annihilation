# Campaign books and the iron plague check

Target `oa-kingdoms-data-campaign-runtime`, header `oa/kingdoms/data/campaign_runtime.hpp`, namespace `oa::kingdoms::data::campaign_runtime`.

Two units. `instance` names no routine. `progress` names two routines that have no body yet: `campaign_free_file_list` and `campaign_has_iron_plague`.

`campaign_has_iron_plague` answers whether that campaign can be opened. `campaign_free_file_list` releases the campaign book list once, when the program exits. A call prints `not implemented:` and the name, then ends the program.

The campaign tables and the mission unit lists live in `src/kingdoms/data/campaign`. The campaign object used by the other game lives in a module only that game calls. This library cannot call it until that code moves where both games can use it. Briefing screens and the campaign dialogue belong to `src/kingdoms/ui/screens/campaign`.

`kingdoms-data-campaign-runtime` prints the two names and checks that they are the two units' lists joined. `kingdoms-data-campaign-runtime-instance` checks that its list is empty and that a call ends the program and names what was called. `kingdoms-data-campaign-runtime-progress` checks the two names and that calling each one ends the program and names it.
