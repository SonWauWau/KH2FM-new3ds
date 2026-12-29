# Kingdom Hearts II Final Mix for New 3DS

Werkzeuge und eigener Code, um **die eigene** Kopie von Kingdom Hearts II Final Mix (PS2) auf einem New Nintendo 3DS / New 2DS XL laufen zu lassen. Das PS2-Programm wird dafür am PC einmal in ein echtes 3DS-Programm übersetzt (statische Rekompilierung), es läuft also kein Emulator.

> **Hier ist kein Spiel drin.** Keine ISO, keine fertige App (.cia), kein übersetzter Spielcode, keine Grafiken, Töne, Texte oder Filme aus den Spieldateien (nur ein paar Screenshots auf dieser Seite) und keine Dateien aus Fan-Übersetzungen. Alles davon entsteht nur auf deinem eigenen PC aus deiner eigenen Disc.
> Kingdom Hearts gehört Square Enix und Disney. Dies ist ein privates Fanprojekt ohne Verbindung zu Square Enix, Disney, Sony oder Nintendo.

## Bilder

| Titelbild | Kampf mit vielen Effekten |
|---|---|
| ![Titelbild](screenshots/titel.png) | ![Kampf mit vielen Effekten](screenshots/kampf_effekte.png) |

| Bosskampf, beide Bildschirme | Unterer Bildschirm und eine Szene auf Deutsch |
|---|---|
| ![Bosskampf mit dem X-Knopf des 3DS](screenshots/bosskampf.png) | ![Menüs auf dem unteren Bildschirm](screenshots/menue.png)<br>![Szene mit deutschem Untertitel](screenshots/szene_deutsch.png) |

Aufgenommen mit der App im Emulator Azahar. Das Spiel und seine Figuren gehören Square Enix und Disney.

## Was schon geht

- Das ganze Spiel startet und läuft auf einem echten New 2DS XL mit 30 Bildern pro Sekunde, optional 60 (je nach Szene)
- Ton, Musik, Filme, Speichern und Laden
- Unterer Bildschirm mit Leben, Magie, Gruppe, Bildrate und Einstellungen, per Touch bedienbar
- Deutsch und Original, umschaltbar beim Start
- Knopfbilder des New 3DS statt der PlayStation-Knöpfe

## Tasten

| PS2 | New 3DS | | PS2 | New 3DS |
|---|---|---|---|---|
| Kreis | A | | L1 / R1 | L / R |
| Kreuz | B | | L2 / R2 | ZL / ZR |
| Dreieck | X | | rechter Stick | C-Stick |
| Viereck | Y | | START + SELECT (1 s) | App beenden |

## Aufbau

| Ordner | Inhalt |
|---|---|
| `tools/` | Übersetzer: PS2-Programm → C++ und ARM-Code, dazu Prüfungen |
| `patches/` | Änderungen an [PS2Recomp](https://github.com/ran-j/PS2Recomp) |
| `gate2/` | Laufzeit für den übersetzten Code, Massentests gegen die Vorlage |
| `gate3/` | erste Bilder auf dem Grafikchip, Zugriff auf die Dateien der Disc |
| `gate4/` | das Betriebssystem der PS2 nachgebaut: Threads, Disc, Speicherkarte, PC-Version zum Testen |
| `gate5/` | dasselbe auf dem 3DS |
| `gate6/` | Grafik: Vektoreinheit und Zeichenbefehle der PS2 auf dem 3DS-Chip |
| `gate7/` | die App: Bild, Ton, Filme, unterer Bildschirm |
| `gate8/` | Sprache und Knopfbilder |
| `GATES.md` | Messwerte, Regeln des Grafikchips, Entscheidungen (Englisch) |

## Was man braucht

- die eigene Disc von Kingdom Hearts II Final Mix, als ISO
- Linux oder WSL, Python 3, devkitPro (devkitARM, libctru, citro3d), makerom, bannertool
- PS2Recomp nach `external/PS2Recomp`, mit den Änderungen aus `patches/`
- einen New 3DS oder New 2DS XL mit eigener Software (ein alter 3DS ist zu langsam)

Die Skripte erwarten den Ordner unter `~/kh2-3ds`. Wo in Pfaden `YOU` steht, gehört der eigene Benutzername hin. Das Bild für den unteren Bildschirm (`gate7/art/panel_user.bmp`) und die eigenen Übersetzungstexte (`gate8/numbers_de.py`) sind nicht dabei.

---

**English:** Tools and our own code to run *your own* copy of Kingdom Hearts II Final Mix (PS2) natively on a New 3DS / New 2DS XL by static recompilation. No game data, no built app and no translated game code are included. Not affiliated with Square Enix, Disney, Sony or Nintendo.
