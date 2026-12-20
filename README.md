<p align="center">
  <img src="assets/sentinel.svg" width="144" alt="Sentinel raven with a red eye">
</p>

<h1 align="center">Sentinel</h1>

<p align="center">
  <strong>Team check-ins and offline messaging for HighBoy</strong><br>
  Desktop simulator · C++17 · LVGL 9.4 · SDL2 · SQLite
</p>

<p align="center">
  <a href="#simulator-tour">Screenshots</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#roadmap">Roadmap</a>
</p>

Sentinel lets you run a four-person team on one computer. Check in as **CORVO**, send **ALFA** a direct message, then look at ALFA’s window to see exactly what arrived. You can disconnect a participant and compare delivery and read receipts from both sides.

**Desktop prototype.** Run separate device processes on the same computer or switch among four profiles in one window. The simulator runs without HighBoy hardware, ESP-IDF or a radio. Integration with [TentacleOS](https://github.com/HighCodeh/TentacleOS) and physical LoRa testing are on the [roadmap](#roadmap).

## Simulator tour

The simulator renders a **240 × 320** display. These captures use the Portuguese interface and a test conversation. The raven animation runs in real time on LVGL.

| Startup | Team overview | Conversation list |
|:---:|:---:|:---:|
| ![Animated raven appearing over a mountain skyline](assets/boot.gif) | ![CORVO viewing four connected members and four pending check-ins](assets/screenshots/team.png) | ![Group and direct conversations with ALFA selected](assets/screenshots/contacts.png) |
| **On-screen keyboard** | **Direct messages** | **Team alerts** |
| ![Writing a message to ALFA with Portuguese accents](assets/screenshots/keyboard.png) | ![ALFA reading and replying to CORVO](assets/screenshots/direct.png) | ![ECO reviewing one unread message and three pending check-ins](assets/screenshots/alerts.png) |

## Features

- **Team presence.** See who is connected, who has checked in and who is still pending. The four colored segments follow the roster order. Mint means confirmed, amber means pending and gray means disconnected.
- **Group and direct chat.** Each participant has a group thread and three direct conversations. Unread counts and drafts stay separate for each conversation.
- **Two ways to type.** Use a physical keyboard or navigate the on-screen keys with the directional controls. Insert a quick phrase, edit it and review the recipient before sending. The limit is 120 UTF-8 bytes per message.
- **Message history.** Browse sent and received messages, inspect timestamps and check delivery and read status for each recipient. SQLite retains the full history across restarts.
- **Link simulation.** Queue outgoing chat messages, disconnect devices and vary latency and packet loss. Each recipient has an independent delivery state.

## Quick start

Use Ubuntu with a graphical desktop or Windows with Ubuntu under WSLg. The build requires CMake 3.22+, SQLite 3.38+ and a C++17 compiler. The first configuration downloads LVGL 9.4.0 from GitHub.

```bash
sudo apt update
sudo apt install build-essential git cmake ninja-build libsdl2-dev fonts-dejavu-core libsqlite3-dev python3
git clone https://github.com/OCorvoexe/Sentinel.git
cd Sentinel
./tools/run.sh --pair
```

### Run two devices

The pair launcher builds once and starts **CORVO** and **ALFA** in separate windows. The title and top-right badge identify each device. Only running devices with an active link appear online. Each process checks for changes every 150 ms.

1. In **CORVO**, press **Right** for **Chat**, **Down** for **ALFA**, then **Enter** twice to start writing.
2. Type a short message and press **Ctrl + Enter**. The receipt starts at **0/1** if ALFA is online with the chat closed.
3. In **ALFA**, press **Right**, **Down**, then **Enter** to open **CORVO**. The sender's receipt changes to **1/1**. Press **Enter** again to reply.
4. Press **L** outside the editor in ALFA to simulate link loss. Check the roster in CORVO, then press **L** again in ALFA to reconnect.

Closing one window leaves the other running. To reopen a device or add a third or fourth, run `./tools/run.sh --device ALFA` in another terminal, substituting **CORVO**, **BRAVO** or **ECO** as needed. Each identity can have only one active process. All devices must use the same Linux account and data directory.

### Single-window mode

Run `./tools/run.sh` without arguments to keep all four participants in one process. Press **Tab** to switch identities. This mode uses the original history and is isolated from the independent windows.

## Controls

| Input | Action |
|---|---|
| ← / → | Switch tabs at the top level or move across the virtual keyboard |
| ↑ / ↓ | Select a contact, browse history or move between keyboard rows |
| Enter | Confirm the highlighted action, inspect a message or select a virtual key |
| Ctrl + Enter | Send the current draft from the physical keyboard |
| Backspace | Go back one level or delete the last character while typing |
| Esc | Leave the editor without sending, go back or quit from the top level |
| Tab / L | Switch participant in single-window mode / toggle the active device’s link outside the editor |
| 1 / 2 / 3 | Set the display scale to 1×, 2× or 3× outside the editor |
| B | Replay the boot animation outside the editor. Enter or Space skips it |

The five tabs are **Equipe** (Team), **Chat**, **Mapa** (Map), **Alertas** (Alerts) and **Ajustes** (Settings). Settings lets you toggle the link. Device switching is available in single-window mode. Map shows an empty state until a location source is available.

## Test the outgoing queue

1. In **ALFA**, press **L** to go offline. Send a direct message from **CORVO**. Open the message details to see **Aguarda link**.
2. Press **L** in ALFA again. CORVO automatically delivers the queued message. Opening the conversation in ALFA confirms the read.
3. In CORVO, open **Ajustes** (Settings). Select **Latência** or **Perda** with ↑ / ↓ and press **Enter** to cycle through values. Set loss to 100%, send another message, then return loss to 0% to let the next attempt through.

| Outgoing chat setting | Values | Effect |
|---|---|---|
| Latência | 0, 250, 500, 1000, 2000, 5000 ms | Minimum delay before each attempt |
| Perda | 0, 10, 25, 50, 75, 100% | Probability of dropping each attempt |

Both controls default to zero on launch and apply to the sending window. Single-window mode shares the settings across profiles. These controls model chat traffic only. Check-ins reflect current presence and go directly to online peers. Read receipts use the existing acknowledgment path.

The sender saves a separate queue entry for every intended recipient, including absent group members. Both links must be active for delivery. A dropped attempt adds 1, 2, 4 and then 8 seconds of backoff, capped at 8 seconds plus the configured latency. Changing a setting does not reset an existing timer. The simulator checks due entries every 150 ms and preserves send order for each sender–recipient pair.

The queue survives restarts. Reopen the sending device to resume retries. Pending chat messages do not expire. Each successful delivery and removal from the queue commit together, so reconnecting one member does not resend the message to everyone else. **Fila** counts pending deliveries, not unique messages. A group message sent with only two windows open may still have two pending recipients.

## Delivery and storage

Outgoing messages appear on the right. The fraction beside **EU** (Me) counts confirmed reads out of successful deliveries. For example, **1/2** means two devices received the message and one has displayed it. Open the message details to see the status of each recipient.

| Status | Meaning |
|---|---|
| **Aguarda link** | The sender or recipient is offline. The message remains in the queue. |
| **Na fila** | Waiting for an attempt. A number in parentheses counts dropped attempts. |
| **Sem entrega** | No copy or queue entry exists, for example an old undelivered message or a missed check-in. |
| **Entregue** | The recipient received a copy. The sender has no read confirmation yet. |
| **Lida** | The full text appeared on the recipient’s screen. A receipt created offline reaches the sender when the recipient reconnects. |

Previews show up to 44 characters. Longer messages require opening the details to register a read. Receipts track display events and cannot verify that a person read the text.

Data lives in `$XDG_DATA_HOME/Sentinel/Simulator/`, normally `~/.local/share/Sentinel/Simulator/`.

- **Single window** uses the original `history.sqlite3`.
- **Independent devices** start with separate histories in `devices/CORVO.sqlite3`, `devices/ALFA.sqlite3`, etc. The local simulator uses SQLite transactions to copy a message into the sender and connected recipient stores. `devices/link.sqlite3` coordinates message IDs. Linux file locks track device ownership, link state and presence, and are released when a process exits.

Drafts, link state and check-ins last only for the current session. Disconnecting a participant resets their check-in.

> **Privacy** — Direct conversations appear only for their two participants in the interface. The local databases are unencrypted and accessible to the same operating system account. Use test data.

## Development

| Path | Responsibility |
|---|---|
| [core/](core/) | Team state, conversations, delivery receipts and SQLite storage |
| [ui/](ui/) | LVGL screens, virtual keyboard and startup animation |
| [simulator/](simulator/) | SDL2 window, keyboard events and frame capture |
| [tests/](tests/) | Message routing, persistence, read receipts and input tests |
| [tools/](tools/) | Build, launch, test and artwork generation scripts |

Run the messaging, independent device, queue and headless display tests with isolated databases.

```bash
./tools/test.sh
```

To capture the interface and the 82 startup frames at 20 fps, run the test suite with an output directory.

```bash
mkdir -p build/frames
SENTINEL_PREVIEW="$PWD/build/frames" ./tools/test.sh
```

The [72 × 54 raven artwork](assets/corvo.px) is the source for the [SVG logo](assets/sentinel.svg) and the [LVGL pixel array](ui/corvo.h). After editing the artwork or palette, run `python3 tools/brand.py`. The 4.1-second [boot GIF](assets/boot.gif) is a preview exported separately from the rendered frames.

## Roadmap

These are proposed milestones. Their order may change after hardware testing.

- [x] **Independent devices** — Each participant runs in a separate process with its own message store.
- [x] **Delivery under poor conditions** — Simulate latency and packet loss, queue outgoing messages and prevent duplicate deliveries during retries.
- [ ] **Team management** — Add editable profiles, custom groups and configurable check-in intervals.
- [ ] **Security** — Authenticate devices and protect messages in transit and at rest.
- [ ] **Location sharing** — Add opt-in position sharing, timestamps and meeting points once a GPS source is available.
- [ ] **HighBoy integration** — Validate the TentacleOS SDK, physical buttons, display, storage and LoRa delivery on real devices.
