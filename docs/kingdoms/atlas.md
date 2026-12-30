# The Atlas of Darien

Kingdoms includes the Atlas of Darien as HTML pages, pictures, Flash movies
and one Java map, in the install's `atlas` folder. Open Annihilation opens
a converted copy. The game folder is never changed, and the converted pages
are not part of Open Annihilation's download.

## Open it

1. Start Kingdoms and open **Settings**.
2. On **Games**, beside **Atlas of Darien**, choose **Open**.

The first time, and again after the install's `atlas` folder or the language
changes, the pages are written to `kingdoms-atlas` in the application's data folder.
That folder is not the game folder, and it is not the Kingdoms copy inside
your Open Annihilation folder:

- macOS: Application Support / `net.coreprime.open-annihilation/kingdoms-atlas`
- Windows: Local AppData / `CorePrime/Open Annihilation/kingdoms-atlas`
- Linux: `$XDG_DATA_HOME/open-annihilation/kingdoms-atlas`, or
  `~/.local/share/open-annihilation/kingdoms-atlas`

Later visits open that copy as it stands. On a desktop the index is handed
to the system's browser. In Steam's Game Mode the game does not open a
browser. It names the `kingdoms-atlas` folder. On iPhone and iPad the
index opens over the game, with a **Close** button. That has not been
tested yet.

What plays today, and what does not yet, is [Kingdoms](README.md).

## In another language

A [language pack](../languages.md#language-packs) may hold a page of the same
name under `files/atlas/`, in UTF-8. The copy then has the pack's page in
place of the install's; the pages the pack leaves out stay English.

## What the pages show

The index is the install's own index, without the step that used to send
the browser off to ask whether Flash was installed, and without its
scripts. Kingdom links go straight to the HTML pages.

A kingdom's main page shows the movie's last frame and a note of how long
the movie ran. Flash no longer runs. The maps of Taros, Veruna and Zhon
are one frame. Each place on the picture still opens its page. Aramon's
map was a Java applet that scrolled a large picture. It scrolls here as
that picture in a box, and its places still link. The Java class files are
not copied.

Pictures are the install's own files. Every HTML page is copied with its
scripts left out, so the index's picture swaps and any other script are
not in the converted pages.
