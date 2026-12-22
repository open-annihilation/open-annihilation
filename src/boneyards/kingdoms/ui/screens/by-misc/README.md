# The pages about Darien's territories

The words of the pages the [meta console](../by-meta/README.md) opens over the Darien Crusades' map: which installed page tells of the war or of a territory, and the fields the service's answers give it. The [profile dialogues](../by-profile/README.md) show the page.

Target `oa-boneyards-kingdoms-ui-screens-by-misc`, header `oa/boneyards/kingdoms_ui_screens_by_misc.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_misc`.

## What the player reads

- **Overview** (`TAK_overview.htm`): the war's description, and for each side the part of the territories it needs and holds, the territories it must hold, and those of them it does not hold.
- **Territory Details** of a contested territory (`TAK_reconhistory.htm`): its battles and victory points, the houses fighting for it, its last three conquerors, and its map's settings.
- **Territory Details** of a territory a side holds (`TAK_history.htm`): who holds it, its last three conquerors, and its map's settings.

A page opens at once with the territory's name, description and map type, which the installation has. The rest is filled in as each answer comes. An answer that names the territory's map also brings the words that come with that map.

## How it fits

- `territory_page` gives the page to open and `answer_fields` the fields of an answer, with the texts made from it. The [War Room session](../../../warroom/README.md) hands both to `ProfileDialogues`.
- The territory's own numbers come from the [Crusades module](../../../crusades/README.md), which has taken the answer already.

## Tests

- `boneyards-kingdoms-ui-screens-by-misc`: the fields of each answer against recorded cases.
- `kingdoms-ui-screens-by-misc-data`: the installed pages with the game's fonts: the words the fields put on them, the kind, setting and size of every picture they name, and the rank badges and map pictures those pages draw.
- `native-kingdoms-warroom-crusades` opens the pages in the running game.

A map the installation does not hold stays the page's clear colour.
