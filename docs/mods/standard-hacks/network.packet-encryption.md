# Packet Encryption

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `network.packet-encryption` |
| Games | Total Annihilation |
| Area | Network (`network`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Once a network game runs, each player's packets are encrypted for the players who can read them. It is the encryption the original recorder uses with its launcher, and it needs no launcher here.

![Diagram: host and player exchange public keys, the host sends the game key encrypted to that player, and packets then travel encrypted with a count at the end](images/network.packet-encryption.png)

## Configuration example

```yaml
hacks:
  recorder.ta-demo-recorder: true
  network.packet-encryption: true
```

## Details

### Behaviour

**Agreeing on a key.** From the battle room on, each machine sends a hello with a fresh X25519 public key and a random salt. The host makes a random game key and sends it to each player who says hello, encrypted to that player alone. A player who has it says so to the others. The messages go out a few times, a second apart, and again when someone new says hello.

**Encrypting.** Once the match runs, a packet to one player is encrypted when that player has said they have the key. A packet to everyone is encrypted only while every other machine has it. All other packets go plain, so players without the hack, and original clients that run without their launcher, play as before.

- A computer player's packets always go plain, and the player who runs it answers for its machine.
- An encrypted packet whose sender's key is not known is dropped, and counts as lost.
- When the system gives no random bytes, packets stay plain.

**`send-key-copy`.** The original recorder's host also sends a copy of the game key, encrypted to a public key built into every copy of that recorder: the platform key. Whoever holds the matching private key can read the whole game from it. Players' machines ignore the copy, and nothing in the game needs it. It goes out only when all of these are so:

- the profile sets `send-key-copy`;
- this machine hosts;
- a launcher started the game: from a launch file with `-c` or `--launch`, one piped in or one the system opens, or with [`--platform-key`](../../command-line.md#launch-settings) on the command line.

The launch can name another key, or `none`, in `game.platform-key`, in `platformkey` of a launcher's settings file, or with `--platform-key`. Without one, a launch file uses the recorder's own key. A game started any other way sends no copy. When a copy went out, the log names its key as the game ends.

### What it protects

It keeps a game's packets from being read on the way. Every game has new keys from the system's random bytes, every player has a key of their own, and no packet count is used twice under one key. It does not prove who sent a packet or that nobody changed it: the packets carry no signature, as in the original. The length of each packet and the count at its end can be read. The players of the game can read everything, as they have to.

### 3.1c behaviour

3.1c sends plain packets and has no such messages.

### Network games

All machines must use the same setting; it is part of the profile hash.

### The messages

They travel as `0xf7` records in ordinary packets. Numbers are little-endian; the length at +1 is the whole record's.

| Kind (+3) | Bytes | Content |
| --- | --- | --- |
| 1, hello | 48 | player id (4), public key (32), salt (8) |
| 2, game key | 60 | host id (4), player id (4), the encrypted game key (32), tag (16) |
| 3, key copy | 89 | `01`, host id (4), the host's public key (32), the encrypted game key (32), tag (16) |
| 4, ready | 12 | sender id (4), the id of the player told (4) |

The game key is encrypted with ChaCha20 under SHA-256 of a label, the X25519 secret and both ids. Each sender's packets use SHA-256 of a label, the game key, the sender's id and its salt. An encrypted packet has bit 7 of its first byte set, the rest under ChaCha20, and the sender's packet count, which is the nonce, as four bytes at its end.

### Interactions

- [recorder.ta-demo-recorder](recorder.ta-demo-recorder.md) has to be on: the messages are recorder records. Without it the hack does nothing.
- Recordings are written from the plain packets.

### Implementation notes

- `src/totala/netgame/match/src/packet_cipher.cpp` holds the exchange and the packets, `packet_layer_start_cipher` puts it under the session's packets, and `net_match_enter_game` starts the encrypting.
- X25519 and ChaCha20 are Monocypher's (`src/base/signing/include/oa/base/signing/key_exchange.hpp`).
- `NetOptions::platform_key` (`src/totala/app/netgame/net_options.hpp`) holds the launch's key, and `WireRules::platform_key` carries it to the session.
- Tests: `net-packet-cipher` for the exchange and who can open the copy, `netgame-launch-file` for which starts have a key.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `network.packet-encryption`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `network.packet-encryption: true` | On, every parameter at its default. |
| `network.packet-encryption: {send-key-copy: false}` | On, the parameters named set and the rest at their defaults. |
| `network.packet-encryption: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `send-key-copy` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### Every parameter at its default

```yaml
hacks:
  network.packet-encryption:
    send-key-copy: false
```
<!-- END GENERATED: schema -->
