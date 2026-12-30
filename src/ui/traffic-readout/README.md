# Traffic readout

`oa-ui-traffic-readout` (`oa/ui/traffic_readout.hpp`) draws the network
traffic readout: "Send - x K/s" and, under it, "Receive - x K/s", each
followed by a bar. The records belong to the caller. A counter table gives
the offset of every field the sample reads and writes, and a place gives the
origin, the label inset, how far the first label sits above that origin, and
the painter scale. Label and bar colours are the caller's too. No other
game's record or placement is built into this module.

Both labels use the same wording. A bar is full at 5600 bytes a second. The
rates are sampled again once more than 30 time ticks have passed, as the
change in each byte counter times 30 divided by the elapsed ticks. The next
label starts one pixel under the bar. A bar is 65 pixels wide and 9 high,
outline included, and the fill is the rate's share of 5600 from the left.

The tests draw two made-up record shapes whose strides and field offsets
differ, and neither shape is a game's traffic counters. They check the
sample boundary, a rate held until the next sample, the shares that fill a
bar, fill part of it or leave the outline, a scale below one, a wrapped
counter, an empty readout with no record, and that bytes outside the named
fields stay as they were.

The debug traffic line stays with Total Annihilation's match overlay. This
module draws the two rate labels and their bars.
