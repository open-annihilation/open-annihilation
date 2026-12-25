# Choose a game

The screen shown before either game is playing. Two cards in the setup's own
frame and colours (`kit::draw_setup_chrome`), laid out in points and drawn
through the OA UI kit (`oa/ui/kit`) at the display's real pixels (including
high-density displays). The host lays it out at the setup's scale, so the
Interface size holds here too. The header shows the mark and, after the setup,
the step it stands in (`Screen::step`). The footer has **Quit** where the
setup has it, and a note right of it.

Each card uses `kit::draw_art_card` to show the game's main menu, whether or
not the game is found, the game's name, its state in plain words, and
`kit::add_button` / `kit::add_focus_ring` for its buttons. The caller gives the
pictures (`Card::art`, `Screen::logo`): the game's are in
[res](../../../res/README.md). A card without one shows the kit's framed well.

A full install says where it is, and Play opens that game. The caller words the
place as the setup does, never as a raw path into the player's own folder. It has no demo button.
The Library starts a demo beside a full game. Nothing installed says Not found
and, under it, to point at the installed game's folder or play the demo, offers
Locate… (on a phone, Set up…), and opens the game files screen. A demo with no
full install says Demo only, and Play opens the demo. Play the Demo opens that
demo when it is on the machine. With no demo it opens the installer chooser on
the game files screen.

A demo is its own install and plays by the full game's rules.

Keys, a pad, a pointer and a finger all reach the buttons, with the kit's
single focus ring shared by every button. Every hit target is at least 44
points on a side; Quit's reaches past its drawn button.
