# Unit events

A hit told to another seat, the percentage a killed unit reports, and the
moment an order loses the unit it was watching. Target `oa-sim-unit-events`,
header `oa/sim/unit_events.hpp`, namespace `oa::sim::unit_events`.

The functions are templates over the caller's records. A unit record provides
`identity`, `state_flags`, `health` and `type` (`damage_scale_16_16`,
`maximum_health`). A hit record provides `record_type`, `target`, `source`,
`amount`, `direction` and `kind`. A killed reading provides `health`,
`maximum_health` and `previous_percent`. An order provides the member the
caller watches across the notify. Nothing here names one game's record layout
or one game's kind numbers: `HitPolicy` carries the record type, the healing
kind, the kind kept on this machine, the scale gate, the owner status that is
told, and the flag masks that refuse a hit. A null veteran percentage skips
that multiply. `run_killed` calls Killed with the argument list the caller
prepared. `wreck_left` clears the wreck when the caller says the build
fraction is unfinished. `notify_and_unlink` saves one member, runs the
caller's notify, and unlinks only when that member is unchanged.

`make_hit` compares the healing kind as a whole word when it decides whether
to scale, and stores the kind's low byte. `submit_hit` heals locally when that
stored byte equals the low byte of the healing kind, and skips the share when
the whole kind equals the kept kind.

3.1c's health events (`oa::sim::unit_health`) and its kill handler
(`oa::sim::match_runtime`) call these with 3.1c's own records and numbers.
The test `unit-events` builds the same hit twice, on two record shapes whose
strides and field offsets differ, and checks the killed percentage, the
Killed arguments and the conditional unlink the same way.

## Carry links

`oa/sim/unit_events/carry.hpp` counts a carrier's children and moves a child
between carriers or its spatial bucket. `attached_child_count` takes a lookup,
two field readers, an optional walk limit and a contribution per match.
Each child contributes one by default or its size for cargo space.
A child with another owner
does not count but its next link still leads to the rest of the list.

`set_carry_link` checks a link, shares it, then passes it to the local
handler. `apply_carry_link` checks a received link without sending it.
`CarryRules` supplies the record type, masks and whether a missing carrier
means a drop. Both paths use `link_carried_unit` to splice the lists.
The access supplies slot lookup, reference conversion, spatial operations,
motion, local orders and a final update. Its `stop_on_detach` selects
whether to clear speed and the three motion components. Its `link_sounds`
enables load and unload effects for remote units with a mobile carrier.

3.1c resolves children through the world, stops after 65,535 links and
keeps motion on a drop. Its local handler applies the accepted link
directly. `unit-events-carry` exercises the other choices with a different
unit layout.

`oa/sim/unit_events/slot_targets.hpp` handles weapon target words, retarget events,
clear notifications and changes to one or all three slots. Each game checks
slot availability and resolves unit ids against its own pool. Paralysis checks
ownership and immunity before consulting the head of the order queue.
