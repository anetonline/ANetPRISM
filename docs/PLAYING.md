# Playing ANetPRISM

## The board

Swap two neighboring gems to make a line of three or more of one color.
A swap that doesn't make a line slides back and costs nothing.

- **Gamepad** (the newest SyncTERM 2.0): the stick or pad moves, A picks a gem
  and then the stick swaps it that way. B puts it down again, or gives up. X
  hint, Y Prism Burst, LB RB LT RT and a press of the right stick are spells
  1 to 5, Start is help. In menus and on the map A chooses, B goes back and
  X is the camp.
- **Mouse** (SyncTERM): click a gem, then a neighbor - or drag a gem onto
  its neighbor. Click spells, the Prism Burst and buttons too. Right-click
  cancels a selection.
- **Keyboard**: the arrow keys move the cursor, Space (or Enter) picks the
  gem under it, and an arrow key then swaps it that way. Esc cancels.

Gems that fall into new lines **cascade**, and every step of a cascade
counts for more than the last.

## The gems

| Gem | Shape | In a battle |
|---|---|---|
| Ruby | red triangle | attacks the enemy |
| Sapphire | blue square | raises your shield, which soaks up blows |
| Emerald | green heart | heals you |
| Topaz | yellow diamond | spark, the fuel for spells |
| Amethyst | violet orb | charges the Prism meter |
| Diamond | cyan cut stone | shards (spent at camp) and a little damage |

## Special gems

| Made by | Gem | When it's matched |
|---|---|---|
| 4 in a line | **Flare** (a bright stripe) | clears its whole row (or column) |
| an L or a T | **Nova** (bright corners) | blasts the 3x3 around it |
| 5 in a line | **Prism** (a rainbow star) | swap it with any gem to clear every gem of that color |

Specials caught in another special's blast fire too.

## Hazards

- **Gloom stones** can't be moved or matched. A match beside one shatters
  it (and hits the enemy a little).
- **Frozen gems** can't be moved but still match; matching one thaws it.

## Battles

Each enemy shows its **next move and a countdown** under its health. Every
move you make counts it down; at zero it acts. Heavy blows are worth
shielding against. Some enemies spread gloom, freeze gems, drain spark,
mend themselves, raise a ward that soaks your damage, or recolor gems.

**Spells** (keys 1-5, or click them) spend spark:

| Spell | Cost | Does |
|---|---|---|
| Firebolt | 5 | 14 damage (more with Ruby Edge) |
| Tide Ward | 4 | +16 shield |
| Bloom | 5 | +20 health |
| Sunburst | 7 | burns away all gloom and frost, 8 damage |
| Stillness | 6 | the enemy waits 2 more turns |

You start with Firebolt and learn one more each time you restore a
region's color. When the **Prism meter** is full, press P (or click it)
for a **Prism Burst**: heavy damage and an X of light across the board
that clears every hazard it touches.

Keys in a battle: 1-5 spells, P burst, H hint, C lobby, ? help, Q flee.

## Story

Eleven battles across six regions: two in each colored region (the second
is its guardian) and the Hueless King in the Pale Citadel. The world map
shows where you are; each guardian you beat brings its region's color
back and teaches you a spell.

Lose, and you keep the shards you collected. Spend them at **camp**:

| Upgrade | Each level |
|---|---|
| Vitality | +10 maximum health |
| Ruby Edge | +1 damage per Ruby, Firebolt +2 |
| Sapphire Skin | start each battle with +6 shield |
| Spark Well | start each battle with +1 spark |
| Prism Heart | +2 maximum health, with no last level; opens when the other four are maxed |

Beat the Hueless King and **Prism+** begins: the journey again, harder,
with every spell known and your upgrades kept. Career points grow faster
on every Prism+ run.

## The Daily Prism

One puzzle a day (UTC), the same for everyone on every A-Net board: the
same starting board, the same gems falling in, the same twist. You have 30
moves; every gem scores, and specials, gloom, frost and cascades score
more. Today's twist changes the rules - Ruby Rush, Gloomfall, Frost
Morning, Prism Day, Diamond Vein, Cascade Carnival or Sapphire Sea.

**Your first run of the day is the one that counts**, even if you stop
early. After that you can practice as much as you like.

## The Gauntlet

Wave after wave of the King's creatures, tougher each time, with a
guardian every fifth wave. Your health carries over (you mend a quarter
between waves). Every third wave a shrine offers a blessing: Fortify (+20
maximum health and a full heal), Sharpen (+1 Ruby damage) or Kindle (+2
spark each wave). Your score is the damage you dealt plus a bonus for
every wave cleared.

## Scores

- **Career points** come from every battle (more for guardians and on
  Prism+), a share of your Daily Prism score and of every Gauntlet run.
- The **Hall of Fame** (H on the title screen) shows this BBS's career,
  today's Daily Prism and Gauntlet boards, and - if your sysop has joined
  the A-Net Score Hub - the same three boards across every board on the
  hub (press I). The InterBBS Daily tab shows today's scores when the hub
  keeps a board per day; on a hub that doesn't, it is titled **Best Daily
  Prism** and shows each player's best run of any day.

## The lobby

Press **C** in a battle or the Daily Prism, or L on the title screen or
map, to open the A-Net lobby: chat with players of every A-Net door on
every board. `/help` lists the lobby's commands; Esc goes back to your
game. The newest lobby line also shows at the bottom of the screen while
you play (Options can turn that off).

## Options

Mouse, sound effects, music and the lobby ticker can each be switched off.
The top line names your terminal and shows what it can do.

**Colors** chooses between the classic 16-color look, the 256-color PRISM
(shaded gems on a black board, a rainbow title, gradient bars) and 24-bit
color (smoothly lit gems with a passing sheen, a night-sky title, and a
world map whose gray regions keep a ghost of their color until you win
them back). *Auto* (the default) picks the most your terminal says it can
show: 24-bit for SyncTERM in its graphical modes and terminals known for
it, 256 colors for other modern terminals such as xterm, Windows Terminal,
PuTTY, iTerm2 and GNOME Terminal. Press **V** in any battle, the Daily
Prism or the Gauntlet (or on the title screen) to cycle 16 / 256 / 24-bit;
the game remembers your choice.

**PRISM HD** (SyncTERM in a window) draws the gems as real pixel art over the
board. The first time on each BBS SyncTERM is sent the gem pictures (about
80 KB) and keeps them in its cache. V reaches it after 24-bit.

HD works in SyncTERM's PC screen modes: 80x25 (also LCD, VGA and EGA 80x25),
80x28 up to 80x60, and the 132 column ones. **80x25** fills the window best.
SyncTERM keeps the mode separately for each BBS: edit the BBS's entry in its
directory (F2) and set Screen Mode there. Where HD isn't possible, Options
says what to change.

Every key shown on the bottom line can also be clicked.
