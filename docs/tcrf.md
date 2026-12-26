# Cutting Room Floor notes: Bow and Arrow (Windows, 1992-1995)

Raw findings for a future article. Status of each:
**confirmed** (checked in the disassembly or directly in the file), **seen** (read in the decompiled code or
visible in the files, effect not tested) or **idea**.
**Proven** means it was made to happen with the original's own code in our test bench (`tests/oracle.py`), which has
no screen or sound. Nothing here has been tried in the complete game on Windows 3.1 yet.

Version: 1.03 "Unabridged". Program dated 1995-04-01; help file built 1995-04-02 16:56 UTC.

## Unused text

| Finding | Where | Status |
| --- | --- | --- |
| "Congratulations! You have the new HIGH SCORE. The End". The program never loads it, so players never see it. A new high score only updates the status panel | text 34 | confirmed: the only text-loading routine is never given number 34 |
| `XXXXXXX`, left-over filler at the end of the *Dragons* hint topic | `B&ARROW.HLP` | seen; may or may not be visible in the help window |

## Unused sound

| Finding | Where | Status |
| --- | --- | --- |
| Sound effect 1 exists in the sound library, but the game never asks for it | `B&AMUSIC.DLL` | confirmed |
| There is no sound effect 5: the library jumps from 4 to 6 | `B&AMUSIC.DLL` | seen |

## Unused graphics

None found. All 82 bitmap names are referenced by the program. The scroll's picture has paper of white and yellow
dots, which players never see: the program floods it with solid yellow before writing on it (confirmed in the code). Whether every one is actually *shown* still
has to be checked in play.

## Cheats

- **No cheat code found.** The windows handle no typed characters. A key press is only used as "any key"
  (start the level, or bring the menu back), without looking at which key it was. The menu shortcuts are all
  documented: F1, Alt+F1, F2, F3, F4, F5. Status: confirmed for both main windows; the dialogs only
  have normal controls.
- **Save files can be edited.** `B&ARROW.INI` holds a 12-byte header and five 12-byte saves with arrows,
  level, score, a check number and lives. The check number depends **only on the level**, from a fixed list
  of 24 values, so arrows, score and lives are not protected. Lives are normally capped at 5, but the
  save has room for 15. Status: seen; not tried.
- A save with the wrong check number quietly starts a new game instead of showing an error. Status: seen.

## Bugs

| Finding | Status |
| --- | --- |
| **The last enemy can make a level endless.** If the last enemy of a wave touches the archer instead of being shot or flying past, the game forgets to check whether the level is over. The field stays empty for ever and only "Stop game" helps. Any wave level: 4, 6, 7, 8, 11, 13, 17 | proven in level 4 |
| **Shooting the dove last makes level 7 endless.** Hitting the dove never checks for the end of the level | proven |
| **Shooting too fast makes levels endless.** The game has 20 places for moving things, and arrows in the air use them too. In level 3, a butterfly freed while all places are taken is never created, yet the level waits for it to fly away. In wave levels the next enemy is lost, and all after it | proven in level 3, with an arrow every 6 ticks (about 3 a second); with one every 10 ticks it did not happen. The wave part is seen, and happens in the remake with the original rules |
| **Counted twice.** A barbarian (level 13) that is falling after a hit but still touches the archer is taken off the count, but stays on the list of falling things, so the level doesn't end | seen; happens in the remake with the original rules |
| **Yellow balloons and watchers forgive.** Watchers in level 12 should cost 500 points, but the penalty is wiped the first time they bounce off an edge | seen; the remake matches |
| **The hurt archer is hardly visible.** His "hit" picture is painted over almost at once by the normal one | seen |
| **The dragon has an extra value 3** that nothing uses. Perhaps it was meant to take three hits | seen; the purpose is a guess |
| **A bug the author kept on purpose.** The help file says that in level 9 part of the bottom tree is cut off at some screen sizes: "a bug which has, at the advice of a friend, been retained" to make the level harder | confirmed (author's own words) |
| **Graphics memory leak between levels.** When clearing the previous level, four of the clean-up lines name the wrong picture (copy and paste), so those pictures are never freed. The exit code has a similar slip | confirmed in disassembly; effect on Windows not tested |
| **Level bonus can turn into a penalty.** The bonus is arrows x 10 x level, kept in 16 bits. Above 32,767 it becomes negative and is subtracted from the score. At level 22 that takes 149 leftover arrows | confirmed in disassembly; not reproduced |
| Yellow balloons and watchers take points away when hit (-400 and -500), as designed | seen |
| **Speed depends on the computer.** The game asks for 40 ticks per second, more than Windows 3.1 timers can give | request confirmed; real speed to be measured |

## Easter eggs and curiosities

- No hidden screen or secret message found so far.
- The level 7 dove matters two levels later: if it survives, a flame appears in level 9 that lights your arrows.
  Without it the trees cannot be destroyed. The help file hides the answer behind a spoiler warning.
- The title scroll alternates with credits: music by Diana, Gary and John Di Troia; art and animation by
  John Di Troia.
- The two halves of the quick help are separate texts, one for swapped mouse buttons.
- The inactive menu says "Press SPACE bar to reactivate Menu", but any key works.
- The About box says the serial number is on the label of the master diskette, and that "This software is not
  Shareware".
- Version numbers disagree: "1.03" in the program, "v1.0" in the help rules, "Version 1.xx" in the text file.
  The text file says Windows 3.0; the program is marked for 3.10.
- Spelling: "you here a strange whirring noise", "Don't loose your head!", "raport", "curruption",
  "Loathesome".

## Debug messages

- None written by the author were found. The program contains only Microsoft's standard run-time errors
  (stack overflow, divide by 0, floating-point errors).

## About this copy

The archive came from an Android DOSBox setup (`GamesLite` folder, not part of the game). Its settings file has
sound off, a 600x400 field and a high score of 11,470, left by whoever used it. Don't describe
those as the game's defaults.

## To look for

- What sound effect 1 sounds like, and whether it fits a missing event
- Differences from the 12-level demo: text, art, level order, the demo's ending
- Whether every bitmap is shown in play
- Whether edited saves work in the original, and what 15 lives looks like on the status panel
- The endless levels on a real Windows 3.1, with a recording
- Pictures inside the help file (13 of them) compared with the game's art
- Leftover data between and after the program's sections
