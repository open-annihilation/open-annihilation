# Flight and free movement

Both games supply their unit and motion records to the templates in
`oa/sim/air_flight_shared.hpp`. Positions and velocities are signed 16.16.
`ArrayFields` reads and writes array coordinates. A game with separate
coordinates supplies the same operations over its own records.

- `attitude` filters the change in velocity, rotates it into the heading
  frame, sets pitch and returns bank. Both angles use the negated sideways
  component. Each game supplies its vertical gravity term.
- `step_velocity` stops a grounded flyer without asking for a target.
  In the air it damps velocity, redirects excess horizontal speed onto the
  heading, limits climb, turns, steers and updates attitude. The game supplies
  the current caps, the damping fraction, the near-goal descent factor and
  the turn and attitude calls.
- `integrate_unattached` advances a free unit. A changed cell or layer
  requires an occupancy decision. Local units test the map and remote units
  use their received collision bits. A block can have a distinct first
  response. The threshold for snapping back and the final position inside
  the cell are separate distances. Each game owns its occupancy updates.

Distances and speed caps in world units round to float. Component rounding
uses a scaled hypotenuse and a double gain, rounding each acceleration axis
to float before and after limiting. Gain rounding uses direct sums of
squares and a float gain. Both axes stay double for the limit test. Only
the Z axis rounds to float before scaling and again afterwards. The final
speed uses the sum of the Z and Y squares followed by the X square.

`sim-air-flight-shared-shape` steers and moves the middle of three records
with a different field order and stride. The games exercise the same steps
in `air-air`, `unit-movement` and `kingdoms-sim-movement-flight`.
