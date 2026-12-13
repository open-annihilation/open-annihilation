# Kingdoms extension table

The versioned table a Kingdoms build fills while Kingdoms is running: the War Room entry, a lobby launch, a battle hand-over and an end-of-game report.

The public header is [`oa/kingdoms/app/extension.hpp`](../include/oa/kingdoms/app/extension.hpp), namespace `oa::kingdoms::app`, version `OA_KINGDOMS_EXTENSION_API_VERSION`. The game calls the hooks through [`hook_call.hpp`](../include/oa/kingdoms/app/hook_call.hpp). `oa-kingdoms-app` compiles the table (`src/kingdoms/app/src/extensions.cpp`). An extension reaches the header by linking `oa-kingdoms-app-extension` (`oa::kingdoms::app::extension`), which publishes that include. The target adds no sources.

A library registers with [`oa_add_extension`](../../../../cmake/OaExtensions.cmake) and `GAME kingdoms`. `INIT` is `void <init>(oa::kingdoms::app::Extension* table)`. `SHELL_INIT` on that registration fills the shell table, which stays active for the process; the Kingdoms init runs only while Kingdoms is running. The library links `oa-kingdoms-app-extension` and does not link `oa-kingdoms-app`: the game links both, and linking the app from the extension would be a cycle.

With no extension registered, the War Room entry stays on the connection screen. The player is told "The War Room is not in this build." The start activates the table for the menu run ([../README.md](../README.md)).

The test `kingdoms-app-extension` checks the empty build, a test extension called only while the list is running, and the order the hooks are combined.
