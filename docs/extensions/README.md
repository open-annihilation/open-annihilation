# The extension API

An extension is a library linked into the game, `open-annihilation`, that
adds to it through tables of hooks: one for the shell and one for each
game. The shell table, `oa::app::ShellExtension`, in
[shell/extension.hpp][shell], holds the nine hooks that run for every game
and before a game exists. The Total Annihilation table,
`oa::app::Extension`, in [extension.hpp][ext], holds the forty of that
game. Kingdoms' table, `oa::kingdoms::app::Extension`, has a
[page of its own](../../src/kingdoms/app/extension/README.md). A hook is a
member of one table. This chapter is for the author of an extension. It says what the tables offer, how an extension
joins the build and chooses a table, which version it follows, the rules
on threads, ownership and errors, and how extensions are tested. The
headers are the contract, and every hook's own `///` block there is its
full description; this chapter is the way into them.

[ui-kit.md](ui-kit.md) is the chapter on the OA UI kit, through which an
extension builds Settings pages, screens of its own, notices, prompts and
the parts of a match overlay, in the look and with the scaling, focus and
touch reach of Open Annihilation's own screens.

[ext]: ../../src/totala/app/include/oa/app/extension.hpp
[shell]: ../../src/app/shell/include/oa/app/shell/extension.hpp
[reg]: ../../src/ui/screen-registry/include/oa/ui/screen_registry.hpp
[regkit]: ../../src/ui/screen-registry/include/oa/ui/screen_registry/kit.hpp
[calls]: ../../src/totala/app/include/oa/app/hook_call.hpp

## Contents

- [What an extension is](#what-an-extension-is)
- [Registering one](#registering-one)
- [The version](#the-version)
- [Threads, ownership and errors](#threads-ownership-and-errors)
- [Screens and overlays](#screens-and-overlays)
- [The services table](#the-services-table)
- [The hooks](#the-hooks)
- [The automation endpoint for an extension's windows](#the-automation-endpoint-for-an-extensions-windows)
- [Testing an extension](#testing-an-extension)
- [Version history](#version-history)

## What an extension is

An extension is a static library with an init function that fills a zeroed
table: a `context` pointer of the extension's own and the hooks, function
pointers the engine calls at set points. `GAME` on `oa_add_extension`
chooses the table.

- `GAME shell`: `void <init>(oa::app::ShellExtension* table)` fills the
  shell table. Those hooks are `take_option`, `check_options`,
  `switch_handler`, `text`, `startup`, `ready`, `shutdown`, `frame` and
  `release_runtime`. The first four run before a game exists. The last
  five are the session hooks, called in the session of whichever game
  plays.
- `GAME totala`, the default: `void <init>(oa::app::Extension* table)`
  fills the Total Annihilation table, the other forty hooks. Those hooks
  run only while Total Annihilation is the active game. The process
  activates that game from the start, so they are available once a runtime
  exists, and deactivates it when that game has shut down.
- `GAME kingdoms`: `void <init>(oa::kingdoms::app::Extension* table)`
  fills Kingdoms' table, whose hooks run only while Kingdoms does.
- An extension that needs its game's table and the shell's (network play
  fills the option hooks and the match hooks) passes
  `SHELL_INIT <shell_init>` on that same registration. `<shell_init>` is
  `void <shell_init>(oa::app::ShellExtension*)`. Its option hooks are
  called whichever game plays, and its session hooks only in the sessions
  of its own game, so it never sees a session it cannot read. A
  `GAME shell` extension's session hooks are called in both games'.

The list calls a shell init once, when the list is built, and keeps that
filled table for the process. It calls a Total Annihilation init while
that game is active. When the game shuts down, the release function the
registration names is called with the context of the Total Annihilation
table, in reverse list order, and those hooks are not called again until
the game is active. A null release keeps the filled table and restores it
without calling the init again. The shell table's context is kept until
the process exits. The shell does not call that release function for it.
No production extension registers a release function. The list does not
copy a hook from one table onto the other.

Every hook the extension leaves null keeps the engine's own behaviour, so
an extension fills only what it needs.

The engine has three extensions of its own, registered in every build:
network play (`oa-app-netgame`, [src/totala/app/netgame](../../src/totala/app/netgame)),
which takes the 3.1c network switches and runs the multiplayer screens, the
networked match and the replay of recorded games; the automation
endpoint (`oa-app-automation`,
[src/app/automation](../../src/app/automation/README.md)), which serves
`--fark`; and the MCP server (`oa-app-mcp`,
[src/totala/app/mcp](../../src/totala/app/mcp/README.md)), which serves `--mcp` and `--mcp-http`.
A project that builds the game may register further extensions after them.
The engine's code and documents never name such an extension:
what one needs that the table does not offer becomes a new hook or a
declared header, open to every extension.

An extension reaches the game only through the table and the headers
declared for it:

- `oa/app/shell/extension.hpp`: the shell table and the types its hooks
  take. It names no Total Annihilation type. A Kingdoms extension may
  include it;
- `oa/platform/preferences/identity.hpp`: the games' records. A session
  names the game that plays by its record;
- `oa/app/extension.hpp`: the Total Annihilation table, the types its
  hooks take, and the functions an extension calls, which are not hooks
  (version 14 onwards);
- `oa/ui/screen_registry.hpp` and `oa/ui/screen_registry/kit.hpp`: the
  registrations of screens, overlays, dispatcher steps and queries, kit
  screens and Settings pages, and the services table;
- `oa/ui/kit/*.hpp`: the OA UI kit, part of the contract from version 15;
- `oa/app/check_host.hpp`: the table through which a check the extension
  runs drives the game, as the engine's own checks do. It is not part of
  the extension table, and `OA_EXTENSION_API_VERSION` does not number it.

A library that needs only those links `oa::app::headers`, which brings the
kit and the registrations with it. One that includes `runtime.hpp` builds
against `oa::extension-sdk`, the include directories and libraries an
extension may use. A new need is met with a hook or a declared header,
never with a new `Runtime` member or friend or another use of one of
`Runtime`'s private names
([conventions.md](../development/conventions.md#application-extensions-and-runsh)).
What network play still uses of them, and the members one extension may
still add through `OA_RUNTIME_EXTENSION_MEMBERS`, are frozen and may only
shrink: [src/totala/app/README.md](../../src/totala/app/README.md#extensions) describes
the `runtime-surface-names` check that holds them.

## Registering one

A project registers each extension library once, after it adds the
engine's directory, with `oa_add_extension` from
[cmake/OaExtensions.cmake](../../cmake/OaExtensions.cmake):

```cmake
add_subdirectory(open-annihilation)

add_library(sample-extension STATIC sample_extension.cpp)
target_link_libraries(sample-extension PRIVATE oa::app::headers)
oa_add_extension(sample-extension INIT oa_extension_init_sample GAME shell)
```

`INIT` names a global C++ function that fills the table `GAME` names. A
shell extension fills `ShellExtension`. `startup` takes `ShellSession*`,
which names the game that plays:

```cpp
#include "oa/app/shell/extension.hpp"
#include "oa/platform/preferences/identity.hpp"

namespace {

// What the extension keeps for the process: the table's context.
struct Sample {
    bool kingdoms{};
};

Sample& sample_state() {
    static Sample state;
    return state;
}

void startup(void* context, oa::app::ShellSession* session) {
    static_cast<Sample*>(context)->kingdoms =
        session->game == &oa::platform::kingdoms();
}

} // namespace

void oa_extension_init_sample(oa::app::ShellExtension* table) {
    table->context = &sample_state();
    table->startup = startup;
}
```

An extension that also fills a game's table registers once, with both
inits. `SHELL_INIT` is only valid with `GAME totala` and `GAME kingdoms`:

```cmake
oa_add_extension(sample-extension INIT oa_extension_init_sample
  SHELL_INIT oa_extension_init_sample_shell)
```

`SWITCHES` names the letters of the game's command line that the
extension's switch handler takes, and `GAME_FILES` the commands that copy
the files it needs beside the game; the comment at the top of
`OaExtensions.cmake` describes both. When the configure ends, the engine
lists the registered extensions, each after every registered extension its
library links and the rest in the order they were registered, compiles the
list into the game and links the libraries. Network play comes first.

`main()` calls every shell init once, before the command line is parsed,
and calls a game's init while that game is active. So every shell init has
run, in list order, before the first Total Annihilation init, and a shell
init cannot use what a Total Annihilation init sets up, its own included.
Network play's launch block and the rest of
`oa/app/netgame/extension_api.hpp` are ready after network play's shell
init, for the shell init of every extension that links it. One
`ExtensionList` (`oa/app/shell/extension_list.hpp`) for each table combines
it into the one the engine calls. The
headers' opening comments state the rules in full; in short, and for each
table on its own:

- most hooks are called for every extension, in list order;
- `shutdown` and `release_runtime` are called in reverse list order;
- a hook that takes something (an option, a switch, a run, a close
  request, a recording, the MULTI button) asks the last extension first,
  since it builds on those before it, and the first that takes it has it;
- answers are combined as each hook needs: the first answer, asking the
  last extension first, for a text such as `return_label`; the usage texts
  joined in list order; the bits of every answer for `state`; true from any
  for `keep_stored_password`, and from every one for `outcome_ready`;
- `frontend_game`, `frontend_states` and each entry of the hosts that
  `message_hooks`, `console_host` and `team_panel_host` fill, and the War
  Room of Kingdoms' table, belong to one extension at most. A second one
  stops the start, or the call, with a message naming both.

With one extension the combined table behaves as that extension's own.

## The version

`OA_EXTENSION_API_VERSION` numbers the shared contract, and
`oa::app::extension_api_version` is its typed copy. The version is 28. It
rises by one with each change to the contract: a hook added, removed or
renamed; a hook's parameters, its return value or the meaning of leaving it
null; when or in which order the engine calls it; what it may keep or must
free; its error behaviour; a type, enumerator or bit the table uses; or a
function an extension calls to read a value the engine resolved. A change
of wording alone keeps it. Each table also has its own version,
`OA_SHELL_EXTENSION_API_VERSION` (`oa::app::shell_extension_api_version`)
and `OA_TOTALA_EXTENSION_API_VERSION`
(`oa::app::totala_extension_api_version`). The shell's is 2, since its
session hooks are called for Kingdoms too, and Total Annihilation's is 1.
An extension checks them with `static_assert` beside the shared version.
Kingdoms' table has `OA_KINGDOMS_EXTENSION_API_VERSION`.

Version 15 takes in the OA UI kit's public headers, `oa/ui/kit/*.hpp`, and
the registrations and services the table names. The header's history
states the rule for them: a change to a kit header before 0.8.0, the first
release that carries version 15, keeps 15, and the engine's own followers
and test extensions follow it in the same change; from 0.8.0 on, any change
to a kit header raises the version. The kit stays provisional all the same
([ui-kit.md](ui-kit.md#provisional-until-it-is-stable)).

Version 16 adds [`run_mutators`][ext]. It tells an extension how many
mutators the run plays, their ids in order, and the simulation hash the run
would have without them. That hash is 64 lower-case hexadecimal digits and
equals [`simulation_hash`][ext] when none play. The two read the same
profile and the same mutator digest, so they agree at the moment of the
call. A running match keeps both until it ends. It is not a hook.

Version 17 adds [`hear_remote_seat_chat`][ext]. It hands a chat line from
another machine to the computer seats on this machine that the line
reached. A null line, and a call while no match runs, hand nothing on.
It is not a hook.

Version 18 adds the kit's keycaps, chord chips, keyboard and mouse
pictures, key tints and marks, and the hold ring. It is not a hook.

Version 19 is Kit 2's look in the kit's headers: `Metrics` gains the type,
spacing and shape scales and Kit 2's control sizes, the theme its new
tokens, and the kit a danger button, information and brand pills, a
paused progress bar, a main-block keyboard picture, a header height, and a
question's callouts, line boxes and quiet button with the update pill; and
the Modern look's faces (`kit::Fonts`' `modern` member, the text functions
that choose a face, the text-font `Style`'s family and two weights). An
extension built against 18 reads `Metrics` and `Fonts` at the wrong places.
It is not a hook.

Version 20 adds four members to `ExtensionControl`, the record an
extension's screen gives of each control: `masked` and `text_length` for a
masked field, whose `text` stays empty, and `scroll_up` and `scroll_down`
for the controls that scroll a list. It adds four calls, none of them a
hook: [`answer_multiplayer_entry`][ext] answers MULTI when an extension
took the press before the menu did; [`defer_inactive_loop_release`][ext]
holds off the inactive-loop check's release; and
[`post_extension_note`][ext] and [`take_extension_notes`][ext] pass short
notes to a program driving the game.

Version 21 adds the accessibility fields on a control: its role, label,
description, value, range, place in a set, shortcut, live announcement and
the states chosen, expanded, pressed, hidden and modal, and the same facts
on the kit's automation entries. The kit's `kit::Control` gains `label`,
`search`, `place` and `set_size`, placed before `parts`, and the kit gains
`kit::AccessRole`. It is not a hook. The Boneyards module sets `hidden` on
its planets while a console covers the map.

Version 21 also adds eight hooks, after `release_runtime`, for a replay the
viewer is watching. `replay_frame` runs one frame in place of the match
clock, and `replay_hold` forgets the time an open menu held.
`replay_play`, `replay_pause`, `replay_set_speed`, `replay_step_speed` and
`replay_seek` are the viewer's controls. `replay_state` is the first hook
to fill what a caller reads (`ReplayPlaybackView`). `ReplayFrameHost` is
how that frame steps, draws and stops the match. None of these is on
`ReplayHooks`, which a director's playback fills.

Version 21 also adds the rectangle where an extension window's art takes
the press: `press_x`, `press_y`, `press_width` and `press_height` on
`ExtensionWindow`. A width or a height of zero means the window states no
such place. A screen button that lies wholly inside it is listed hidden,
and stays enabled as the screen reported it. It is not a hook.

Version 21 also adds `ScreenServices::main_menu_order_owns_key`. The
main-menu overlay calls it before its own windows see a key. Nonzero means
the host owns that key: the overlay drops its focus and passes the key on.
The engine fills it. No extension fills it. It is not a hook.

Version 22 adds `path` to `RecordingInput`, the recording the engine asks
[`open_recording`][ext] to replay. The engine names a replay file by its
path, with only the file's first bytes in `bytes`, enough to tell what it
is, and the extension reads the file as its replay reaches it, so a
recording of any length is replayed without being held. A director's
bundle still hands its recording over as bytes, with `path` null. It is not
a hook.

Version 23: the kit's colour tokens read the active tone set, Total
Annihilation, Kingdoms or neutral. It is not a hook.

Version 24 moves nine hooks off `Extension` onto `ShellExtension`:
`take_option`, `check_options`, `switch_handler`, `text`, `startup`,
`ready`, `shutdown`, `frame` and `release_runtime`. No hook was added, and
no hook is a member of both tables. The lifecycle hooks take
`ShellSession*` in place of `Runtime&`. `switch_handler` returns
`const ShellSwitchHandler*`. `command_line::SwitchHandler` is that type.
An extension chooses one table with `GAME`, or fills both with
`SHELL_INIT`, as [Registering one](#registering-one) says. An extension
built against version 23 stops at the `static_assert` below.

Version 25 puts RGB drawing in `oa/ui/kit/artless.hpp` and the list of
characters a bitmap font draws in `oa/ui/kit/text.hpp`. Both hook tables
stay the same. The menu headers still expose the same names.

Version 26 adds two screen services. `focus_chosen` tells whether Return
presses the control the player chose, even after the ring disappears.
`dialog_opened` gives a newly shown panel the opening focus rule.

Version 27 defines `ShellSession`: the game that plays and what that game
keeps for the session. The hooks, their order and their parameters stay
the same. An extension reads a Total Annihilation session through
[`session_runtime`][ext], which throws for another game's, and no longer by
a cast of the handle. `ExtensionList` is a template over the table, and
`shell_session` is gone.


Version 28 hands the kit's colours to a screen as data. A colour token names
a tone, and [`kit::Canvas::tones`](../../src/ui/kit/include/oa/ui/kit/canvas.hpp)
is the table its value is read from. The canvas a hook draws on carries the
playing game's table; `canvas.rgba(token)` is a token's red, green, blue and
opacity. The setter for the active tone set of version 23 is gone.

An extension states the version it follows, so that a build against a
table of another version stops until its author has read the change. The
automation endpoint's fixture window
([window_fixture.cpp](../../src/totala/app/automation/window_fixture.cpp)) does it
so:

```cpp
// Version 24 moves take_option, text and startup onto the shell table.
// This extension fills both tables. No hook was added.
// Version 25 moves RGB drawing into the kit and keeps both hook tables.
// Version 26 adds focus_chosen and dialog_opened to ScreenServices.
// Version 28: the kit's colour tokens name tones, and the canvas an extension
// is handed carries the table they are read from. No hook was added.
constexpr uint32_t kExtensionApiVersionFollowed = 28;
static_assert(
    oa::app::extension_api_version == kExtensionApiVersionFollowed,
    "the engine's extension table changed: follow its change, then raise "
    "kExtensionApiVersionFollowed"
);
static_assert(
    oa::app::shell_extension_api_version == OA_SHELL_EXTENSION_API_VERSION,
    "the shell extension table changed: follow its change"
);
static_assert(
    oa::app::totala_extension_api_version == OA_TOTALA_EXTENSION_API_VERSION,
    "the Total Annihilation extension table changed: follow its change"
);
```

The macro serves an extension that builds against more than one engine
and tests the version with `#if OA_EXTENSION_API_VERSION >= 15`.

## Threads, ownership and errors

**Threads.** The engine calls every hook on the thread that runs `main()`,
and the services table and the check host are called on that thread too.
The functions an extension calls say which may come from any hook and
which from any thread: the modern text calls (`modern_text_chain`,
`modern_text_layout`, `modern_text_pixels`) may be called from any thread,
and take turns with the faces.

**Ownership.** The extension owns the `context` of each table it fills. The
engine passes that pointer back unchanged to the hooks of that table. A
shell extension keeps its shell context until the process exits. An
extension that fills both may hand each table its own context. The release
function a registration names, when it is not null, frees the Total
Annihilation context when that game shuts down. It must not free a pointer
the shell hooks still use. The shell context is not released then. A
pointer or a reference a hook receives is valid for that call only, unless
the hook's documentation says otherwise: the `ShellSession*` given to
`startup` lives until the run returns, a `ScreenContext`'s host and
services may be kept while the runtime lives, and the hosts that
`console_host` and `team_panel_host` fill keep their addresses as long as
the runtime. What a registration names (a screen's state, a page's rows, a
kit screen's name and model) must live as long as the runtime. A text a
hook returns stays the extension's and is read at once. A notice or a
prompt request is copied when it is queued.

**Errors.** A hook reports bad input by throwing `std::runtime_error`, as
the engine's own code does. The engine calls every hook through one guarded
call, `call_hook` ([hook_call.hpp][calls]), which catches whatever the hook
throws before it reaches engine code. What follows is the hook's handling,
which its `///` block states and `hook_call.hpp` lists:

- **raised:** the engine raises the hook's message as its own error at the
  call. Mostly that ends the game, which prints
  `open-annihilation: <message>` and exits with status 1. A match start the
  front end falls back from (a campaign mission, a skirmish started from its
  setup, a saved game loaded from the load dialog, the in-game restart) is
  abandoned instead, and the front end runs on, its status line showing the
  message. Every hook not named below is raised.
- **reported:** the engine writes one line,
  `open-annihilation: extension hook <hook>: <message>`, to standard error
  (the game's log when it plays), and carries on mostly as it does when the
  hook is null. The same line again is written only when its count reaches a
  power of two, with the count. These are `simulation_step`, `player_gone`,
  `message_hooks`, `match_event`, `draw_loading`, `draw_match_hud`,
  `draw_match_overlay`, `pause_changed` and `load_progress`.
- **must not throw:** `speed_changed`, `app_mode_set`, `release_runtime`,
  the hooks of a replay (`ReplayHooks`), and the replay viewer's hooks
  `replay_frame`, `replay_hold`, `replay_play`, `replay_pause`,
  `replay_set_speed`, `replay_step_speed`, `replay_seek` and `replay_state`.
  One that throws all the same is reported, and the engine carries on as for
  a null hook.

When several extensions fill a hook, those after the one that threw are not
called for that call.

## Screens and overlays

From `register_screens` an extension adds to the runtime's
`ScreenRegistry` ([screen_registry.hpp][reg]), as the engine's own screen
packages do:

- a screen, a `ScreenDesc` with an id from `kFirstPackageScreen` up, its
  GUI assets and its `enter`, `leave`, `event`, `tick` and `draw`
  (`screen_register`);
- an overlay over every screen or one, an `OverlayDesc` drawn in ascending
  `z` and given input in descending `z`, before the screen itself
  (`overlay_register`);
- a handler for a step or a query of the front end's dispatcher
  (`step_register`, `query_register`);
- a kit screen, a `KitScreenDesc` ([screen_registry/kit.hpp][regkit]) laid
  out with the OA UI kit and hosted by the engine's OA layer
  (`kit_screen_register`, version 15; [ui-kit.md](ui-kit.md#a-kit-screen)).

A registration the registry refuses stops the start once the hook returns,
with "screen registration rejected: <name>", the name of the first one it
refused. Settings pages are registered by a hook of their
own, `register_settings_pages`, called right after `register_screens`
([ui-kit.md](ui-kit.md#a-settings-page)).

Each callback receives a `ScreenContext`: the assets, the frame's surface,
the match (null outside one), the input during an event, the screen shown,
and the host and the services table. Event callbacks return nonzero to
consume the input. [src/totala/app/README.md](../../src/totala/app/README.md#adding-a-screen-or-overlay)
walks through adding a screen or an overlay step by step.

## The services table

`ScreenServices` ([screen_registry.hpp][reg]) is the engine's table of
services, reached through a `ScreenContext`'s `services`, with its `host`
as each entry's first argument. Its host and services stay the same while
the runtime lives, so an extension may keep them from an overlay's
`create` and use them outside its callbacks, on the main thread.

| Entries | What they do |
|---|---|
| `request_screen`, `run_frontend`, `set_frontend_signal`, `set_frontend_state` | move the front end: show a screen, run a pass of its dispatcher once the current event or frame is handled, set its signal and state bytes |
| `close_main_menu_panel`, `reload_main_menu_panel`, `set_main_menu_overlay` | take the main menu's panel away, load it again, or say that an overlay with buttons of its own stands on the main menu |
| `play_sound`, `play_sound_alternate`, `stop_sounds`, `register_sound` | play a registered sound, play one on the menu music's route, stop every sound, register a sound file under a name |
| `read_number`, `write_number`, `read_string`, `write_string` | read and write the preferences; `read_string` with a null section reads a whole key, as a Settings page's row binds one (version 15) |
| `set_status`, `set_text_input`, `current_tick`, `pointer_position` | set the status line, start or stop text input, read the front end's clock and the pointer |
| `quit` | end the run once the current event or frame is handled, leaving a running match first, with a reason and an exit status |
| `open_kit_screen`, `show_notice`, `ask_prompt` | open a registered kit screen by name, and queue a notice or a prompt with the engine's own (version 15; [ui-kit.md](ui-kit.md#notices-and-prompts)) |

Each entry's comment in the header says when it acts and what it reads.

## The hooks

The shell table holds the command line and the session's life. The Total
Annihilation table holds the screens, the front end, the match, drawing
and recordings. Each paragraph names a group of hooks; every hook's own
block in its header says when it is called, what it is given, what it
answers and how its errors are handled.

**The command line, on the shell table.** [`take_option`][shell] takes a
long option the engine does not know, with its values and the
`option_effect` bits it implies; [`check_options`][shell] checks the
options taken, as a whole; [`switch_handler`][shell] returns the handler
of the game switches the extension takes; [`text`][shell] words the usage
`--help` prints and the reason `-r` stops the start.

**The session, on the shell table, and registration, on the Total
Annihilation table.** [`startup`][shell] starts the extension's part of
the session as it is built; [`register_screens`][ext] registers its
screens, overlays, dispatcher steps and kit screens;
[`register_settings_pages`][ext] its Settings pages; [`ready`][shell]
finishes its start once every screen exists, before the preferences load;
[`frontend_entry`][ext] gives the front end's launch values (the game name
and the nickname); [`frontend_states`][ext] names front-end states the
extension runs in place of the engine's.

**Runs and frames.** [`run_mode`][ext] offers the extension a run of its
own at three points of the run; [`start_scene`][ext] starts an interactive
run's first scene; [`frame`][shell] does its work at three stages of every
frame (`FrameStage`); [`close_requested`][ext] answers the window's close
button or the system's quit; [`app_mode_set`][ext] reports each
application mode the front end sets; [`shutdown`][shell] stops its work
once the main loop ends; [`release_runtime`][shell] frees what it keeps
for a session as that session is destroyed. In Kingdoms' sessions
`startup`, `ready`, `frame`, `shutdown` and `release_runtime` come in that
order, at the points their blocks name.

**The main menu and the front end.** [`select_multiplayer`][ext] chooses
what MULTI does, and may take the game over; [`frontend_game`][ext] returns
the front end's Game block, which the extension then keeps;
[`keep_stored_password`][ext] tells the preferences write whether to keep
the stored password; [`check_multiplayer_menu`][ext] runs
`--check-multiplayer-menu` in place of the engine's check;
[`state`][ext] returns the `extension_state` bits of the running game
(a multiplayer session, a shared match, a replay, a watcher).

**The match.** [`match_game`][ext] writes the launch values the extension
owns into a new match's Game block; [`simulation_step`][ext] runs a
pending simulation step itself; [`outcome_ready`][ext] holds a finished
match on its outcome; [`match_event`][ext] follows a match's life
(`MatchEvent`); [`player_gone`][ext] announces a player who lost the last
unit; [`give_resources`][ext] moves a console gift itself;
[`disconnect_text`][ext] words the end-of-game screen's disconnect reason;
[`return_label`][ext] names the match's return in its menus;
[`pause_changed`][ext] and [`speed_changed`][ext] report the Pause key and
the game speed the local player set; [`message_hooks`][ext],
[`console_host`][ext] and [`team_panel_host`][ext] fill the extension's
part of the message log's hooks, the console's host and the team panels'
host; [`check_console`][ext] checks the extension's console commands in
the navigation check.

**Drawing.** [`draw_loading`][ext] draws over the loading screen and
[`load_progress`][ext] follows its rows; [`draw_match_hud`][ext] draws the
extension's readouts in the HUD pass, over the side panel and the bars;
[`draw_match_overlay`][ext] draws over the battlefield through the
`MatchOverlay` painter, whose calls include the kit's text, chips, progress
bars and hover card from version 15
([ui-kit.md](ui-kit.md#drawing-in-a-match-overlay)).

**Recordings.** [`open_recording`][ext] opens a recording a director script
names and replays it into a match the engine steps one tick at a time,
through the `ReplayHooks` the extension fills.

**Functions an extension calls.** From version 14 the header also declares
functions an extension calls; none is a hook, the engine does not call
them, and no extension fills them: [`player_folder`][ext],
[`set_unit_limit`][ext], [`keep_running_while_inactive`][ext],
[`web_address_available`][ext] and [`open_web_address`][ext], the modern
text calls ([`modern_text_chain`][ext], [`modern_text_layout`][ext],
[`modern_text_pixels`][ext], [`message_log_text_size`][ext],
[`game_text_preferences_of`][ext], [`game_text_preferences`][ext],
[`set_focused_text_field`][ext]), [`read_game_file`][ext],
[`set_extension_window_source`][ext], [`extension_clock`][ext],
[`simulation_hash`][ext], from version 16 [`run_mutators`][ext], and from
version 17 [`hear_remote_seat_chat`][ext].

## The automation endpoint for an extension's windows

A program on the same machine can drive the game through the automation
endpoint ([docs/automation.md](../automation.md)), which lists the screen's
controls by name. Windows an extension draws itself are shown to it through
[`set_extension_window_source`][ext]: the extension registers a source,
which the endpoint calls on the main thread whenever the program asks for
the controls. The source appends `ExtensionWindow`s, each a name and its
`ExtensionControl`s (a kind, a place on the canvas, its state, text and a
list's rows), and the endpoint lists them ahead of the screen's own
controls, since they take the pointer over it. A window may also state the
rectangle where its art takes the press. A screen button that lies wholly
inside that rectangle is listed hidden, and stays enabled. A null source removes it,
and at most 16 are kept. [`extension_clock`][ext] is the clock an
extension's idle work follows, so that a run the program drives advances it
by a fixed step each frame.

Pages, screens, notices and prompts built with the kit need no source: the
endpoint lists them under the OA layer's names
([ui-kit.md](ui-kit.md#automation-names)).

## Testing an extension

The engine tests its boundary with test extensions of its own, under
[tests/extension](../../tests/extension), which only a build configured
with `-DOA_RECORD_EXTENSION_HOOKS=ON` combines:

- the recorder, which fills every hook of both tables but the two that
  network play fills, and the follower, whose library links the recorder's.
  `extension-hooks-options` and, over the installed game,
  `extension-hooks-game` check that the game calls every hook of both in the
  order the rules set. The shell probe, registered with `GAME shell` and
  listed last, records each shell hook as `shell.<hook>` and takes nothing.
  Those checks require that record in every run that recorded the hook.
  The recorder's Kingdoms half does the same for Kingdoms, and
  `games-extension-hooks`, over both games' files, checks the order of the
  calls in runs of Kingdoms and in a process that plays Total
  Annihilation, Kingdoms and Total Annihilation again;
- the automation endpoint's fixture window, which
  `native-automation-extension-windows` drives through the endpoint;
- the Kit fixture ([kit_fixture.cpp](../../tests/extension/kit_fixture.cpp)),
  which uses the OA UI kit through the table alone: a Settings page, a kit
  screen, a prompt and the overlay's kit calls. `extension-kit` drives it
  through the automation endpoint in 640x480, 1280x720 and 1920x1080
  windows, and finds its chip in a headless match's frame.

Every build also runs `app-extension-list`, which checks each rule of the
combined tables over two test extensions, and `extension-game-activation`,
which checks that a Total Annihilation extension stays unfilled and holds
no state while its list is stopped, and that a session's hooks are called
for the extensions of that session's game alone;
`app-hook-call`, which throws from
a hook of each handling; `hook-calls`, which fails when engine code calls a
hook pointer other than through `call_hook`, or calls a hook nowhere, and
when a session hook is not called for both games; and
`extension-layout-mismatch`, a unit that sees `Runtime` with members the
game does not have, which must fail to link.

An extension's own tests can take the same road. A build of the game with
the extension registered runs it on the dummy drivers (`SDL_VIDEO_DRIVER`
and `SDL_AUDIO_DRIVER` set to `dummy`) with `--fark`, and a test drives it
by control name through the endpoint, as
[check_kit_fixture.py](../../tests/extension/check_kit_fixture.py) does.
`--headless-check` with `--match-ticks` and `--snapshot` runs a match
without a window and writes its frame, in which the test finds what the
extension drew over the battlefield.
[testing.md](../development/testing.md#the-kit-for-an-extension) describes
these checks, and [src/totala/app/README.md](../../src/totala/app/README.md#extensions)
what each test extension fills.

## Version history

One line per version; the paragraphs of
[src/totala/app/README.md](../../src/totala/app/README.md#extensions) and the history in
[extension.hpp][ext], beside `OA_EXTENSION_API_VERSION`, describe each.

- 1: the table before the layered layout.
- 2: the layered layout's names, `oa/app/extension.hpp` among them
  ([extension.hpp][ext]).
- 3: `select_multiplayer` in place of `offers_multiplayer`
  ([extension.hpp][ext]).
- 4: `post_message`'s sender, `console_host` at each match start, and
  `draw_match_overlay` ([extension.hpp][ext]).
- 5: `pause_changed`, `load_progress` and `team_panel_host`
  ([extension.hpp][ext]).
- 6: `close_requested`, the services `quit`, `stop_sounds`,
  `play_sound_alternate` and `run_frontend`, and `query_register`
  ([extension.hpp][ext]).
- 7: `speed_changed` and `app_mode_set` ([extension.hpp][ext]).
- 8: several extensions, each with its own init, combined by the rules;
  `return_label` and `keep_stored_password` ([extension.hpp][ext]).
- 9: `open_recording`
  ([src/totala/app/README.md](../../src/totala/app/README.md#extensions)).
- 10: every hook called through `call_hook`
  ([src/totala/app/README.md](../../src/totala/app/README.md#extensions)).
- 11: `release_runtime`
  ([src/totala/app/README.md](../../src/totala/app/README.md#extensions)).
- 12: `option_effect::remote_controlled`
  ([src/totala/app/README.md](../../src/totala/app/README.md#extensions)).
- 13: `FrameStage::presented`
  ([src/totala/app/README.md](../../src/totala/app/README.md#extensions)).
- 14: the functions an extension calls
  ([src/totala/app/README.md](../../src/totala/app/README.md#extensions)).
- 15: the OA UI kit
  ([src/totala/app/README.md](../../src/totala/app/README.md#extensions),
  [ui-kit.md](ui-kit.md)).
- 16: `run_mutators`
  ([extension.hpp][ext]).
