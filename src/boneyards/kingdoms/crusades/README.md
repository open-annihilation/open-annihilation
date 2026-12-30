# The shared campaign Kingdoms players join together

The Darien territory map and its data, as the client shows them.

Target `oa-boneyards-kingdoms-crusades`, header `oa/boneyards/kingdoms_crusades.hpp`, namespace `oa::boneyards::kingdoms_crusades`.

## What the player sees

- The territory map of Darien: 313 territories with their names, briefing texts, native races and fire and text anchors, read from the installation's territory definition.
- The painted map: the borders picture supplies the frame and each territory's interior, and every interior is painted in its owner's colours from the Honor, Terror and contested pictures, filled from the territory's fire anchor. A second table at half the size says which territory lies where.
- The territory details: how long a territory has been contested, its momentum, its leading houses with their painted crests, its past owners, and the map's races and rules.
- The war: which territories each side still needs, the activity of the contested ones, and the sentence that tells of a war's end or of a territory's new holder.
- The shields of the Order of Honor and the Council of Terror.
- The turn movie, war replays and end-of-war screen: a replay's files, downloaded one after another from the war's address and played from the first file's arrival over a 367 by 240 map that starts from the installed owners; the turn movie's timed lines, black boxes, fade, veil, red flash and 37 territory groups over a 492 by 319 map; and the end-of-war screen's lines and shields, with no map, ending in the war's replay.

## Entry points

- `load_crusades_data` loads the definition, the allegiance pictures, the crest pictures, the side shields, the frame of the map window and the capture scale's mask from an installation, or from the files an open session reads, and paints the map. An allegiance picture or a shield of more than 67,108,864 pixels is refused before its rows are read.
- `apply_answer` takes one answer or event of the Crusades service into the data. New owners repaint the map; the crest numbers of a recon or history answer are painted.
- `map_markers` in `kingdoms_crusades_markers.hpp` places the fires, capture bars, strategic points, territory names and selection. The small map shows up to five active contests in descending order of activity. Ties keep map order in lists of up to sixteen. Longer lists can move tied territories across fifth place.
- `opening_territory` chooses the territory the map opens on, and `contested_territory` the one it goes on to when a side holds that one.
- `load_darien_definition` reads the definition through the shared record reader; `find_territory` and `territory_id_less` locate and order territories.
- `paint_territory_map` and `fill_territory` paint the map; `picture_colour16` converts a palette colour to its 16-bit colour. `joined_runs` finds the pixels joined to a point, for the fill and for the console's tint.
- `crest_from_number`, `draw_crest_layer` and `paint_crest` read and paint a crest.
- In `kingdoms_crusades_movies.hpp`: `read_movie_file` reads one replay file into the replay so far and `replay_address` names each file's address; `MoviePlayback` plays the replay at its own speed; `MovieMap` paints and fills the small maps; `draw_movie_lines`, `draw_movie_shields`, `draw_movie_veil` and `draw_movie_flash` age and draw the screens' pieces as requests of the display; `restore_movie_marks` undoes one fill's marks; `MovieDialogues` shows the turn movie, the replay viewer and the end-of-war screen as War Room dialogues, advancing on the session's clock, and downloads a replay's files through the session's service.
- `crusades_rect_x_or_width` and `crusades_rect_y_or_height` give a painted frame's edge or size for a corner mode.

## Tests

- `boneyards-kingdoms-crusades-markers` checks the two map scales, partial clips, animation, drawing order and both keys against stored cases.
- `boneyards-kingdoms-crusades-marker-pictures` checks the fire speeds, the five busiest contests and clipped sprite colours.
- `native-kingdoms-warroom-crusades-markers` checks both maps in the running console through three presses of `~` and checks the flash outside the selection picture.
- `boneyards-kingdoms-crusades`: stored cases (`tests/crusades_cases.hpp`) of the contest and momentum lines, the map's races, the activity and crest texts, the war's events, the map's fill and a crest's layer; the definition reader and the painted owner colours on a made-up installation; and what each answer leaves in the map.
- `boneyards-kingdoms-crusades-movies`: stored cases of the lines, shields, veil and flash drawing and of the fill marks' restore.
- `boneyards-kingdoms-crusades-movies-files`: the replay files, the playback and the small maps.
- `boneyards-kingdoms-crusades-movies-replay`: a war's replay addresses, play from the first file when a later one fails, the viewer's map and its controls, the lands Stop and the slider fill again, a file later than the film's own time, lands whose owner the film does not tell, and leaving with Cancel or Escape.
- `boneyards-kingdoms-crusades-movies-turn`: the turn movie's frames at Peace, at the veil lifting and at the first flash against stored cases, its lines' places and times, its opening owners and groups.
- `boneyards-kingdoms-crusades-movies-war`: the end-of-war lines in order for either side, where each starts, the shields, no way to cut the screen short, and the replay or the line that follows.
- `kingdoms-crusades-movies-data`: the viewer's and the turn movie's maps in the installed panels.
- `kingdoms-crusades-territory-data`: reads the installed definition and pictures, then takes the answers of `tests/data/territory_answers.replay` through the War Room session and checks owners, colours, activity and crests of all 313 territories, and that every briefing text stays the definition's.

## Known limitations

- The Crusades' [console](../ui/screens/by-meta/README.md) and [pages](../ui/screens/by-misc/README.md) are not in this module; the War Room session holds the data, enters the Crusades and asks for answers when its caller says so.
- The game names all three past owners of a territory after the first house; so does this module.
- An activity or crests text that ends early leaves the territories past its end as they were.
