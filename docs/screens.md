# Two screens of their own in bank $B2: $B29578-$B2A126
C: c/screens.c, c/screens.h (what it shares with c/sound_intro.c), c/sound_window.c (the round window). Area sound. Numbers with `$` are hexadecimal.
Each screen is a mode that makes the picture and names its frame as the next mode (docs/kernel.md).

## Before a bonus level ($B29578, frame $B298BA)
The mode reads the bonus level's header (`LevelNumber`): its kind ($075E: 1 find the coin, 2 and 5 beat the enemies, 3 stars, 4 bananas), the amount
($075F, two decimal digits) and the song. It loads a picture for the kind (tiles: table $B297F6; palette $33 + kind, or $4E + kind for the second player
or with the code's other colours, `ModeFlags` $40), and makes object $208, a line of text. The text comes from the table $B296EA (four words for each
language, kinds 1 to 4): its first byte says where the amount is written into it, the rest goes to $7EFFE0.
The frame draws the line as letters of 16 x 16 pixels that go up and down ($B29816, `draw_wavy_texts`, also called by the file menu through $B284CD): one
sprite for each letter, its height from 16 signed bytes at $B298AA by frame count and place.
A, B or Start, or the time ($25D frames, $1CC with the code's other music), fades out; the music goes to its second part. Then the mode $808493 loads the level.

## The cave of the queen ($B29952, others set $B284D0; frame $B29AEF)
The mode makes the two Kongs (they walk in from the right), the queen (spawn $328), three hidden objects, four HDMA channels and the text group $14.
| memory | what |
|---|---|
| $1C35 | bit 0: a text is ready to be sent to VRAM; bit 1: the ending follows |
| $1C37 | stage of the talk, 0-4: the routine of the table $B29FCA that runs when $1C39 has counted down |
| $1C39 | frames to the next step; 0 = none |
| $1C3B | twice the number of the stage's next text |
| $1C3F, $1C41 | the queen's object; the object whose height moves the text |
| $1C49, $1C4B | radius of the round window; the white that is left of the flash |
| $15E4, $15E6, $15E8 | the wall: its glow, whether it flickers, the clock of its breaking (somebody else counts it: not found in this range) |

Stages: 0 her story in six texts (only the first time: `MapFlags2` $10 says that she is known), later 1 "bring me NN more" (15 less `BirdsFound` $05CD,
divided by the console's divider), then 3 one of four goodbyes by chance and 4 the fade. With all 15: stage 2, two texts and the Kongs go; or, when
`MapFlags2` $40 is set, four texts, the wall breaks during the second one, and the ending's mode $808069 follows.
The wall ($B29D64): its fifteen colours are greys from the table $B29E81 made darker by the glow; while it breaks (clock $180-$1BF) a round window
grows by 6 a frame ($B29BCE, `window_circle`: the edges of each line into $7EA45A) and the picture inside it is whitened, less each frame.

How the cave is reached: the map is left "by air" ($B2CDFC, area things: `MapFlags2` bit $0400), and the map's way out ($B4B2AB) then starts the mode
$B284D0 instead of a level. The scenario `s_queen` (cfg/scenarios.json) does that three times with written flags: 3 birds and known (stage 1, then 3
and 4), 3 birds and not known (stage 0, the story), 15 birds and bit $40 (stage 2: the wall breaks, the round window grows).

## The objects of these screens
The frames run the engine's loop over the objects (run_screen_objects in c/sound_intro.c). Asked of each object (screen_object_is_sane): the routine
and both bank bytes are those of its type, and its state is one the routine has. The number of states is read from the routine itself where it
begins with `jmp (list,x)` and the list follows at once (182 of 312 types): the list ends where the lowest address in it lies. For the other
types the state is not asked about. Reason: with a state past the list the processor runs whatever the bytes say (seen: invented state $84 in the type
$1E0, four states), that code took the frame's own return address off the stack, and the C has none there; the comparison then ended in "brk
executed" on the C's side only.

## Quirks of the original
- `draw_wavy_texts` leaves its own data bank ($B2) to its caller.
- Stage 1 reads twice through the pointer at $00 while the divider works. $00 is the frame count, so the reads go to any place of bank $B2, also to
  a register. The C makes the same two reads.
- A text's first byte is its number of lines (1-4); a larger one is taken as the first letter of a single line.
- copy_task_text ($B29800) reads a word for each letter and uses its low byte. The C does the same: with an invented place the second byte can be a
  register that a read changes.

## Checked by
See docs/boot.md, "Checked by": the area sound is checked as one.
