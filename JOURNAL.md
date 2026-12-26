# Journal

What was done, what was decided and why, and mistakes found along the way. Newest entries at the bottom.
Cut content, cheats, bugs and curiosities go in [docs/tcrf.md](docs/tcrf.md). The plan is in [PLAN.md](PLAN.md).

## Decisions

| # | Decision | Why | Alternatives |
| --- | --- | --- | --- |
| D1 | Base the game on the decompiled full version, not on the old remake's logic | Owner's request. The old logic was made by eye from the demo | Extend the old remake |
| D2 | One game core, with separate Windows and N64 layers | The same tested rules run on both | Two ports |
| D3 | NuSystem for N64; ignore libdragon | Owner's request | |
| D4 | Match behaviour, not machine code | Goal is a game that plays the same on two new systems | Byte-for-byte rebuild |
| D5 | Original files, raw decompiler output and extracted art stay outside the repository | The repository is public and the licence forbids redistribution | Commit them |
| D6 | ~~Work on the branch `decompiled-remake`~~ Replaced by D8 | | |
| D7 | 60 fps drawing, with game logic at its own speed | Owner wants 60 fps; the original logic runs slower than that | Speed up the logic, which changes the game |
| D8 | A new private repository, `Bow-and-Arrow-Remake` | Owner's request. The public one stays as it was | |
| D9 | Test with the original's machine code in the Unicorn processor emulator, with our own stand-ins for Windows | Exact, repeatable, and thousands of times faster than playing in DOSBox | Windows 3.1 in DOSBox-X |
| D10 | Default speed is one step per Windows 3.1 timer tick (54.925 ms); "fast" is the 25 ms the game asks for | That is what players had in 1995. Not confirmed on a real Windows 3.1 | Fast by default |
| D11 | Original controls by default, "easy" as an option | The walk-only-while-drawing rule is part of the difficulty | Easy by default |
| D12 | Original bugs stay, except those that leave the player stuck, and the bonus that turns negative. Those are fixed by default, with an option | Nobody wants to be stuck in level 4. The parity tests run with the fixes off | Keep all, or fix all |
| D13 | N64 picture is 640x480 interlaced, 4-bit pictures with one palette, drawn as plain rectangles | The original's own size, no scaling. Most frames draw about 100,000 pixels, little for the chip | 320x240 |
| D14 | N64 saves in SRAM | Quick to write; the owner's Pickle Wars remake already uses it on an EverDrive | EEPROM |
| D15 | Sound is computed by the processor, one square wave, as the PC speaker | One voice needs no sound library | NuSystem's audio library |
| D16 | The background green of the pictures is see-through | The original paints it over whatever is behind, which shows as green boxes when things overlap | As the original |
| D17 | Easy controls are the default (replaces D11) | Owner's request after playing: the original is really hard | |
| D18 | On the N64 the game runs in a 544x400 window inside the 640x480 picture | The owner's TV cut off the top and bottom. Nintendo's Safe Frame page (Developer News 1.3) gives 42 and 32 for a TV with 15% overscan; we keep 48 and 40. Checked against the original's code at this size | Shrinking the picture, which blurs it |
| D19 | New status bar and menus; the Windows 3.1 look is an option | Owner's request | |
| D20 | The repository is public (replaces D8), with the finished Windows program in it | Owner's decision, to share the game with family. The licence question in the plan was pointed out first | Private, sharing the zip another way |
| D21 | The N64 margin is 24 on every side, so the game runs in 592x432 (changes D18) | Owner's request: 48 and 40 was too much. The first version's 20 at top and bottom was reported as cut off, so slightly more than that | 16 to 20 |
| D22 | The N64 margin is 16 on every side, so the game runs in 608x448 (changes D21) | The owner still saw black borders at 24 on the TV | |

The owner had not answered the plan's four questions when this was built; D8 and D10 to D12 are the plan's own
recommendations, except that the fixes are on by default.

## Timeline

### 2026-12-26
- **Archive extracted.** The game is version 1.03 "Unabridged". Beside it is a `GamesLite` folder from an
  Android DOSBox app, not part of the game. SHA-256 of `B&ARROW.EXE` starts `ede4b944`, of `B&AMUSIC.DLL` `59cb0879`.
- **It is the full version.** 22 levels plus an ending are present in both the text and the level code.
  The 2018 remake has levels 1 to 12.
- **Program examined** with `tools/re/ne_info.py`: 16-bit Windows program, two code sections, not packed.
- **First decompilation** with headless Ghidra 12.2 (`tools/re/DumpAll.java`). About 50 game functions. Found the
  object table (20 slots of 30 bytes), the main tick, the level setup, the random generator and the save format.
- **Art extracted** with `tools/re/extract_bitmaps.py`: 82 bitmaps, all 16-colour, 247 KB as N64 textures.
- **Help file read** with `tools/re/help_text.py`. The author describes a bug he kept on purpose.
- **N64 logo examined** with `tools/re/check_logo_mesh.py`. The model is sound; lighting directions are being
  shown as colours.
- **Speed problems in the N64 code** found by reading it. Not measured yet.
- **Difference found in the 2018 remake:** the losing messages for the vulture level and the whirlwind level are
  swapped compared with version 1.03. The demo has not been checked, so it may have had them that way.
- **Toolchain:** the N64 SDK with NuSystem is already installed in WSL from Pickle Wars.
- **The original's code runs in a test bench** (`tests/oracle.py`): 16-bit code in Unicorn, with stand-ins for the
  Windows functions it calls. Time, mouse and random numbers are ours, so every game can be repeated.
- **All 22 levels and the ending rewritten** in `src/core/game.c` and compared step by step: more than 700 games and
  2 million steps in the final rounds, 0 differences. 99.9% of the lines were run in these comparisons. The one line
  never reached is a level 20 trident thrown when the archer is at exactly the same height.
- **Planted mistakes:** 20 small ones, all noticed. Two needed more games or a clearer mistake first: a one-pixel edge on
  the dragon is reached in about 1 game in 50.
- **Several original bugs that leave the player stuck** were found, some by a test that plays every level 40 times.
  Details in the Cutting Room Floor notes.
- **Shared shell, Windows version and N64 version** built. The N64's own compiled code draws all 208 test pictures
  exactly as the Windows version, pixel for pixel.
- **N64 speed, estimated:** 22,000 to 42,000 processor instructions for drawing a frame, up to 2,000 for a game step
  (1.5 million cycles are available per frame at 60 fps), and at most 171,000 pixels drawn. Not measured on a console:
  there was no emulator or N64 at hand.
- **N64 logo repaired** (`tools/make_logo.py`): each face has its own corners and one plain colour.
- **mkspriten64**, the owner's tool that made the old sprites, cleaned up and given palette modes. This remake
  doesn't use it, because it reads the pictures straight from the original.
- **First run on a real Nintendo 64** by the owner, through an EverDrive and an HDMI converter: it starts and plays.
  The edges were cut off, the controls were too hard and the bar looked like Windows 3.1; see D17 to D19.

### Mistakes and corrections
- The scroll was first drawn with its dotted white and yellow paper, as in the file. The original floods it with solid
  yellow before writing on it. Noticed because our own flood fill turned out to do nothing.
- The first fixes for stuck levels covered only two cases. The test written to prove them found the others.
- The first scan listed the logo model as sound; it has three triangles without any area. They are left out now.
- "White and yellow scrolls" in our shrunken test pictures were an effect of the shrinking, not of the game.
- Ghidra prints wrong names for many constants in this program (pieces of error messages instead of segment
  numbers) and shows Windows call arguments in reverse order. Findings that matter were re-checked in the
  disassembly.
