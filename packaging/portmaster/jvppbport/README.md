# JVPPBPort for PortMaster

Pokémon Pinball: Ruby & Sapphire as a native port, with a camera that
follows the ball, pixel-perfect on the Brick, and lit and neon styles. Built on the pret decompilation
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

## Views and styles

Options -> SCREEN (or `conf/jvppbport.ini`, section `[Display]`):

* **VIEW**: FOLLOW (default: a window that follows the ball, the table's
  full width, pixel-perfect at 4x on the Brick's 1024 x 768), TABLE (the
  whole table at once) or 3D (experimental, needs GL ES 2).
* **STYLE**: LIT (default: the table lit from the top left, soft shade at
  the walls, ramp and ball shadows), NEON (dark, with glowing neon edges,
  shining lights and a ball that lights up the table) or CLASSIC (exactly
  as the GBA drew it).

```ini
[Display]
View=Follow
Style=Lit
```

## Speed check

To see how much of each frame the game needs on your device, add this to
`conf/jvppbport.ini` and look in `log.txt` after a minute of play:

```ini
[Debug]
Profile=1
```

It writes a line every 300 frames: milliseconds per frame running the game,
drawing the picture, and styling and showing it (a frame has 16.7 ms).

## Files

`conf/` holds your save (`jvppbport.sav`, a real GBA save that also works in
emulators), settings, and the data taken from your ROM (`gamedata.bin`,
`tables.bin`: don't share those). `log.txt` is the last run's log.
