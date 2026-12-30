# Gate results

## Gate 0: files - GO (2026-12-25, PC)
- ISO SHA-256 9486a553ba4355337d62b937a3206eb0360c23f2e6bf4151f1b134e44b7b47b1, the same as the decompilation's disc.
- SLPM_666.75 SHA-256 d869ce4b... matches. The five overlays from OVL.IMG match the decompilation's hashes.

## Gate 1: code size - REWORK as translated, GO on size with the lean version (2026-12-25, PC compile only)
PS2Recomp d21b8ac + patches/ps2recomp_jalr.patch, devkitARM gcc 16.1.0, -Os. Game code only, without runtime.

| Version | Main program | Five overlays | Total |
|---|---|---|---|
| PS2Recomp output, -Os | 38.2 MB | 17.1 MB | 55.3 MB |
| Lean experiment, -Os | 13.2 MB | 5.9 MB | 19.0 MB |

- Main: 13,592 functions, 2.23 MB of PS2 code. 13,591 compile. gap_00367080 is left out (3 unhandled instructions).
- Overlays: 5,433 functions, 1.05 MB of PS2 code, 0 unhandled instructions.
- PS2Recomp output with -O2: 97.1 MB or more (66.3 + 30.8). One main program batch, u123, was stopped unfinished and is missing.

Lean experiment = register writes without SIMDe, memory access and calls through shared helpers, no program counter store
per instruction, no delay slot flags. It proves SIZE ONLY. The helpers are declared, not written, and nothing was run.
Answered in Gate 2: the runtime reads the program counter only at safe points, calls, syscalls and exceptions. It is kept there.

Faults found on the way
1. PS2Recomp made every instruction an entry point in functions with an indirect call. Patched (160,404 -> 798 entries).
2. ps2_analyzer proposed to blank out 113 stores as "self-modifying code". All 113 write to data. Removed from the config.
3. The decompilation's layout.tsv leaves out 2,209 functions. tools/make_function_map.py adds them.

Known gaps before anything can run
- 24 direct calls in the main program and 315 in the overlays go to addresses that are not function starts in our map (some
  may be data read as code). The boundaries must be cleaned up.
- Two functions still have unresolved jumps: FUN_0025eee8 in the main program, and two promotions in ovl_gumimenu.
- Speed: unknown. That is Gate 2.

## Gate 4: does the game's own code run on the PC? - GO (2026-12-26, PC only)
**Decision rule, written 2026-12-26 before the first start**
- What runs: the fast translation of the whole main program and the five overlays (`tools/lean_all.py`), the same C++ that later goes on the 2DS, compiled for the PC.
- Replaced by hand: the PS2's kernel, the disc, the controller, the memory card and the game's task switch. Left out: picture and sound (their calls return "done").
- Go: with scripted button presses only, the game gets from the start through its title screen into a room, Sora stands in it, and he walks when the stick is pushed (his
  position in memory changes, and stays inside the room). It then keeps running for 5 minutes of game time without a stop.
- No memory may be changed by hand to get there, and no game function may be skipped except those for picture, sound and movies. Every skipped one is listed.
- Rework: it stops for a known reason that can be fixed. Stop: a core part (tasks, loading, scripts) cannot be made to work.
- Beside it, if a second source is possible: the same memory compared with PCSX2 at fixed points.
- It says nothing about speed. That is Gate 5.

**Result.** The game starts, shows (without a picture) its title screen, takes "New Game", loads Twilight Town, plays its first cutscenes and hands over control in the sandlot (tt07,
mission TT07_MS101) at picture 18,350, 306 s of game time. Only button presses from a script were used (`gate4/walk.keys`).

| Point of the rule | What was seen |
|---|---|
| He stands in a room and walks | The player's place (x, height, z at [0x341708] + 0x70) stays still without the stick. Stick pushed for 90 pictures: 720 units, 8.00 a picture. Pulled back: the same line back |
| He stays in the room | 41,400 pictures of random play: x -4152..-587, z -4840..681, height 0..145 (jumps) |
| 5 minutes without a stop | 8 random plays, each 100,000 pictures (27.8 min of game time, 22.7 min of it after control was handed over): no stop. Repeated after all corrections below: no stop |
| No memory changed by hand | None |

**The player is Roxas, not Sora.** The rule said Sora; a new game begins with Roxas. It is the same kind of object (his own full set of motions, P_EX110.mset). Sora comes days later in the story.

**Left out or replaced** (`gate4/build.py`, lists SKIP, REPLACE and OWN)
- Movies: one function, 0x1f18140 of the movie overlay (MOVIE::functionCall). Each movie counts as over after 60 pictures.
- 0x30ef58: Sony's library patches the PS2's kernel. We have no such kernel. This is the only one that is neither picture, sound nor movie; it belongs to the replaced kernel.
- By hand: the task switch (0x102350, 0x105550, 0x1055b8, 0x105620) and 0x30f620 (writes a timer with interrupts off). Sony's library calls (`gate4/lib.cpp`, `card.cpp`).
- Sound: requests to the sound processor count as done at once. The title music therefore stops loading after four pieces, because nobody plays them.

**What this does not show**
- Nothing was drawn, so nobody saw a picture. The graphics data the game builds for the PS2's chip was not checked.
- No comparison with PCSX2 (it needs a BIOS from the user's own PS2). The comparison with the emulator Play! is below. Random play does not check that everything is *right*, only that it runs and that walking, jumping, one fight and the story go on.
- One playable room and the first minutes of the story. Not reached: magic, menus in depth, save and load, other worlds, shop, gummi ship (their overlays are linked but never ran).
- Random play stays at the same point of the story after a while (181 different files up to the first steps, 22 more in the five plays that reach the second mission, TT07_MS103; the 69 and 85 written earlier came from a wrong count).
- Speed: that is Gate 5. The PC is no measure.

**The game's own answer to slow pictures (guide 5.6)**
- In menus it makes 60 steps a second. In the field it limits itself to 30 (dk::Vsync::setLimit(1), value at 0x349e1c). So 30 pictures a second is the original speed there.
- It measures how many refreshes a step took (0x349e10) and makes the step longer, up to 6 refreshes. Tried by making the game's clock slower (`SLOW`):

| Refreshes a step (steps a second) | Walking speed per refresh |
|---|---|
| 2.0 (30) | 8.00 |
| 5.3 (11) | 8.00 |
| 9.0 (7) | 5.33, slow motion |
| 12.2 (5) | 3.95, slow motion |

So the port needs no frame skipping of its own. Only walking was measured; that everything else follows the step length, too, is likely but not checked.

**Two faults of ours that only the running game showed** (both corrected; the wide test had not noticed either)
1. A function that calls itself, or a place inside itself, was translated as a jump, so the way back was lost. 223 calls (`tools/lean.py`, parse).
2. The list of functions was wrong in places. 88 jump tables led out of a function that was cut too early, and several hundred functions were hidden inside others and never
   on the list for calls through a register. `tools/fix_map.py` now follows the code from every start through branches and jump tables and corrects the list; `tools/check_tables.py`
   proves that every target of all 355 jump tables exists in the C++. Functions now: 13,693 in the main program (13,592 before), 5,940 in the overlays (5,433 before).

**PS2Recomp writes about 20 instructions wrongly** (found 2026-12-26 with a test of our own, `tools/ops_test.py`; corrected by `tools/fix_ops.py`)

The wide test compares our code with PS2Recomp's. It cannot see a fault that both have. So every instruction form the game uses was checked against a description written separately
(`tools/ops_ref.h`), from my memory of the PS2's manuals. No real PS2 was there to compare with.

| Instruction | What was wrong | Where the game uses it |
|---|---|---|
| Reading the vector unit's flags (43 places) | never worked out, always 0 | the game's own drawing of models: is a point behind the camera, outside the screen, is a triangle seen from behind |
| `vclipw` (235) | plus and minus side swapped | the same. The game's own mask 0x28514A fits only the corrected order |
| `vsqrt` (579), `vdiv` (591), `vrsqrt` (2) | negative numbers, division by zero | everywhere in the 3D maths |
| `prot3w`, `pexcw`, `psllvw`, `pmaddh`, `pmultw`, `pdivw`, `pmfhi`, `pmflo`, `pmthi`, `pmtlo` | wrong places or only half of the result | drawing of models, movie decoder |

- 292 instruction forms are now right with ordinary numbers. One known difference stays: `addi` does not stop at an overflow (on the PS2 that ends the game).
  Not in this test: reads of `$vi29` and `ctc1` (no reference written), branches, jumps, system instructions, random numbers.
- All 62,917 branch conditions fit their instruction words; 23,367 addresses that PS2Recomp worked out beforehand are right, 0 wrong, 2,134 could not be checked (`tools/const_test.py`).
- Numbers from 2^128 up exist on the PS2 but not on the PC or the 3DS. Results are capped at the largest ordinary number. Comparisons could go wrong only if the game itself
  loads such a number. A watch in the game's code (`-DGM_WATCH255`) saw none in the 8 random plays.
- Gate 4 was repeated with the corrected instructions: same room, same way, same speed. The flags matter for the picture, and Gate 4 has no picture, so **that part is only proven by the tests of
  single instructions and functions**.

**Hidden accesses to the PS2's hardware (found 2026-12-26, corrected by `tools/hw_scan.py fix`)**
- PS2Recomp writes an access to a hardware register in a special form, but only if it sees the address. It missed 324 of 700 places: the drawing code starting its transfers, and nearly all loops that
  wait for the hardware. On the PC, Gate 4 checks every address, so nothing went wrong. The fast form for the 3DS does not check: it would have written into ordinary memory and could have waited forever (not tried on the 2DS).
- `hw_scan.py` follows the addresses through every branch of every function. In the running game a watch (`gate4/hwrun.sh`) looked for places that still get there the ordinary way:
  5 in 4 functions before the last correction, all of them on the list of `hw_scan.py`, 0 afterwards (22,400 pictures).
- What stays open: an address that a function gets from somewhere else (one known case, `sceDmaGetChan`, is handled). The watch only sees code that runs. Repeat it with every new part of the game.
- A read of a hardware register is never left out any more, even if nobody uses the value (1 case in the movie overlay).

**The fast form of the whole game runs on the PC, too** (`FAST=1 python3 gate4/build.py`: no address checks, the same C++ that the 2DS will get)
- The same key script: end of the run reached, all 181 recorded places of the player equal to the bit, the same files loaded at the same moments as in the checked form.
- The 8 random plays of 100,000 pictures, once in each form: no stop, and all recorded places of the player (14,652 to 20,056 a play) the same to the bit.
- The whole 32 MB compared at pictures 2,000, 9,000, 18,600 and 22,300: of about 6 million words in use, 6 differ. All six are arguments that nobody set, saved on a stack by a function
  with a variable number of them (0x2b6708, found with a debugger). Left out of the comparison: the first 16 KB, where the fast form keeps the scratchpad.

**A second opinion: the emulator Play! (2026-12-26 and 27, finished)**

Play! (github.com/jpd002/Play-, commit fcca0c4a, in `external/Play`, not changed) needs no BIOS. It runs the original machine code from the disc. Our own programs around it are in `gate4/play`;
nothing was installed. It is an emulator and not a PS2: a difference does not say who is wrong.

*What it found: one more wrong instruction, `pexew`.* It swaps words 0 and 2 of a register. PS2Recomp swaps 0 with 1 and 2 with 3, and my own description in `tools/ops_ref.h` had the same mistake, so
`ops_test.py` said it was right. The game shows which is right: before a depth sort (0x214420) it puts z into word 2 and needs it in word 0. 15 places in 5 functions: drawing of models
(0x20f338, 0x212338, 0x213ea8, 0x215f28) and one in the movie player. Corrected in `tools/fix_ops.py` and `ops_ref.h`. The walk of Gate 4 is the same to the bit before and after.

| Compared | Result (all after the fix) |
|---|---|
| **Roxas walking**: four pushes of the stick (up, down, left, right), 90 pictures each, on level ground with one low edge (5 units) | **All 181 places the same to the bit**, in both of our forms. The emulator answers the stick one picture later |
| Where he appears | The same to the bit (c50f1975, 0, c4ca091f). Picture 42,141 there, 18,117 in ours, because the emulator plays the movie |
| Memory while he stands (44,900 there, 20,876 ours) | Program code the same; data 1.4 % and variables 6.2 % different. Largest area: the same content, loaded 55 KB apart; two others: his idle motion, less than 1 % apart. The rest was not looked at one by one |
| Title screen, memory at picture 1,000 (before the fix) | Program code the same; differences in counters, tasks, library and sound data and the drawing lists that we leave out |
| Every instruction form alone (`play/ops.sh 300`) | 300 of 336 compared (the rest are branches, jumps and system instructions), 290 the same, the other 10 explained below |
| Functions of the main program (`play/func.sh 100`) | 611,459 runs in 10,223 functions; 17,809 use numbers beyond the PC's range (left out); of the others 21 runs in 6 functions differ, explained below |
| Functions of the five overlays (200 inputs) | 512,201 runs in 4,248 functions, 16,899 left out; of the others 2 runs in 1 function differ, explained below |

Differences that are explained and not our fault, or known:
- **`pmfhl.sh`: the emulator is wrong.** It joins two halves without cutting the sign off the lower one (`MA_EE.cpp`, PMFHL_SH), so a small negative number overwrites its neighbour. Four functions of the movie player
  showed it in 236 runs. With the same mistake built into our side (`PLAYBUG=1`), all 236 disappear. `ops.sh` had missed it because its numbers always had halves that belong together; corrected.
- Conversions of too large numbers (`cvt.w`, `vftoi`): the emulator gives the smallest integer, the PS2 (as far as I know) and our code the largest.
- `vrsqrt`: last digit. `mfsa`/`mtsa`: another unit, only saved and loaded again. `lwr`: upper half after half a load; the game always does both halves. `cfc2`: old flags that the test cannot set.
- Comparisons with numbers from 2^128 up, the known gap above: 144630, 144860, 144d10, 2e05a8 and 1f1d208 (gummi battle).
- 2f42e8 is max/min of numbers below 1e-38; 134030 waits for the transfer chip.

**All checks repeated after the fix**

| Check | Result |
|---|---|
| Wide test, 300 inputs | 14,568 functions, 7.6 million runs, 0 differences |
| Wide test, huge numbers, 150 inputs | 3.5 million runs, 0 differences |
| 8 random plays of 100,000 pictures, in both forms | no stop; all 14,652 to 20,056 places a play the same in both forms |
| Places that reach the hardware the ordinary way (`hwrun.sh`) | 3, all in our own `hw.cpp` and `lib.cpp`, as before |
| Whole game compiled for the 2DS | 331 of 331 files, 0 errors |
| Speed test functions in Azahar | 140 of 140, 1.26x, as before |
| The same with 1,500 inputs on the PC | 912,032 calls, 0 differences |

The apps on the SD card do not contain `pexew` (Gate 2 tests other functions, Gate 3 has its own drawing code).

**A fault in our own translator, found on the way:** in the rare path that repeats a calculation exactly because a number overflowed, the quotient of a later division was used (24 places,
found in 0x195c80). Corrected in `tools/lean_fast.py`.

## Gate 5: is the game's own code fast enough on the 2DS? - GO FOR THE CODE ALONE (2026-12-27)
**Verdict, measured on the owner's New 2DS XL, build 87bfb795, installed as a CIA:** the slower scene (the fight) has 95 % of its steps within **21.8 ms**. By the rule below (20 to 28 ms) that is a go for the game's code alone; code and drawing together must be measured
before anything else is built on it. It counts: "Finished.", fast clock x3.01, all 1,798 places the same as on the PC, every difference in the memory explained, 106.7 MB free. Files: `results/gate5_2ds_87bfb795.txt` and `..._pictures.bin` (times of all pictures, 1/100 ms).

| Scene | Steps | Mean ms | 95 % ms | 99 % ms | Worst ms |
|---|---|---|---|---|---|
| A: Tram Common | 2000 | 10.2 | 10.6 | 10.8 | 12.2 |
| **B: fight** | 2000 | 17.0 | **21.8** | 23.6 | 25.4 |

- Calculated again from the single times: the same. In the fight 13.2 % of the steps take more than 20 ms, none more than 28.
- A step may last 33.3 ms. **Estimate, not measured:** if the drawing takes away as much speed as in Gate 3 (73 % left, itself from a run without a verdict), the fight needs 29.9 ms for 95 % of the steps and 11 of 2,000 steps miss 33.3 ms; the walk needs 14.5 ms.
  Sound and the translation of the drawing lists come on top. So rooms have room to spare, fights are tight.
- For the full "go" (20 ms) the fight has to become 8 % faster.
- **The 2DS needs 0.67 to 0.68 times what Azahar counts for this app** (mean of the scenes; 0.65 to 0.70 for 90 % of the single steps). So Azahar's counts can predict a change to this app's speed; the proof is still a run on the 2DS. For 20 ms on the 2DS the fight must show about 29.3 ms in Azahar (now 31.9).
**Decision rule, written 2026-12-27 before the first run on a 3DS (emulator or console).** Known at that point: on the PC a step in the room takes about 0.4 ms, and 1.18x from Gate 2.
- **Scene A:** Tram Common (tt07, mission TT07_MS101; first called "the sandlot" here and on the 2DS's screen, a wrong name of mine, the room is the same) as in Gate 4, from picture 18,400 to 22,400: Roxas stands, then walks four times. Only button presses from the script. The game makes 30 steps a second there.
- **Scene B:** a fight with several enemies. If it can only be reached by changing the game's memory, that is allowed here (it is about time, not about the story) and must be written down.
  - *Fixed on 2026-12-27, before it ran on any 3DS:* the battle in front of the mansion, TT14_MS001 (world 2, room 0xe), pictures 22,800 to 26,800, straight after Scene A in the same run: Roxas, Donald, Goofy and one more
    helper (P_EX230) against three waves of 2 to 6 enemies at a time (M_EX990, M_EX880, M_EX910). Reached with the game's own function for changing rooms (0x104f58), called at picture 22,420 with the programs map none, fight 0xa6, event none.
    Buttons: `gate5/scenes.keys` (made by `gate5/fight_keys.py 1 22600 26900`). It was the heaviest of the seven fights tried on the PC: a step takes 0.54 ms in the middle and 0.68 ms at 95 %, Scene A 0.32 and 0.38. There are heavier places in the game
    (the battle of the 1000 in Hollow Bastion, for example); this is an ordinary fight.
- **Measured:** the real time of each step (two pictures of 1/60 s) on core 0 of the New 2DS XL, as a CIA. Reading files waits for the card and is counted apart.
- **Limits for 95 % of the steps, the slower scene counts:**
  - up to 20 ms: go. (28 ms from the guide, times 73 %: Gate 3 showed that the drawing beside it takes that much speed away.)
  - 20 to 28 ms: go only for the game's code alone; both together must be measured before anything else is built on it.
  - 28 to 40 ms: rework. More than 40 ms: too slow for 30 pictures a second.
- **It counts only if** the app ends with "Finished", the console reports full speed, and the game did the same as on the PC: Roxas' places to the bit and the 32 MB of memory at fixed pictures, apart from
  differences that can be explained one by one.
- **Memory:** at least 64 MB must be free beside the game (what the drawing test of Gate 3 used).
- **Not in it:** the drawing, the translation of the PS2's drawing lists for the 3DS, sound, movies. Said again with the result.

**The app (build 87bfb795, 2026-12-27): ran on the 2DS on 2026-12-27, the verdict is at the top of this section. The next lines were written before that run.** `gate5/`: `pack.py` (what the run reads from the disc, 34.7 MB), `build.py`/`build.sh`, `host.cpp`, `run_cia.sh` (installs and runs it in our Azahar copy). The PS2 system around the game
is the same code as on the PC (`gate4/*.cpp`). To make it again: `python3 gate5/pack.py gate5/scenes.keys 26850 "2000 9000 18600 22300 24000 26800" gate5/scenes.warp && gate5/run_cia.sh` after `gate5/build.sh`.

In Azahar as an installed app (counts, **not speed**):

| Scene | Steps | Mean ms | 95 % ms | Worst ms |
|---|---|---|---|---|
| A: Tram Common | 2000 | 15.2 | 16.2 | 18.2 |
| B: fight | 2000 | 24.9 | 31.9 | 37.1 |

- Same as on the PC: all 1,798 of Roxas' places to the bit, through walk and fight. Memory at six pictures: at most 4 of 8,192 parts differ (0x38c000, 0x395000, 0x396000, 0x39e000). All four are written by 0x2b6708, which keeps arguments that nobody set
  (watched with a debugger). The app reports any other difference as "not explained": 0.
- 106.7 MB free as an installed app (64 needed). 7.0 MB of code. No bad memory access in Azahar's log. The game's code makes no misaligned access in either scene (`FAST=1 OUT=gate4align python3 gate4/build.py -fsanitize=alignment`).
- **What the counts may mean:** in Gate 2 the 2DS needed 0.56 times Azahar's time on average for functions running hot, and about 1.1 to 1.3 times for cold ones (and the cold column is unreliable). For the fight that is anything from about 18 to 41 ms: from "go" to "too slow". Only the 2DS can say.
- The game still makes 30 steps a second on its own clock in the fight (300 steps for 600 pictures; 292 once, while loading).

**Changing rooms by script** (`WARP="picture world room entrance map fight event"`): the three programs must belong together. Three stops while trying it came from my jump, not from the port: program 0 beside a mission made the party twice (list of objects overrun), a missing map
program left the room without a player, and after a game over "Continue" went to room 255 because no save point was ever set.

**Checks repeated after the changes to `gate4/`:** both forms of the code do the same in both scenes (1,798 places, memory at 31 pictures); the walk is the same to the bit as in the emulator Play!; 8 random plays of 100,000 pictures the same in both forms; hardware check: 3 places, all in `hw.cpp`/`lib.cpp`.
14 more random plays of up to 1,000,000 pictures (4.6 hours of game time each) ended without a stop; they reach missions TT07_MS105 and TT04_MS106 to MS108.

## Step 6: the first real picture - DONE ON THE PC (2026-12-27), nothing of it has run on the 3DS
**What counts as success, written 2026-12-27 before the first try.** One room: Tram Common (tt07), Roxas standing there after the first cutscenes (picture 18,500 or later in `gate4/walk.keys`).
1. **The game's lists are right.** The drawing lists our translated game builds for one picture are run through a vector unit and a graphics chip in software and give a picture that a person recognises as that place in the game.
   The same moment in the emulator Play! (the original PS2 program) gives the same picture; every difference is explained.
2. **The lists can be used on the 3DS.** A translator reads the game's own lists and turns them into draws of the converted data of Gate 3 (room, characters), with the camera and the bones the game put into the lists. No place, camera or pose may be taken from anywhere else.
   Its picture shows the same things at the same places as the picture of point 1. What it leaves out (effects, status display, ...) is listed.
3. The game itself still does the same as before (places and memory).
- Not in it: speed, the 3DS itself, other rooms, sound. If only point 1 works, that is said so.

**Result: all three points are met on the PC.**

Point 1, the game's lists (`gate6/same.py`, 12 moments from 17,902 to 22,262, standing and walking): our finished pictures against the original program in Play!, both drawn by the same software chip `gate6/softgs.h`:
1 to 60 of 229,376 points differ by more than 8 of 255. Left over: outlines of the three townspeople (another moment of their animation) and faint shimmer.
- What this cannot see: a mistake in `softgs.h` itself, because both sides use it. That the picture looks right was judged by eye only.
- Three things had to be corrected in our stand-ins for the PS2's library; all three had been answered with "done" and nobody had noticed without a picture: lists sent right after each other
  (the depth buffer was never cleared), pictures sent to the chip (`sceGsExecLoadImage`: window, letters, faces), and reading back the depth buffer around the sun.
- The depth read-back is answered with "sun hidden" for now (`SUN=1`: visible). That is a choice, not a result. On the 3DS our own depth buffer has to answer.

Point 2, the translator (`gate6/lists.h`, models from `gate6/pack6.py`; `gate6/check.sh FOLDER PICTURE...`), seven moments, against the same lists run through the software vector unit, straight after the 3D list:

| | seven moments |
|---|---|
| Pieces of the list it did not know / bones missing | 0 / 0 |
| Draws in one picture | 301 to 464, from 532 to 832 parts |
| Triangles of the original with a partner in ours, all corners within 2 points | 99.7 to 100 % |
| All corners within 1/8 point | 99.2 to 99.6 % |
| Points of the picture that differ by more than 8 / more than 32 of 255 | 0.18 to 0.70 % / 0.02 to 0.21 % |

- Triangles are compared only if they lie completely inside the picture and are larger than 1 point, without the ground pieces that receive a shadow.
- Differences found: Roxas' shadow (left out, the largest part), small shifts of up to 2.4 points at his trousers (Gate 3 gives a corner held by several bones only to the strongest one), compressed textures.
- One real mistake found and corrected: surfaces seen from both sides are in the model twice; Gate 3 kept the first half of the list, which is wrong when a part has several packets (holes in the watering can,
  a missing leaf). Corrected in `gate6/pack6.py`; **the converter of Gate 3 still has it**.
- Planted faults (`PLANT=1/2/3 gate6/trans.sh`), picture 21,460: camera turned a little: 26 % of the points differ instead of 0.70 %. One bone per character moved by 3 units: 33 triangles without a partner instead of 12.
  One draw missing: 1.38 % instead of 0.70 % of the points, but the triangle check alone hardly notices it (13 instead of 12). Both checks are needed.
- **Left out so far:** characters' shadows, glow, lens flare and other effects, status display, message window, letters, faces. Textures that change while playing (eyes, for example) were not checked.

Point 3, the game does the same as before: 181 of 181 places of the walk the same to the bit as in Play!, and the same in the checked and in the fast form. Whole memory of both forms at pictures 2,000, 9,000, 18,600, 22,300: 0, 4, 6, 6 words
differ, the known ones. `hwrun.sh`: 3 places, all in `hw.cpp` and `lib.cpp`. 4 random plays of 30,000 pictures without a stop. `hw.cpp`, `lib.cpp` and `lists.h` pass the 3DS compiler (syntax only, no app was built).
- Not repeated: the eight long random plays of 100,000 pictures. The translated game code itself did not change in this step.

Language: the owner's disc has message files only in `msg/jp`. The battle voices are loaded from `voice/us`, those of the cutscenes from `voice/fm` (folder names; not listened to).

## Step 7: the first real picture on the 3DS - GO
**Verdict, measured on the owner's New 2DS XL on 2026-12-27, build 06def12f, installed as a CIA: 95 % of the steps within 11.2 ms (limit 28), 100 % of the pictures on time.** It counts: "Finished.", fast clock x3.00, 181 of 181 places, memory and all 2,391 drawing lists the same as on the PC.
Files: `results/room_2ds_06def12f.txt`, `_steps.bin`, `_photo.jpg`; calculated a second time from the single times: the same.

| ms on the 2DS, 2,000 steps | mean | 95 % | worst |
|---|---|---|---|
| game (core 0) | 10.6 | 11.2 | 12.9 |
| translating the lists (core 2) | 3.7 | 5.7 | 6.0 |
| making the chip's commands (core 2) | 2.8 | 2.9 | 3.4 |
| both (core 2) | 6.4 | 8.3 | 9.2 |
| graphics chip | 6.7 | 7.0 | 7.4 |

- Core 2 and the chip one after the other: 14.9 ms at 95 %, 16.2 at worst, of 33.4.
- Against Azahar: game 0.72, translating 0.51, commands 0.46 times. The guess of 11 ms for core 2 was too high (8.3).
- The owner's look at the picture: "it looks... damn good". The photo shows room, sky, sign, townspeople and Roxas at the right places. Colours, flicker and holes were not checked in any other way on the real screen.
- **What it does not say:** this is a light scene (Roxas and three townspeople, 364 draws). Shadows, effects, status display, text and sound are missing. In the fight of Gate 5 the game's code alone needs 23.0 ms at 95 %; the translator has never seen a fight on the 3DS.
- Longest translating anywhere: 12.3 ms at the first picture, 9.2 when a new model appears. Two longer pauses before the measured part: 0.28 s at picture 17,890 (the game itself sends no list for 24 pictures there) and 0.15 s at 18,390 (the test compares the memory).

**What counts as success, written 2026-12-27 before the first try.** One app: the game's own code on core 0, the translator and the drawing on core 2, Tram Common as in `gate4/walk.keys`.
1. **The game does the same as on the PC**: every place of Roxas and the memory at the comparison pictures, as in Gate 5.
2. **The translator does the same as on the PC**: for every step of the scene (pictures 18,400 to 22,400) a number over everything it puts out (draws, cameras, settings, bones) is the same to the bit as on the PC. Nothing unknown, no bone missing.
3. **The picture is right**: at several moments, standing and walking, the 3DS screen shows the same as the PC's picture of the same step, compared as numbers; a planted fault must show.
4. **The real chip would take it, as far as we know its rules**: shaders and model files checked, recorded commands checked, no bad memory access in the emulator's log.
5. The times are written down, but the emulator gives no verdict. The rule for a later run on the 2DS is the one of the combined test: of game, translating plus drawing, and chip the longest counts, 95 % of the steps, up to 28 ms go, up to 33.3 ms go for rooms, up to 40 ms rework.
- Left out on purpose, as on the PC: characters' shadows, effects, status display, text. The sun counts as hidden.
- The picture is 320 x 240 in the middle of the screen (4:3): the game leaves out what a 4:3 screen does not show, so a wider picture needs a change in the game first.

**Result in Azahar, build 06def12f (`kh2room.cia`): points 1 to 4 are met. No verdict on speed.** `results/room_azahar_06def12f.txt`, `_steps.bin`.
1. 181 of 181 places, memory at pictures 2,000, 9,000, 18,390, 22,406 the same apart from the known parts of 0x38C000, 0x395000, 0x396000, 0x39E000.
2. The number over the translator's output is the same as on the PC for all 2,391 lists from picture 17,600 to 22,400. Nothing unknown, no bone missing.
3. Eight moments, the 3DS screen against the PC's picture drawn in the same size (`SMALL=1 BIAS=-1 gate6/trans.sh`, `gate6/screen.py`): 0.01 to 0.02 % of the points differ by more than 16 of 255, no shift, mean difference 0.6 to 1.1.
   Planted faults (in the PC's picture): camera a little to the side: 5 % of the points, shift (-1, 0). A bone moved by 3 units: worst spot 8 and 14 points instead of 1. A missing draw: 113 points in one spot in one picture, not visible in the other
   (that piece was covered); the number of point 2 notices it always.
4. Shaders, 924 draws and 251 textures checked; the commands of eight pictures checked; 0 bad memory accesses in the log.

| ms in Azahar, 2,000 steps | mean | 95 % | worst |
|---|---|---|---|
| game (core 0) | 14.8 | 15.7 | 17.7 |
| translating the lists (core 2) | 7.2 | 11.2 | 11.8 |
| making the chip's commands (core 2) | 6.0 | 6.2 | 7.5 |

- The game's own code needed 0.67 times Azahar's time on the 2DS. If that held for the translator, too, core 2 would need about 11 ms of 33 at 95 %. **That is a guess**: Azahar does not count waiting for memory, and the translator jumps around in it.
  Azahar's number for the chip (1.6 ms) means nothing.
- How it works: the game sends a list and goes on with the next step; core 2 reads the list meanwhile. That is only right if the game does not write over it before the next list. Tested on the PC (`LIVE="FROM TO"`, `gate4/live.cpp`):
  every list was translated again just before the next one, 0 of about 50,000 had changed (walk from the first picture on, and four random plays). A planted change was noticed 5 of 5 times.
- Found on the way: (a) the search for a new model compared whole models although the first piece did not fit: 0.6 s pause when a model appeared, and "an endless loop" in the first cutscenes on the PC. Now 21 ms at worst in Azahar.
  (b) An address once taken for "not a model" stayed that for good. (c) The chip's choice of the smaller texture sizes was too blurred (pale sign); one size sharper is nearest to the original (`BIAS`: 0 / -0.5 / -1 / -1.5 -> 2.89 / 2.69 / 2.66 / 2.72 in picture 18,500).
- Fog: one value per corner in the alpha channel; where a mixed surface needs that channel itself, one value for the whole draw. Only texture unit 0 is used, as in Gate 3.
- The first list after a jump into the middle takes over settings from the lists before it, which the app does not read (picture 17,600 only).
- Left out: shadows (19,851 ground pieces in 2,391 lists), effects, glow, status display, text; the sun counts as hidden; textures that change while playing not checked.

## Gate 5, second part: the game's code and the drawing side by side - GO
**Verdict, measured on the owner's New 2DS XL on 2026-12-27, build ca6166ca, installed as a CIA: 95 % of the steps within 23.0 ms (limit 28), 100 % of the pictures on time.** It counts: "Finished.", fast clock x3.01, all 1,798 places and the memory the same as on the PC, draw calls the same as in Gate 3 picture by picture, 94 MB free.
Files: `results/both_2ds_ca6166ca.txt`, `_steps.bin`; the verdict was calculated a second time from the single times (`gate5/both_steps.py`): the same.

| ms on the 2DS | walk: mean | 95 % | worst | fight: mean | 95 % | worst |
|---|---|---|---|---|---|---|
| game (core 0) | 10.8 | 11.3 | 13.3 | 18.0 | 23.0 | 26.7 |
| the same alone (first part) | 10.1 | 10.6 | 12.2 | 17.0 | 21.8 | 25.4 |
| drawing, CPU (core 2) | 4.5 | 7.0 | 7.5 | 5.2 | 7.9 | 8.6 |
| graphics chip | 13.8 | 16.8 | 17.8 | 16.6 | 20.3 | 22.1 |

- No step over 33.4 ms, not one late picture in 4,000. The slowest picture was ready 29.4 ms after its step began (drawing and chip one after the other).
- The drawing makes the game 6 % slower (4 to 8 % for 90 % of the steps), not 22 to 29 % as the stand-in of Gate 3 suggested. The estimate of 28 to 31 ms for the fight was too high.
- The chip is faster than in Gate 3, too: 0.78 times in the same views (0.71 to 0.82 for 90 %). The stand-in used the memory harder than the real game, and the game leaves the memory alone once its step is done. 16.8 ms lies between "core 0 idle" (14.9, heavy view) and "stand-in" (21.1), as it should.
- So the times of Gate 3 for the largest room (32.3) and the fight with 9 enemies (33.1) are probably too high as well. Not measured again.
- Left in each step of 33.4 ms, 95 % value: core 0 10 ms in the fight and 22 ms in the walk, core 2 25 ms, the chip 13 ms. Out of this must come: the translation of the game's drawing lists, sound, more effects, loading while playing.

**Decision rule, written 2026-12-27 before the first run of this app anywhere.** Known at that point: the game's code alone 10.6 ms (walk) and 21.8 ms (fight), the drawing beside a stand-in 21.1 ms, stand-in at 78 % speed (71 to 77 % in the heavy view).
- **What runs:** one app. The game's own code on core 0, exactly as in the first part (same buttons, same two scenes, 2,000 steps each). Beside it, during both scenes, the drawing of Gate 3 on core 2 and the graphics chip, with the same code and data:
  Tram Common with sky, moving parts, shadows, status display, 2 effect layers, Sora with Keyblade, Donald, Goofy, the camera turning around at the six places. In the walk 3 enemies (the deciding scene of Gate 3), in the fight 6 (the most the game has there at once).
- **It is not the game's picture yet.** The drawing does not know what the game does; this is about time.
- **Pace:** real 30 pictures a second. A step of the game and the drawing of a picture start together, at the earliest two screen refreshes (33.4 ms) after the last start, and only when the game has ended its step and the drawing has handed over its picture.
- **The number:** for every step the largest of: the game's step on core 0 (without file reads), the CPU's time for the drawing on core 2, the graphics chip's time. The value that 95 % stay under; the slower scene counts.
  - up to 28 ms: **go**. That leaves about 5 ms of each step for what is still missing.
  - 28 to 33.3 ms: **go for rooms, but fights must become faster** before sound, effects and the translation of the drawing lists are added.
  - 33.3 to 40 ms: rework. Over 40 ms: too slow for 30 pictures a second.
- **And the pictures must really come:** at least 95 % of the steps of each scene start on time (two refreshes after the one before) **and** their picture is ready for the screen at most three refreshes (50 ms) after the step began, so that an even 30 pictures a second can be shown.
  (The second half was added after the first run in Azahar and before any on the 2DS: a step that is a little too long only moves the next one, so the starts alone did not show that a picture came late. The number of steps over 33.4 ms is shown too.)
  Steps in which the game read files are counted apart. If this fails while the number is fine, the verdict is one step worse.
- **It counts only if** the app ends with "Finished" on a New 2DS/3DS at full speed, the game did the same as on the PC (Roxas' places to the bit, memory at fixed pictures as in the first part) and the number of draw calls in the walk is, picture by picture, the one Gate 3 had.
- **Memory:** both together must fit, with at least 20 MB left for what is missing.
- **Not in it:** the game's own picture, the translation of its drawing lists, sound, movies, loading while playing.

**The app** (`gate5/build_both.sh` -> `build/gate5both/kh2both.cia`, UniqueId 0xF4E65, `gate5/run_both.sh` installs and runs it in our Azahar copy). `gate5/draw.cpp` includes `gate3/app/main.cpp` unchanged and adds only the pace;
`gate5/host.cpp` is the host of the first part, with `-DDRAW` it keeps step with the drawing. Pictures on the upper screen, text on the lower. Results on the card: `kh2both/result.txt` and `steps.bin` (per step: game, file reads, drawing, chip in 1/100 ms, gap, draw calls, refreshes until ready).
`gate5/both_steps.py steps.bin` calculates the verdict a second time, apart from the app.

**In Azahar, as an installed CIA, build ca6166ca (2026-12-27); its times say nothing about the drawing and count the game 1.5 times too long:**

| | walk, 3 enemies | fight, 6 enemies |
|---|---|---|
| game, mean / 95 % / worst | 15.3 / 16.3 / 18.4 | 25.0 / 32.0 / 37.2 |
| the same in the first part, without the drawing | 95 % 16.2 | 95 % 31.9 |
| draw calls, triangles (mean) | 527, 34,639 | 595, 40,164 |

- The game does the same as on the PC with the drawing beside it: 1,798 of 1,798 places, no unexplained memory at six pictures. The 2,000 walk pictures have the same number of draw calls as Gate 3 had on the 2DS, one by one.
- Free: 94 MB in all, 23.9 MB of it graphics memory. No bad memory access in the log.
- The 2,000 steps see the six places 8.3 times around, not evenly. With Gate 3's times from the 2DS that makes 20.96 instead of 21.07 ms, so it hardly matters.
- Two faults planted on purpose (`EXTRA=-DPLANT`) were both noticed: one more enemy in one walk picture gives "NOT VALID", 45 ms of waiting in every tenth fight step gives 89.9 % on time.
- Azahar does not make core 0 slower when core 2 and the chip use the memory. How much that costs the real game is what only the 2DS can say.

## Gate 3: can the 2DS draw the game? - GO (2026-12-27)
**Verdict, measured on the owner's New 2DS XL, build f267cd6e, installed as a CIA: 95 % of the frames within 21.1 ms** (limit 28), with shadows and everything else the rule asks for. It counts: "Finished.", model 5, fast clock x3.00, no step left out.
Files: `results/gate3_2ds_f267cd6e.txt`, `..._frames.bin` (all frames, 1/100 ms), `..._steps.txt`.

| Tram Common, 2,880 frames, 3 enemies | |
|---|---|
| 95 % / 99 % / worst | 21.1 / 21.6 / 22.7 ms, both rounds the same, no frame over 28 (calculated again from the single frames) |
| GPU / CPU on core 2, 95 % | 21.1 / 8.5 ms; one after the other, as this app works, 28.8 ms |
| stand-in for the game on core 0 keeps | 78 % of its speed (71 to 77 % in the heavy view) |
| the same view with core 0 idle | 14.9 instead of 21.1 ms: the two slow each other down |

- Real 30 pictures a second, 719 pictures: none late.
- Other rooms, 95 %: Station Plaza 18.6, HB Borough 18.1, hb27 21.1, **al05 (the largest) 32.3 ms**. **Big fight (9 enemies, 6 effect layers) 33.1 ms**, 36 of 1,440 frames over 33.3 ms.
- Limits in the heavy view: 9 enemies stay under 28 ms, 26 under 33; 12 effect layers under 28, 16 under 33.
- What costs most in the heavy view: the room 12.4 ms, characters 7.6, shadows 4.9. 800 pixels wide costs 9.6 ms more: too much.
- (Measured since then, see Gate 5, second part: the real fight beside the drawing needs 23.0 ms; this estimate was too high.) Meaning for Gate 5: with 78 % (75 %, 71 %) of the speed left the fight there would need 28.0 (29.1, 30.7) ms for 95 % of the steps, the walk 13.6 (14.1, 14.9). Still an estimate: the stand-in is not the game. The verdict of Gate 5 stays as it is.

**Decision rule, written 2026-12-26 before the first measurement**
- The scene: Tram Common (tt07; 94 % of the rooms have fewer triangles) with its sky and moving parts, Sora with Keyblade, Donald, Goofy and 3 enemies, all
  animated, each with its shadow, a 2D status display and 2 full-screen blended effect layers, at 400x240 on the top screen.
- The camera stands behind a character's place at several spots of the room and turns once around at each.
- The number: for every frame the larger of the GPU's time and the CPU's time for building the draw commands on core 2 (they work side by side), while core 0 is
  kept busy with a stand-in for the game. Of all frames, the value that 95 % stay under.
- 28 ms or less: go on. 28 to 40 ms: rework. Over 40 ms after optimizing: stop.
- Reported beside it, without changing the verdict: four other rooms, 9 enemies (90 % of the enemy groups are not larger), more characters, more effects, and what breaks it.
- The run only counts on a New 2DS/3DS at 804 MHz, and only if the app ends with "Finished".
- Not in this gate: the game's own code, sound, loading from the card during play.

**Before the verdict (written on 2026-12-26): two tries on the 2DS stopped early because of faults of mine. The second gave the first real numbers, but without shadows.** The third build,
f267cd6e, `build/gate3/app/kh2gate3.cia`, title id 000400000F4E6300, is the one that gave the verdict above.
A third start on 2026-12-26 at 18:46 (2DS clock) was still the second build, installed again before the new file was on the card (copied 19:07): shadows and gate left out, nothing
measured (`results/gate3_2ds_4290279f_old_build_again.txt`). To see which build is installed: content id 9b0854c8 = 4290279f, ad9b2c7a = f267cd6e (`Nintendo 3DS/.../title/00040000/0f4e6300/content`).

**Numbers from the 2DS, build 4290279f, 2026-12-26, shadows left out** (`results/gate3_2ds_4290279f_stopped.txt`; New: yes, model 5, fast clock x3.00):

| Tram Common, 2,880 frames, 3 enemies, no shadows | |
|---|---|
| 95 % of frames under | 15.5 ms (GPU 15.5, CPU 7.1), both rounds the same |
| mean / worst | 11.9 / 16.9 ms |
| CPU and GPU one after the other, 95 % | 22.4 ms |
| mean per frame | GPU 11.90, CPU 4.17 ms, 389 draw calls, 25,376 triangles, 31,263 corners |
| stand-in for the game on core 0 keeps | 73 % of its speed while the picture is drawn |

This is not the verdict: the rule asks for shadows and for a run that ends with "Finished". The 73 % matters for Gate 5: drawing takes memory speed away from the game's code.

**What stopped the runs**
1. Build 311706eb froze before the first picture. Cause not known for sure. Repaired since: shaders that wrote only half of an output (3dbrew: the chip freezes), empty frames
   (reported to freeze), shadow fields that began beyond x = 511, where the place is a signed 10 bit number and wraps to -510 (the emulator reads it so, too: two of six
   characters had no shadow; whether this alone stops the real chip is not known).
2. Build 4290279f, step "shadows": not the chip but a crash. I had added `C3D_TexBind(1, NULL)`; citro3d reads the texture, address 0xC. Proven by the console's report
   (`results/gate3_2ds_4290279f_crash.dmp`: kh2gate3, core 2, data abort, address 0xC, r0 = 1, r1 = 0). Azahar logged the bad read 11,000 times a run; nobody looked.
3. Same build, second start, step "gate": very likely a false alarm. The measurement was over and the app was saving a 288 KB picture; every new 32 KB take 4 to 7 s on the
   owner's card (seen in the Mario port, too), and my alarm rang after 20 s. The picture on the card is cut off at 181 KB.
A wrong idea on the way: that a command list left the CPU's cache too late. A counter showed 0 such lists.

**Changed for the third build:** the shadows use one texture, no field beyond 511 and only RGBA8 targets, as the Mario port did on this 2DS. If they stop the chip anyway, the next start uses a simpler kind
(the shadow model pressed flat onto the ground), and the scene stays complete. No pictures are saved on the 2DS. The alarm only rings when the graphics chip itself is late (8 s) or nothing
happens for 3 minutes. Also new: how much speed the stand-in keeps, for every line of part 2.

**Checks before every run on the 2DS:** `app/build.sh` (shader rules, 7,515 draw calls, 635 textures) and `run_azahar.sh` (bad memory reads in the emulator's log: 0; commands of
five recorded pictures against the rules). The app notes on the card what it is about to try; after a stop the next start leaves that out. Tried with a faked freeze.

What it draws (all from the owner's disc, converted on the PC by `gate3/make_data.py`):

| | Triangles | Draw calls in the file | |
|---|---|---|---|
| tt07 Tram Common (decides) | 35,523 | 1,004 | recounted by hand from the model files: equal |
| tt08 Station Plaza / hb09 Borough | 20,157 / 28,458 | 770 / 715 | |
| hb27 / al05 (largest) | 63,255 / 75,680 | 1,581 / 3,377 | places to stand partly chosen by the converter |
| Sora with Keyblade, Donald, Goofy | 3,365 / 2,840 / 2,968 | 12 / 7 / 6 | plus their simpler shadow models |
| Enemies M_EX990, 420, 710, 020, 520, 010 | 806, 1,480, 1,956, 794, 397, 1,290 | 2 to 5 | the first three stand in the deciding scene |

What the run does: 1. the deciding scene (6 places, twice around, 2,880 frames). 2. The view that is as heavy as the 95 % value, with one thing taken away or added at
a time. 3. Enemies 0 to 60 and effect layers 0 to 32 until it breaks. 4. The other four rooms and a big fight (9 enemies, 6 layers). 5. A real 30 pictures per second run
that counts late pictures. Last, 800 pixels wide. It also tells how much speed the stand-in on core 0 loses while core 2 draws. If no new picture comes for 20 s it writes what ran last.

Simpler than the game, so the real cost can differ:
- No fog, no shiny surfaces (5 parts in these rooms). Moving scenery stands still.
- Effects are full-screen layers, not the game's particles. The status display is put together from the game's pictures, not laid out like the game's.
- Animations are worked out on the PC beforehand. In the game that is work for the game's code (Gate 5). Feet are not exact (Sora's soles turn outwards).
- citro3d waits for the GPU before it builds the next frame, so in this app CPU and GPU work one after the other. The rule takes the larger of both; the file also gives the sum.
- The stand-in for the game is my own loop (small reads and writes over 4 MB), not the game.

Faults found on the way: a comment had swallowed the line that adds the moving scenery (1,884 triangles missing, noticed by the recount); one mirrored object had its
triangles inside out; the Keyblade hung beside Sora because its first bone already holds the hand's place; a second sky layer (hb09) was left out at first.

## Gate 2: speed - GO, 1.18x (measured on the owner's New 2DS XL, 2026-12-26)
Build 77afe213, installed as a CIA, one run. The app reported a New 3DS/2DS, model 5, fast clock x3.00, 140 of 140 results equal to the PC and
"Finished, all results right." The full result file is in results/gate2_2ds_77afe213.txt.

| Version | Hot | Cold | Worst function |
|---|---|---|---|
| PS2Recomp -Os | 24.91x | 20.90x | 68.9x |
| PS2Recomp -O2 | 22.50x | 23.26x | 58.8x |
| lean-small | 5.92x | 6.63x | 16.6x |
| **lean-fast** | **1.18x** | 1.12x | 2.6x |
| lean-fast-Os | 1.32x | 1.43x | 4.4x |
| nocheck | 1.06x | 1.21x | 4.4x |

Verdict by the rule below: 1.18x is under 2x, so go on. The two things that flatter the number (below) do not change that: together they are
worth about 13% in the emulator.

What it does not show:
- The speed of the game. These are 20 small functions, not a game step. That is Gate 5.
- What 5.9 MB of code cost when they compete for the 2 MB L2 cache. "Cold" only empties the 16 KB instruction cache, not L2.
- How much one run differs from the next: it was one run.

**lean-fast against native per function, hot, on the 2DS**

| det3 | hermite | wrap | decode | matcopy | normdot | camera | cull | depthsort | priority |
|---|---|---|---|---|---|---|---|---|---|
| 1.20 | 1.29 | 1.29 | 1.30 | 1.03 | 1.21 | 1.83 | 1.15 | 1.58 | 1.36 |

| lookup | texrect | gauge | addtable | clear | crctable | anim | effect | chunk | onscreen |
|---|---|---|---|---|---|---|---|---|---|
| 0.93 | 1.18 | 0.95 | 1.33 | 1.04 | 1.09 | 1.06 | 1.54 | 0.59 | 1.25 |

- Slowest: camera, 1.83x. `chunk` is faster than the native version, so that native version is probably not a good one. Without it: 1.23x.
- **The hot column is good to about 4%, the cold column is not usable.** Nine functions have the same machine code in lean-fast and nocheck. Hot, their times
  differ by 4% at most. Cold, they differ by up to 3.6x (addtable), and some functions came out faster cold than hot, which cannot be true. Likely reason, not proven:
  the time for emptying the cache is taken off afterwards, and it varies more than a short function takes.
- So the cold average (1.12x) and the "worst" column, which also counts cold results (2.6x is `priority`, cold), say little. The rule only uses hot.
- A better cold test is needed before Gate 5: time the function alone, without the emptying, and empty the L2 cache, too.

Test app: gate2/build_3ds.sh -> kh2gate2.cia, build 77afe213, UniqueId 0xF4E62, 804 MHz, L2 on, 178 MB mode.
Result on the console: sdmc:/kh2gate2/result.txt

**Decision rule, written before the run on the 2DS and not changed**
- The number: geometric mean over the 20 test functions, `lean-fast` divided by `native`, "hot" column.
- Up to 2x: go on. 2x to 5x: rework, then measure again. Over 5x after optimizing: stop this route.
- `cold`, `lean-small`, `lean-fast-Os` and the worst function are reported beside it. They do not change the verdict.
- `nocheck` does not count: it is not exact.
- The run only counts if the app itself ends with "Finished, all results right."

**Azahar numbers are not speed.** It seems to count instructions and shows no cache effect (hot = cold). It said 1.25x where the 2DS says 1.18x:

| Version | Average | Worst function |
|---|---|---|
| PS2Recomp -Os / -O2 | 27.2x / 25.0x | 70x / 62x |
| lean-small | 6.97x | 15.0x |
| **lean-fast** | **1.25x** (first version 4.68x, then 1.73x) | 1.9x |
| lean-fast-Os | 1.40x | 2.0x |
| nocheck | 1.11x | 1.6x |

**Where 1.73x -> 1.25x came from**

| Step | Average |
|---|---|
| PS2 memory at a fixed address | 1.59x |
| Better code for calls and saved registers | 1.46x |
| The test calls the functions as the game does (see below) | 1.31x |
| Float checks merged, no maximum before the root of a sum of squares, plain `addi`, rounded pointers | 1.27x |
| Stack variables nobody else can reach become host variables | 1.25x |

Two things that flatter the number:
- **How the test calls the functions changed** (before any run on the 2DS). Arguments and results now go through host registers, as between two
  game functions. Before, the test wrote them to memory first. Worth 1.46x -> 1.31x; it is not better code.
- The stack step helps 3 of the 20 test functions, but only 87 of about 13,600 in the main program. Without it: 1.27x.

The rest is mostly safety: no float checks 1.11x. Dropping the address mask and the pause counter as well gave about 1.05x, measured at 1.31x.
None of these can go safely.

**Correctness of the test functions**
- PC: 1,500 random seeds, 912,032 calls per version, 4,102,810 stops at safe points, 0 differences.
- Azahar: all 7 versions of all 20 functions give the PC's results (140 of 140).
- Alignment (tools/align_check.sh, PC): no misaligned access in any version, 60,804 calls each. The 2DS can crash on those; the PC and Azahar let them through.

**Correctness beyond the test functions (tools/mass_all.sh, PC only)**
- **Newest state, 2026-12-26:** 14,568 of the 17,507 functions the game can reach ran through at least once, 7.6 million runs of our code, 0 differences. The same with many huge numbers in
  registers and memory (`BIG=1`, for the rare path that repeats a calculation exactly): 3.5 million runs, 0 differences.
- New in this test: hardware registers (both sides must do the same accesses in the same order), system calls, the vector unit's random numbers, functions with more than 40 others below
  them, and functions that call the library directly. The last were left out before by a slip in the test itself.
- Not counted as differences: arguments that nobody set, saved on a stack that is finished (functions like printf). In three functions, read by hand, runs that go past a buffer because
  of a random length do not count.
- The figures from here to the end of this section belong to the state before (10,571 functions, 5.5 million runs, 0 differences). The planted faults were not repeated.
- The inputs are random registers and memory plus the program's own data. Runs with addresses a PS2 would not accept do not count,
  nor do the few in which a function read a stack variable it never set (631) or a pointer came up from below address 0.
- Library code, other modules and calls through a register are a stand-in on both sides; their arguments are compared.
  47 library functions (matrix, sine, memory, strings) are the game's own code now instead of PS2Recomp's replacements (tools/real_lib.sh).
- 784 more functions can be tested than with the 1.73x version (10,446 then). Functions with `add`/`addi` are among them.
- Planted faults: 1,734 faults, 912 changed a value, 211 went unnoticed. In arguments (PLANTARG=1): 3,301 changed a value, 582 unnoticed.
  That is 77-82% found, less than the 94.5% of the old version, so the misses were checked (SENS): the same register was changed in PS2Recomp's
  original. Of 412 misses not about the stack pointer, the original did not depend on the register in 390, went astray in 14, and depended on it in 8.
  I read the code of 2 of those 8 only. The other 6 are open.
- Another 193 misses are a wrong stack pointer. In 110 of them neither the function nor anything it calls uses the stack any more, in 52 only something it calls
  does, in 31 the function itself does. One of the 31 was read: the value changes, but the code takes the same branch. The others were not looked at.
- Float checks alone (PLANTIF=1, one check left out in each of 384 functions, 600 seeds): 213 fired, 181 were noticed (85%), 32 were not. The other 171
  never fired with random data, so leaving them out could not be noticed. A check that fires may still give the same result; this was not proven for the 32.
- What that means: the test sees faults on the paths it runs. Paths that random data never reaches are NOT tested.
- Not covered: about 7,800 more functions, real library code, interrupts, threads, the game's own task switch.
- Use 200 seeds or more. Some faults only show with that many.

**Whole game with the fast translator (tools/lean_all.py), compile only**

| Version | Main program | Five overlays | Total |
|---|---|---|---|
| lean-fast, newest | 5.30 MB | 2.22 MB | **7.5 MB**, 19,632 functions, 0 errors |
| lean-fast at Gate 2 | 5.9 MB | 2.6 MB | 8.5 MB (was 15.0 MB) |
| lean-fast-Os at Gate 2 | 5.4 MB | 2.3 MB | 7.7 MB (was 13.6 MB) |

Newest code in Azahar (build 7a6c6b00, not run on the 2DS): 140 of 140, 1.26x; 1,500 seeds on the PC, 0 differences; 0 misaligned accesses.

At Gate 2 all 19,024 functions translated and compiled, 0 errors (gap_00367080 is still left out). The guide's goal before Gate 5 is 15 MB.
Compile the whole game after every change: it found two faults in functions the wide test has to skip.

**How a call works now**
- A function always comes back to its caller. A safe point calls gm_yield, which may switch to another thread's host stack. Gate 4 therefore needs
  one host stack per game thread, and the game's task switch (0x102350, 0x105550, 0x1055b8, 0x105620) written by hand.
- Saved registers are host variables, not on the PS2's stack. Calls through a register go to t_NAME, with arguments in the register block.
- Fixed addresses on the 3DS: game memory 0x0A000000, register block 0x09F00000. Works on the owner's 2DS, too.

**What the fast code takes for granted**
- Calls through a register follow the normal calling rules. An argument register that nobody set since the last call is not an argument.
- Nobody reads or writes another function's saved registers on the stack. No tested function does so regularly (tools/keep_saves.txt is empty). The C++ exception
  unwinder would; it must stop loudly in Gate 4.
- A stack variable that the game reads but never set may hold other garbage than on the PS2.
- sp is always a multiple of 16. sp, gp and ra only hold 32-bit addresses.
- A register used as an address holds a valid address itself, not only after adding the offset. Hardware registers (0x10000000) must not get there:
  use GM_CHECKED for every first run of new code.
- The first 16 KB of memory belong to the PS2's kernel; the scratchpad lives there.
- `add`, `addi` and `sub` never overflow (on the PS2 that ends the game). `break` (division by zero) ends the program.
- Loops that end by themselves have no safe point. Loops that wait for something keep theirs.
- 32 KB are free on both sides of the game's 32 MB.
- The analysis sees every call. gm_lookup_call must stop loudly for anything not on its list.

**Faults in our own translator found and fixed on the way to 1.25x**
1. A jump at the end of a function into another one could leave wrong saved registers for the caller (0x10c8d8, found at seed 116).
2. The root of an overflowed sum of squares gave "not a number" (188 functions, a fault of the speed-up itself).
3. Code after a call into unreachable functions did not compile (found by compiling the whole game).
4. The translator's output differed slightly from run to run. Now it is always the same.

**Faults in PS2Recomp (d21b8ac) found on the way**
1. Float to integer does not saturate. Ours does, as the PS2.
2. `vrnext` (403 places) never writes its random number. Rewritten in lean.py from memory of PCSX2, untested.
3. Writes to vf0 are really done (27 places). On the PS2 vf0 is always (0, 0, 0, 1). Ours ignores them.
4. `pmaddh` (72 places, two functions of the movie overlay) adds everything into one sum; the PS2 keeps eight. Corrected now, with about 20 other instructions: see Gate 4.
5. Known limit, the same in ours: a sum or product of ordinary numbers that overflows gives 0x7F7FFFFF, not the PS2's value.

## Step 8: steer it yourself in Tram Common - WORKS IN THE EMULATOR (2026-12-27), never run on the 2DS
The app plays the way to Tram Common by itself (as in step 7); from there on the controller of the 2DS steers. Rule, written on 2026-12-27 before the first try:
1. **Explored on the PC first:** an explorer (`EXPLORE`, `gate4/play.cpp`) that only uses buttons the app has walks through the room in at least 8 different plays of at least 15 minutes of game time after the script. No stop, no hang.
   Everything these plays read from the disc is in the app; what they meet that the app cannot draw is counted and written down here.
2. **The game does the same as on the PC:** the app writes down every input. The same input replayed on the PC gives the same places and the same number for every drawing list, in at least two explorer plays and one play steered through the emulator's own controller.
3. **The controller is right:** each stick direction and each button arrives as the right one, tested through the emulator's controller, not only through a file.
4. **What the app cannot do ends well:** another room, a missing file or an unknown model gives a clear message or a missing thing in the picture, never a frozen screen. It can always be left with START and SELECT together.
5. As in step 7: no bad memory access in the log, recorded commands without a fault. Times are written down; no verdict on speed from the emulator. For the 2DS later: the rule of step 7 (95 % within 28 ms go, 33.3 go for rooms, 40 rework; at least 95 % on time), counted while the owner plays.

Left out as before: shadows, effects, status display, text, sound. START and SELECT do not reach the game, because its menus would open without being visible.

**Result in Azahar, build 06cc11f3 (`kh2walk.cia`, UniqueId 0xF4E67): points 1 to 5 are met. No verdict on speed.** `results/walk_azahar_06cc11f3_*.txt`.
1. Explorer on the PC: 8 plays of 15 minutes after the script, 8 of 64 minutes, 24 of 31 minutes: no stop, no hang. Tram Common has three parts of the story: the search with the friends (TT07_MS101; goes on in front of the jewellery shop, within 450 units of -1094, -2911),
   the skateboard (TT07_MS103), one more (TT07_MS105); after that the next room (tt04). No door is active before. Models added: 8 people and things. Nothing unknown is left in the three parts. Files: 230, 40.9 MB; the last 26 of 42 plays needed no new one.
2. The same walk on the PC and in the app: play 204 (4,278 lists, first and second part, with the conversation), play 308 (5,911 lists, all three parts up to the next room), the film of all buttons (1,802) and a walk that a person steered in the emulator (1,801): every single list the same.
   Memory at the end: 4 to 6 of 8,192 parts differ, word by word 8 to 12 words, all of them the arguments that 0x2b6708 keeps (its mark "bar" stands 12 bytes before; that is the test now, no longer a list of places).
3. Through the emulator's controller (`gate6/walk/film.py`, Azahar `-p`): 4 + 4 directions and 12 buttons right, running and jumping together right, START alone and SELECT alone do nothing, both together end the app.
4. Message windows: `gate6/window.h` finds them in the game's memory, the lower screen says "PRESS A TO GO ON". In 8 plays Roxas stood still without a window 30 times, always at the edge of the room. Next room: "The game wants to go on into a part that is not in this app".
5. 0 bad memory accesses, recorded commands without a fault, 0 late pictures.

| ms in Azahar, play 308, 5,806 steps | mean | 95 % | worst |
|---|---|---|---|
| game (core 0) | 15.1 | 19.2 | 34.2 |
| translating and commands (core 2) | 11.4 | 17.3 | 27.6 |

- **Found on the way:** (a) The game can send more than one list for a picture (up to 37, smoke from the chimney). The first one is the picture; the others are effects and are left out. Only the others are written over before the next list is sent (0 of about 1.8 million real ones changed too early).
  The app of step 7 would have shown each of them as a picture of its own; in its walk there was just one.
  (b) `gate4/live.cpp` and `gate4/play.cpp` both had a `struct Start`; the linker silently kept one, so the first 8 explorer plays did nothing and "passed". Now in a namespace of their own, and `gate6/walked.py` says how far each play walked.
  (c) In a conversation the player's pointer (0x341708) is 0. (d) `NAME` is already set in this WSL; do not use it in scripts.
- Tools: `gate6/explore.sh LAST SEED...`, `gate6/replay.sh REC LAST`, `gate6/walk/build.sh`, `run.sh`, `check.py FOLDER [REC]` (plays a walk of the 3DS again on the PC), `gate6/doors.py tt07 -a` (doors, triggers, people).

## Part 1: finish the first room (steps 9 to 15 of the list in the handout) - IN WORK (started 2026-12-27)
Rule, written before the first try. "Reference" is the picture that the emulator Play! with our software chip draws from the same recorded lists (`build/play/kh2gfx`).
1. **Reading:** our own reader of the PS2's drawing commands (`gate6/gif.h`, `gate6/vu1.h`) gives the same writes to the graphics chip as the emulator, for all recorded pictures.
2. **Windows, letters, faces, status display, menus, effects, glow (9, 10, 13, 15):** drawn on the PC from what the app will draw (`gate6/flat.h`), on top of the reference's own 3D picture, the result is close to the reference: at most 1 % of the points differ by more than 24 of 255
   in every recorded picture, and I look at each one. Nothing is left out silently: everything the layer does not know is counted; the count must be 0 in the plays 204 and 308.
3. **Shadows (11):** they lie under every character in the same place as in the reference (difference of the darkened area looked at and measured), and none where the reference has none.
4. **Changing textures, joints (12):** faces that blink or talk change in the app when they do in the reference; corners that hang on several bones follow all of them.
5. **Fights (14):** in the next room the fights of the story are played and won by a recorded play in the emulator, with everything drawn (unknown pieces 0). Winning on the 2DS is the owner's run.
6. **START and SELECT (15)** reach the game; what they open is visible and can be closed. The app can still be left in one clear way.
7. **Nothing breaks:** the drawing lists and the memory stay the same as on the PC in plays 204, 308, all buttons and the walk of a person; no bad memory access; the recorded chip commands pass the check (`hwcheck`), with the rules learned at Gate 3 (no empty draws, no zero sizes).
8. Times in the emulator are written down. No verdict on speed: that is step 8 on the 2DS, with the rule of step 7.

### What was built and what the PC says (2026-12-27)
- **Windows, letters, faces, status display, effects, glow** come from one general layer (`gate6/flat.h`): it follows the PS2's graphics chip (settings, the pictures copied into its memory, the vector unit's effect programs) and puts out draws the 3DS can do.
  Compared with the reference in 9 recordings, 100 pictures: at most 1 % of the points off by more than 24, with three exceptions (picture 20000: 1.88 %, 27000: 1.03 %, 27700 with the sun: 4.09 %). In all three the difference is the reference's own: it smears its glow because it reads
  what it has just written. With the same smearing on our side (`RECURSE=1`) 0 to 0.01 % is left. The real PS2 has a texture cache there; which of the two it looks like is not known.
- **Found on the way and added:** the previous picture as a texture; pictures laid over themselves (cross-fades, zooms); **out of focus** (far things blurred, or near things with the help of the alpha channel; six scenes in play 308; exact to 0.00 %);
  texture strips that begin between two blocks; draws that only write alpha.
- **Unknown pieces in play 308 (three fights, 70,259 pictures) and play 204 (27,301 pictures), sun switched on for the test: 0. Missing bones: 0.**
- **The sun:** the game reads the depth of at most 32 x 8 points around the sun (0x1faea8), counts those farther away than the sun and makes the lens flare that bright; 17,540 questions in play 308. The app answers from its own depth buffer of the picture finished before;
  the graphics chip makes the copy. Every answer is written down (`sun.bin`), and the PC plays the walk again with the same answers (`SUN=file`).
- **The 310 ms hitch:** at every cut the game sends all models a second time to a buffer that the picture does not use; the app calculated all of it (22,000 pieces of data). Now left out (`vu.unseen`). A program that is started before new ones are loaded would count as an error; none was.

### Emulator, and where the work stopped (2026-12-27, 22:45)
- **Run s6, build 00cf61fb, play 308 to picture 42,100 (walk, cutscenes, first fight):** 11,850 of 11,850 pictures the same as on the PC (models, windows and effects), 92 of 92 numbers, memory 0 not explained, 0 bad memory accesses, nothing against the chip's rules.
  ms, mean / 95 % / 99 % / worst: game 18.7 / 21.7 / 22.9 / 37.2; core 2 altogether 14.2 / 21.3 / 23.0 / 35.7; chip 1.3 / 3.2 / 4.1 / 4.7; largest 18.9 / 22.1 / 23.4 / 37.2. 99.9 % on time, 3 steps over 33 ms. No statement about the 2DS.
- **The sun, corrected after s6:** the game asks after the models and before the windows; s6 copied the depth after the windows, which write depth, too (sun "free" at 24,912 to 25,208, the reference says hidden). The copy is now between the two (build 382632a3); no finished run has checked that yet.
- **Run s7 (build 382632a3, all three fights) has no result:** the emulator was shut down in an orderly way at 22:37:42, after the photo at picture 155,000 and before the end at 158,900. 15 photos are left (`build/walk/run/s7`); no times, no comparison with the PC.
- After that the list of answers was made shorter (build aa59374c, never run): "hidden" is not written, "free" as first and last picture. `build/gate4fast` still reads the old format: rebuild it together with the app.
- **60 steps a second:** the game's own setting (0x349E1C, 0x35EB54), see the handout. Tried on the PC only (`SIXTY=picture`); the app's part was finished on 2026-12-28, see below.
- Against the rule: 1, 2 (PC), 3 and 4 shown; 5 for the first fight only; 6 on the PC only; 7 for play 308 to 42,100 only (204, buttons, a person's walk still to do with the new app); 8 written down.

### FPS viewer and 60 a second (2026-12-28, build f37dc352, emulator only)
- **30, run v30c, to 28,600:** the same game as on the PC; 99.8 % on time, 3 steps over 33 ms; largest 17.8 / 22.2 / 23.8 / 37.3 ms (mean / 95 % / 99 % / worst).
- **60, run f60, 19,000 to 29,300 (no fight):** 56.6 pictures a second, 51 to 60 over 5 seconds each, speed 99 %, 96 % of the steps one refresh long. The game 15.5 ms for each 1/60 s, core 2 about 14.
- **First try 34 to 36:** the lateness was measured in the game's thread and slowed it down although core 2 waited 10 ms of every picture. Measured at the screen: 54 to 57.
- **Speed at 60, PC, one recorded walk at 30, 60 and mixed:** the same places to 0.1 units while walking; jump 103.5 instead of 115.1 high, 33 instead of 34 sixtieths long.
- **Touch, run ftouch2:** 30, 60, 30. Two runs before it (`touch`, `ftouch`) looked fine but tested only one switch: the first touch came before the owner may steer.
- **Sun:** depths of the app and of the reference at 8 pictures: middle difference 0.01 to 0.19 %; hidden in both. In the app a visible sun has not come up; the sky lies at 1 to 2, the limit at about 700.
- Not done: a fight with this build, a fight at 60, anything on the 2DS.
- Copied to the owner's SD card on 2026-12-28, 13:12 (`cias/kh2walk.cia`, 74,101,696 bytes, sha256 f5a95166...), read back without the cache: the same.

## The whole game as one app (steps 16 to 34, 2026-12-28) - RUNS IN THE EMULATOR, NEVER ON THE 2DS

App: `gate7/` -> `build/game/kh2game.cia`. Files beside it: `sdmc:/kh2/` (disc.idx, disc.0, disc.1, models.idx, models.bin, movies.idx, movies.bin; saves in `save`).

### Numbers
- **PC, whole disc:** 278 rooms run (11 of them have no map on the disc), 845 fight programs, 2,322 scenes. Stops left: mu01 0x64 (see below), po06 0x36 (its mission is not on the disc), hb08 0x19 (leads to hb36, which has no map).
- **Missions that are asked for and are not on the disc:** HE00_MS104, ZZ_HE09_MS201, TEST_MU07_MS999, TEST_EH22_MS111, PO01_MS500, PO07_MS200, PO08_MS300, TEST_PO08_MS300, PO09_MS400, TR02_MS102, PO06_MS100.
- **Emulator, 100 changes of room, build 35fe88e1:** no stop, heap 10.1 MB free of 28, 1,022 models fetched, 737 thrown out, 0 failed, 0 bad memory accesses, all lists for the chip clean, sound waited 709 times, skipped 1.
- **The same run with the build on the SD card, 8cfa154d:** 100 changes, no stop, 10.1 MB free, 0 failed, 0 bad memory accesses, nothing against the rules of the chip; 92 pictures with something not drawn (the PC: 92 lists with missing bones). 13 photos beside the PC's pictures: 12 look the same, in one (Underworld entrance) the PC's picture is black and the app's is not.
- **Emulator, single things (mostly with builds just before that one):** saving, loading, two shops, item making, Master form, defeat and "continue", Gummi menu, garage, one flight: each to its end, no bad memory access.
- **Gummi flight:** core 2 needs 32 ms before the models and 56 ms after them for each picture (emulator).
- **PC, forms:** Valor, Wisdom, Limit, Master, Final. Master and Final stopped only because the test save had one keyblade.

### Faults found late, and how
- **Sora missing in the game-over menu, background missing in the Gummi menu:** sender 0x11D378 was taken for an effect; it draws figures, into 0x140 (game over) or 0xD8 (Gummi). Found by laying the app's photo beside the PC's. Checked after the change: gumi2, garage, over: 0 lists with "other buffers" (before 684, 487 and all of the menu).
- **Wrong colours of twins:** 326 groups of models have the same pieces and other textures; the first one in memory was always taken. 1,218 models now carry samples of their textures (2,438 of 64 bytes, `gate7/twins.py`); every pair can be told apart. Checked: three screens in the Gummi menu have the PC's colours.
- **mu01, program 0x64:** about 25 enemies at once, the room memory of the game (3.5 MB) runs full, crash at 0x120FE8. 62 programs have neither a limit nor a partner like this one. The progress table never names it. Likely a leftover, not proven.
- **Flicker of place names:** a picture was cut by the clock; now by the game's own flip (0x349F00).

### Assumptions
- The twins' textures lie in the game's memory as in the file and are not changed there. If the game changes them, the first twin is taken (as before), and after 2,000 changes the check stops.
- The 2DS keeps up with core 1 at 80 % for the sound (`MaxCpu` 0x50): emulator only.

### First run on the 2DS (2026-12-28, build 8cfa154d): CRASH WHILE LOADING
- Data abort in `ndspInit` (PC 7A60D0, write to 1FF57FFE): the app's rights lacked the DSP's memory. Never seen in Azahar: no `dspfirm.cdc` there, so the app played through CSND, and Azahar does not check rights.
- Build 23b84b78: right added, checked in the finished CIA (`gate7/rights.py`), `svcQueryMemory` before `ndspInit`. MaxCpu 0xD0 instead of 0x50: same 80 %, but the kernel's mode "multi" (from Luma's source, `pm/source/reslimit.c`; the other mode is called half broken there). Emulator with a stand-in `dspfirm.cdc` (zeros): sound by DSP, new game with movies to 21,000: waited 16, lost 0; fight and defeat to 8,200: waited 117, lost 0.
- The emulator cannot show whether the right works on the 2DS. The same line works there in the owner's other project.

### After the first good run on the 2DS (2026-12-28, evening): speed and picture faults
- **2DS, build 23b84b78:** a second player played it: 68,594 steps, no crash. 60 mode: 52.6 pictures a second, 93 % of the game's speed. 879 file reads, 158.8 s in all; the game waited for them. 17,710 movie pictures shown, 0 not read.
- **Reader thread:** the game no longer waits for a read it does not need yet. The same walk in the emulator: standing still 0.6 s instead of 2.4 s.
- **Gummi flight:** the vector programs are translated to C++ (`vugen`) instead of interpreted. Drawing 56.67 -> 9.65 ms, pictures on time 29.7 -> 67.9 %.
- **Effect squares** (function 0x217D80): written by hand (`gate4/quads.h`), bit for bit the same. Checked on every square in 203 runs over all rooms, fights, scenes: 0 different (`QUADTEST=1`, `build/x_qtall.sh`). Whole memory (32 MB), model lists and effect lists of six recordings: the same with and without. First version left other values in registers that a later function stores (2 words at 0x380DB8): now also the same.
- **Triangle strips of effects** (`gate6/gif.h` `many()`, `gate6/flat.h` `strip()`): each corner worked out once. 24.6 million corners the same.
- Emulator, ms for one step: hb14 70.1 -> 52.7 (game code), over 25.5 -> 13.7 (effects); he13 41.0 -> 30.0 and over 25.5 -> 9.7.
- **Port Royal's people** have light instead of colours: the direction of each surface is stored in the colour bytes (`LIT`), the light comes from the game's list (UNPACK 5x3). Night scene against the original: 0.00 to 1.51 % of the picture far apart.
- **Black points in textures:** `tex3ds` (etc1a4) makes points with alpha 0 black; the smoothing pulls the black into the edges. 5,059 of 23,594 textures. `gate3/conv.py` takes the colour half from a second conversion without alpha.
- **Layers of a floor** (lm09): the same triangle began at another corner in 52 cases, so the chip's depth differed by a hair. `pack7.py`: every triangle starts at its first corner in space. 7.22 -> 0.98 %. My first idea (rounding of the corners) was wrong for this room; that change stayed in, it does no harm.
- **Timeless River:** `dk::Monochrome` (0x13A8B8, switches 0x347FF8 and 0x347FFC) changes every palette that is loaded: 0.299 r + 0.596 g + 0.211 b (0x1319D8; the sum is 1.106, so everything gets brighter) and marks the texture pack (byte 2). The app reads that mark and changes its ETC1 blocks the same way (`greyen()`); for another world the colours come from the card again. wi08: 11.86 -> 0.12 %; mean difference of the other rooms 7 to 12 -> 3 to 5.
- **Shadows:** 279 characters have no simple body; the game draws them whole into 0x140. The app skipped that ("other buffers").
- **Comparing:** with real loading times a scene starts at another moment; `build/x_exact.sh` plays the app's walk again on the PC with the app's own reads. The PC cuts long steps in two (first part in picture n, rest in n+1): `x_same.sh` then calls effect lists different that are not (checked corner by corner: shared part the same).
- **Evening sky of Twilight Town** (tt08 18.7 % far apart): two causes, neither a fault in the app's steps.
  1. The 3DS chip mixes the colours of a triangle's corners in correct perspective, the PS2 straight across the screen; on the huge triangles of a sky this shows (`DEEPCOLOUR=1` lets the reference drawer mix like the chip): 18.7 -> 11.4 %.
  2. The glow is blurred in twelve steps, each drawn from its own place. The reference drawer read points it had just written, which smears the light downwards. With `BEFORE=1` it reads what was there before the step, as the app does: 11.4 -> 4.2 %. **What a real PS2 does inside one step is not checked**; if it smears too, the app's glow is up to about twice as strong at dark edges and does not reach below the horizon.
  Left over: the app is about 5 (bare sky) and 7 (glow) of 255 brighter; the PS2 cuts off after every one of the steps, the 3DS rounds. Not changed.
- `build/x_exact.sh` now uses both switches. Runs 1 and 9 again (16 rooms): all between 0.1 and 4.3 % (tt06 57.9 -> 1.4, tt11 17.4 -> 2.3, hb34 14.1 -> 1.9, bb00 20.9 -> 0.2 compared with the first sweep, which did not hit the same moment).
- **My mistakes here:** I first wrote that colour mixing was "mostly" the cause, when it explained less than half; splitting the picture into bare sky and added light showed the rest. And large differences in the first sweep were put down to "another moment" after only three rooms had been checked. A large difference is only explained when that very room was compared exactly.

### German (2026-12-28/29, build cdd43d97; PC and emulator only)
- `.kh2patch`: a list of files by the hash of their name, simply XORed (`gate8/patch.py`). 6 of the 7 patch files are used. `gate8/german.py` packs the changed files again like the game does and writes a changed `KH2.IDX` in front of them. German files get sectors behind the end of the disc (0x240000 and up); `gate4/lang.h` sends such reads to `german.bin` and gives back the old sector for looking up converted models (`lang.home`).
- Program: only the letter widths of the patch are used (0x1aab84, 0x1ab8fc, 0x1ab934, 0x1ab968, 0x1ab99c, 0x1ab9d4, 0x1aba04), behind the switch `gm_latin`. With the switch off the memory is the same to the byte (shop1 at 3400, sc1 at 5000).
- Voices: `build/x_voice.py` looks for each voice file in the recorded sound output. al205, nine lines: 0.97 to 1.00 in the right language, at most 0.18 in the other one. Simply subtracting the two outputs proves nothing, the music starts at slightly different times.
- **Heap in pieces:** be450d12 stopped in the 100 rooms at 28,706 (512 KB wanted, 8.4 MB free in pieces). `Pool` now takes its copies (900 to 1,200 pieces) from the linear memory if more than 6 MB are free there, and `px`/`hold` in `flat.h` keep their size. Build 9a3a5c31: to the end (32,700), arena 18.8 of 28 MB, graphics memory at least 5.1 MB free.
- **"Reads the picture it draws into":** after a copy of the scene (KEEPS, HALVES) the scene itself was still set as texture while the next draw without texture went into it. Nothing was read, but the chip had it switched on. `scene_again()` now sets the kept picture.
- **bb05, black floor:** texture 19 is 0 in all colours on the disc; two layers with texture 24 (blue light) have corner alpha 0 in the middle. App and PC agree.
- **Open:** `Friend::followMove` (0x10e810) uses friend+0xB70 (its place, 1 or 2) as an index; the third companion never gets one (0x10c128 and 0x111eb4 only give 1 and 2). Seen in al0d with program 51 forced from an unfitting save: Goofy twice.
- **Closing run with cdd43d97 (emulator):** saving, loading, movies (2,152 pictures, 0 not read), 60 mode (48.3 a second, message gone): all to the end, 0 bad reads, nothing against the chip's rules. Heap 14.7 MB free after saving (be450d12: 13.0).
- Pictures at exactly the same moment: fight in bb05 3.8 to 4.4 %, shop 1.3 to 4.0 %, garage 8.2 to 10.6 % (ship turned a little further, letter edges, a faint picture in the chosen field: not examined).
- **The reference needs all pictures since the last kept one:** the shop shows a picture of the room that the game kept when the shop opened. With `GFX` only around the photo it is missing in the reference (shop 34 % apart, falsely). Give the whole range, e.g. `GFX="0 40 2985 3486"`. `build/x_reg.sh` still compares with old references of "over" made with the wrong memory card (98 %): use `x_exact.sh`.
- **100 rooms with cdd43d97, German (emulator):** to the end (32,700), 93.5 % on time, arena at most 18.8 of 28 MB, 0 bad reads, nothing against the chip's rules.
- **Movies and German (2026-12-29):** none of the 7,220 patch entries is one of the 12 movies. The game draws the movie's subtitles itself (opening, pictures 2,695 + 60 a second: "Mein Name ist bedeutungslos." at 22,136), so they are German with the patch. The names list has `movie/gr/` (German, 11 files: all but sec2), so the European disc has them. Such a disc runs at 50 Hz: check pictures a second and length before mixing. Not begun.
- **"FAKE" (2026-12-29):** message 0xADC of `sys.bar` is what the game shows for a message it cannot find; the patch calls it "FAKE". Missing in the patch: es 14 (0x4D83 to 0x4D90), ca 20, wi 21 (`gate8/gaps.py`). In ca and wi the table has the disc's length but fewer real entries, the rest is text read as numbers. Seen over `lop.pss` on the PC and in the app; the original shows Japanese lines there. Not a fault of the port. Not filled yet.
- `KH2FM.German.ISO` (made by the user on 2026-12-29): the 175 patch files compared are in it unchanged, `SLPM_666.75` has the same place and length, all 12 movies are the same to the byte as on our disc (`gate8/iso.py ISO`).
- **55 messages filled (2026-12-29):** `gate8/fill.py` (texts, coding, rebuild of the table; the patch's table in ca and wi says 560 and 314 but ends 20 and 21 entries earlier, where the text begins), called by `gate8/german.py`. `build/x_gbcheck.py` reads `german.bin` back through its own index: 0 missing in all 22 files, every other message as in the patch. german.bin 8b62ff53..., german.idx 9699254d...
- **Pace of a text:** command 0x17 (two bytes): the first is the time for each sign, the second the fading. Retellings (scenes with "s" at the end, 920 scene steps = 1,840 pictures) have 0a 78; German needs more signs, three texts were cut off by the end of the scene. Ours use 06: all done by picture 1,500. The patch's own (Atlantica 0x5419 to 0x541F) still have 0a, not looked at.
- **Place by spaces:** a movie line is centred as one block; the titles of `sec2` (0x4D8A to 0x4D8E) are moved with spaces. A space is about 12 points wide in both fonts. Ours: middle at most 6 points from the Japanese one (measured in `lop` with exchanged numbers: `build/x_germantest.py`, `build/x_jptest.py`, `build/x_lop.sh`, `build/x_textpos.py`).
- **Numbers instead of texts:** 153 messages of the patch are only their own number (`build/x_numbers.py`): 71 retellings, 52 in gumi, 30 others. Not filled.
- **`KH2 Deutsch.ISO`:** the same patched Final Mix as `KH2FM.German.ISO` (58 bytes differ). `build/x_isofiles.py ISO`: 33,720 files, 6,355 from the patch, 19 indexes, 1 broken (`obj/W_EX030_B4_LK.a.fm` points at a voice; ours is right), nothing else. Movies the same to the byte.
- **Reading Japanese messages:** the fonts lie in blocks of 512 (evt) or 256 lines (sys): block 0 = bits 0-1 top, 1 = bits 2-3 top, 2 = bits 0-1 below, 3 = bits 2-3 below. evt 24 x 24, 21 in a row, 21 rows a block; sys 18 x 18, 28 in a row, 14 rows a block. Codes 0x19 to 0x1F as written here before: right. `build/x_gapdraw.py`, `x_gapdraw2.py` draw messages. German letters in the patch: ae 0xBA, oe 0xC7, ue 0xCB, ss 0xB6, Ue 0xE4, Ae 0xD3; ! 0x48, ? 0x49, . 0x4F, comma 0x50, colon 0x52, dash 0x66, quote 0xED, apostrophe 0xEE; digits from 0x21.
- The key script for a new game in the app (`build/scr/newgame.keys`) worked once and missed once: the second run stayed on the title and played `lop`. For photos of the opening use a recording or more key presses. The opening begins at about 2,695 on the PC and 6,080 in the app, speech 302 s later.
- `C:\Users\YOU\kh2_test\movie` holds the unpacked movies (for looking only, can be deleted; `gate7/movie.py all` makes its own).

### Lower screen, buttons, speed (2026-12-29, build 9870255c; PC and emulator only)
- **Same walk, before and after** (`heavy`, to 18,200; `heavy_before` = cdd43d97): late 505 -> 313, on time 92.6 -> 95.4 %. For a fair comparison `original.idx` was moved away: with it the files have other sizes, the walk goes another way and photos and rooms no longer match (he08 124 steps instead of 87).
- Heap after that walk: 8.8 -> 6.7 MB free (7.0 with `original.*`). After the short fight 13.5.
- **Buttons:** `gate8/buttons.py` frees palette colours for the new button colours. In `fontimage.bar` the colours no picture point uses belong to the letters of the font: when they were overwritten, all text stood on grey boxes. Only colours the picture itself uses are touched now. The patch's own sheet has the row of buttons one line lower than the disc's; the script measures it.
- **Names of buttons in the text:** `fill.buttons()`, 33 places, same length or shorter, so nothing moves.
- **HP bar:** the game draws it by the highest HP. Test values: 250 (panel.scr) is more than the game ever gives; use 120 (`build/x_panel120.sh`, `build/scr/hp78.scr`).
- Picture sizes: 480, 320 and 224 lines ran to the end, nothing against the chip's rules. The chip's time for them is not known before a run on the 2DS.

### Buttons, saving, sound, speed (2026-12-29, evening, build 9ca89b1c; PC and emulator only)
- **PUSH! button in fights:** not in the font files but in `field2d/jp/??0field.2dd` (19 worlds), put together from mirrored halves coloured by the layout. An X is the same on both sides, so only the half sign is drawn anew and the discs become blue (`push()` in `gate8/buttons.py`). In nm a present lies in the way: one half disc is 14 points further right.
- **Hint box and world sheets:** 17 more font sheets `msg/jp/WORLD.bar` hold the same row of buttons. 158 files with new buttons in all.
- **Portraits:** `faces.bin` has fixed name fields of 19 and 11 letters; one longer name moved everything behind it (Roxas, Mickey, Auron, Mulan, Tron missing).
- **Saving:** a file is kept in memory, written once when closed and only if it changed, into a spare file of the same size, then swapped by name; on the 3DS beside the game (`gate4/card.cpp`). 504 simulated cut-offs, 0 lost saves. The game needs "." and ".." first in a folder's list; without them overwriting an old save failed.
- **Sound, why it was distorted:** libctru starts the sound chip in "soft clipping", which bends everything loud (Azahar does not do that); the game's mix is over 90 % of full in 5 % of the time in fights; 40 % of the energy lies under 150 Hz, where the small loudspeakers only rattle. Now: clipping mode normal, -1.5 dB, a high-pass at 180 Hz only without headphones, loudness comes back slowly.
- **Sound, why it crackled:** late steps. What lies ready: 62 -> 94 ms (the chip's own queue 62 -> 55), up to 1 % by the step, splices 16 ms long and set before it runs dry. PC test for late steps: `SNDSLOW=0.998 SNDLATE=0.5 SNDKEEP=3072 SPEAKER=1`.
- Tried and thrown away: envelopes as straight lines instead of steps of 8 samples: 58 dB under the sound, not to be heard.
- **Silent copy of the sound chip:** a voice is worked out only when asked for (4 % of the game's time before). Sound of 8 minutes the same to the byte.
- **Box test 0x1466B0 by hand** (`gate4/boxes.h`): was 12.7 % of the time in the Twilight Thorn fight. `BOXTEST=1` compares both: 6.0 million boxes, 0 different.
- **Order of the code** (`gate7/order.py`, linker's `--section-ordering-file`): 90 % of the time lies in 87 instead of 130 pages of 4 KB (Thorn), 121 instead of 188 (heavy). The emulator does not show whether it helps. **The app's start must stay first:** a CIA starts at 0x100000 whatever the ELF says; build d88cd43c crashed at once. `gate7/build.sh` refuses such a build now.

### English mode (2026-12-29, build 96327287; PC and emulator only)
- `gm_latin` 0 = disc as it is, 1 = German, 2 = English. Files `english.bin`/`english.idx`, same form as the German ones, BASE 0x240000. Read back through its own index: 33,894 files, 0 wrong.
- The button patterns must be cut from the owner's disc, not from the English one: the other way round gave 1,063 false buttons.
- 202 recordings: English 64 stops, disc as it is 65, German 65. `qt_fights_8_0` stops only in German: it jumps into program af of he09, whose file `ZZ_HE09_MS201.bar` is not on the disc, so what happens depends on what lies in memory. Not a fault of the German files.
- The recording `over2` needs `KEYS=gate4/steer.keys` and the card `card_save`. Without them it jumps while the title is still up and stops in picture 18791, in every language.
- Emulator: Thorn 98.9 % on time in English, 99.1 % in German; heavy walk 95.5 %; saving over an old save 1.85 s beside the game. 0 bad memory.
- "Nothing for a minute" does not count while the card works (up to 5 minutes), goes away when pictures come again, and START then writes the measurements first.

### One command from the disc to the finished files (2026-12-29, build 59783b01)
- `make_cia.py` (started by `START_WINDOWS.bat` or `make_cia.sh`) runs all steps in a home folder of its own (`~/kh2fm-build/home`), so no script needed another path. A step is done again only if the code or the files it depends on changed.
- **Clean folder, disc + both languages, 16 threads: finished, about 20 minutes.** Compared with ours: translated code, sound, models list, movies, disc files, English: the same to the byte. German: the same to the byte once `numbers_de.py` is there (not published). Lower screen: another picture on purpose (our artwork is not published). `models.bin`: 17 Gummi files hold the same triangles in another order (ours were made one minute before a change of the converter).
- Emulator: that app 99.1 % on time, without any translation 99.0 %, menus 98.8 %, 0 bad memory. Without translations `original.bin` (the disc with our buttons) is used; an X stands before "save".
- **`tools/lean_sum.py` needed more than 12 GB** (one copy of the same list for each of 14,000 functions) and was stopped with 4 GB. Now one list for all: 0.9 GB, same content, same code.
- The vector programs are cut out of the disc's program by position (`gate6/vuprog.json`), the order of the code comes from our profiles (`gate7/order/*.txt`: names and shares only).
- **Clean folder from the repo's files, no translation, held to 4 processors and 4 GB: finished in 44 minutes**, most memory 1.56 GB (models). 27 of the minutes are the models.
- Not tested: a fresh Windows without WSL, the downloads from the internet (addresses and versions checked, files taken from our copies), ffmpeg of Ubuntu.

### The Windows program (2026-12-29, `builder/`)
- `KH2FM-Builder-windows-x86_64.exe` (0.8 MB): a window around `make_cia.py`, the project is packed inside. `builder/build_exe.py` makes it with the C# compiler that is part of Windows (on Windows or in WSL). A pushed tag `v*` makes GitHub build and publish it (`.github/workflows/release.yml`). It still needs WSL, and installs it if missing.
- What it unpacks lies in `%USERPROFILE%\KH2FM-Builder`, **not in AppData**: for programs started out of a Store app Windows puts AppData somewhere else without saying so, and Linux does not find it.
- The window holds the input of the Linux side open. When it is gone (Stop, closed, killed), the build ends its whole process group: 0 programs left each time. Reading that input must be `os.read`, with `sys.stdin` Python died at its end and a good build counted as failed.
- Test through the window: both languages, paths with spaces, an umlaut and an apostrophe; result the same to the byte (English, movies, disc, models list), app in the emulator 99.0 % on time. Wrong game, small file, wrong English copy, no Linux: each says what to do.
- Copying to a pretend card: all files the same, save, `session.bin` and other apps untouched, second time nothing copied. It only offers removable drives with the folder "Nintendo 3DS" and refuses anything but FAT32.
- Not tested: a real card, a PC without WSL, the downloads, Ubuntu's own ffmpeg.

## World check: every fight on the PC (2026-12-29)

`gate7/fights.py` reads all 739 fight programs from the disc, `gate7/arena.py` puts the game into a fitting story state, jumps there and lets a bot fight (`fight` in `gate4/play.cpp`). Party healed every 40 pictures, enemies near Sora lose HP down to 1, the last hit is real. A second run with `STRONG=200` for fights not finished. `gate7/snap.sh`: pictures of a fight. `STOPMEM=file`: memory at a stop, `tools/objs.py` lists the characters in it, `tools/mipsdump.py` reads the game's code out of such a file.

| Result (best of the runs all5, strong2, nc1, nc2) | Fights |
|---|---|
| won | 505 |
| nobody came | 114 |
| not finished | 88 |
| stopped | 14 (12 without a file on the disc, 2 that never load their data) |
| mission failed / left the room | 12 / 6 |

Caution: the runs are put together, and the bot and the rules changed a little between them; "won" is the best result of a fight, not the last.

**One real fault, fixed:** 0x1cc358 reads s0 at its start; calls through a pointer handed over only a0-a3. Its caller 0x1c18d0 has the same value in both, so the entry now takes a0. All other functions that seem to read a saved register only save and restore it (looked at one by one). Before / after: ca01 36, ca07 3a, ca10 16 stopped / go on (ca07 3a won). Without the drawing layer and without touching the enemies' HP they stopped as well.

**What the test itself got wrong** (each one looked like a fault of the game):
- Entrance 0 when the fight has its own place for the party: party there twice, stops in al13 51 and mu03 1a. Now an entrance number nobody uses.
- The bot lowered "HP" of the presents in Halloween Town, which was an address: stops in nm10 3f, 48.
- A mission's end is a signal (7 complete, 0xf exit, 0x10 boss dead). With an event program that does not listen the game stands still for ever: 9 fights, among them the escort of Minnie (dc02 2, it needs event 1: then scene 105 plays).
- "Bones missing" in thousands of pictures: 0 corners hang on them, they belong to parts the game hides.
- Characters looked for in all of memory find leftovers. The game's own list starts at 0x1D48DA0, next at +0x8B4.

## 60 pictures a second, music, 800 (2026-12-30, app 491f1fe4, emulator only)

| Check | Result |
|---|---|
| 30 mode against b41de4c8 (heavy, 7,200 pictures, 4:3) | memory 0 bytes different, 6 of 6 photos the same, 0 pictures between |
| 60 mode against b41de4c8 (same scene) | memory 0 bytes different, 6 of 6 photos the same, 1,418 between, 0 late |
| Picture between against both neighbours (thorn, 5 places) | in the moving places about two thirds of the whole distance to each side: a true middle |
| Step after a picture between, as shown, against drawn anew | 17 of 17 the same (heavy, panel, thorn, form1, ca, fd) |
| Pictures between: shown / no time | heavy 1019/281, panel 744/164, thorn 1812/77, form1 1784/80, ca 1632/165, fd 1188/465 |
| 800 lines, 30 a second (panel) | 2,412 of 3,147 steps at 800, 653 at 640; nothing against the chip's rules |
| 800 with 60 on | 0 pictures between (864 times no time) |
| 480 with 60 on | 415 between, 446 no time |
| HOME, 8 presses (d4f1b203) | still within 75 to 108 ms, 5,488 steps both times |
| Echo filter, short form against the first | the same but where the sum is over 16 bits; without that limit 0 different (thorn, 9,000 pictures) |
| Sound, core 1, emulator, one second in the fight | b41de4c8 822 ms, first form 926, now 903 |

- `steps.bin`, 4th number = draws + 65536 x missing pieces, not a time. New against old: 0 missing, fewer draws (shadows once for two pictures, the picture to the screen is no draw any more).
- `gfxGetFramebuffer` gives the buffer that is NOT on the screen. Normal photos are drawn four times, so it never mattered; a picture between is drawn once.
- In the emulator `options.txt` is only read when `panel.txt` is there. `build/x_app.sh` writes one when OPTIONS is given.

## 30 a second with 800 points (2026-12-30, app 7bf0bebd, emulator only)

| Check | Result |
|---|---|
| Normal size, 4:3, against b41de4c8 (heavy, 7,200 pictures) | memory 0 bytes different, 6 of 6 photos the same |
| 800 wide: steps at 800 | heavy 3,723 of 4,377; panel 3,214 of 3,647; thorn 3,097 of 3,656 |
| On time | heavy 97.8 %, panel 96.0 %, thorn 99.1 % (normal size, heavy: 98.4 %) |
| Sound on core 1 only / on both (panel) | 58 / 61 late steps, 0 gaps in both |
| First column of points in a black picture at 800 | before the fix 43 of 255, now 0 |
| Real chip times (2DS, 96327287) | on marks 1.9 to 2.1 ms apart: 97, 100, 99, 99 % in four stretches of 6,000 steps, 53 to 92 % in the others (even spread: 42 %). Cause not known |

## Sharp menus over an 800 picture (2026-12-30, app 72893383, emulator only)

| Check | Result |
|---|---|
| Normal size, 4:3, against b41de4c8 (heavy, 7,200 pictures) | memory 0 bytes different, 6 of 6 photos the same |
| Steps at 800, own choice of size | heavy 3,471 of 4,377; panel 3,132 of 3,647; thorn 2,853 of 3,656 (7bf0bebd: 3,723; 3,214; 3,097. Fewer because it climbs up more slowly) |
| On time | heavy 98.6 %, panel 96.0 %, thorn 99.1 %, over 92.3 % (over: 92.2 % at forced 480 and 800 too) |
| Menus over a scene of 480 against real 800, points that changed | thorn off by 13.1 to 15.4 before, 0.0 to 1.2 now; panel 11.8 and 12.0 before, 0.1 and 0.0 now |
| Memory halves | scene, second, kept, figure, shadows A; screen, wide, depth, copy B; 283 KB free |
| HOME, 8 presses (d43ea9ba) | still within 68 to 106 ms, 5,488 steps both times |

## Less work for the chip (2026-12-30, app 71fc626a, emulator only)

| Check | Result |
|---|---|
| Against 72893383, heavy, panel, thorn, over, each at 800 and 480 | 38 of 38 photos the same, steps.bin the same; memory 0 bytes different, thorn 2 (address 0x390ea8: a pointer to the app's own `__malloc_recursive_mutex`, differs from build to build) |
| Normal size, 4:3, against b41de4c8 (heavy) | memory 0 bytes different, 6 of 6 photos the same |
| Steps at 800, own choice of size | heavy 3,613 of 4,377; panel 3,274 of 3,647; thorn 3,041 of 3,656 |
| On time | heavy 98.6 %, panel 96.0 %, thorn 99.1 % |
| HOME, 8 presses | still within 73 to 111 ms, 5,488 steps both times |
| Windows and effects, covered area in whole pictures (`build/x_fill.py`) | about 1 to 2.5 a picture, at most 0.06 of it cannot be seen: nothing to gain by leaving pieces out |
