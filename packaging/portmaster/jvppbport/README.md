# JVPPBPort for PortMaster

Pokémon Pinball: Ruby & Sapphire as a native port, with a camera that
follows the ball and an optional 3D table. Built on the pret decompilation
via jonnisvibes/jvppbport. **No game data is included**: you need your own
copy of the US game.

## Install

1. Copy `Pokemon Pinball RS.sh` and this `jvppbport` folder into your
   ports folder.
2. Put your ROM in this folder (any file name ending in `.gba`). It must be
   the US release (SHA-1 `9fec81ce2c5df589e0371a0bf2f92a5fe8db730b`).
3. Start it from Ports. The first start takes the game data from the ROM and
   draws the table pictures (a few seconds); after that the ROM isn't needed.

## Controls

| | |
|-|-|
| Left flipper | D-pad Left, or L2 |
| Right flipper / launch | A (right face button), or R2 |
| Tilt left / right / up | L1 / R1 / L1+R1 |
| Pause | Start |
| Quit | Select + Start |

All keys can be changed in Options → PINBALL KEYS (PAD tab).

## Views

`conf/jvppbport.ini`, section `[Display]`:

```ini
[Display]
View=3D       ; 3D (default here), Follow (flat, follows the ball) or Table (the whole table)
```

The window shows the table's full width and as much height as your screen's
shape allows (256 x 192 table pixels on a 4:3 screen such as the TrimUI
Brick's 1024 x 768: exactly 4x). The 3D view needs GL ES 2; without it the
flat Follow view is used.

## Files

`conf/` holds your save (`jvppbport.sav`, a real GBA save that also works in
emulators), settings, and the data taken from your ROM (`gamedata.bin`,
`tables.bin`: don't share those). `log.txt` is the last run's log.
