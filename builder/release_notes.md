Builds Kingdom Hearts II Final Mix for New 3DS / New 2DS from **your own disc**. There is no game in it.

1. Download `KH2FM-Builder-windows-x86_64.exe` below and start it. Windows warns because the file has no paid signature: **More info**, then **Run anyway**.
2. Choose your files, press **Start** and wait.
3. Press **Copy to SD card...**, then install `cias/kh2game.cia` with FBI.

**You have built the game before, on this PC?** Then take `KH2FM-Updater-windows-x86_64.exe` instead: put in the SD card of your 3DS, press **UPDATE**, install `cias/kh2game.cia` with FBI. Only what is new is built and copied, your saves stay. You need to download the Updater only once. It is new and not tested with a real SD card yet: please report problems under Issues.

**Linux or Mac?** Take the files with `linux` or `mac` in their name, and read [how to start them](https://github.com/SonWauWau/KH2FM-new3ds#linux-and-mac). They are new, and not tested on a real Mac yet.

The [guide on the front page](https://github.com/SonWauWau/KH2FM-new3ds#make-your-own-app-step-by-step) explains every step.

This is an early version. Not tested yet: a PC that has no Linux (WSL) so far. Please report problems under Issues, but never attach the game, the patches or the result.

**New in 0.3.1**

- The app has its own look in the HOME menu: a 3D logo on the upper screen, an icon, and a sound when you select it. Another short sound plays when the game starts.

**New in 0.3**

- The HOME button works: the game pauses, and you can go back to it or close it from the HOME menu. If the game is saving, it finishes that first.
- Closing the game should no longer crash the console. Parts of the game were still running when its memory was already gone; crash reports from a real New 2DS XL showed it.
- Both were tested on the PC only, not yet on a real console. If something still goes wrong, please open an issue and attach `kh2/close.txt` from the SD card.
- Already built the app? Build it again with this version, copy the result to the SD card and install the new `cias/kh2game.cia`. Save in the game first. Your save in `kh2/save` stays.

**New in 0.2.1**

- Fixed a crash in Port Royal: the game stopped in three fights, one of them the second fight against the Grim Reaper. Checked in the PC version of the port, not yet on a real 3DS.

**New in 0.2**

- English: any copy with the English patch in it is taken now, also one you patched yourself. Version 0.1 took only one exact copy.
- German: a copy with the German patch in it (`.iso` or `.chd`) is taken too, not only the `.kh2patch` files.
- Clearer messages if a file is the wrong one, and a `.chd` that cannot be read no longer hangs.
