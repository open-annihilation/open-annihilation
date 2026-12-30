# Toolkit

The online client's windows: the window records and their dispatch tables,
rows, edits, the bitmap faces, the default services and the modern chat line.
They run the shared bodies of [ui/toolkit](../../ui/toolkit/README.md).

## Entry points

`oa/boneyards/toolkit.hpp`, in the library `oa-boneyards-toolkit`. It brings
the names of `oa::ui::toolkit` into `oa::boneyards`. `oa/boneyards/utf8.hpp`
finds character boundaries and `oa/boneyards/release.hpp` says who sees each
unfinished feature. The chat line that calls the engine is
`oa-boneyards-console-chat-faces`
(`src/boneyards/console/app/modern_chat_engine.cpp`), which the toolkit library
does not compile.

## State

Reads the installed services and the font atlases. Writes the windows'
pixels. The chat line reads the engine's modern faces when modern fonts
are on.

## Invariants

Release options are compile definitions on this library, all off. The chat
engine is not part of the toolkit archive, so a test that wants it links
`oa-boneyards-console-chat-faces`.

## Tests

`boneyards-font-atlases`, `boneyards-modern-chat`, and the window, edit and
resource checks. Names that contained the word "test" drop that word.
`boneyards-shared-bodies` runs the shared bodies on the toolkit's own windows.
It exercises the toolkit's control tables, a radio group that grows during
notification, state operations on a third shape, and every widget draw: the
ordered paints through the actual control tables and a progress bar with a
different record layout. A third layout adds a child during a state change to
check that the walk visits it. `boneyards-window` also walks a tree whose pulse
and draw slots remove a later sibling.

## Limitations

The modern chat faces are the engine's extension faces. They are not safe to
use from two threads at once; the engine locks its own calls.
