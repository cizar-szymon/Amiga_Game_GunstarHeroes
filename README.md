# Gunstar Heroes for the Amiga with a Warp card

**Gunstar Heroes** (Treasure / Sega, 1993) from the Mega Drive on the Amiga. This port runs the
**original Mega Drive code natively on the 68060** of a Warp card: the 68000 code of the cartridge is
not emulated, only the Mega Drive hardware (the VDP picture chip, the sound, the pads) is replaced by
Amiga code.

**This is a special port for the Amiga 500 / 1200 / 3000 / 4000 with a Warp accelerator card:
Warp 560, Warp 1260, Warp 1260 Extreme or Warp 7060 with a 68060.** It was ported and tested on an
A4000 with a Warp 7060 (68060). The Warp's graphics card makes full speed possible: the game runs
like the American console (NTSC, 60 frames per second) on an RTG screen.

This is a test (beta) version.

- the original game, full speed, on an RTG screen, with the console's raster effects
- **two players at once**: player 2 joins during a stage; two joysticks (joystick port and mouse
  port) or keyboard + joystick, CD32 pads
- **Polish game texts** as an option (English or Polish, chosen in the settings window)
- a settings window for both players: Paula or AHI sound, game texts, device of each player, the
  game's actions (shot, jump, change weapon, Start, pause) with the key or button next to each, a
  live view of the buttons
- keys: cursor keys, Z shot, X jump, A change weapon, Return Start, P pause; Esc asks before
  quitting; joystick: button 1 shot, 2 jump, both together change weapon
- **bug reports from the game**: F10 saves a picture and the state of the game and opens the
  WarpReport window (e-mail, description) to send them to the game server

## Play it

The release is in [`releases/amiga`](releases/amiga): `GunstarHeroes-<version>.zip`, also unpacked
next to it. On the Amiga: `UnZip GunstarHeroes-<version>.zip -d Work:Games`, then put your ROM into
`GunstarHeroes/rom` and double-click **GunstarHeroes**. Read
[`GunstarHeroes_en.txt`](releases/amiga/GunstarHeroes/doc/GunstarHeroes_en.txt) (Polish:
[`GunstarHeroes.txt`](releases/amiga/GunstarHeroes/doc/GunstarHeroes.txt)),
[`Install.txt`](releases/amiga/GunstarHeroes/doc/Install.txt) and the release history
[`GunstarHeroes_release_en.txt`](releases/amiga/GunstarHeroes/doc/GunstarHeroes_release_en.txt).

**Requirements:** an Amiga with a 68060 (Warp card), at least 16 MB of free Fast RAM (about 32 MB
with sound), AmigaOS 3.2, RTG (Picasso96), `mmu.library` (MMULib by Thomas Richter); a joystick or a CD32 pad, or a keyboard connected
through USB (to the Warp card) to play from the keyboard. Bug reports need
a TCP/IP stack.

**The ROM is not included.** You need your own dump of the cartridge **Gunstar Heroes (USA)**,
1 048 576 bytes, SHA-1 `7721e302555f16e3242ad4a47ed87a1de1882122`, as `GunstarHeroes/rom/gunstar.md`.
The program reads it at start; the game code is never stored in this repository or in the release.

**The sound recordings are not included.** The game plays its sounds from recordings in `sounds/`
(`index.txt` and `*.snd`); without them the game is silent.

## How it works

The 68000 code runs on the 68060 under `mmu.library`: the Mega Drive address space (ROM at
`$000000`, RAM at `$FF0000`) is mapped into the game's own MMU context, accesses to the Mega Drive
hardware fault and are handled by a fast bus error handler, the VBlank interrupt is delivered as a
task exception, and the game's wait for the next frame is patched into a real wait. The game's
HBlank effects (a handler the game writes into RAM) are simulated line by line. The VDP picture
(two planes with line and column scrolling, sprites) is drawn by a line renderer into an 8-bit RTG
screen. Sound: the game's sound driver runs on the 68000; the port takes the sound commands from it
and plays recordings through Paula or AHI. Both Mega Drive pad ports are read, so two players can
play at once. The Polish texts replace the game's text table at start (`LANG=PL`).

The port is built on the code of the BattleTech, Streets of Rage 2, Ranger X, Contra Hard Corps and
RoboCop versus The Terminator ports. The full story, the measurements and the decisions:
[`docs/PORTING.md`](docs/PORTING.md).

## Building

- Amiga: bebbo's gcc in Docker (`amigadev/crosstools:m68k-amigaos-gcc10`):
  `port\amiga\native\build.ps1` (game), `port\amiga\launcher\build.ps1` (settings window).
- PC reference version (Musashi + SDL2, MSYS2 UCRT64): `port\pc\build.ps1`.
- Release: `sh tools/make_release.sh`.

## Licence

The port code and the Polish texts are under the GNU GPL 2 (`COPYING`). Gunstar Heroes (C) 1993
Sega, developed by Treasure; Gunstar Heroes is a trademark of Sega – not included.
