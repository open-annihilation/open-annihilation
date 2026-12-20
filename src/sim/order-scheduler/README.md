# Order scheduler

Runs a unit's two order lists. Both games call it. The order record, the list
heads, the sleep draw and the handler's result numbers all come from the
caller. This module chooses none of them.

An order carries a kind, a phase, a wait word, a wake tick, a raised-event
word and a link to the next order on the same list. The link is the
caller's type: an address, or a slot in the caller's store. The caller says
how a link names an order, how an order is named by a link, and which link
is empty, and the list heads hold the same kind of link. Marks on the order choose
the list, survive a partial clear, record that the order left the head, and
record that it will be tried again. The caller says which bit of which word
each of those is.

## Entry points

`oa::sim::order_scheduler::primary_orders` runs the primary list until a
handler yields. A deadline that has passed raises the timer bit and stores
the caller's wake value. Events the order is waiting for are taken off the
unit and the order, and a weapon mask in those events clears the caller's
weapon slots. The handler's result then:

- restarts the phase, or advances it, or leaves the order,
- sleeps, drawing below the wait bound and adding the bias,
- removes the order,
- moves it to the tail,
- tries it again: the retry mark is set, an order with a successor is
  removed, and an order at the tail restarts and sleeps with the retry bound,
- or clears both lists.

An empty primary list is the caller's idle case. A caller that counts steps
stops when the step budget is spent. A caller that sets a handler limit
clears both lists when the next ready order would pass it. A caller that
guards the pass can stop before the list is read.

`secondary_orders` walks the second list. An order that is waiting and whose
wake is still ahead is skipped. A stop result removes the order and returns.
Any other result that does not keep, restart, advance or wait removes the
order and continues from the head.

`clear_orders` destroys primary orders. A partial clear keeps an order whose
keep mark is set. A full clear then empties the second list. An order other
than the primary head saved at the start is marked detached. That comparison
uses the primary head even when the order came off the second list.

`remove_order` unlinks one order from the list its list mark selects and
hands it to the caller to destroy. An order that is not on that list is left
alone.

`rotate_primary` moves a primary order to the tail. The tail is found before
the order is unlinked, so a walk that runs out of its budget leaves the list
as it was. A caller can leave an order of kind 0 where it is.

`find_order` returns the first order of a kind on the list the caller
chooses for that kind.

`arm_timer` sets the timer bit and stores the clock plus a delay as the wake
tick. The sum wraps at 32 bits. The passes sleep by drawing below a bound
and arming the timer for the draw plus the bias.

`insert_before` splices an order before a successor on the list its list
mark selects (or appends it when the successor is null), propagating the
successor's overlay mark onto the inserted order.

`insert_after_tail` moves the queue-tail mark onto the new order and links
it behind the primary order that previously carried that mark, or at the
end of the primary list. Bounded walks track visited nodes up to
`cycle_guard_limit` and stop on cycles or unowned nodes.

`drop_head_overlays` removes consecutive overlay orders from the head of
the primary list up to an optional stop order or walk bound.

`ensure_patrol_cloned` checks whether any primary order already carries the
patrol-cloned mark; if not, and the order has a nonzero kind, it asks the
caller to append a patrol return copy before marking the order.

`command_binds_cursor_unit` tells whether an armed command byte binds the
unit under the pointer (every byte except unload 5, stop 10 and build 14).

`queued_count` sums the counts of the orders, on both lists, that count builds
of one type. The caller walks its own lists.

`within_cancel_reach` tests whether two 16.16 coordinates on one axis lie
within 16 pixels (`0x100000`) under 32-bit wrap-around subtraction.

## Callers

Each game passes its own order type, its own list heads and its own
`Parameters`. A walk the caller bounds stops rather than running on; the
caller chooses the bound. A handler limit of zero does not count calls. A
weapon mask of zero clears no weapon. Each result number should be used for
one outcome; a repeated number takes the earlier one.

## Tests

`order-scheduler-wide-record` runs the passes on an order whose size and
field positions are not those of the unit update's order, with another set
of marks, draw numbers and result numbers. Its links and list heads are
16-bit slots in a pool, with 0xffff as the empty link.
