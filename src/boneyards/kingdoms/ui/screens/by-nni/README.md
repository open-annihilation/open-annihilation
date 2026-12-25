# War Room news, ladders and help

The two War Room consoles that show a list of titles beside a page: the news, with the ladders and the player's own profile, and the help.

Target `oa-boneyards-kingdoms-ui-screens-by-nni`, header `oa/boneyards/kingdoms_ui_screens_by_nni.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_nni`.

## What the player sees

- **News and Information** (`bynniconsole`) has three lists, chosen by the buttons over it. The news comes from the news server. The ladders use the list the service sent to the player's folder, or the installed list when there is no such copy. Their pages come from the ladder server. The profile is the game's own page, filled in with the player's answers from the service.
- **Boneyards Help** (`byhelpconsole`) shows the installed help.
- A list has categories, each with an arrow, and headlines under those that are open. The first category opens with its first headline's page. A press on a category opens or closes it. Opening one shows its first headline, and closing the one that holds the page shows another. The row of the page showing is shaded, the first one too.
- A page has text, pictures, links and a slider. A link opens its page and leaves the headline chosen as it was.
- The button under the list searches. The news and the help look for a word and show the first headline that has it. A ladder looks for a player and shows the page of the ladder with their place, or says that they are not listed. On the profile the button opens the dialogue that edits it.
- While a list is on its way the page says so, and it says when there is no list, or no first page, to be had. A later page that cannot be fetched leaves the one before it on screen, and an answer that comes after the player has gone on is dropped.
- The other buttons lead to the War Room, the map of Darien, Quick Play, the other of the two consoles, and out of the Boneyards. Quick Play is closed as it is in the War Room, and always in the Crusades.

## Parts

- `src/contents_console.cpp`: `ContentsConsole`, the dialogue the multiplayer screens show: the lists, the pages, the searches and the ways out, which `take_request` tells the session.
- `src/standings.cpp`: the player's standing on each ladder, which the pages of the profile show.

The lists are read by [`oa-boneyards-screens`](../../../../screens/README.md) and the pages by the [profile page](../by-profile/README.md). The [War Room session](../../../warroom/README.md) opens the consoles, hands them the files that arrive, and follows their requests.

## Tests

- `boneyards-kingdoms-contents-console`: the console over a service of the test's own: which row a press on a category chooses, against recorded cases, what is asked of the servers, and late, wrong and missing answers.
- `kingdoms-warroom-news-data`: the consoles on the multiplayer screens with the game's files, in the [War Room's tests](../../../warroom/README.md).
- `native-kingdoms-warroom-news`: the running game shows news, ladders, the profile and the help, searches each, and goes every way out.

## Known limitations

- The advertisement over the page stays black, and no news ticker runs under it.
- A page another player sends, and a ticker line, are not shown while one of these consoles is open. A box from the server is.
- The help boxes that rest on a word are not shown.
- The house button over the news stays closed: the list of houses is not here.
- Control with a digit or Enter does not press the buttons, here or in the other War Room consoles.
