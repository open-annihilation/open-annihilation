# Order marks

`oa-ui-order-marks` (`oa/ui/order_marks.hpp`) works out the marks drawn
over the battlefield for a unit's queued orders, for either game. The
records belong to the caller, and so does the drawing: these routines take
the values a game reads from its records and give back world points,
screen points and frame numbers.

- `walk_path_pips` places the pips that slide along an order's path, one
  every 48 pixels, and numbers their frames. `SumOrder` says in which
  order a game sums the squares of the path's length; the caller's draw
  call says whether a pip was drawn, and only a drawn pip advances the
  frame.
- `target_ring` gives the seventeen points of the ring flattened to 0.89
  around an order's target.
- `circle_segments` and `circle_point` give a circle's segment count and
  its points lifted onto the ground.
- `target_point` gives where an order's target unit is marked and keeps
  where it was last seen; `target_frame` numbers the target picture's frames.
- `target_circles` asks for the labelled area, coverage and attack-length
  circles around an attack's target.

Each game projects the points onto its own screen, chooses its colours and
draws the lines and pictures itself.
