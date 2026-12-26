# Saving, file menu, totals, best times, cast: $8090F4-$80C20D
C: c/menu_save.c (battery memory, files, best times), c/menu_text.c (text into tilemaps and sprites, numbers), c/menu_file.c (the file menu's mode and drawing),
c/menu_file_obj.c (its objects), c/menu_screens.c (totals, best times, music test, cast, winner), c/menu_misc.c (text pages as sprites, small things for other areas).
Headers: c/menu.h (layout of the battery memory), c/menu_screen.h (the menu's memory). Tables of the range lie behind the code, $80C20E-$80CA44 (not all looked at).

The range is not only a file menu. It holds five screens and the saving that all of them use:

| what | mode / entry | frame | reached from |
|---|---|---|---|
| file menu | $809489 ($808045) | $809586 | the title ($B28E8C, $B28F52), the totals screen, the music test |
| totals of a game | $80AE3E ($808048) | $80B1ED | Left on a used file; the map's cave when GameFlags2 bit $20 is set ($B499EF) |
| best times | $80B593 ($80805A), `$BA` 0 or 2 | $80B605 | the game's end ($B3D5A4) |
| music test | $80B593, `$BA` 1 | $80B714 | a code in the file menu |
| cast of the ending | $80B2C8 | (levels as demonstrations), name screens $80B378 / $80B45D, end $80B33D | $808789 (a level of world $23 is left), $80C1FE, itself |
| a game by turns is won | $80C114 ($808084) | $80C1AA | $BBA3C5 |

Other entries from outside: $80802A → $8091A3 save (from $BBA3B0, $B49B10, $B4B117), $80804B → $809399 exchange the players (from $B49D2A, $B4B330), $808066 → $8092EB load,
$80805D → $80B4C8 enter a time (from $B3D59E), $80806F → $80BCDC, $80807B → $80C05A, $80807E → $80C0F1, $808081 → $80C104.
Object types (table $BB8084): $068 → $80ADE7 hand, $110 → $80BF03 line of text, $1A4 → $80974E the menu, $1A8 → $80AB38 name entry, $1B0 → $80A7EB a file's number,
$1E4 → $80BD4D page of text, $330 → $80A84C a file's picture and the entries of the new-game panel.

## Battery memory ($B06000-$B067FF)

| at | what |
|---|---|
| $6008 | language (0, 1; 2 is asked for in one place of the name entry, probably a leftover of another edition) |
| $6009 | 1 = mono (goes to `$0432`) |
| $600A | two fixed words that mark the memory as set up ($80BBA6 writes them, $80BC55 looks for them) |
| $600E, $6010 | sum and exclusive-or of the words $6012-$6061 |
| $6012 | best times: 5 records of 16 bytes: +0 kind of game, +1 name(s), 10 bytes, +$0B time, 32 bits, +$0F per cent. Copy in memory: $7EA8DE. Defaults: table $80C608 |
| $6062, $62EC, $6576 | the three files (table $809171), $28A bytes each |

A file: +0 sum (a sum of 0 is stored as 1, so that 0 means "empty"), +2 exclusive-or, both over the words +6 to +$289; +4 a fixed byte, +5 TwoPlayerMode (0 one, 1 team, 2 by turns);
+6 the first player's part ($142 bytes), +$148 the second's (used only in a game by turns). A part: +0 names (10 bytes, $05D9), +$0A time, +$0E per cent, +$0F GameFlags,
+$11 GameFlags2 without bit $20, +$13 bear coins, +$15 bonus coins, +$17 birds, +$19 DK coins, +$1B `$05D1`, +$1D-$DC = `$05E3`-`$06A2` (levels, map, shops), +$DD the Kong in front,
+$DE language, +$DF `$0432`. The file is built in memory at $7E2AF4 and copied ($8091CB write, $8091EC read); `$04C8` is the file's number.

**Checksums** ($809177): the words from +6 to +$289 are added up (16 bits, the carry is dropped) and, in a second pass, combined with exclusive or. The game is packed into the copy
($80920D), the two sums are written at +0 and +2, and the copy goes to the battery memory byte by byte from its end ($8091CB). The best times have the same two sums over their 80 bytes ($80BBCB), at $600E and $6010,
without the "0 becomes 1". Nothing else of the 2 KiB is protected: language, mono and the mark are plain bytes. The third file ends with the memory's last byte ($67FF). $6000-$6007 are not used by this range: the start of the game
($808105-$8081B7, the kernel's, not in C) tries whether the word at $6000 can be written and puts 0 there (read, not followed further).

**The mark** ($80BBA6, when the menu is made): if the four bytes at $600A are not the two fixed words, they are written and the best times are set back to the cartridge's ($80BBF5). The files are not touched.
**The best times are read** by $80BC55: with wrong sums the cartridge's table is taken into memory, and the battery memory stays as it is until a time is entered.

**Valid** ($809141): the word at +4, without its lowest bit, is one of three fixed values, and both sums are right. **A damaged file**: the menu shows it as empty and writes 0 into its
first word in the battery memory ($80A1AA), so it is gone after the menu was seen once. No second copy of a file exists; "copy" in the menu copies to another, empty file.
In a game by turns each player has his own game: $809399 exchanges `$C0`-`$C5` and `$05AF`-`$06A2` with a buffer at $7E2900.

## Language and sound
`$06D6` is the language (0 English, 1 French), `$0432` 1 = mono. Both are in the battery memory twice: once for the cartridge ($6008, read by the start of the game at $8082DB, where a value above 2 becomes 0; $6009, read when the menu is made, $80949F), and once in each player's part of a file (+$DE, +$DF). Loading a file sets both from the file ($8092F2), so a game goes on in the language it was saved in; the cartridge's
two bytes change only in the menu. On the two options of the lower row Up and Down turn the word round in 8 frames (states 5, 12, 6, 13: four sprite texts move a pixel a frame through a window), then the byte is
exclusive-ored with 1 and written to the battery memory at once; for the language the menu's texts are unpacked anew ($80957A) and the headline comes again ($809E09). The panel of a new game takes its words by
both options ($80A2DE). A third value, 2, is asked for in three places (the panel's words $80A2DE, the name entry: `$1C9E` = $29 in place of $28, the cast's page $80BD56) and has texts of its own in some tables,
but the menu cannot choose it (the option turns 0 into 1 and back), so it can only come from a battery memory that this game did not write ($8082DB takes a 2 from $6008).
With it the panel of a new game takes the third word of the language from the fifth word of table $80A337, which has four: the bytes of the code behind it, $5ADA, an address
where nothing answers. The text routine then probably goes on until a byte with bit 7 comes, which would be in the ROM at $808000 and after: about 9500 tiles from $7EF62C on, over the
end of bank $7E into $7F (read from the code, not watched; scenario `m_lang2`, which FAILS against Mesen2: see "Seen in play").

## File menu
Setup $809489: tiles, palettes, texts, the objects, HDMA tables at $7EA15A (window and colours of the chosen row), then the three files are shown ($809F4A).
The frame $809586 uploads the tilemap ($7EF000), runs the objects, draws the sprite texts ($1C41, 4 bytes each) and leaves when the fade is over:

| MenuFlags `$1C35` | leaves to |
|---|---|
| $2000 | the map: $B48009 by `$808003`/$80803C with frame routine $8362 ($8096C2); before it $8090F4 loads the file or sets up a new game |
| $0020 | the totals screen $80AE3E |
| $0001 | $80B593 with `$BA` = 1: the music test |
| $0008 | the title $B284D6, after $0E10 frames (one minute) without a button |

Cursor `$1C37`: 0-2 files, 3 copy, 4 erase, 5 stereo/mono, 6 language. Task `$1C3B`: 0 choosing, 10 copy: which file, 13 copy: where to, 7 erase: which file; the state that B, A,
Start or Select starts is `table $809DA7[cursor + task]`. States of the menu's object $80974E: 0 choose, 1 a file was chosen, 2 the panel of a new game (one player, team, by turns: three
objects that turn like a wheel), 3 the name entry runs, 4 to the map, 5/12 stereo ↔ mono (up/down), 6/13 language, 7 copy chosen, 8 its source (must be used), 9 its target (must be
empty), 10 erase chosen, 11 the file to erase, 14/15 a code. A refused choice ($80A3D8) makes a sound and locks the pad for a moment.
Name entry $80AB38: five letters at most, up/right and down/left through the alphabet with repeat ($80B28E: at once, after 16 frames, then every third), B/A takes a letter, two special
letters go back and end, Start ends. An empty name becomes the Kong's. In a game of two the second name follows; in a game by turns the second player gets a new game of his own.

**Codes**: on a file, ten buttons of L and R in the order of table $809AA7 open the name entry for a code. Table $809A02: five letters and a word each. Word 0: music test;
$FFFF: the best times are set back to the defaults; $FFFE: bits $C000 of `$053B` are cleared; anything else is set in `$053B` ($8099B3). Nine codes exist. What the bits do is
other areas' business (lives, colours, harder game, a season's look, saving anywhere: probably; not tried here).

## Totals ($80AE3E)
Names as a headline, time (hours:minutes), per cent ($80B18E), DK coins, bear coins, bonus coins, birds, and objects that show the things collected. A game by turns shows both players,
one above the other, read from the file ($8093AD, $8093BA). From the cave (GameFlags2 bit $20: set at $B49B97 and $B49AF2, says the owner of the map's code) the game is saved first, and the
screen ends in the map; from the menu it ends in the menu.

## Best times, music test ($80B593)
$80B4C8 puts a finished game into the table if it has more per cent than one of the five, or the same and less time; `$053F` is its place, and the
screen shows that line in another colour. The per cent ($80B18E) end at 103 for every game; exactly there one more is given if `$06A1` has none of its bits $C000 (a game has $4000 from the
start, $808305; only the code that clears them takes it away: 104), and two more with both $8000 and $0080 (the code that sets $8080: 105). Seen: `m_timesp` 103, `m_timesh` 104, `m_timesu` 105.
The mode's table has three entries for `$BA` (0 and 2 the best times, 1 the music test). Both places that go there ($B294C3, $B3D59E) clear `$BA` first and the menu sets 1; no other
reference to $80805A or $80B593 is in the ROM (searched as operands of lda/ldx/ldy/jmp/jsr/jml/jsl and as three bytes): the entry for 2 is never used, probably.
What ends the lake's view (level 18) before the best times: the thing that flies across the picture ($B2F703, type $364, the things' code) lets the picture get dark from its frame $500 on when B, A or Start
is new, and by itself in its frame $7000 (`m_times`: B after 1500 frames; `m_timesr`: no button, logic frame 30112). A line under the headline depends on the per cent (limits at $80C37A) and on bits of `$06A1`. The frame $80B605 waits for B, A or Start; then a window closes over the picture (`$1D39` counts down from $90), and the game begins again with the logos ($8082EC).
Only a game by turns goes on: the file is loaded again, the players are exchanged, and the other one is on the map.
The music test lists titles (table $80C385: string, song), five at a time; B or A plays the middle one, Start goes back to the menu. Both have the same background, whose lines shake (HDMA, $80B96B-$80B9AC).

## Cast ($80B2C8)
List at $80C67B, 8 bytes each: +0 a number (minus $39A to `$BE`), +2 level, +3 kind, +4 frames (to `$051D`; negative: the end). Kind 0: the level runs at once as a demonstration
($808493 with frame routine $83CC). Else the screen $80B378 comes first for 300 frames: the first time the cast's title with its song, later a name (text $3A + 2 × (kind − 1));
kind $FF has no level. At the end mode $80B33D sends four words to the sound driver, one every 16 frames (table $80B35B), and after 64 frames goes to the title's part 4 (`$BA`). $80C114 comes before the cast when a game by turns is won: a picture and a text for the player whose turn it is.

## Bugs and oddities of the original
- $809A43 (the buttons that open the code entry) leaves a number in Y where its caller keeps the menu's object, when the tenth button was pressed; the caller goes on with it and
  would write a state to low memory if a direction or B/A/Start were new in the same frame. The tenth button is L or R, so this probably never matters (read; kept in the C).
- On the two options B/A/Start is tested, and then the cursor's number is tested as if it were the buttons: nothing follows.
- $80A65F returns its digits on the caller's stack; it is no routine of its own in C (its three callers are).
- Name entry: Left is asked for a second time behind the repeat, where it can never arrive.
- $80BC90 leaves DB at $7E.
- The window that closes over the best times ($80B68C calls the circle routine $B284D3 with the radius in A): that routine goes by the flags of the comparison before the call, which was with 2,
  so the circle of radius 2 is not drawn.
- $80A64A (a number as tiles) takes its place from `$1C` once; $80A4B2 (as sprites) reads `$1C` again for each digit.
- $80A511 (sprite text ending with bit 7) and $80A588 (large text by number, for other banks) are never called: no label use in the disassembly; in the ROM no `jsr`/`jmp`/`pea` with $A511 or $A588 in
  bank $80, no `jsl`/`jml` to them with bank $80, $00 or $C0 anywhere, no three bytes address + $80 anywhere, the word $A588 nowhere in bank $80, the word $A511 twice ($80A100, $80AE23) and $A510 once ($80B510),
  each time a branch's distance followed by the opcode $A5 inside decoded code. Both stand behind an `rts`, so nothing falls into them.
- $80C05A changes the colours of a bird's cave: its caller $B4AFF4 is the cave's setup ($B4AF94, screen 4 of the map's places).
- The best times take more per cent first and then less time ($80B4C8): a new game (0 per cent) never gets into the table, whatever its time (seen: `m_times`; with per cent written: `m_timesp`, `m_timesq`, `m_timesh`, `m_timesu`, `m_timesl`).

## Not in C
| what | why |
|---|---|
| $80A65F | returns its digits on the caller's stack; it is inside its three callers |

Every decoded instruction of $8090F4-$80C20D belongs to a C routine (tools/progress.py --tree: 150 routines, 4903 instructions, 12105 bytes). The 14 pieces the disassembly keeps as data are tables and strings that the C reads by
address: $809171, $809A02, $809AA7, $809DA7, $809FDB, $80A02F, $80A173, $80A184, $80A337, $80A352, $80A644, $80B35B, $80BE77, $80C0A8.

The frames that run the objects assume that every object carries its type's routine and a state inside the type's table (c/menu_screen.h, objects_have_their_routines): invented
values that break this lead into the middle of other code, where the result depends on what old calls left below the stack.

## Seen in play (agent parity, Mesen and the translated program, replays build/lockstep/m_*)
- The file is written when a new game begins, and again before the cave's choice appears; choosing to save writes the same bytes.
- An erased or damaged file has only its sum word set to 0; the rest stays.
- Stereo and language change with Up or Down, not with B. A refused choice leaves the task as it was.
- With the mark at $600A spoiled the files are still there afterwards and the mark is whole again: probably only the best times are set back ($80BC55; read, the times not looked at in the play).
- A menu left alone leaves for the title.

Scenarios of this area (cfg/scenarios.json; each but `m_lang2` identical with Mesen2 in every logic frame, `tools/pclockstep.py`, seed 1; the best times' ones made again on 2026-12-25 without a written fade):

| scenario | played | written |
|---|---|---|
| `m_music` | L R R L R R L R L R on a file, the word for the music test typed, the list moved, songs started, Start: the menu again | nothing |
| `m_codes` | on an empty file: the word that sets the best times back, a wrong word (refused), a word ended early with Start, the arrow back, four words for `$053B` (bits $0010, $8080, the two upper bits cleared, $0040: each `want`ed) | nothing |
| `m_codeused` | three words on a used file (bits $0004, $0001, $0002), then the file loaded | nothing (battery memory of `m_save`) |
| `m_turns`, `m_team` | new games for two: by turns in file 1 (mark $52, players 2), as a team in file 2 (players 1); the second name with pad 2 | nothing |
| `m_totals2` | totals of both (the game by turns shows two players), copy 1 to 3, erase 2, a code on the game by turns, file 1 loaded | nothing |
| `m_times`, `m_timesb`, `m_timest` | new game (one player; team; by turns), the lake's view ended with B after 1500 frames, the best times, B / Start / A there | level 18 by LEVEL |
| `m_timesr` | the same without a button in the view: it ends by itself (logic frame 30112) | level 18 by LEVEL |
| `m_timesp`, `m_timesq`, `m_timesl` | games that count 103 per cent, and fewer with 30 of the bytes (`m_timesl`: 62); the last with the code for 50 lives typed first (`$06A1` bit $10: the other line under the headline) | the bytes that count as per cent (`$0642` on) when the game begins; level 18 by a write to the mode |
| `m_timesh`, `m_timesu` | the codes that clear `$053B` bits $C000 / set $8080 typed first, then as `m_timesp`: 104 and 105 per cent, each above the one before in the table | the same |
| `m_birds` | nothing | jumps into the caves of four birds (as the tours do): $80C05A |
| `m_giveup` | copy chosen, Down below the last file: given up ($809D20 with $809700); the same with erase | nothing (battery memory of `m_save`) |
| `m_lang2` | Start on an empty file with language 2: FAILS against Mesen2, see below | `$06D6` = 2 before the menu |
| `m_winner` | a game by turns, the winner's screen, Start: the cast begins | level 35 by LEVEL, written as done (as `end_turns`) |

What they showed: the ten buttons are taken with the cursor on any of the three files; each place of the name entry begins with the letter before it; after the best times a game for one or for a team starts
again with the logos, a game by turns goes to the map with the other player (`m_timest`).

`m_lang2` is not identical: "FAIL first difference at logic frame 1194: low WRAM | beam differs in 112, first at logic frame 1194 by +2812832 clocks", 43 bytes, among them the stack ($01E2-$01F7) and the queue
of uploads ($156E on). That is the frame in which the panel's words are drawn; with language 2 the third one is the string at $5ADA (see "Language and sound"), which runs for several frames, so the next
interrupts arrive inside it: both sides have the bytes of an interrupted address ($808331, bank, flags) in the stack, the original at $01EA-$01ED, the program at $01E1-$01E4. Probably the
program lets the interrupt in at another place of that long frame than Mesen2; not traced further. It is the translated program without the readable C, so the runtime's business, in a state that
only a battery memory not written by this game can make.

## Checked by
2026-12-25, the C of 06:03 (the last change: tile_at's ASSUME), built again at 06:33 with what engine and things had published at 06:30. Replays: 31 `m_*` (all but `m_lang2`, which has none), boss31,
leave_done23, leave_done23two, end_cast; `m_timesr` only for menu_save and menu_screens, placesa, placesb, tky only for menu_misc. PASS = real calls compared; FORCED = invented calls only.

| what | command | result as printed |
|---|---|---|
| each file alone, the replays and level 41 | `tools/ccheck.py <file> --exe <copy> --replays ... --levels 41 --seeds 1 --fuzz 60 --jobs 1 -v` | "menu_text: 25 PASS, 4 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 29 routines; 36 runs, 0 broken; 2053177 comparisons; 579 of 579 instructions run"; "menu_save: 19 PASS, 5 FORCED, 0 THIN, 0 WEAK, 2 FAIL, 1 NODATA of 27 routines; 37 runs, 0 broken; 284769 comparisons; 585 of 585 instructions run"; "menu_misc: 7 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 7 routines; 39 runs, 0 broken; 122923 comparisons; 343 of 345 instructions run"; "menu_file: 32 PASS, 11 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 44 routines; 36 runs, 0 broken; 2163718 comparisons; 966 of 1006 instructions run"; "menu_file_obj: 19 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 19 routines; 36 runs, 0 broken; 1538447 comparisons; 554 of 554 instructions run"; "menu_screens: 18 PASS, 3 FORCED, 3 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 24 routines; 37 runs, 0 broken; 546418 comparisons; 1230 of 1481 instructions run" |
| menu_save's two FAILs (read_slot, player_2_from_file, both in `m_timest`, invented values) | the same with the checker repaired in a private copy (build/scratch/menu/pb) | "menu_save: 21 PASS, 5 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 27 routines; 37 runs, 0 broken; 284690 comparisons; 585 of 585 instructions run". The fault is the checker's: pc/src/native.c `add_to()` writes a word at the battery memory's last byte (S7FF) and so one byte behind it; the ROM is then read one byte off (the C got $7662 from the table of the files' addresses, its bytes 3 and 4) |
| the same run before engine's and things' publication (06:03) | the same | menu_text 25 PASS, 4 FORCED; menu_save 19 PASS, 5 FORCED, 2 FAIL, 1 NODATA (repaired checker: 21 PASS, 5 FORCED, 1 NODATA); menu_misc 7 PASS; menu_file 32 PASS, 11 FORCED, 1 THIN; menu_file_obj 19 PASS; menu_screens 18 PASS, 3 FORCED, 3 THIN; no other FAIL |
| routines that are FORCED, THIN or NODATA above because only C calls them there: entered alone by the original's callers | `tools/ccheck.py <names> --replays ... --fuzz 60` | totals_text alone: "1 PASS ... 2 runs" (3 calls, 3 compared; 90 of 96 instructions, not: AF80 AF9E AFEF AFF2 AFF6 AFF9); centre_of alone: "1 PASS" (195 calls, 150 compared); clear_list alone: "1 PASS" (39 calls, 32 compared); stars_hdma alone: "1 PASS" (3 calls, 3 compared); add_to_buffer, show_buffer, show_totals, times_line: "4 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 4 routines; 9 runs"; write_slot, pack_game, insert_time, checksum_times, default_times, times_to_battery: "6 PASS ... of 6 routines; 9 runs"; reset_menu, headline_in_new_language, headline, start_hdma, show_all_files, option_names, erase_names, option_words, name_from_file, put_percent, erase_file: 11 PASS; text_length, text_number_length: "2 PASS"; back_to_choosing (`m_giveup`): "1 PASS" (2 calls) |
| results | `tools/results.py menu`, `--pushed` | "results: 0 of 150 routines with a register or flag that callers read and the NATIVE line does not name; not followed: 109 calls and 1069 jumps through pointers" |
| whole plays with everybody's C, NATIVE_POISON=1 | `tools/playcheck.py --exe <copy> --replays <PLAYS>` | "57 of 57 plays identical, 38033 fingerprints, 5531421 calls of C, 0 places where the game itself breaks an ASSUME" (the 32 `m_*` with a replay, 12 `fr_*`, boss31, leave_done23, leave_done23two, end_cast, end_turns, end_again, end_played, end_contest, two_team40, two_contest, placesa, placesb, tky) |
| lines and conditions | `tools/ccov.py show build/menu menu -w` | "9 of 2342 lines never run in a comparison; 19 of 386 lines with a condition never went every way" (the whole area with `--fuzz 20` over the same replays, menu_file_obj alone, and the routines entered alone as above; the whole-area run itself: "menu: 91 PASS, 46 FORCED, 9 THIN, 0 WEAK, 3 FAIL, 1 NODATA of 150 routines; 38 runs, 0 broken; 2629628 comparisons; 4295 of 4550 instructions run", the three FAILs checksums, read_slot, player_2_from_file all with S7FF invented: the checker's fault above, gone in `m_codes` with the repaired copy: "menu: 41 PASS, 81 FORCED, 18 THIN, 0 WEAK, 0 FAIL, 10 NODATA of 150 routines; 1 runs"). The 9 lines: the menu leaving for the music test and for the title (c/menu_file.c leave_menu), and the music test's B (play_song_part): the music test's two behind a button inside a frame (see below); the leave for the title is one call of `m_idle`, probably among the quarter of calls that the check leaves alone |
| planted faults (2026-12-24) | build/scratch/menu/plant.py, faults.sh | found by ccheck: save (insert_time), text (sprite_number), file (draw_time), fileobj (code typed), misc (line_next_tile), screens (music list), the frame routine of go_to_map; found only by playcheck: the frame routine at the music test's end; without any effect: the frame routine at the winner's end (the cast sets its own before it is used) |
| planted faults in winner_frame (2026-12-25) | the same, `winpad`, `wintext` | the list of texts at another address: "winner_frame: 0 PASS, 0 FORCED, 0 THIN, 0 WEAK, 1 FAIL" (1372 differences); Start no longer leaves: ccheck "1 PASS" (also with four seeds and with `--samples 2000`: "33 of 59 instructions run"), playcheck "FAIL replay m_winner: first difference at logic frame 2290 ... 0 of 1 plays identical" |

Why ccheck cannot see a button inside a frame routine: while a call is compared, the pad's register is not taken from the replay (pc/src/bus.c, `joy_read_hook && !bus_watch`). A routine that reads the pads itself
(the frames of this area all do) gets a new value only in the quarter of its calls that are left alone, so a new button never arrives in a compared call, and the replay falls behind by one value for each compared
call: with more calls compared the winner's screen lasted 1116 and 1204 calls in place of 754. So in a file-alone run of menu_file or menu_screens the later buttons of a scenario never come, and what they lead to
is FORCED there; the routines entered alone (the frame is then the original's) and the whole plays cover it.

Real faults of the C found on 2026-12-24 by the new scenarios: times_frame called the circle routine without its radius (242 bytes differed in `m_times`); times_line's ASSUME said that a name ends within five letters (the cartridge's
own have more); text_number read `$1C` for each digit.

Changed on 2026-12-25: the sound calls go through c/sound.h (queue_effect, play_effect_if_free, play_song, play_song_part, change_song_part, send_to_apu), the circle through window_circle(), the winner's text
through draw_wavy_texts(). Nothing reads what the old calls left (32 places, read one by one): inside the routines no instruction behind a call reads A, carry or overflow before it is written (the effect routines keep X and Y,
which $80ABDB uses); for the routines' own callers `tools/results.py` finds none that reads a register or flag which is not named (the two that hand flags on, lock_pad and find_code, set them themselves
with `clc`/`sec`); the object routines go back to $BBB8EC, which loads Y and clears carry, the frames to $808384/$808387/$80839D, which read A at most.

Never called: sprite_text $80A511 and large_text_number_far $80A588 (see "Bugs and oddities"); both FORCED.
Probably cannot happen in the game, so only invented: the best times with `$BA` = 2; a count of 103 per cent with `$06A1` bits $C000 other than $4000, 0 or $8000 with $0080 (see "Best times").
Open: the language value 2 past the menu (`m_lang2` differs from Mesen2, see above); a second name by pad 1; name entry: the arrow back at the fifth letter; the six instructions of totals_text named above;
the frames' branches for a button (only whole plays, see above); 251 of menu_screens' 1481 instructions were in no comparison of the file-alone run (the cast's screens and the ends of the frames, for the same reason).

ASSUMEs for invented values, each with its reason in the C: strings among the registers or in the stack page (IN_MEMORY, also the large letters' table); tiles written over the stack page or over the object loop's
return pointer at $04F5 (tile_at); the file address of draw_file_times; `$04F9` in the stack page; a language above 2 (unpack_menu_texts). show_totals no longer has one: the difference seen on 2026-12-24 with
an invented shift was the large letters' table pointer at $46-$48 overwritten by a digit's lower tile at $47 (shift $0E39: the bear coins' number begins at $7E0007), after which the next digits were read from
an address among the registers; that is excluded where it happens, in large_letter. Whole plays report no ASSUME as broken.

Repaired on 2026-12-25: reads where nothing answers. `tools/ccheck.py menu --replays m_save,m_options`: 12 FAIL before, "33 PASS, 89 FORCED, 18 THIN, 0 WEAK, 0 FAIL, 10 NODATA of 150 routines; 2 runs, 0 broken;
49526 comparisons" after. The tables of bank $80 are read by `tab16()`, `tab8()` (the operand's high byte is left on the bus), the file by `save16()`, `save8()` (the pointer's bank), both in c/menu.h. In
invented calls only: a file or a line that is none. The sum of table and index goes on into bank $81, it does not wrap. file_picture's differences at `$A20C`-`$A270` were this, too
(PanelFile invented as $B187; $C3 is read). `tools/ccheck.py menu --replays m_save,m_options --fuzz 60`: "35 PASS, 87 FORCED, 17 THIN, 0 WEAK, 0 FAIL, 11 NODATA of 150 routines; 2 runs, 0 broken; 157834
comparisons".
