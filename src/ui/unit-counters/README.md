# Unit counters

`oa-ui-unit-counters` (`oa/ui/unit_counters.hpp`) writes the figures
[ui.unit-counters](../../../docs/mods/standard-hacks/ui.unit-counters.md) shows
over a unit's health bar: `<ready> +<queued>` for stockpiled shots and
`<carried>/<capacity>` for a transport's load. The caller counts them from its
own records and draws the lines.
