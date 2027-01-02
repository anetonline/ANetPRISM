<center><img width="637" height="398" alt="image" src="https://github.com/user-attachments/assets/56541f78-bfb2-41b6-bad7-432236b62b7a" /></center>



<center><img width="640" height="400" alt="image" src="https://github.com/user-attachments/assets/0e0b166b-c050-4077-9c01-e71dbd60105a" /></center>




# ANetPRISM 1.3.1

> **"Accept no Prismitations"** - Codefenix, ConstructiveChaos BBS

A match-three duel RPG door game for BBS systems, by StingRay of A-Net
Online BBS.

The Hueless King has drunk the color out of the world. You are a
Prismwright: match gems to wake their light, and turn it on the creatures
that guard each gray region until the Ember Wastes, Tidemere, the Verdant
Hollow, the Sunspire and the Violet Reach shine again and only the Pale
Citadel is left.

ANetPRISM is a native C door built on OpenDoors. It runs on any BBS that
writes a DOOR32.SYS (or another standard drop file), on Linux, Raspberry Pi,
Windows, FreeBSD and macOS.

- **Gem battles.** Six gems, six jobs: Rubies attack, Sapphires shield,
  Emeralds heal, Topaz fuels spells, Amethyst charges the Prism Burst and
  Diamonds pay for upgrades. Cascades multiply everything. Four in a row
  makes a Flare, an L or T a Nova, five a Prism that clears a whole color.
- **Enemies that think ahead.** Every enemy shows its next move and a
  countdown: heavy blows, gloom stones that choke the board, frost that
  locks gems, spark drains, wards, recoloring. Plan your shield.
- **Story mode.** Eleven battles across six regions, each with its own
  hand-drawn portrait, a world map that turns from gray to color as you
  win it back, a new spell for every region restored, a camp to spend
  your shards at, an ending, and Prism+ (New Game+) after it.
- **The Daily Prism.** One puzzle a day, the same board and the same twist
  for every caller on every A-Net board: 30 moves for the best score, and
  your first run is the one that counts.
- **The Gauntlet.** Endless waves, health carried between them, a shrine
  blessing every third wave. How far can you get?
- **Graphics for every terminal**: CP437 half-block art in 16 colors,
  shaded 256-color and smooth 24-bit color looks, and PRISM HD in SyncTERM,
  where the gems are real anti-aliased pixel art. Every gem color has its
  own silhouette; swaps, falls, flashes, sparkles and damage numbers are
  animated. Each player picks a look, and V switches it in any game.
- **Mouse play in SyncTERM**: click two gems or drag one onto its
  neighbor; click spells, buttons and every key on the bottom line.
  Everything also works from the keyboard on any ANSI terminal.
- **Sound and music in SyncTERM**: synthesized sound effects (SyncTERM
  1.10 and later) and three original MIDI pieces - title, battle and boss
  themes (SyncTERM 2.0). Nothing is sent to terminals that can't play it.
- **The A-Net lobby built in**: press C anywhere to chat with players of
  every A-Net door on every board, and see the newest lobby line on a
  ticker while you play.
- **InterBBS scores** through the A-Net Score Hub: career, today's Daily
  Prism and the Gauntlet, with each player's BBS beside their name.

## What's new in 1.3.1

- If the list of players can't be read, the game says so and asks to try again,
  instead of taking the caller for somebody new.
- The package now lists the licenses of the libraries built into the program, in
  `THIRD-PARTY.txt`.

## What's new in 1.3.0

- **The Prism Heart**, a new upgrade in the camp. It opens when the other four are
  maxed and has no last level, so shards are always good for something. Each level
  adds 2 health, in the Story only. Thanks to Deuce, SyncTERM's author, for asking.
- HD now works in SyncTERM 1.10a too.

## What's new in 1.2.1

- The screens name the gamepad's buttons only while you are using the gamepad.
  Before, having one plugged in was enough, so the Gauntlet's blessings and the
  yes or no questions showed X, Y, A and B to someone at the keyboard, where
  those letters did nothing. Now they work there too. Thanks to Deuce,
  SyncTERM's author, for the report.
- **Windows:** faster for callers. The game no longer draws everything a second time
  in the window on the BBS computer, so that window stays blank during a call.
- If the BBS gave the caller's speed as 0 in DOOR32.SYS, the game ran on the BBS
  computer's own screen and the caller saw nothing. It now goes to the caller.

## What's new in 1.2.0

- **Gamepads**, in the newest SyncTERM 2.0: the stick moves over the gems, A picks one
  up and the stick swaps it, and the menus work too. See [Playing](docs/PLAYING.md).
  The keyboard and mouse are as they were. Thanks to Deuce, SyncTERM's author, for the
  suggestion.
- Gloom and frost could leave a board with no possible move, in a battle or, on
  a very rare day, at the start of the Daily Prism (the next was July 17, 2027).
  The gems now shuffle themselves until there is one. Thanks to Gnickel of
  Eat My Shorts BBS, whose Wildcat! edition already did.
- A motto on the title screen: "Accept no Prismitations", by Codefenix of
  ConstructiveChaos BBS.
- On the first page of How to play, the gems' pictures were one line too low.

## What's new in 1.1.6

- **Synchronet sysops can install it with one command**: the package now has an
  `install-xtrn.ini`. See [the install guide](docs/INSTALL.md). Thanks to Rob Swindell for
  suggesting it.

## What's new in 1.1.5

- A dropped line in the middle of a Daily Prism, a Gauntlet run or a Story
  fight no longer loses it: what was earned so far is scored and saved. Before,
  the Daily could be saved as 0, with the day's scored run used up. Thanks to
  BarelyBooting for the report.

## What's new in 1.1.4

- A line that paused for a second lost the rest of what was on its way: HD could
  switch itself off after a minute of waiting, or the screen was left garbled.
  Now the door waits for the line and carries on.

## What's new in 1.1.3

- **PRISM HD in nearly every SyncTERM screen mode**: VGA 80x25, EGA 80x25,
  80x28, 80x43, 80x50, 80x60 and the 132 column modes, as well as 80x25.
  Before, HD only came on with 8x16 characters, and in the other modes the
  door quietly showed 24-bit color instead.
- **The gems sit on pure black** in HD, 24-bit and 256 colors, instead of
  dark glass tiles, so the shapes stand out. Thanks to Xbit for suggesting
  it, and for finding that HD was missing in VGA 80x25.
- Where SyncTERM still can't show HD, Options and the V key now say so, and
  what to change.

## What's new in 1.1.2

- The door starts when the path to DOOR32.SYS is longer than 59 characters.
  Before, it stopped with "Unable to read door information (drop) file".
- The Windows version tells the score hub its real version number.

## What's new in 1.1.1

- **The music loops without a gap.** 1.1.0 waited for SyncTERM to say a
  track had ended before queueing it again, which left a short silence
  every time round. The next copy is now always queued before the one
  playing ends (thanks, Deuce). Changing tracks no longer queues extra
  copies either.
- A caller hanging up at the wrong moment could kill the door before it
  saved and cleaned up (a broken-pipe signal from inside OpenDoors); it is
  now ordinary lost carrier.

## What's new in 1.1.0

- **256-color and 24-bit PRISM.** In 256 colors: shaded gems on a glass
  board, a twelve-hue rainbow on the title, gradient meters and title bars.
  In 24-bit color: smoothly lit gems with a sheen that sweeps the board,
  glass tiles, soft pulsing highlights, a night-sky title with a turning
  spectrum, and a world map where each gray region keeps a ghost of its
  color and blooms back to full color when you win it. Options has a new
  **Colors** setting (Auto, 16, 256, 24-bit or HD, kept per player), and
  **V** cycles 16 / 256 / 24-bit / HD at any time, in any game. Auto picks the most the
  terminal reports: 24-bit for SyncTERM's graphical modes and terminals
  known for it, 256 for other modern terminals. The 16-color look is
  unchanged.
- **PRISM HD (SyncTERM).** In SyncTERM's graphical modes the gems become
  real pixel art: faceted, anti-aliased 48x32 sprites (with flare, nova and
  frost overlays) pasted over the glass board through SyncTERM's image
  buffer. The sprite sheet (74 KB) is stored in SyncTERM's cache once per
  BBS. A fifth Colors choice; Auto picks it when SyncTERM reports pixel
  graphics and 8x16 character cells.
- **A real campfire.** Camp's fire is now a little heat simulation:
  flickering flames from deep red to white-hot, rising embers, drifting
  smoke, crossed logs in a ring of stones, a moon, and firelight on the
  ground. In every color mode (16 colors folds it to the DOS palette).
- **Click the footer.** Every key in the bottom line (Q back, H hint,
  Left/Right, PgUp ...) can be clicked, and in SyncTERM the one under the
  pointer lights up.
- **Your terminal, by name.** Options now names the terminal: SyncTERM's
  own version ("SyncTERM 2.0b"), or what a modern terminal reports
  (XTVERSION, Secondary DA). Classic BBS terminals that don't answer are
  sent nothing new.
- **The InterBBS Daily board was never "today's".** The hub keeps each
  player's best Daily Prism of any day, so the tab showed old scores. With
  a hub that keeps per-day boards (`tools/hub/scorehub-daily-boards.patch`)
  it now shows today's scores; otherwise it is titled "Best Daily Prism".
  See [InterBBS compatibility](docs/INTERBBS-COMPATIBILITY.md).
- **OpenDoors updated** to the current RealDeuce/OpenDoors (6.4.0 and
  later), with DOOR32.SYS placeholder-handle checks, DOORDROP.INI and
  BBSDEV.DRP support, batched socket output and a built-in fix for the
  telnet Enter key, so this door no longer patches OpenDoors. A
  `DOORDROP_INI` or `BBSDEV_DRP` path relative to the BBS's folder still
  works when the door moves into its own folder.

## What's new in 1.0.10

- **New: FreeBSD and macOS versions.** Nothing else changes; BBSes on Linux,
  Raspberry Pi and Windows can stay on 1.0.9.

## What's new in 1.0.9

- **The finale can't get stuck.** If a caller dropped just as the Hueless
  King fell, choosing Story and then Fight afterwards crashed the door
  every time. They now get the ending they missed, with its career points,
  and go on to Prism+. Players already stuck are freed the next time they
  open Story.
- **Linux and Raspberry Pi: `--sync` and `--rebuild-scores` are safe to run
  as root or another user.** The files they make now stay usable by the
  account the BBS runs the door as. Before, they could turn away new
  players and stop InterBBS scores from going out.
- **One bad row can't hide an InterBBS board.** A row the door can't read
  is left out, and the rest are shown.
- **Windows:** a save no longer fails because another node was reading the
  same file at that moment.
- `data/scores-history/` no longer grows for ever: it keeps the oldest
  score list and the newest 20.
- A Daily Prism run that scores nothing no longer says it was sent to the
  InterBBS board.

## What's new in 1.0.8

Reliability maintenance for player-file protection, complete local rankings,
Daily Prism midnight handling, native session locks, and recoverable rejected
InterBBS records. Gameplay, artwork, sound and music are unchanged.

**Upgrading:** stop all nodes and synchronization jobs, back up the entire
installation, and follow [docs/UPGRADING.md](docs/UPGRADING.md). Never run 1.0.7 and
a later version against the same `data/` folder. Separate BBSes can run any of
them and still share InterBBS scores and the lobby; see
[InterBBS compatibility](docs/INTERBBS-COMPATIBILITY.md).

## What's new in 1.0.7

- **No more stray "7" after leaving the door.** When the music stops,
  SyncTERM answers a moment later with an audio status report. The door
  used to be gone by then, so the BBS's menu read the report as typed keys,
  and its "7" could start another door. The door now waits for that report
  (at most about a second and a half) before it exits.
- **The title screen no longer quits on half a report.** When a BBS
  relayed a terminal report in two pieces, its leading ESC could arrive
  alone and read as Esc, which quit from the title. The door now waits
  longer for the rest of a sequence and drops a late remainder, and Esc
  at the title asks "Leave ANetPRISM?" first. Q still quits at once.

## What's new in 1.0.6

- Setup notes only: on **Mystic for Linux**, run the door with `DD` (Exec
  external program) and a DOOR.SYS drop file:
  `/path/to/anetprism/anetprism -D %PDOOR.SYS`. Mystic's DOOR32.SYS doesn't
  work with doors on Linux. The game itself is unchanged from 1.0.5.
- Each archive now has its FILE_ID.DIZ at the top level, where BBS
  file-area tools look for it, and each one names the system it's for.

## What's new in 1.0.5

- The start-up folder check from 1.0.4 now trusts only a folder holding the
  door's own `hub/sync.json` or program. A `data/players` folder that an
  older version left in Mystic's folder no longer makes the door stay there.

## What's new in 1.0.4

- **Works when the BBS starts it outside its own folder (Mystic).** Mystic
  runs a door from the BBS's folder, not the door's. ANetPRISM then
  couldn't find `hub/sync.json`, so the lobby said it wasn't set up even
  on an enrolled board, and it kept its players in a `data/` folder inside
  the BBS's folder. The door now moves into its own folder at start-up
  (keeping the drop-file path right) whenever it wasn't started there.

## What's new in 1.0.3

- **No more flashing text on bright backgrounds in SyncTERM 2.0.** The
  door turned on bright backgrounds but SyncTERM 2.0 also kept blinking the
  text in those cells, so the selected Hall of Fame tab and some header
  bars flashed on and off. Text blink is now switched off too (and both
  are restored when the door exits).
- **The Daily Prism panel**: the moves meter showed only 28 of the 30
  moves (it's now a 15-cell meter, two moves a cell); "Today's scored run"
  appears only on practice runs, where it means something; and the line
  under the board now says what each move scored instead of repeating
  "Make your first move!".

## What's new in 1.0.2

- **The lobby connects.** The door looked for the A-Net lobby on the score
  hub's address and was turned away (HTTP 403). It now uses the lobby's
  own address, `https://chat.a-net.online/v1/chat`. Nothing to change in
  `hub/sync.json`.

## What's new in 1.0.1

- **Animations keep their pace when the mouse moves.** Moving the mouse in
  SyncTERM made the title, map and camp animations race ahead, and froze
  the blinking hint and special-gem glints in battle. Every animation now
  runs on the clock.
- **`--chat-test` explains a refusal**: it prints the BBS name it used, the
  server's reply, and whether the lobby refused the BBS or the address
  isn't reaching the lobby at all.

| Document | |
|---|---|
| [docs/INSTALL.md](docs/INSTALL.md) | setting it up on your BBS, InterBBS scores, the lobby |
| [docs/PLAYING.md](docs/PLAYING.md) | how to play, the modes, scoring |
| [docs/BUILDING.md](docs/BUILDING.md) | compiling it yourself |

Quick local try: `./anetprism -L` (Windows: `anetprism.exe -L`) in an
80x24 or larger terminal.

## License

ANetPRISM is released under the MIT license, copyright (c) 2026 Jerry Reed
(StingRay): see [LICENSE](LICENSE).

The third-party code in `third_party/` keeps its own licenses.

ANetPRISM uses OpenDoors (https://github.com/RealDeuce/OpenDoors); see
`docs/OPENDOORS-LICENSE.txt` in the release archives. All of the game's
art, music, characters and story are original.
