# Campaign books and the iron plague check

Target `oa-kingdoms-data-campaign-runtime`, header `oa/kingdoms/data/campaign_runtime.hpp`, namespace `oa::kingdoms::data::campaign_runtime`.

`progress::campaign_has_iron_plague` remembers the first check for both the Iron Plague and IPalt files. The expansion switch can suppress the check. The owner supplies a fresh `ExpansionCache` for each installation and binds the option, path, open and close services in `ExpansionHooks`.

The campaign tables and the mission unit lists live in `src/kingdoms/data/campaign`. The campaign screen (`src/kingdoms/ui/screens/campaign`) counts the installed books. Briefing screens and the campaign dialogue belong to `src/kingdoms/ui/screens/campaign`.

`kingdoms-data-campaign-runtime-instance` checks that `not_implemented` ends the program and names what was called. `kingdoms-data-campaign-runtime-progress` checks the file checks and the cached answers.
