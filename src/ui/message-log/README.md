# Message log

`oa-ui-message-log` (`oa/ui/message_log.hpp`) places the lines of a battle's
message log. `message_log_places` answers with one place, the game's own, or
with the places [ui.chat-layout](../../../docs/mods/standard-hacks/ui.chat-layout.md)
asks for: the whole log moved, or the players' chat moved and the game's
messages left where they were. The caller gives the battlefield, the place its
game starts the log at and the height of a row, and draws the lines itself.
