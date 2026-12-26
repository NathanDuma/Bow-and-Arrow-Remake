# Bow and Arrow

A remake of *Bow and Arrow: In Search of the Greatest Archer* (John Di Troia, Windows 3.1, 1992-1995) for **64-bit
Windows** and the **Nintendo 64**: all 22 levels and the ending, rebuilt from the decompiled full version 1.03.

The rules are checked step by step against the original program's own machine code (see [Tests](#tests)).

**Play it on Windows:** download [BowAndArrow-Windows.zip](https://github.com/NathanDuma/Bow-and-Arrow-Remake/raw/main/distribution/BowAndArrow-Windows.zip),
extract it and open "Bow and Arrow".

## Building

You need your own copy of the original (`B&ARROW.EXE` and `B&AMUSIC.DLL`, version 1.03 Unabridged). Its pictures,
texts and tunes are read from there. (The finished program in `distribution/` does contain them.)

    python build.py             both versions, into dist/
    python build.py windows     only dist/Bow and Arrow.exe
    python build.py n64         only dist/BowAndArrow.z64
    python build.py test        builds and runs every test (under a minute)
    python build.py --original FOLDER ...    if the original isn't in ../original/ARROW

Windows needs MSYS2's UCRT64 gcc and SDL2. The Nintendo 64 needs WSL Ubuntu with the Modern SDK (libultra, NuSystem).
The tests need `pip install unicorn`. The finished programs contain the original's art,
which belongs to John Di Troia.

## Playing

| | Windows | Nintendo 64 |
| --- | --- | --- |
| Load an arrow | right mouse button, or Ctrl | B or Z |
| Draw the bow | hold left mouse button, or Space | hold A |
| Shoot | let go | let go |
| Walk | move the mouse, or Up and Down, while drawing | stick or pad while holding A |
| Pause, menu | Esc or F3 | Start |
| Full screen | F11 | |
| Speed meter | | L + R + C-up |

A game controller works on Windows too. `--small` and `--large` start with the original's 600x400 and 800x600 fields.

The controls start on **easy**: Up and Down (or the stick) always walk, and the bow loads itself. The table shows the
original's way, which is an option.

Other options: original or fast speed, smooth or stepped movement, sound, the new or the Windows 3.1 look, and whether
the original's bugs that leave you stuck are repaired.

Saves use the original's file format: a `B&ARROW.INI` from the original works next to the Windows program.

## What is where

| Folder | Contents |
| --- | --- |
| `src/core/` | the rules: no drawing, sound or clock, the same code everywhere |
| `src/app/` | title, scrolls, menus, saves, smooth movement, sound: shared too |
| `src/win/`, `src/n64/` | the two machines |
| `tools/` | reads the original's data; `tools/re/` are the analysis scripts |
| `tests/` | see below |
| `distribution/` | the finished Windows program with instructions, and as a zip |
| `old-remake/` | the 2018 Nintendo 64 remake (12 levels, made from the demo by eye) |
| [JOURNAL.md](JOURNAL.md), [PLAN.md](PLAN.md), [docs/tcrf.md](docs/tcrf.md) | what was decided and found; Cutting Room Floor notes |

## Tests

- `tests/parity.py`: runs the **original's code** in an emulated processor and the remake with the same mouse
  movements, and compares every object, score and random number after every step.
- `tests/n64_check.py`: runs the **Nintendo 64 program's code** in an emulated MIPS processor, carries out its display
  lists in a small model of the graphics chip, and compares every pixel with the Windows version.
- `tests/stuck.c`: every level can end when the fixes are on.
- `tests/screens.c`: all screens, menus and saves. `tests/mutants.py`: do the parity tests notice planted mistakes?

These say nothing about timing on a real Nintendo 64; that needs the console and the speed meter.
