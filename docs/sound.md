# Sound calls and the screens before the game: $B28000-$B29CED
C: c/sound.c (the main CPU's side of the sound, $B28000-$B284CC, all of it), c/sound_intro.c (the mode $B284D6 and its frames). The sound CPU's program is
not ported; it is the same bytes as in ../dkc2 (its docs/sound.md describes commands, tunes and opcodes). Numbers with `$` are hexadecimal.

## Talking to the sound CPU
A message is a word in $2141/$2142 and then a running number in $2140. The sound CPU gives the number back when it has taken the word. Before each message the
game waits for the answer to the one before (`ApuHandshake` $06). There is no time limit: a sound CPU that does not answer stops the game.
Start ($B2802D): the console's own start program takes $88 bytes ($ED0000) to $04D8, a faster loader. That one takes blocks: a target, a number of words, the words;
no words = jump there.

| what | ROM | sound memory |
|---|---|---|
| loader | $ED0000, $88 bytes | $04D8 |
| program | $ED0088, $67F words | $0560; begins at $0672. The first $100 bytes are the table "sample of the game -> number in the directory" |
| songs | $ED0D86, 9 bytes each: 24 bits data, 24 bits list of samples, 24 bits the effects that go with it | blocks: target, size in words, data |
| common effects | $F1B663 | a block |
| sample directory | built in $7E2000 | $3100, 4 bytes each: start, loop |
| common samples | list $ED0F36 (words, ends with $FFFF) | from $3400 |
| a song's samples | its list | behind the common ones (`ApuSongData` $10, `ApuSongSamples` $14) |

Samples: $EE078A has 24-bit pointers; a sample is loop point (bytes from its start), size (bytes), then the sound chip's own format.

## Entries ($B28000-$B2802C are jumps)
| address | C | does |
|---|---|---|
| $B28000 | init_sound | loader, program, common samples and effects |
| $B28003 | load_song | silence (command $FF), then song A into the sound memory. No caller found |
| $B28006 | start_song | forgets waiting effects, starts the tune ($FE), sends mono or stereo ($FA). No caller found |
| $B28009 | play_song | both |
| $B2800C | play_song_part | A = part << 8 \| song: loads, then $FB part |
| $B2800F | change_song_part | another tune of the loaded song |
| $B28012 | queue_effect | A = voice << 8 \| effect: into the queue |
| $B28015 | run_effect_queue | once in a frame, from the object loop $BBB903 |
| $B28018 | play_effect_if_free | at once; if the voice is held, on voice 4; if that is held, too, not at all |
| $B2801B | play_effect | at once, and the voice is held until effect 0 is sent to it |
| $B2801E, $B28021 | set_sound_volume, set_sound_pitch | commands $FD and $FC (in DKC2: of the effect on voice 5) |
| $B28024 | hold_effect | the effect that a voice shall hold; sent by run_effect_queue |
| $B28027 | send_to_apu | any word; X and Y are kept |
| $B2802A | reset_effects | |

## Effects on the main CPU's side
- The queue: 8 words at $043A, read place $0434, write place $0436. At most one leaves it in a frame ($0438 = the frame of the last one). The same effect twice in a row
  counts once while the first one waits; a full queue drops the new one.
- Held voices (new against DKC2): `HeldOnVoice` $0428 says for each voice which effect shall sound there, `SentOnVoice` $0420 what was sent. In a frame in which
  the queue sends nothing, run_effect_queue sends the first difference (voice 7 first) and sets or clears the voice's bit in `ReservedVoices` $0430.
  hold_effect takes a new wish only if none is there yet, or if it is what sounds already. The object loop clears the wishes each frame ($BBB8AE).
- `SoundOff` $044A bit 15: queue_effect, play_effect_if_free, hold_effect, pitch and volume do nothing. play_effect and the songs go on.
- `MonoSound` $0432 is sent with every start of a tune.
- hold_effect's carry is a result (found 2026-12-24 with the replay boss35, logic frame 10780): when the voice has a wish already, it is the comparison of the
  effect with what sounds there; otherwise it stays. The lightning of the laboratory ($B5E8F4) returns with it to a caller that tests it.

## Bugs and quirks of the original
- play_effect does not set its data bank: what was sent, the held voices and the voice's bit are read and written in the bank of whoever calls. Banks other than $B2
  have other bytes at $81F3. (As in DKC2.) The C does the same through cpu.db.
- run_effect_queue, when a held voice is let go (effect 0): the test for 0 is made with 16 bits (`tay` with an 8-bit A), and the hidden high byte is the frame
  count's when the queue has sent something in the same frame. Then, from frame 256 on, the voice's bit in `ReservedVoices` is set, not cleared. Found by invented
  values ("W0430:80/00"); not seen in a real call.
- reset_effects clears $0421-$0428: what was sent to voice 0 stays, and the wish for voice 0 goes while those for 1-7 stay.
- A list of samples is numbered with an 8-bit counter; the table for the sound program has 256 places.

## The screens before the game (c/sound_intro.c)
The mode $B284D6 clears everything and makes the screen `TitlePart` ($BA) ready; each has a frame of its own as the next mode. `ScreenTime` $F4 counts its frames.
| part | setup | frame | what |
|---|---|---|---|
| 0 | $B2861F | $B28751 | a mode 7 plane with three objects on it, zoomed ($5C/$5E scale, matrix by $B28800), song $16; $E2 frames |
| 1 | $B289B9 | $B28B2C | the title: the picture scrolls down, the letters come in turning, one object draws all that turn ($B291D6), twelve others stand for the letters that have arrived; $276 frames |
| 2 | $B28CFF | $B28E05 | a new game is set up, a scene with the Kong (song $18) for $81C frames less the lengths of the four demonstrations chosen ($B28D82); then the first demonstration ($80803F) |
| 3 | $B28EB4 | $B28EE5 | a still picture, $5A frames |
| 4 | $B2935C | $B293EF | after the ending's cast (replay end_cast, about logic frame 19360): the title's screen again, tune 4 of song 1, and a text by language that scrolls; setup_end_text and frame_end_text |
Order after switching on: 3, 2, demonstrations, 3, 0, 1, 2 ... (`StartFlags` $06AB: 1 = was reset or 3 was shown, 4 = 3 was shown twice, 2 = a button was pressed).
A, B or Start fades a screen out, but not before the still picture has been shown once since the console was switched on (after a reset at once). From part 2 a button leads to the choice of a game ($808045).

## The objects of the screens (c/sound_title.c, written 2026-12-24 late; checks: docs/boot.md)
| type | routine | C | does |
|---|---|---|---|
| $214 | $B28F5C | sway_with_picture | the title: one at each side, placed by two sines of `CameraYLessOne` |
| $210 | $B290AC | hang_below | the title: hangs below one of those (its address in +$10), falls, is held $27 or $3C below it |
| $DC, $44 | $B28FC6, $B28FC9 | title_idle, only_animate | nothing; only the animation |
| $F0 | $B28FD0 | fall_and_land | falls to y = $C0; sounds $62, $63, $64 on voice 7 for the first, second and later landings; sets $15FE, later also $1600 |
| $218, $21C | $B290F8, $B29167 | first_rider, second_rider | the first picture: sit on the object in $7EA15C at the seat of its picture (bytes at $B29073), are thrown off when $1602 becomes 1 and 2 |
| $FC | $B292BE | come_from_left | the scene: waits +$5E frames, moves by its program to x = +$5C, stays |
| $19C | $B29305 | fall_in | the scene: the same, falling; sounds $70 and $79 (voice 6) for its first two bounces; ends at y = +$6A |
$B2903B, $B29057 (step_x, step_y): a step by the speed without ground. START_BUTTON puts the scene's two types at their last places at once.
A state behind the three of $FC and $19C runs bytes that are no table entry; frame_scene has an ASSUME for it (c/sound_intro.c).

## Checked by
See the report in docs/boot.md, "Checked by": both are checked together (area sound).

## Part 4: the text after the cast ($B293EF frame_end_text, $B294D3 write_end_line; in C since 2026-12-25)
The third layer is moved up by one dot every second frame (`$1975`). Every sixteen dots one line of the list at $B2A126 (place in `$15E4`) is written
twenty rows below the top, centred in twenty places, each letter as two tiles one above the other (tile numbers by letter from the table $B6F42C);
the row at the top is emptied each frame. A line's first byte: 0 = empty line; 1, 2, 3 = palette of the letters from here on (`$15E2`); else the first
letter. The last letter of a line has bit 7. The layer's place per screen line comes from two lists of 54 entries ($B2B080 in frames that move,
$B2AFDE in the others) plus the place of the top. When `ScreenTime` reaches `$15EC` the screen fades out with tune 3; when it is black, the game's
time is filed ($80805D) and the mode $80805A follows. The first C had `ASSUME(TitlePart <= 3)` and stood still in end_cast.
The original adds the place in the list to the full address, so a place past the bank's end would read the next bank's low memory and registers; the C asks for a place inside the bank (ASSUME in text_byte), because a register that does not answer gives the byte the processor fetched last.

## Not in C
- The jumps for other banks at $B28000-$B28029 and $B284D0 are C since 2026-12-25: c/sound_entries.c.
- In C: c/sound_window.c, $B29BCA (others call $B284D3): a circle of radius A around 128, 128 into the window table $7EA45A, called from $80B68C.
- $B29578-$B296EC, $B29800-$B29BC9, $B29CED-$B2A126: decoded on 2026-12-24 from the tours of the map (the lead's private copy); only looked at: $B29578 sets up a screen (level header, text list $1D93), $B29CED-$B29D40 places the two Kongs. No sound; probably the map's screens (area scene).
