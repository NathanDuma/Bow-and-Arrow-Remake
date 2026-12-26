# Bow and Arrow: decompiled remake plan

> **Status, 2026-12-26: built.** Phases 0 to 4 and the code of phase 5 are done. Still open: playing the ROM on a
> real Nintendo 64 (60 fps is estimated, not measured), and a complete playthrough by a person. The text below is the
> original plan. Where the result differs: the N64 shows the original's full 640x480 instead of 320x240; saves are in
> SRAM instead of EEPROM; bugs that leave you stuck are fixed by default, with an option to put them back; and the
> folders are as in the [README](README.md). Decisions are in the [journal](JOURNAL.md).

## Goal

1. Decompile the full Windows game (version 1.03 "Unabridged", 1995) into readable C.
2. One game, all **22 levels** plus the ending, running on **64-bit Windows** and the **Nintendo 64**.
3. Prove it plays like the original, tick by tick, wherever that is possible.
4. A steady **60 fps** on N64, and a repaired N64 logo.
5. Keep a [journal](JOURNAL.md) and collect material for a [Cutting Room Floor page](docs/tcrf.md).

The existing N64 remake (12 levels, based on the demo) is the starting point for the N64 platform
code. Its game logic is replaced, because it was written by eye rather than from the original.
The libdragon files are ignored.

## What we know (measured 2026-12-26)

| Fact | Why it matters |
| --- | --- |
| `B&ARROW.EXE` is a 16-bit Windows program (NE, linker 5.30), not packed | Can be decompiled directly, but **cannot run on 64-bit Windows** without an emulator |
| 36,027 bytes of game code in about 50 functions, plus 10,145 bytes that are mostly the C library | Small enough to decompile completely |
| All game objects live in one table: **20 slots of 30 bytes** | Trivial memory and CPU load for an N64. It is also easy to compare during testing |
| Positions and speeds are whole numbers | No floating-point differences between PC and N64 |
| Random numbers are Microsoft C's `rand()` (`seed * 214013 + 2531011`) | We can reproduce every "random" level exactly |
| 82 bitmaps, 16 colours each, 247 KB as 4-bit N64 textures | They fit the N64's palette textures as they are, with no colour loss |
| Sound is the PC speaker through `B&AMUSIC.DLL`: note tables and noise | Easy to extract and replay |
| The main timer asks for 25 ms, but Windows 3.1 timers tick about every 55 ms | See "Speed" below. This is the biggest open question |

### The 22 levels

"Arrows" is what the level setup adds to your quiver; unused arrows carry over. Speeds are pixels per tick.

| # | Name | Contents | Arrows added | In old remake |
| ---: | --- | --- | ---: | --- |
| 1 | Target Practice | Line of red balloons | one each, max 15 | yes |
| 2 | More Target Practice | Balloons, a quarter of them yellow (minus points) | one per red | yes |
| 3 | Bouncing Bubbles | Butterflies in bubbles | one each | yes |
| 4 | SLIMED | 30 slimes, speed 5 | 30 | yes |
| 5 | Bulls Eye | Moving target | 1 | yes |
| 6 | FIREBALLS | 60 fireballs, speed 8 | 60 | yes |
| 7 | Unfriendly Skies | 15 vultures and the dove | 16 | yes |
| 8 | Whrrrrrrrrrr | 80 whirlwinds, speed 10 | 80 | yes |
| 9 | Dark Forest | Apple-throwing trees; flame appears only if the dove got through | one per tree | yes |
| 10 | Bulls Eye | As level 5 | 1 | yes |
| 11 | Marching Pyronians | 100 fire walkers, speed 7 | 100 | yes |
| 12 | Imprisoned | Fairies, a quarter turned into watchers | one per fairy | yes |
| 13 | Berserk | 20 barbarians with axes | 20 | **no** |
| 14 | Outpost | Catapult, rat, ricochet shot | 1 | **no** |
| 15 | Dragons | One dragon | 1 | **no** |
| 16 | Bulls Eye | As level 5 | 1 | **no** |
| 17 | Night Predators | 75 bats, diagonal flight | 75 | **no** |
| 18 | Demons | One demon, eye bolts | 1 | **no** |
| 19 | Harpies | Harpies with small arrows | one each | **no** |
| 20 | Imperial Guards | Guards with shields and tridents | one each | **no** |
| 21 | Bulls Eye | Target plus golden ring | 1 | **no** |
| 22 | The Duel | The Black Archer | 10 | **no** |

After level 22 the scroll shows the victory text.

## Structure

    src/core/             game rules in C: no Windows, no N64, no allocation, whole numbers only
    src/platform/win64/   SDL2: window, mouse/keyboard/controller, sound, settings
    src/platform/n64/     NuSystem: drawing, controller, sound, EEPROM saves (from the existing code)
    tools/re/             our analysis scripts
    tools/assets/         converts art, text, notes from the user's own copy of the game
    tests/                recordings and comparison tests

Outside the repository, next to it: `original/` (untouched game), `extracted/` (art) and `re-local/`
(Ghidra project and raw decompiler output). These are never committed.

C rather than C++: the original is C, and so is the current N64 code.

## Phases

Each phase ends with something you can check.

### 0. Workspace: done
Archive extracted and hashed, repository cloned, first Ghidra pass, level list, art extracted,
logo fault found. The N64 toolchain (Modern SDK with NuSystem) is already installed in WSL.

### 1. Name everything
- Name and type every game function and global; describe the 30-byte object record.
- Check anything surprising in the disassembly, because the decompiler hides arguments in 16-bit code.
- **Done when:** every byte of the game segment belongs to a named function with a known purpose.

### 2. Test harness (the "oracle")
- Run the **original machine code** in a small 16-bit CPU emulator with our own stand-ins for the 100 or so
  Windows functions it calls. We control time, mouse and random seed, so every run is repeatable.
- Record the object table, score, arrows and lives after every tick, and every drawing call.
- **Done when:** level 1 of the original can be played from a script, twice, with identical results.

### 3. Game core
- Rewrite in order: object table and main tick, archer, levels 1 to 6, 7 to 12, 13 to 18, 19 to 22, then
  scoring, bonuses, feathers, saves.
- Each level is compared with the oracle as it is written, not at the end.
- **Done when:** all 22 levels and the ending match.

### 4. Windows 64-bit version
- SDL2, one `.exe`. Mouse controls as in the original, plus keyboard and controller.
- Field sizes 600x400, 640x480 and 800x600, saves, high score, quick help, sound on/off.
- **Done when:** the game can be finished from level 1 to 22 on Windows 11.

### 5. Nintendo 64 version
- Move the build to the Modern SDK. First rebuild the *old* remake with it as a speed baseline.
- New sprite renderer (below), new game core, controller mapping, EEPROM saves, sound.
- Fix the logo (below).
- **Done when:** all 22 levels run at 60 fps on real hardware through the EverDrive.

### 6. Finish
- Final parity report, playtest, article draft, README.

## Parity testing: what is possible

**Yes, for the rules of the game**, and more strictly than for most games: little code, whole numbers,
one object table, and a known random generator.

| Area | Method | Expected result |
| --- | --- | --- |
| Movement, hits, scoring, enemies, arrows | Same recorded input through original and remake; compare state every tick | Exact |
| Level layouts | Same random seed on both sides | Exact |
| N64 against Windows | Same recordings, checksum per tick | Exact |
| Pictures | Compare the list of bitmaps and positions; screenshots at 640x480 | Exact for sprites |
| Text | Drawn by Windows with its "Helv" font | Close, not identical |
| Sound | Compare note and length tables | Notes exact, tone approximate |
| Real-time speed | Depends on the PC and Windows version | Must be chosen, see below |

If the harness turns out not to work, the fallback is the original inside Windows 3.1 in DOSBox-X with
recorded input. That is slower and less precise, and needs a copy of Windows 3.1. A short session there is
useful anyway, to confirm that the harness behaves like a real system.

**Not a goal:** rebuilding identical machine code.

## Speed

The game asks Windows for a tick every 25 ms (40 per second). Windows 3.1 could only deliver about
18 per second; later versions could be faster. So the same game ran at different speeds on different PCs.

**Proposal:** default to the Windows 3.1 speed, measured in phase 2, with a "fast" option at the requested
40 per second.

Drawing is separate: the game logic runs at its own tick, and the screen is redrawn 60 times a second with
positions moved forward between ticks. Objects travel in straight lines, so this gives smooth motion without
changing the rules.

## Why the old N64 version is slow, and how to reach 60 fps

These come from reading the code. They still need measuring on hardware (phase 5 baseline).

| Found in the current code | Replacement |
| --- | --- |
| Built with `-g`, no optimisation, debug libraries (`-DNU_DEBUG`, `_d` libraries) | `-O2`, release libraries |
| Clears a full-screen depth buffer every frame, and sprites use it (`SP_Z`), in a 2D game | No depth buffer |
| Every sprite sets up and tears down the old Sprite Library and rebuilds its display list each frame | Direct textured rectangles, one setup per frame |
| 16-bit colour textures, smoothed and scaled | 4-bit palette textures: a quarter of the data |
| Scroll text is drawn twice per frame (`font_show_string` runs again after the `switch`) | Drawn once |
| Game text goes through the debug console (`nuDebCon`) | A real font |
| Up to 50 enemies at once, each with allocated memory | The original's 20 fixed slots |
| Arrows move once in the update and **again in the drawing code**, so their speed depends on frame rate | Logic never runs in drawing code |

**Budget:** 16.7 ms per frame. The load is at most 20 sprites, the archer and a flat green field, which is
light for the N64. The target is under 8 ms for both CPU and graphics, measured by an on-screen meter in
test builds.

**Resolution:** keep the original's 640x480 coordinates and show them at 320x240 first. A sharp 640x480 mode
is worth trying afterwards, and is kept only if it also holds 60 fps.

**Controls (proposal):** the original loads with one mouse button, then draws and walks while holding the other.
On N64: B loads, hold A to draw, stick or D-pad walks while A is held, release A to shoot. A "simple" option
keeps your current one-button controls.

## The N64 logo

The 3D model is fine: 96 triangles, closed, no missing faces and none inside out
(checked with `tools/re/check_logo_mesh.py`). The drawing code is the problem:

1. The numbers stored per corner are **lighting directions**, but lighting is off, so the N64 shows
   them as **colours**. That produces the random pink, green and blue patches.
2. Corners are shared between faces, so one corner can't hold the right colour for each face.
3. The perspective scale is calculated but never sent to the graphics chip (`gSPPerspNormalize` is missing),
   which costs precision.

**Fix:** give each face its own corners and a set colour, turn lighting off on purpose, send the perspective
scale, and stop drawing the "NINTENDO 64" text through the slow sprite path. Checked by picture in an
emulator, then on hardware.

## Risks

| Risk | Answer |
| --- | --- |
| Original speed is uncertain | Measure it, and make it a setting |
| Emulator timing differs from real N64 | 60 fps only counts when measured on the console |
| Original bugs: keep or fix? | Keep those that affect play, list them, offer fixes as options |
| **Rights** | The game's licence forbids reverse engineering and redistribution, and this repository is **public** and already contains game art. The original, raw decompiler output and newly extracted art stay out of it. Consider making it private, or asking the author, before publishing the decompiled version. The Nintendo logo in a public ROM is a separate trademark question. This is not legal advice |

## Decisions for you

| # | Question | Recommendation |
| --- | --- | --- |
| 1 | Repository public or private? | Private while the decompilation is in progress |
| 2 | Default speed | Windows 3.1 speed, "fast" as an option |
| 3 | N64 controls | Original style by default, "simple" as an option |
| 4 | Original bugs | Keep by default, fixes optional |
