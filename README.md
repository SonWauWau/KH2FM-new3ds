# Kingdom Hearts II Final Mix for New 3DS v.04

Tools and our own code to run **your own** copy of Kingdom Hearts II Final Mix (PS2) on a New Nintendo 3DS / New 2DS XL. The PS2 program is translated once, on your PC, into a real 3DS program (static recompilation), so there is no emulator involved.

> **There is no game in here.** No ISO, no finished app (.cia), no translated game code, no graphics, sounds, texts or movies from the game's files (only a few screenshots on this page), and no files from fan translations. All of that is created only on your own PC from your own disc.
> Kingdom Hearts belongs to Square Enix and Disney. This is a private fan project with no connection to Square Enix, Disney, Sony or Nintendo.

**Want to play? Go to [Make your own app, step by step](#make-your-own-app-step-by-step).** You choose your disc image in a small program for Windows, Linux or Mac, press Start and wait.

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
- [ ] A PC with Windows 10 or 11 (64 bit), 8 GB of memory and 30 GB free on drive C:. Or [Linux or a Mac](#linux-and-mac)
- [ ] **Your own disc** of the Japanese *Kingdom Hearts II Final Mix* (SLPM-66675) as an `.iso` file, **not patched**
- [ ] If you want English texts: a **second** copy of the disc with the English patch by Crazycatz00 already in it, as `.iso` or `.chd` (tested with v0.99.15222.0425r). If you patch it yourself, choose the new file the patcher makes (usually `KH2FM.new.iso`), not the one you put in. The patch file alone is not enough
- [ ] If you want German texts: a copy of the disc with the German patch already in it, as `.iso` or `.chd`, **or** the six `.kh2patch` files of the patch

Without a translation the texts are Japanese and the voices are English. You can have English and German together, the app asks at the start.

We cannot give you the game or the patches, and please do not ask for them in the issues.

### Step 1: Download the Builder

Get **`KH2FM-Builder-windows-x86_64.exe`** from the [newest release](https://github.com/SonWauWau/KH2FM-new3ds/releases/latest) (under "Assets") and start it.

Windows says "Windows protected your PC"? That comes with every small program that has no paid signature. Click **More info**, then **Run anyway**. If you would rather not run a downloaded program: everything in it is in this repo, see [Without the .exe](#without-the-exe).

### Step 2: Choose your files

1. **The game:** the `.iso` of the Japanese disc. This one is needed.
2. **English**, if you want it: the copy with the English patch, `.iso` or `.chd`.
3. **German**, if you want it: the copy with the German patch, `.iso` or `.chd`, or the folder with the six `.kh2patch` files.
4. **Where to put the result:** any folder with 8 GB of room.

You can also drag the files into the fields.

### Step 3: Press Start and wait

- **The first time** it may ask to install Linux inside Windows (WSL, a part of Windows made by Microsoft). Say yes. If it tells you to restart the PC, do so, open the Builder again and press Start. It remembers your files.
- It checks your files first and tells you if something is wrong with them.
- It took 20 minutes on a fast PC (16 threads) and 45 minutes in a test with 4 cores and 4 GB of memory. The first time comes the download on top (about 250 MB, and Linux if it is missing). Slow PCs and hard disks can take longer.
- You may stop it or close it at any time. The next time it goes on where it was.

### Step 4: Copy it onto the SD card

1. Switch the 3DS off, put its SD card into your PC.
2. Press **Copy to SD card...**, choose the card, press **Copy**. Nothing on the card is deleted and your saves stay as they are.
3. Eject the card in Windows, put it back into the 3DS.

Your card is not in the list? Press **Open the result** and copy **both** folders, `cias` and `kh2`, to the top of the card yourself, not inside another folder:

```
SD card
 ├─ cias
 │   └─ kh2game.cia
 ├─ kh2
 │   ├─ disc.0, disc.1, models.bin, movies.bin, ...
 └─ (everything that was there before)
```

### Step 5: Install it on the 3DS

1. Open **FBI**, then **SD**, then **cias**, then **kh2game.cia**, then **Install CIA**.
2. **For sound** (only once per 3DS; skip it if other homebrew has sound already): install and start the small app [DSP1](https://github.com/zoogie/DSP1/releases). It makes the file `3ds/dspfirm.cdc` on your card.
3. Go back to the HOME menu and start the game. Have fun!

The **HOME button** pauses the game: you can go back to it or close it from the HOME menu. Or hold **START + SELECT** for one second to quit.

### Problems

| What you see | What to do |
|---|---|
| "The game you chose is not the right one" | It must be the Japanese *Final Mix* (SLPM-66675, not the first Kingdom Hearts II, SLPM-66233) as it was sold, without any patch, unpacked (not `.zip`, `.7z`, `.rar`). The line with a `!` says what is wrong |
| "This place cannot be read from Linux" | Copy the file to a folder on drive C: and choose it there |
| "Could not download" | Check your internet connection and press Start again |
| "Not enough room" | Make room on the drive it names and press Start again |
| Installing Linux fails, or something about "virtualization" | Virtualization is switched off in your PC's BIOS. Search the internet for the name of your PC and "enable virtualization", then try again |
| "This step failed" | Press Start once more. If it fails at the same place, open an issue with the text you see and the file it names (button **Logs**). Never attach your disc, the patches or the result |
| "The card must be FAT32" | The 3DS cannot read this card. Use the card that is normally in your 3DS |
| No sound on the 3DS | Step 5, point 2 |
| The app says that files are missing | The folder `kh2` is not at the top of the card, or not everything was copied. Copy it again |
| It is slow in big fights | Known, see [What works](#what-works). On the lower screen under OPTIONS, "Sharper picture" off and "Automatic speed" on help |

### New version? Use the Updater

Get **`KH2FM-Updater-windows-x86_64.exe`** from the [newest release](https://github.com/SonWauWau/KH2FM-new3ds/releases/latest) once. From then on, for every new version:

1. Put the SD card of your 3DS into the PC on which you built the game, and start the Updater.
2. Press **UPDATE**. It gets the newest version by itself, builds only what is new from your own disc (a few minutes, on slow PCs longer), and replaces only the files on the card that changed.
3. Put the card back into the 3DS and install `cias/kh2game.cia` with **FBI**.

Your saves stay: the Updater never writes into `kh2/save`, and it keeps a copy of your saves in the folder `KH2FM-Updater` in your user folder. It needs the disc images you gave the Builder, and the Builder's work inside Linux. It is new: tested on one PC with a copy of a card, not yet with a real SD card. Please report problems under Issues.

The Builder can still do it, too: download the new one, press Start, then **Copy to SD card...**. Do not delete the folder `kh2` on the card, your saves are in it.

**Need the room back?** The Builder keeps its things in the folder `KH2FM-Builder` in your user folder, and its work (about 12 GB) inside Linux. If you use that Linux for nothing else, open the Windows start menu, type `cmd`, press Enter, and enter `wsl --unregister Ubuntu-24.04`. **This deletes the whole Linux and everything in it.** The next build or update then starts from zero. The folder with the result (about 7 GB) can go as soon as everything is on the card.

**Please keep the result to yourself.** It contains the game. Do not upload or share it.

### Linux and Mac

The steps are the same as above, only the download and the first start are different. These versions are new: on Linux a whole build was tested, **on a real Mac nothing was tested yet**. Please report problems under Issues.

| | Builder | Updater |
|---|---|---|
| Linux (64 bit PC) | `KH2FM-Builder-linux-x86_64.tar.gz` | `KH2FM-Updater-linux-x86_64.tar.gz` |
| Mac (Apple chip or Intel, macOS 13 or newer) | `KH2FM-Builder-mac.zip` | `KH2FM-Updater-mac.zip` |

The window is a page in your browser. It is shown by the program on your own computer, nothing is sent anywhere. Closing the page while it builds does not stop the work: start the program again to see it. To stop, press **Stop**. If nothing is being built, the program ends by itself after you close the page.

**Linux:** unpack the file (right click, "Extract"), then right click the program and choose "Run as a Program", or start it in a terminal with `./KH2FM-Builder`. If tools are missing it installs them and Linux asks for your password (Ubuntu, Debian, Fedora, Arch, openSUSE; only Ubuntu was tested). It works in `~/kh2fm-build` (about 12 GB) and keeps its settings in `~/KH2FM-Builder`.

**Mac:**
1. Double-click the `.zip`, then the program. macOS says it cannot check it, because it has no paid signature. Close that message, open **System Settings**, then **Privacy & Security**, scroll down and click **Open Anyway**.
2. The first time it downloads a small Linux, in which it builds, and on a Mac with an Apple chip it asks whether it may install Apple's Rosetta. You need 35 GB of free room and 8 GB of memory or more.
3. macOS may ask whether the program may read the folder with your disc or the SD card. Say yes.

Need the room back? On both, delete the folder `KH2FM-Builder` in your home folder, on Linux `kh2fm-build`, too. The next build then starts from zero.

### Without the .exe

**Windows:** click the green button **Code** on this page, then **Download ZIP**. Unpack it, put your files into the folder `input` and double-click `START_WINDOWS.bat`. The result is in the folder `output`.

**Linux:** put your files into `input`, then:

```bash
./make_cia.sh
```

On Ubuntu, Debian, Fedora, Arch and openSUSE it installs what is missing (it asks for your password), on others it tells you what to install. The work folder is `~/kh2fm-build`.

```
input
 ├─ my game.iso              the Japanese disc, needed
 ├─ my game english.chd      only for English
 └─ my game german.iso       only for German, or a folder with the six .kh2patch files
```

## For developers

`make_cia.py` runs all steps one after the other and is the best place to see how things fit together. It fetches PS2Recomp, devkitARM, makerom and a few lists at fixed versions and checks every file. The scripts expect the project at `~/kh2-3ds`; `make_cia.py` gives them a home folder of their own, so nothing else on your PC is touched. Where a path in a test tool says `YOU`, put your own user name.

`builder/` is the Windows program, a window around `make_cia.py` with this project packed into it. `python builder/build_exe.py` makes it with the C# compiler that is part of Windows. The `.exe` in the releases is built by GitHub itself out of this code, see `.github/workflows/release.yml`.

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
| `banner/` | what the HOME menu shows of the app: 3D logo, icon, two short sounds. Added for this port, not needed to build it |
| `builder/` | the Windows program |
| `desktop/` | the programs for Linux and Mac, Builder and Updater in one: `python3 desktop/build.py` makes them (needs Go) |
| `GATES.md` | measurements, rules of the graphics chip, decisions |

Not included: our artwork for the lower screen (without it the app draws a plainer one) and our own German texts for places the German patch leaves empty (`gate8/numbers_de.py`). Some strings in the code are German on purpose: they are what the app shows in its German mode.
