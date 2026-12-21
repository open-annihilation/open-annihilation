# The shared campaign Kingdoms players join together

The Darien territory map and its data, as the client shows them.

Target `oa-boneyards-kingdoms-crusades`, header `oa/boneyards/kingdoms_crusades.hpp`, namespace `oa::boneyards::kingdoms_crusades`.

## What the player sees

- The territory map of Darien: 313 territories with their names, briefing texts, native races and fire and text anchors, read from the installation's territory definition.
- The painted map: the borders picture supplies the frame and each territory's interior, and every interior is painted in its owner's colours from the Honor, Terror and contested pictures, filled from the territory's fire anchor. A second table at half the size says which territory lies where.
- The territory details: how long a territory has been contested, its momentum, its leading houses with their painted crests, its past owners, and the map's races and rules.
- The war: which territories each side still needs, the activity of the contested ones, and the sentence that tells of a war's end or of a territory's new holder.
- The shields of the Order of Honor and the Council of Terror.

## Entry points

- `load_crusades_data` loads the definition, the allegiance pictures, the crest pictures, the side shields and the frame of the map window from an installation and paints the map.
- `apply_answer` takes one answer or event of the Crusades service into the data. New owners repaint the map; the crest numbers of a recon or history answer are painted.
- `opening_territory` chooses the territory the map opens on.
- `load_darien_definition` reads the definition through the shared record reader; `find_territory` and `territory_id_less` locate and order territories.
- `paint_territory_map` and `fill_territory` paint the map; `picture_colour16` converts a palette colour to its 16-bit colour.
- `crest_from_number`, `draw_crest_layer` and `paint_crest` read and paint a crest.
- `crusades_rect_x_or_width` and `crusades_rect_y_or_height` give a painted frame's edge or size for a corner mode.

## Tests

- `boneyards-kingdoms-crusades`: recorded cases (`tests/crusades_cases.hpp`) of the contest and momentum lines, the map's races, the activity and crest texts, the war's events, the map's fill and a crest's layer; the definition reader and the painted owner colours on a made-up installation; and what each answer leaves in the map.
- `kingdoms-crusades-territory-data`: reads the installed definition and pictures, then takes the answers of `tests/data/territory_answers.replay` through the War Room session and checks owners, colours, activity and crests of all 313 territories, and that every briefing text stays the definition's.

## Known limitations

- The Crusades' screens are not in this module; the War Room session holds the data, enters the Crusades and asks for answers when its caller says so.
- The game names all three past owners of a territory after the first house; so does this module.
- An activity or crests text that ends early leaves the territories past its end as they were; the game reads whatever follows the text.
