# Choose a game

The screen shown before either game is playing. Two cards, in the neutral
tones, laid out in window points and drawn through the OA UI kit
(`oa/ui/kit`) at the display's real pixels (including high-density displays).
Each card uses `kit::draw_art_card` to show the game's own title art from
the player's installed or demo data when present (or, when the game is not
found, a neutral framed well that says to point at the installed game's
folder or play the demo), the game's name, its state in plain words, and `kit::add_button` / `kit::add_focus_ring` for its primary filled
action and secondary outlined Play the Demo action beneath it.

A full install says Found at <folder> (or Found when no path is given), and
Play opens that game. Nothing installed explains to point at the installed
game's folder or play the demo, offers Locate… (on a phone, Set up…), and
opens the game files screen. A demo with no full install says Demo only, and
Play opens the demo. Play the Demo opens that demo when it is on the machine.
With no demo it opens the installer chooser on the game files screen.

A demo is its own install and plays by the full game's rules.

Keys, a pad, a pointer and a finger all reach the four buttons, with the
kit's single focus ring shared by every button. Every hit target is at least
44 points on a side.
