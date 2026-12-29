# Kingdom Hearts II Final Mix for New 3DS v.01

Tools and our own code to run **your own** copy of Kingdom Hearts II Final Mix (PS2) on a New Nintendo 3DS / New 2DS XL. The PS2 program is translated once, on your PC, into a real 3DS program (static recompilation), so there is no emulator involved.

> **There is no game in here.** No ISO, no finished app (.cia), no translated game code, no graphics, sounds, texts or movies from the game's files (only a few screenshots on this page), and no files from fan translations. All of that is created only on your own PC from your own disc.
> Kingdom Hearts belongs to Square Enix and Disney. This is a private fan project with no connection to Square Enix, Disney, Sony or Nintendo.

**Want to play? Go to [Make your own app, step by step](#make-your-own-app-step-by-step).** You put your disc image into a folder, double-click one file and wait.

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

## Make your own app, step by step

You need no knowledge of programming. Your part takes about 15 minutes, the PC does the rest alone.

### What you need

- [ ] A **New** Nintendo 3DS, New 3DS XL or New 2DS XL. An old 3DS or 2DS is too slow, it does not work there
- [ ] Custom firmware and the app **FBI** on it. If you do not have that yet, follow <https://3ds.hacks.guide> first
- [ ] 8 GB free on the SD card of the 3DS
- [ ] A PC with Windows 10 or 11 (64 bit), 8 GB of memory and 30 GB free on drive C:
- [ ] **Your own disc** of the Japanese *Kingdom Hearts II Final Mix* (SLPM-66675) as an `.iso` file, **not patched**
- [ ] If you want English texts: a **second** copy of the disc with the English patch by Crazycatz00 (tested with v0.99.15222.0425r), as `.iso` or `.chd`
- [ ] If you want German texts: the six `.kh2patch` files of the German patch

Without a translation the texts are Japanese and the voices are English. You can have English and German together, the app asks at the start.

We cannot give you the game or the patches, and please do not ask for them in the issues.

### Step 1: Download this project

1. On this page click the green button **Code**, then **Download ZIP**.
2. Right-click the ZIP, choose **Extract all**.

### Step 2: Put your files into the folder `input`

Open the unpacked folder, there is a folder called `input`. Copy the `.iso` into it, and the translations if you have them. The names of the files do not matter. It should look like this:

```
input
 ├─ my game.iso              the Japanese disc, needed
 ├─ my game english.chd      only for English
 └─ german                   only for German, the six .kh2patch files
```

### Step 3: Double-click `START_WINDOWS.bat`

- Windows says "Windows protected your PC"? Click **More info**, then **Run anyway**.
- **The first time** it may install Linux inside Windows (WSL, a part of Windows made by Microsoft). Click **Yes** when Windows asks. If it tells you to restart the PC, do so and double-click `START_WINDOWS.bat` again.
- It checks your files first and tells you if something is wrong with them.
- Now wait. It took 20 minutes on a fast PC (16 threads) and 45 minutes in a test with 4 cores and 4 GB of memory. The first time comes the download on top (about 250 MB, and Linux if it is missing). Slow PCs and hard disks can take longer.
- You may close the window at any time. Double-click again and it goes on where it stopped.

When you read **FINISHED**, a folder called `output` opens.

### Step 4: Copy it onto the SD card

1. Switch the 3DS off, put its SD card into your PC.
2. Copy **both** folders from `output` onto the card: `cias` and `kh2`. Put them at the top of the card, not inside another folder. If Windows asks whether to merge folders, say yes.

```
SD card
 ├─ cias
 │   └─ kh2game.cia
 ├─ kh2
 │   ├─ disc.0, disc.1, models.bin, movies.bin, ...
 └─ (everything that was there before)
```

3. Eject the card in Windows, put it back into the 3DS.

### Step 5: Install it on the 3DS

1. Open **FBI**, then **SD**, then **cias**, then **kh2game.cia**, then **Install CIA**.
2. **For sound** (only once per 3DS; skip it if other homebrew has sound already): install and start the small app [DSP1](https://github.com/zoogie/DSP1/releases). It makes the file `3ds/dspfirm.cdc` on your card.
3. Go back to the HOME menu and start the game. Have fun!

To quit, hold **START + SELECT** for one second.

### Problems

| What you see | What to do |
|---|---|
| "I did not find the game" | The `.iso` is not in `input`, is still packed (`.zip`, `.7z`, `.rar`), or is another version. Lines with a `!` above it say which |
| "is Final Mix, but changed by a patch" | You need the disc as it was sold, without any patch. The patched copy is only an extra |
| "Could not download" | Check your internet connection and start again |
| "Not enough room" | Make room on the drive it names and start again |
| The window closes or the PC was switched off | Double-click `START_WINDOWS.bat` again, it goes on |
| Installing Linux fails, or something about "virtualization" | Virtualization is switched off in your PC's BIOS. Search the internet for the name of your PC and "enable virtualization", then try again |
| "This step failed" | Start it once more. If it fails at the same place, open an issue with the text you see and the file it names in `logs`. Never attach files from `input` or `output` |
| No sound on the 3DS | Step 5, point 2 |
| The app says that files are missing | The folder `kh2` is not at the top of the card, or not everything was copied. Copy it again |
| It is slow in big fights | Known, see [What works](#what-works). On the lower screen under OPTIONS, "Sharper picture" off and "Automatic speed" on help |

**New version of this project?** Download it, move your `input` folder into the new one and start again. Only what changed is built again. Then copy `cias` and `kh2` onto the card again. Your saves are in `kh2/save` on the card: do not delete the folder `kh2` there, only copy over it.

**Need the room back?** The work folder is inside Linux. When all is done you can delete it: open the Windows start menu, type `cmd`, press Enter, and enter `wsl -d Ubuntu-24.04 -u root rm -rf /root/kh2fm-build`. The next build then starts from zero.

**Please keep `output` to yourself.** It contains the game. Do not upload or share it.

### Linux

Put your files into `input` as above, then:

```bash
./make_cia.sh
```

On Ubuntu and Debian it installs what is missing (it asks for your password), on others it tells you what to install. The work folder is `~/kh2fm-build`.

## For developers

`make_cia.py` runs all steps one after the other and is the best place to see how things fit together. It fetches PS2Recomp, devkitARM, makerom and a few lists at fixed versions and checks every file. The scripts expect the project at `~/kh2-3ds`; `make_cia.py` gives them a home folder of their own, so nothing else on your PC is touched. Where a path in a test tool says `YOU`, put your own user name.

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

Not included: our artwork for the lower screen (without it the app draws a plainer one) and our own German texts for places the German patch leaves empty (`gate8/numbers_de.py`). Some strings in the code are German on purpose: they are what the app shows in its German mode.
