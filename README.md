# Kingdom Hearts II Final Mix for New 3DS v.01

Tools and our own code to run **your own** copy of Kingdom Hearts II Final Mix (PS2) on a New Nintendo 3DS / New 2DS XL. The PS2 program is translated once, on your PC, into a real 3DS program (static recompilation), so there is no emulator involved.

> **There is no game in here.** No ISO, no finished app (.cia), no translated game code, no graphics, sounds, texts or movies from the game's files (only a few screenshots on this page), and no files from fan translations. All of that is created only on your own PC from your own disc.
> Kingdom Hearts belongs to Square Enix and Disney. This is a private fan project with no connection to Square Enix, Disney, Sony or Nintendo.

## Screenshots

| Title screen | A fight with many effects |
|---|---|
| ![Title screen](screenshots/title.png) | ![A fight with many effects](screenshots/fight_effects.png) |

| Boss fight, both screens | Lower screen, and a scene in German |
|---|---|
| ![Boss fight with the X button of the 3DS](screenshots/boss_fight.png) | ![Menus on the lower screen](screenshots/menu.png)<br>![Scene with a German subtitle](screenshots/scene_german.png) |

Taken with the app in the emulator Azahar. The game and its characters belong to Square Enix and Disney.

## What works

- The whole game starts and runs on a real New 2DS XL at 30 frames per second, 60 as an option (depending on the scene). Heavy fights can still drop below that
- Sound, music, movies, saving and loading
- Lower screen with health, magic, party, frame rate and options, all usable by touch
- German and English, chosen at the start. Both need the matching fan translation, which you have to bring yourself
- Button pictures of the New 3DS in place of the PlayStation ones

## Buttons

| PS2 | New 3DS | | PS2 | New 3DS |
|---|---|---|---|---|
| Circle | A | | L1 / R1 | L / R |
| Cross | B | | L2 / R2 | ZL / ZR |
| Triangle | X | | L3 / R3 | ZL + SELECT / ZR + SELECT |
| Square | Y | | Right stick | C-Stick |
| START, SELECT | START, SELECT | | Quit the app | START + SELECT (1 s) |

## Layout

| Folder | Contents |
|---|---|
| `tools/` | the translator: PS2 program → C++ and ARM code, plus checks |
| `patches/` | changes to [PS2Recomp](https://github.com/ran-j/PS2Recomp) |
| `gate2/` | runtime for the translated code, mass tests against a reference |
| `gate3/` | first pictures on the graphics chip, access to the files of the disc |
| `gate4/` | the PS2's operating system rebuilt: threads, disc, memory card, and a PC version for testing |
| `gate5/` | the same on the 3DS |
| `gate6/` | graphics: the PS2's vector unit and drawing commands on the 3DS chip |
| `gate7/` | the app: picture, sound, movies, lower screen |
| `gate8/` | languages and button pictures |
| `GATES.md` | measurements, rules of the graphics chip, decisions |

## What you need

- your own disc of Kingdom Hearts II Final Mix, as an ISO
- Linux or WSL, Python 3, devkitPro (devkitARM, libctru, citro3d), makerom, bannertool
- PS2Recomp in `external/PS2Recomp`, with the changes from `patches/`
- a New 3DS or New 2DS XL that can run homebrew (an old 3DS is too slow)

The scripts expect the folder at `~/kh2-3ds`. Where a path says `YOU`, put your own user name. Not included: the picture for the lower screen (`gate7/art/panel_user.bmp`) and our own German texts (`gate8/numbers_de.py`).

Some strings in the code are German on purpose: they are what the app shows in its German mode.
