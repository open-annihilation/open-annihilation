# Flight and free movement

Both games supply their unit and motion records to the templates in
`oa/sim/air_flight_shared.hpp` and `oa/sim/air_flight_shared/steering.hpp`.
The first holds flight and the movement of a free unit, the second ground
steering, speed and the steps of a carried unit. Positions and velocities are signed 16.16.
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

## Ground steering

- `turn_heading` limits a requested turn. Kingdoms scales the limit by the
  road or water and has a second rate for turning in place.
- `change_speed` adds a speed change, asks the game for the top speed at the
  slope's percent, and points the velocity along the heading. The slope table
  is the same in both games. Total Annihilation takes a whole percent of the
  type's speed and halves it under water. Kingdoms makes the percent a 16.16
  fraction first and applies it to a limit that depends on the surface, the
  movement mode and the squad, so the two round differently.
- `shorten_aim` pulls a distant route point back along its segment. Both
  games steer for a point within 80 world units. Kingdoms can ask for 16. The
  games measure the distance differently: Total Annihilation uses its
  hypotenuse, Kingdoms the root of the sum of two squares.
- `turning_distance`, `stopping_distance` and `room_to_speed_up` decide
  between speeding up and braking. Kingdoms measures the angle after the
  turn, and limits both rates by the unit's own speed limit.
- `move_rate` picks the movement animation. Kingdoms measures a flyer by its
  horizontal speed and scales both thresholds by the surface. Each game starts
  its own scripts.
- `floating_height`, `follow_carrier` and `change_layer` place a carried
  floating unit, copy the carrier's motion, and move a unit between the ground
  and the air.

Each game keeps its route queries, its choice of rates, its script calls and
the order of its movement tick.

`sim-air-flight-shared-shape` steers and moves the middle of three records
with a different field order and stride. The games exercise the same steps
in `air-air`, `unit-movement`, `kingdoms-sim-movement-flight` and
`kingdoms-sim-move-03`, whose recorded steers cover near and far route points,
roads, water and slopes.
