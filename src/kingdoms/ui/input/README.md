# Fallback cursor and posted events

The fallback cursor and the ring of posted interface events for a Kingdoms
battle (`oa/kingdoms/ui/input.hpp`, `oa::kingdoms::ui::input`). Target
`oa-kingdoms-ui-input`.

## What it holds

- `choose_cursor` stores the fallback cursor slot, from -1 through 31.
- `peek_posted` returns the next posted event the filter keeps and leaves it
  in the ring. `read_posted` removes it. `set_posted_limit` sets the ring
  length, at most 30 slots, and clears both cursors. A kept event of 0 makes
  `peek_posted` read that slot again.

The battle's key-to-binding map lives beside the battle input that calls it.
A command's installed key is a separate lookup, `installed_key_for_command`.

`kingdoms-ui-input-cursor` and `kingdoms-ui-input-posted` cover the cursor
and the ring.

No routine of this module is left without a body.
