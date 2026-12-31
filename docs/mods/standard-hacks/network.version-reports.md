# Version Reports

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `network.version-reports` |
| Games | Total Annihilation |
| Area | Network (`network`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

In the battle room any player can type `.crcreport` to see what every machine runs: its program, and the mod's main archive with a checksum. When one player's archive differs from the others', it shows at once, before the game starts.

![The battle room's messages after Ben typed `.crcreport`: on the left, Total Annihilation 3.1c, the line is only chat; on the right, Open Annihilation, two lines follow, one for Ben and one for Anna, each with the program, the main archive's name and its checksum.](images/network.version-reports.png)

*`.crcreport` in the battle room: chat and nothing more in 3.1c, and a line for each machine with the hack. The checksums agree, so both play the same archive.*

## Configuration example

```yaml
hacks:
  recorder.ta-demo-recorder: true
  network.chat-extension-channel: true
  network.version-reports: true
```

## Details

### Behaviour

**Asking.** Each of these lines, typed in the battle room, first says this machine's own line to everyone and then asks every other machine for theirs. The room's CRCREPORT button says `.crcreport`.

| Command | Request | Asks for |
| --- | --- | --- |
| `.tdreport` | 3 | the display library |
| `.gp3report` | 4 | the revision archive |
| `.tpreport` | 5 | the recorder library |
| `.exereport` | 6 | the program |
| `.crcreport` | 7 | everything |

**Answering.** A machine answers a request in the battle room and in the game, each kind at most once a second, with a chat line that everyone sees:

| Request | Line |
| --- | --- |
| 4 | `*** <player> uses <archive> CRC=<checksum>` |
| 7 | `<player>: <program>, <archive> <checksum>` |
| 3, 5, 6 | `*** <player> uses <program>` |

The archive is the one the profile's `layout.revision-archive` names, and its checksum the CRC-32 of the whole file in hexadecimal, without leading zeros. Open Annihilation is one program, so it names itself where the display library, the recorder library or the program is asked for. Without a mounted archive the program is named in its place. A line is cut at 63 characters.

**The request.** It is a 65-byte chat record on the chat extension channel, which 3.1c shows as nothing: `05 00 2b`, the 16-bit word 0x41, the request, and zeros.

### 3.1c behaviour

3.1c has no such commands or requests: a command is only chat.

### Network games

Machines may differ in this setting. One without it does not answer in the battle room; with [network.vercheck](network.vercheck.md) it still names its program in the game.

### Interactions

- It needs [network.chat-extension-channel](network.chat-extension-channel.md) with `framing: sub-id-dispatch`; without it, it does nothing. The commands are read with [recorder.ta-demo-recorder](recorder.ta-demo-recorder.md) only.

### Implementation notes

- `version_report_line` and `version_report_due` in `src/totala/netgame/wire/recorder_session.cpp` write the line and keep the limit.
- `ask_version_reports` and `answer_version_request` in `src/totala/ui/frontend-multiplayer/src/battleroom.cpp` are the battle room's, `handle_integrity` in `src/totala/netgame/match/src/net_match.cpp` the game's.
- `version_archive` in `src/totala/app/netgame/runtime_net.cpp` reads the archive's checksum.
- Tests: `ui-multiplayer-lobby`, `net-match` (`integrity_report_request_is_answered`), `netgame-wire-rules` (`every_rule_maps`) and `native-net-unit-checks`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `network.version-reports`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `network.version-reports: true` | On. |
| `network.version-reports: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  network.version-reports: true
```
<!-- END GENERATED: schema -->
