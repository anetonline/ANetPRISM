# Installing ANetPRISM

## 1. Copy the files

Unpack the archive for your system into a folder of its own, for example
`/sbbs/xtrn/anetprism/` (Linux, FreeBSD, macOS) or `C:\sbbs\xtrn\anetprism\` (Windows).

| Archive | Use on |
|---|---|
| `anetprism_v1.2.1_linux-x64-static.tar.gz` | 64-bit Linux (any distribution - no libraries needed) |
| `anetprism_v1.2.1_linux-arm64-pi.tar.gz` | Raspberry Pi 3 or newer running 64-bit Raspberry Pi OS, other ARM64 Linux |
| `anetprism_v1.2.1_win64.zip` | 64-bit Windows |
| `anetprism_v1.2.1_win32.zip` | 32-bit Windows, or if the 64-bit one won't start |
| `anetprism_v1.2.1_freebsd-x64.tar.gz` | 64-bit FreeBSD 14 or newer (no libraries needed) |
| `anetprism_v1.2.1_macos.tar.gz` | macOS 11 or newer, Apple silicon or Intel |

Except on Windows, make sure the program is executable: `chmod +x anetprism`.

The macOS program isn't signed with an Apple developer certificate. If macOS
refuses to open it after a download, run this once in its folder:
`xattr -d com.apple.quarantine anetprism`.

The door must be started **in its own folder** (the "start-up directory").
It creates a `data/` folder there for players and scores; the BBS user the
door runs as needs write access to it.

## 2. Add it to your BBS

ANetPRISM reads a **DOOR32.SYS** drop file and talks to the caller's
socket through it. Pass the drop file with `-D`.

### Synchronet

**The quick way:** put the files in `xtrn/anetprism`, go to Synchronet's `exec`
directory and run (`./jsexec` on Linux and other Unix systems)

    jsexec install-xtrn.js ../xtrn/anetprism

or, as sysop while online, `;exec ?install-xtrn ../xtrn/anetprism`. It reads the
door's `install-xtrn.ini`, asks which section you want it in, and adds it with
the settings below. If ANetPRISM is already on your menu you don't need this:
just replace the program.

**By hand**, in SCFG > External Programs > Online Programs:

| Setting | Value |
|---|---|
| Name | `ANetPRISM` |
| Internal Code | `ANETPRSM` |
| Start-up Directory | `../xtrn/anetprism` |
| Command Line | `anetprism%. -D %f` |
| Multiple Concurrent Users | Yes |
| Native Executable/Script | Yes |
| BBS Drop File Type | DOOR32.SYS |
| Place Drop File In | Node Directory |

Synchronet turns `%.` into `.exe` on Windows and into nothing elsewhere.

Either way Synchronet runs a native door works: with the caller's socket
named in DOOR32.SYS, or with the door's standard input/output connected to
the caller (DOOR32.SYS then says comm type 0, handle -1, and ANetPRISM
uses stdio). Leave "Pause After Execution" off.

### Mystic

**Linux:** use menu command `DD` (Exec external program) with a
**DOOR.SYS** drop file. Mystic's DOOR32.SYS doesn't work with doors on
Linux.

| Setting | Value |
|---|---|
| Command | `DD` (Exec external program) |
| Data | `/mystic/doors/anetprism/anetprism -D %PDOOR.SYS` |

Use your door's real path, and keep `DOOR.SYS` in capitals, the way
Mystic writes it.

**Windows:** menu command `D3` (DOOR32 door), data
`C:\mystic\doors\anetprism\anetprism.exe -D %Pdoor32.sys`.

Mystic starts doors in its own folder rather than the door's. Since 1.0.4
ANetPRISM notices and moves into the folder its program is in, so no
wrapper script is needed. (Earlier versions didn't: the lobby said it
wasn't set up, and players were saved in a `data/` folder under Mystic's
folder. If you ran one of those, see "Moving from 1.0.3 or earlier on
Mystic" below.)

#### Moving from 1.0.3 or earlier on Mystic

Those versions kept their players in Mystic's own `data/` folder. Mystic
doesn't use these names, so they're ANetPRISM's:

    players/   names.dat   names.lock   scores.tsv   scores.lock
    interbbs-*.tsv   interbbs-outbox.tsv   interbbs-sync.cursor
    interbbs-sync.log   interbbs-sync.lock (a folder, if left over)

With no one playing, move them into the door's `data/` folder (create it
if needed), replacing anything there, then install 1.0.5 or later. (1.0.4 would still use a `players/` folder it
found in Mystic's `data/`; 1.0.5 never does.)

### ENiGMA 1/2

```
anetprism: {
    module: abracadabra
    config: {
        name: ANetPRISM
        dropFileType: DOOR32
        cmd: /path/to/anetprism/anetprism
        args: [ "-D", "{dropFilePath}" ]
        cwd: /path/to/anetprism
        io: stdio
    }
}
```

It has to be `io: stdio`: with `io: socket`, callers see a blank screen.

### Other BBS software

Anything that writes DOOR32.SYS (or another drop file OpenDoors reads:
DOOR.SYS, DORINFO1.DEF, CHAIN.TXT, SFDOORS.DAT, ...) will work. Point `-D`
at the drop file. Some systems write DOOR32.SYS with comm type 2 and handle
-1 to mean "use standard input/output"; ANetPRISM recognises that and uses
stdio instead of a socket.

## 3. Try it locally

    ./anetprism -L          (Windows: anetprism.exe -L)

starts a local session in your own terminal (an 80x24 or larger window).
To see the mouse, sound and music locally on Linux, run it inside
SyncTERM: `syncterm "shell:./play.sh"`, with a `play.sh` in the door's
folder containing:

    #!/bin/sh
    export LC_ALL=C
    exec ./anetprism -L

(`LC_ALL=C` keeps the output CP437, which SyncTERM expects.)

## Players and scores

Everything lives in `data/` and is shared by every node:

- `data/players/` - one small text file per player: story progress,
  upgrades, shards, career points, Daily Prism and Gauntlet bests,
  settings. While someone plays, a `.lock` folder beside their file stops
  the same player from entering on two nodes at once. A lock left by a
  crashed session clears itself (the process that held it is gone).
- `data/scores.tsv` - the local Hall of Fame.
- `data/names.dat` - which name each caller plays under.

**Names.** The first time a caller enters, if the BBS gave both an alias
and a different real name, they are asked which one to play under, once.
To have someone asked again, delete their line from `data/names.dat`.

A caller who drops mid-battle keeps everything they had before that
battle.

## InterBBS scores and the lobby (optional)

ANetPRISM joins the **A-Net Score Hub**, https://scores.a-net.online (the
same hub PUMPKO, ANetRACE and ANetFLIGHT use). With it, the Hall of Fame
gets three InterBBS boards - **career points**, **today's Daily Prism**
and **the Gauntlet** - and callers can open **the A-Net lobby** (C, from
anywhere in the game) to chat with players of every A-Net door on every
board.

**Turn it on** from the door's folder, once:

    ./anetprism --enroll "Your BBS Name"     (Windows: anetprism.exe --enroll "Your BBS Name")

Use the same 1-20 character BBS name you use everywhere else. This
registers your BBS with the hub and saves a private credential in
`hub/sync.json` (Linux: readable only by you). That's all. Never publish
or share that file.

- **Already enrolled for another A-Net door?** The hub won't enroll the
  same BBS name twice. Copy that game's `hub/sync.json` into ANetPRISM's
  `hub/` folder. That's all: ANetPRISM always reports its scores as
  `anetprism`, whatever the `"game"` line in the copied file says.
- **Turn it off:** delete `hub/sync.json`. Nothing is sent without it.
- **Scores without the lobby:** add `"chat": false` to `hub/sync.json`.

**How scores travel.** When a player's career points grow, or they finish
today's Daily Prism or beat their own Gauntlet best, the door appends a
line to `data/interbbs-outbox.tsv` and starts `anetprism --sync` in the
background (at most once a minute; also whenever a caller enters and
leaves). It sends anything new, signed with your credential, and
downloads fresh InterBBS boards. A checkpoint
(`data/interbbs-sync.cursor`) only moves on once the hub has accepted a
score, so a dropped connection or a hub outage just means the next sync
sends it, and nothing can be counted twice. You can also run
`./anetprism --sync` from cron or the Windows Task Scheduler.

**The lobby** is the A-Net shared lobby at
`https://chat.a-net.online/v1/chat`, reached with the same credential.
(For a hub other than scores.a-net.online the door tries
`<hub url>/v1/chat`; either way, `"chat_url": "https://..."` in
`hub/sync.json` overrides it.) A background thread keeps
the caller's presence fresh and fetches new lines, so a slow hub never
slows the game. Lobby commands (`/users`, `/dm`, `/mail`, `/inbox`,
`/help`) are the hub's own; `/quit` or Esc goes back to the game.

**Requirements.** Linux and Raspberry Pi: `curl` (for HTTPS, using the
system's certificate store). FreeBSD: `pkg install curl`, and if you run
`--sync` from cron, make sure the crontab's `PATH` includes `/usr/local/bin`.
macOS: nothing extra (`curl` is included). Windows: nothing extra (it uses WinHTTP;
Windows 7 needs TLS 1.2 enabled and current root certificates).

**Diagnostics:**

- `./anetprism --sync` prints what happened.
- `./anetprism --interbbs-test` only refreshes the boards (sends nothing).
- `./anetprism --chat-test "Some Name"` polls the lobby once and prints
  what it got; add a second argument to post it as a message.
- Background syncs print nowhere; the result of the last one is kept in
  `data/interbbs-sync.log`.

The boards travel as the hub's `story` (career points), `daily` (Daily
Prism) and `gauntlet` boards. The Daily Prism follows the UTC calendar, so
every BBS on the hub plays the same one on the same day.

## Requirements and notes

- Callers need an ANSI terminal of at least 80x24 with the CP437 character
  set (SyncTERM, NetRunner, Mystic/ENiGMA web clients, PuTTY with
  CP437...). Callers without ANSI are told so and can still choose to try.
- **SyncTERM extras** are switched on only when the terminal answers as
  SyncTERM: the mouse, bright background colors, synthesized sound effects
  (SyncTERM 1.10 and later) and MIDI music (SyncTERM 2.0, uploaded once per
  visit, about 13 KB). Callers can turn each one off under Options; the
  game is fully playable from the keyboard on any ANSI terminal.
- ANetPRISM sends only the screen cells that change; a battle in motion
  averages a few KB a second.
- The caller's time limit is enforced by OpenDoors. ANetPRISM keeps its own
  idle timer instead of OpenDoors': 5 minutes without a key ends the visit.
- Several callers can play at once; they meet on the boards, the Daily
  Prism and in the lobby.
