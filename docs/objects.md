# Objects: the engine, $BB8564-$BB9786, $BBA647-$BBADD8, $BBB880-$BBBA94, $B9A000-$B9A640, $B9E000-$B9F8FF
C: c/engine*.c; c/object.h (fields and names, for everybody). Everything that moves is an object: a block of $6E bytes with a type; the type's routine runs once per logic frame.
The enemies, barrels, animals and both Kongs are objects. This document says how they are made, run, moved, animated and removed.

Units: places in pixels, with 1/256 pixel in the byte before. Speeds in 1/256 pixel per frame, negative = up or left. Times in frames. Numbers are hexadecimal, except where "pixels" or "frames" follows.
How it was found: "seen" = watched in Mesen2 (LEVEL=40, own input, build/scratch/engine/objdump.lua prints the blocks at chosen frames), "read" = from the code, "probably" = a guess.

## A frame
Everything that lives in a level is an object: the Kongs, enemies, barrels, bananas, the things that only make other things. Once a logic frame the level's logic program ($B3A62E and its like) calls RunObjects $BBB8A5 (other banks: $BB85C1), and that gives every object one turn. C: c/engine_run.c, run_objects().

1. **Clean up.** ClearHitBoxes $BCE2F5: nobody has a box for hitting yet. $6B-$6C = $FF1B: the bank of Constants is $FF. HeldOnVoice $0428-$042F = 0 (sound's).
2. **Where a turn ends.** ObjectReturn $04F5-$04F7 = $BBB8EC. A type's routine is not called. The loop pushes its address and "returns" to it, and the routine ends with `jml [$04F5]`. So a routine can stop anywhere, also deep inside its own subroutines, as long as its stack is as it got it.
3. **The turns.** The 28 blocks from $0878 to $147F in their order in memory (the Kongs are the first two). A block whose type is 0 is free and is passed over. Else:

   | what the routine gets | from |
   |---|---|
   | CurObject $70, and Y | the block |
   | data bank | +4 |
   | Constants $6A | +6: the numbers of this kind of object, in bank $FF |
   | A and X | the state (low byte of +38) * 2 |
   | carry | clear |

   The state is one that the routine has: 182 of the 312 types' routines begin with `jmp (list,x)`, and the list's length is read from the ROM (up to the first address the list names;
   `screen_object_is_sane()` of c/screens.h, area sound, is the one place that does it). The Kongs' two types take the whole word +38 as one of their 120 states (STATE_COUNT in c/kong.h).
   Who writes +38: the routine itself, the spawn scripts, animation scripts and the routines they name, the Kongs' requests, and others that set a constant for a type they know.
   run_object() (c/engine_run.c) says so with an ASSUME at the object's turn, when the routine is the type's own. It cannot be asked at a frame's head: there the comparison's junk can lie in a
   state that another object writes before this one's turn.

   and the processor goes to +2/+5 (address - 1, bank; SetType $BBB884 takes them from the type table $BB8084). Most routines begin with `jmp (table,x)`: one routine for each state (seen: type $2F8 at $B680DE).
4. **Going on.** The loop goes on behind CurObject, not behind the block it started: a routine that changes CurObject and does not put it back changes whose turn is next (read; the routines seen put it back). An object made during the loop gets its first turn in the same frame if its block lies behind the maker's, else in the next one. The blocks are read through the data bank that the last routine left.
5. **After the last block.** $B8806C (kongs'), RunDeferredCalls $BBBA8F (below), RecordTrail $BBB9EB (where the active Kong was, for the one that follows), RunEffectQueue $B28015 (sound's). $B8806C is the Kongs' request ($B882E6, c/kong_requests.c): when the level is left by it (request 45, or the picture has gone dark while leaving) it does not come back, the
   three bytes of the loop's `jsl` stay on the stack and nothing of the loop goes on. The loop's C calls kongs' and sound's C for these two (`native_run_request()`, `native_run_effect_queue()`), so what they say about
   the request's number and the queue's place holds here, too. ActiveKong $04F9 is a block or 0 there (written from the two Kongs' addresses, CurObject and NewObject).
6. **The vblank's time.** If $1D8B is 0 and palettes wait in the queue ($E6 is not $E8): UploadUsed $1560 += $63, so that fewer graphics are sent in the frame that sends palettes.

The usual body of an enemy's state: WasStruck $BEC006 (messages), LoadOwnHitBox $BCE425 + KongContact $BEC009, Animate $B9A006, MoveByProgram $B9E000, then `jsl RemoveIfAway; jml [$04F5]` ($B6805A).

### While something stands still
Freeze $BBB9DD (A = flags, Y = frames) sets FreezeFlags $194B and FreezeTime $194D. While the flags are not 0, RunObjects does steps 1 and 2 (ObjectReturn = $BBB976) and then asks for each block whether it gets its turn ($BBB90A, runs_when_frozen()):

| flags | who |
|---|---|
| 80 | nobody gets a turn; steps 5 and the counting still happen |
| 08 | not the active Kong ($04F9) |
| 10 | not the other Kong ($04FD) |
| 04, 20 | of the things only types with bit 0 in their flags (byte 3 of the type table) |
| 20 | a Kong whose own bit is clear counts as a thing: it runs only if its type has bit 0 |
| 04 alone | both Kongs run |

After step 5 FreezeTime is counted down; at 0 FreezeFlags = 0 and step 6 follows (in the frames before, step 6 is left out). Freeze with 0 frames lasts $10000 frames (read).

### A routine that does not come back
A type's routine may end the frame from inside the loop: it jumps to the kernel ($808003, $808006, $80803C; an object ends the level), and the loop and whoever called it are never returned to. The C loop has nothing to do for that: original() leaves the C for good at the kernel's address (pc/src/native.c, run_c(); found by scene). In the plays that were searched no type did it during the loop (private build, build/scratch/engine/progscan.sh, LEFT lines when the frame counter moved during a routine: 49 replays leave_*, levelw_*, boss29-36, sign42, sign73, beetle29, exitpause, attract: none), but in level 149 a real call moved the frame counter during a routine (an ASSUME that forbade it was wrong there; which type was not looked up).
With invented states a routine also "returns" with the loop's own return address (a state number without a routine runs bytes that are no code). The processor does the same in both then, but tools/ccheck.py stops the original at that return and the C at the frame's end, and reports a difference: see "Checked by".

DeferCall $BBBA95 (A = address, bank of the caller): puts a call off until all objects have run; RunDeferredCalls takes the last one first, with CurObject set back. 5 bytes each at $17D8, $17D6 = bytes used.

## The block (28 of $6E bytes at $0878)
c/object.h has the names and what was seen.

| off | name | meaning |
|---|---|---|
| 00 | OBJ_TYPE | 0 = free; type = byte offset into the type table, a multiple of 4 |
| 02, 04 | OBJ_ROUTINE, OBJ_ROUTINE_BANK | address - 1 and bank (twice) of the routine, set by SetType |
| 06 | OBJ_CONSTANTS | bank FF: the numbers of this kind |
| 08 | OBJ_PLACE | 1 + index in the level's list; 0 = made in play |
| 0A | OBJ_PLACE_FLAGS | word 0 of the list's entry: bits 0-3 how it leaves, 4-7 how far, 1F00 group; 5 = made in play |
| 0C | OBJ_AWAY_TIME | high byte: frames until it is given up when away |
| 0E | OBJ_ORDER | drawing order: larger = nearer. The list $1524 (29 words, the first is the block $080A of the status display) is sorted with the larger first and drawn from its start ($B78857, from area world) |
| 10, 12 | OBJ_X_FRACTION, OBJ_X | place in the level |
| 14, 16 | OBJ_Y_FRACTION, OBJ_Y | of the feet |
| 18, 1A, 1C | OBJ_GROUND_Y, OBJ_GROUND_BELOW, OBJ_GROUND | ground under it: its Y, the distance, its kind. Own use of types that never call MoveWithGround |
| 1E | OBJ_ATTR | as in OAM: 4000 = looks left, 3000 priority, 0E00 palette, 01FF place in VRAM |
| 20, 22, 24 | OBJ_FRAME_SHOWN, OBJ_FRAME_SENT, OBJ_FRAME | picture in VRAM, on its way, wanted. +24 also picks the hit box |
| 26 | OBJ_VISIBLE | 0 drawn, C000 not drawn, 8000+n a way of drawing (0-A, DRAW_... in c/object.h; from area world) |
| 28, 29 | OBJ_CONTACT, OBJ_CONTACT_BEFORE | what the last move ran into: 1 = ground |
| 2A, 2E | OBJ_XSPEED, OBJ_YSPEED | |
| 30, 34 | OBJ_XTARGET, OBJ_YTARGET | speeds that they go to |
| 36 | OBJ_XPUSH | added to the X target: slopes |
| 38 | OBJ_STATE | low byte: state |
| 3A | OBJ_COLLIDES | what may touch it (mask) |
| 3C, 3E | OBJ_MESSAGE, OBJ_SENDER | what happened to it, and who did it (address - 080A, bits 14-15 direction) |
| 40-4A | OBJ_ANIMATION, _TIME, _SPEED, _SCRIPT, _ROUTINE, _FLAGS | animation |
| 2C, 32, 4C-52, 58 | | own use of each type (probably) |
| 54, 56 | OBJ_X_BEFORE, OBJ_Y_BEFORE | place before the last MoveWithGround |
| 5A | OBJ_MOVEMENT | low byte movement program, high byte its step |
| 5C-6C | | own use of each type and of the movement programs |

The numbers of a kind (bank FF, constant()): word 0 gravity, word 2 largest falling speed, word 4 rate at which the X speed goes to its target. The rest belongs to each type (not looked at).

## Types
TypeTable $BB8084: 312 entries of 4 bytes: address - 1, bank, flags (bit 0: runs while things are frozen; 15 types have it). 297 different routines, in banks $B6 (125), $B2 (79), $BE (27), $B5 (26), $B8 (22), $BB (22), $80 (7), $AC (3), $BA (1: type $F4 is a bare `jml [$04F5]`).
SetType $BBB884 (A = type, X = object) copies the entry into the block. All routines are listed in cfg/entries.d/engine.txt. What each type is: open, the work of the areas that own the routines.
Seen: $22C and $230 the two Kongs ($B89F2C, $B89F34), $2F8 an enemy that walks ($B680DE), $298/$29C/$2C4 things of the level ($BBD015, $BBD1B9, $BED2FE), $1A4/$1B0/$330/$68/$104 in the file menu.

## Where objects come from
| way | |
|---|---|
| the level's list | SpawnFromLevel $BBA647, once per frame before RunObjects. `$FE0000 + 2 * level` = address of the list in bank FE (0 = none); 8 bytes for each thing: flags (to +0A), X, Y, kind. Kind = offset into the table of scripts $FF0040. Levels 0-20 have empty lists; 37 is the first with many (47). A word for each place at $7E6180 remembers whether it is out now (low 13 bits = object) or gone for good (8000) |
| by number | Spawn $BB8F61 (other banks: $BB8585), Y = spawn number = offset into the table $FF218C. Finds a free block (FindFreeObject $BB8F8B: the first with type 0; carry set = none) and a place in VRAM (TakeSpriteSlot $BB9507), clears +06, +08, +1C, +20, +26, +28, +36, +3A, +3C, sets +0A = 5, runs the script. Result: carry clear, NewObject $76 |
| variants | SpawnNoSlot $BB8F12 (no VRAM), SpawnHidden $BB8F34 (no VRAM, +26 = C000), SpawnTwoSlots $BB8FAE, SpawnSlots $BB8FA4 (A = how many), SpawnByKind $BB8F59 (table $FF0040) |

### Spawn scripts (bank FF)
Bytes. A byte below EF is a field's offset and is followed by the word for that field (the code sets D to the offset and stores to `$00,x`). Others:

| byte | length | what |
|---|---|---|
| FF | 3 | type: SetType with the word |
| FE | 3 | priority and flips of +1E from the word; priority forced to 3000 if $0775 has bit 1 |
| FD | 3 | the same without the forcing (never seen running) |
| FC | 3 | palette: TakePalette with the word, into +1E |
| FB | 3 | palette for the special way of drawing: +26 = 8002 + palette bits, and the palette of the low byte into +1E |
| FA | 3 | animation: SetAnimation with the word |
| F9 | 3 | runs the script at the word, then goes on here |
| F8 | 9 | address, mask, script A, script B: runs B if (word at address & mask) is not 0, else A (never seen running) |
| F7 | 6 | type, picture, byte: a thing with pictures of its own in VRAM ($C00000 table); shares them with another object of the same type if there is one |
| F6 | 3 | two signed bytes: place = the running object's + (x, y), x mirrored when that one looks left; takes over its order + 1, visibility, fractions, priority |
| F5 | 1 | place = the point $1867/$1869 (middle of the last contact, $BEC237), order F8 |
| F4 | 12 | a thing with a movement of its own (never seen running; not decoded by hand yet) |
| F3 | 3 | picture: +24 = table $B9B6E7[first byte * 2] + 5 * second byte |
| F2 | 3 | drawing order = the word, and InsertInOrder |
| F1 | 4 | field's offset, word: the word negated if the running object looks left |
| F0 | 1 | end, behind: clears bit 6 of +0E, priority 2000 (never seen running) |
| EF | 1 | end |

## Leaving
RemoveObject $BB9482: gives the palette back ($BB9726), frees the place(s) in VRAM according to the type (below $F0 one, $F0-$127 several, $128-$20F ..., from $210 none: read, not checked), type = 0.
RemoveIfAway $BBAB52: if the object is from the level's list and is farther from the screen than its flags allow (tables $BBA958/$BBA978, by bits 0-3 of +0A), counts +0C down and removes it; the place stays, so it comes back. Carry set = removed.
ForgetPlace $BBAD15, for things that were beaten or collected. From the level's list: only if bits 1F00 of +0A are set, they are cleared and the place is marked as gone for good (8000 in $7E6180).
Made in play (+08 = 0): the low 4 bits of +0A are cleared; if they were F, the high byte of +0A is the number of the object that holds this one (1 = first block; the 29 block addresses are a table at $BBAD64).
That object has five words at +4C-+54 for the objects it holds: the one naming this object is cleared.

## Animation ($B9A000)
SetAnimation $B9A0BA (A = number): bank F9, 4 bytes for each at $F90100: address of the script, flags (to +4A, bit 15 of +4A is kept). Time = 0, speed = 100, routine = 0.
Animate $B9A101, once per frame from the type's routine: time -= speed; when it is 0 or below, the next entries of the script are taken until the time is positive again:
`duration, picture` (3 bytes): time += duration * 100, +24 = picture. A first byte with bit 7 is a command, 80-9A (table $B9A15A, 27 of them): calls of routines in bank B9, jumps, loops with a counter in a field, sounds ($B28012), writes to a field, random durations.
After that the animation's routine (+48, bank B9) is called if there is one. While $F8 is not 0 the time runs at a quarter (probably: slow motion in water).
SetKongAnimation $B9A0AC: stores the number at AnimKong ($72) first; the second Kong's animations are 87 further.
The commands one by one: see "Animation (c/engine_anim.c)" below.

## Movement ($B9E000)
MoveByProgram $B9E02A: low byte of +5A picks one of 83 programs (table $B9E042; many entries are the empty one), high byte is the step inside it. Programs use +5C-+6C.
Building blocks: AddXSpeed $B9E0EC (X += speed, 24 bits), AddYSpeed $B9E108, AddSpeeds $B9E0E9, ApplyGravity $B9EE78 (Y speed += constant 0, at most constant 2 when falling),
TurnToXTarget $B9EE6E (rate = constant 4), ApproachXTarget $B9F4B0 / ApproachYTarget $B9F478 (A = rate: the speed goes a part of the difference towards target + push; 20 rates in table $B9F4F0, each a sum of shifts).
MoveWithGround $B9EEA0: remembers the place (+54, +56), moves, looks up the ground ($B9F13A, map routine $B7C766), sets +18, +1A, +1C and the contact bits +28. SlopePush $B9F62E sets +36 from the kind of ground.

## Contact
The hit box of a picture: HitBoxOfFrame $BCE535, table at $BC8000 (5 bytes a picture: 24-bit address of the picture, then the address of its box: 4 words, probably left, width, top, height relative to the object; mirrored with +1E). Boxes are kept at $1800-$1863.
FindObjectInBox $BCE8EA (A = mask; $BCE905 goes on after the one found): goes through the blocks from the last to the first, and then one further to $080A, which is no object (see bugs), skips the running one, and returns the first whose +3A has a bit of the mask and whose point lies in the box $1840-$1846: carry set, OtherObject $78.
WasStruck $BEC2A3 (A = mask): takes +3C and clears it; OtherObject = sender. Carry clear: no message. Carry set, A = 0: a bit of the mask was there (and ForgetPlace is called unless $1862 is not 0). Carry set, A = 1: another message.
KongContact $BEC2FB (A = what beats it, 3 bits for each kind of attack; the Kong's kind of attack is in its +4A): carry and A say what happened: see "Contact with a Kong" below (two bits for each kind of attack, not three).

## Tables in ROM
| address | entries | layout |
|---|---|---|
| $BB8084 | 312 | type: routine - 1, bank, flags |
| $FF218C | open | spawn number -> script |
| $FF0040 | open | kind in the level's list -> script |
| $FE0000 | 512 words | level -> list of things, 8 bytes each |
| $F90100 | open | animation: script, flags |
| $B9E042 | 83 | movement programs |
| $B9A15A | 27 | animation commands |
| $B9F4F0 | 20 | rates of ApproachXTarget |
| $BC8000 | open | picture, 5 bytes: address (24 bits), hit box |

## Bugs of the original
- None certain. FindObjectInBox also tests the block at $080A, one before the first object. That block is used: the status display keeps the picture of the life sign there ($BBB261, from area world), the order list has it as its first word, and the drawing passes over it while its type is 0. Whether a search can ever find it was not looked at.
- DeferCall does not check whether the list at $17D8 is full.

## Never used
Spawn commands FD, F8, F4, F0 and SetType's far entry $BBB880 were not seen running in the coverage of 2026-12-24. $BBB880 is C all the same (THIN: invented calls only).

## Not in C, and why
- RunObjects $BBB8A5 with $BBB90A is C since 2026-12-24, 20:00 (c/engine_run.c); $BBB9B0 (one object run outside the loop, way back $BBB9DC) since 22:00.
- Cannot be a NATIVE: $B9A1B0 and $B9A1B7 (16 bytes), the two ways out of a routine of command $80: they are jumped to, never called. Since 2026-12-25 the waits themselves are C (c/anims_waits.c, docs/anims.md) and `run_script()` does what the two ways out do.
- Counted as the original's by `tools/progress.py` though C replaces them: the code behind a pushed return and a jump through a pointer: $B9A14C, $B9A1D3, $B9A212, $B9A245 (behind `jmp ($0042)`, the script reader's commands), the 23 waits, $BBB8EC (where an object's routine comes back).
- The jump lists at the heads of the banks are C since 2026-12-25: c/engine_entries.c, and beside the routine where a jump leads into the middle of one: $BB858E, $BB85CA, $BB85CD, $BB8603 (a script by its address instead of its number: engine_spawn.c), $BB85A0 (engine.c), $B9E009, $B9E00C (sine and cosine of A: engine_programs_c.c), $BEC027 (engine_contact.c).
- $BB85C1, the jump to the objects' loop, is C since 2026-12-25 (enter_run_objects, c/engine_entries.c). The rare differences (first seen as 30 in 347257 invented calls, replay placesa) came again as 266 in 309275
  with seed 2, all from one cause: OtherKong ($04FD) invented as $01E6, an address in the stack page. The game writes only $0878 or $08E6 there ($B89C7B, $B89C95), so the loop now asks for that (ASSUME in after_objects(),
  c/engine_run.c); the same run then: 0 in 320025. The older explanation, a Kong's constants pointer (+06 = $31xx) with movement program 4, did not come again: planted in 23644 invented calls, 0 differences
  (approach_step() asks for one of the 26 rates). What values of +06 are right for which type stays open.
- $BEC379 (others call $BEC027) is for a caller that asked with bit 15 of the arguments set, "only say whether": it does what then follows from the answer in $185A. One caller, $B68603.
- The C calls these of the original: $B9A003 SetAnimationOfNew (script command $FA), $B78009 (area world: sends the tiles for command $F7), $808027 (fault $20: no palette free), $BBA85F (reached as the second away test of tests 14 and 15, see "Away from the screen").

## Away from the screen (c/engine_away.c)
LeaveIfAway $BBAB52. The low 4 bits of +0A choose the test (table $BBA958), bits 4-7 a row of margins (table $BBA8BE, 16 bytes a row: two sets of four words: how far left of the camera the range begins, how wide it is, how far above, how high; the first set is for the thing's home in the level's list, the second, 8 wider, for the object).
Tests: 0, 13, 14 none (always away); 2 the object with the widest margins (row 5); 5 the object only; 15 an object held by another (in range itself or inside the holder's region, bytes +2C, +2D, +32, +33 of the holder in 8 pixels; if not, the holder forgets it); all others: the object or its home.
In range: if +0C is not 0, its high byte is set to its low byte (the time it may be away, in frames). Away: the high byte counts down; when it is over, a second test (table $BBA978 of 13 words: 2 = home in range, the others none; tests 13, 14, 15 read past its end into the next table, $BBA992, the ways of making: 13 gets a `clc`, 14 and 15 get $BBA85F, the making of a thing of the level's list; probably a bug of the original, kept: the C calls $BBA85F as the original's code) decides: the object stays as a sleeper (removed, but the block gets type $260 and waits) or it is removed and the list's word in $7E6180 loses its pointer (low 13 bits).
Made in play (+08 = 0): no second test. From the list with bits 1F00 in +0A: only tested once the place is marked 8000.
IsAway $BBAB2D / RemoveIfAway $BBAB46: the object against the wider margins of its row, at once.
In C since 2026-12-24, 22:00 (c/engine_away.c): $BBAB29 (IsAway for other banks), $BBAB3B (away, and the home too; never seen running), $BBAB04 (the object is removed and its place points to no block any more, so the list makes it again; a member of a group stays, carry clear), $BBADC1 (the place gets the mark $2000; what reads it was not looked at).
The holder of a group (+5C = the group's number, from 1): $BBAC47 once a frame: while one member is still in its range, or would stay as a sleeper, nothing; otherwise every member is removed, its place points to no block, the holder's word in $1786 is cleared and the holder is freed; with bit 8 of $059B only a holder of type $134 asks, any other removes its group at once. $BBAC30 removes without asking (never seen running). The holder's word is written with a long address and X, so only a small number stays in the low memory: the C asks for a number of 1 to 32 (an ASSUME; the table of $1780 has 32 words). $BBABFC is type $260, the sleeper (never seen running): state 1 counts +5C down, state 0 frees the block when the second test no longer holds.

## Moving over the ground (c/engine_ground.c)
MoveWithGround $B9EEA0, for the object being run; the caller sets $AA (how high a step it walks up) and $AC (from which steepness, 0-7, a slope is a wall).
1. +29 = contact of the frame before (low byte of +28), +28 = its high nibble; +54/+56 = place before.
2. Step in x ($B9F1E0). The ground is asked (area world, $B7C766; y of the ground = $6300 - height, none = $7F00). Ground at or below the feet: go on. Above by more than the step, or too steep, and the block's side is closed (bit $80 of the kind against the direction, also one pixel higher): a wall: x is taken back, both x speeds are put aside in $AE/$B0 and cleared, contact 2 ($B9F181). Otherwise y goes up onto it. An object that was inside the ground (contact 4) is lifted up to 3 pixels.
3. Step in y ($B9F226). Upwards: a ceiling stops it below the block (speed 0, contact 1, kind | 8). Downwards: on reaching the ground y = ground, contact 1, and the y speed is set from the table $B9F126 by the slope (8 words), or 0 below the y in $050F; an object that stood on the ground follows it down a slope by 1 pixel (4 on a slope).
4. +18 = y of the ground, +1A = distance (0 on it, $8050 none), +1C = kind: bits $1E00 from the block at the place itself, the rest from the ground found.
Standing on another object (bit $10 of +29, the object in +4C): it is carried by +52 in x and kept 3 below +18.

## Hit boxes (c/engine_boxes.c)
A box is four words: left, top, right, bottom in pixels of the level; right = 0 means no box. A picture's box is in the ROM as left, top, width, height relative to the object (its address is at +3 of the picture's entry in $BC8000) and is mirrored with the object's flips; pictures with bit 15 take it from a list in RAM ($7F0003, offset in $7FFFFE). Fixed boxes: table $BCE14B, 8 bytes each.
| at | box |
|---|---|
| $1800, $1808, $1810 | active Kong: picture's box, second box, both together |
| $1818, $1820, $1828 | the other Kong, the same three |
| $1830, $1838 | the object being run (LoadOwnHitBox $BCE425, or a fixed one $BCE43C); a second one (never seen in use) |
| $1840 | search box: a copy of $1830 |
| $1848 | what a Kong carries or rides ($7A, $7C) |
| $D0, $D8 | wanted box and the found object's box of FindTouching |
ClearHitBoxes $BCE2F5 runs once a frame before the objects. The Kongs run first and write their boxes ($BCE376 active, $BCE3FC other, $BCE321/$BCE365 fixed second boxes). The pointer at $1864 is the test the types call: $BCE59E (active Kong, then what it carries), or $BCE58E once the other Kong has a box (that one first). A = mask against the Kong's +3A; carry set = touched, OtherObject = who, $1852 = which box: 1 second box, 2 own second box, 4 picture's box, $200/$400 the carried thing.
With LevelFlags & $0200 two objects of different priority do not touch unless one has $2000 in +3A.
FindTouching $BCE75E (A = mask): like FindObjectInBox, but with the pictures' boxes of the others, from the third block on (not the Kongs' two); $BCE779 goes on.
Probably a bug: with a second own box, the test against the carried thing compares two edges with the active Kong's box ($1802, $1806) instead of the carried one's ($BCE63E). Kept; never seen to run.

## Contact between objects (c/engine_contact.c)
- Strike $BEC1B1 (A = mask, Y = message): the first object found by FindTouching gets the message (bits added to +3C) and the sender in +3E; a puff (spawn $0C) appears in the middle of where the boxes meet ($BEC1E4, $BEC237 -> $1867/$1869) unless $1860 is not 0.
- TouchesObject $BEC25E (Y = other): picture's box against picture's box.
- StandOnBox $BEC04E / $BEC05C: the object being run is a platform. Its box, moved by the picture's shift in y less 3, is searched for objects of kind 4; each that came from above (or has contact bit $1000) gets the platform's top as ground (+18), is carried (+52, +4E/+50, +4C = platform) and gets contact bit $10 ($BEC0CF). Result: nobody / only riders with bit $1000 / one without it (NewObject).
- $B9F7CA (others call $B9E021; put_beside_kong() in c/engine_ground.c): the object in X stays where it is if the active Kong could have walked there, else it is put as near as the ground allows. An x walks from the Kong towards the place ($88/$8A) in steps of 8 ($D0, $D4) and counts each rise of the ground ($D2); a rise of 8 pixels or more ends the walk, and then it goes back in steps of 2 until the ground is no longer 8 or more above. The steps are in the comment of the C. X is the object again afterwards; the data bank is $B7 (the ground's routine leaves it, nobody puts the caller's back). $B9F136 (others call $B9E027): y of the ground below the object in X, also with the data bank left at $B7.
- $BEC122: fixed box against the Kongs with mask $80; the Kong that touches gets a routine to call ($BEC161, the object) in its data at +28..+2C.
- $BEC176: a Kong takes the object (mask $20): picture's box, carried thing, or second box while the Kong's flag $4000 is clear; then ForgetPlace.

## Contact with a Kong (c/engine_contact.c, $BEC2F9-$BEC872)
KongContact $BEC2FB (A, X, Y = answers for Kong 1, Kong 2, everything else; $BEC2FA: A, X; $BEC2F9: A for all). The object being run is tested against the Kongs through the test in $1864 with mask $20. Carry clear: not touched. Carry set, A: 0 the Kong was asked to be hurt (request $23), 1 the two bounce apart (request $13, $14 for the other Kong; speeds in $17CA-$17CE), 2 the Kong beat it (request $11, $12, or $10 for the other Kong), $8000 only asked (bit 15 of the answers).
- The answers hold two bits for each kind of attack: 0 hurt, 1 bounce, 2 beaten, 3 nothing. Bits 0-1 plain, 2-3 from above (lower edge less than $20 below the object's top) or from the side while both look the same way, 4-5 coming down, 6-7 face to face, 8-9 and 10-11 two more attacks. Which one counts: bits 3-5 of the Kong's byte +4B (0-4). How the answers are read: bits 0-2 of the same byte (0: by Kong; 1-3: the third argument; 4, 5, 7: its low four bits; 6: probably "taken").
- A Kong that flashes ($CA) beats what would hurt it. A Kong touched only with its second box and with flag $4000 passes message $80 on to the object (probably a thrown or rolling attack), and the next Kong is asked.
- Before anything $B8807B (A = 1, area kongs) is asked whether this Kong can be touched at all.
- Compared in play (levels 40, 58, 47, 48 seed 1; 34, 61, 27 seed 4, where the bird, the spider and Kong 2's roll are): readings 0-5 and the first part of 7, attacks 0-4, the message path, hurt, beaten, bounce. Never compared (ccov): reading 3 together with attack 2 ($BEC5C4), reading 6 and its answers "taken" and "special" ($BEC73A, $BEC75F; marked never run in the disassembly; probably no Kong has it: only animations $11E/$11F), the deep part of reading 7 and the beating of a holder ($1B63; type $220, levels 45, 64, 112, 113, 123, not seen happening), a touch with only the object's own second box ($1852 bit 1; $183C is never set by anything seen). They are read from the code only. In the "special" answer the Y the original leaves is not reproduced.

## Making the things of the level (c/engine_level.c, $BBA647)
- The level's list: bank $FE, address by level number in the table at $FE0000 (0 = no list). 8 bytes a thing: flags, x, y, kind (index into $FF0040, which gives the spawn script). $EA/$EC/$EE/$F0 hold the addresses of the four columns. Things are counted from 1: the "place" (OBJ_PLACE).
- Flags: bits 0-3 the test (also the way of making it and, later, the away test), bits 4-7 the row of margins ($BBA8BE), bits 8-12 a group (0 = none).
- $7E6180: a word for each place. Low 13 bits: the block that it is now (0 = not made); $8000: probably "gone for good"; a member of a group with $8000 is treated as a single thing.
- The level is cut into squares of 256 pixels. $15FA = squares in a row; $15FE: for each square an offset into $7E4180, where the places of that square are listed (words, 0 ends). Once a frame SpawnFromLevel takes the square one left of and one above the camera's (not below 0) and looks at each place of its list.
- Tests ($BBA93E): 0, 5 never (made by others); 1-4, 6 the place within its margins; 7 the same while $194F bit 0 is set; 9/10 while $053B bit 15 is clear/set; 11/12 while $053B bit 7 is clear/set; 8 never seen running.
- Making ($BBA992): 6 a free block without tiles; 4 the same with more fields cleared; 3 a block with two places for tiles in a row; the others a block with one place. The block gets x, y, order $EC, the flags (+0A), then the kind's script runs, then +08 = place and the place's word points to the block.
- Groups: the first member that comes near makes a holder (spawn $0E; type $134 instead while $059B bit 8 is set), noted in $1786 + (group - 1) * 2, and then every member of the group's list (address in the table that $1780 points to) that is not made yet, without their own tests.

## Animation (c/engine_anim.c, $B9A000-$B9A594)
- +40 the number, +46 the place in the script (bank $F9), +42 the time left in 1/256 frames, +44 the speed ($100), +48 a routine of bank $B9 called after every step (0 = none), +4A bit 15 kept, the rest from the table. Table $F90100: 4 bytes an animation: script, flags. While $F8 is not 0 only a quarter of the speed is taken off.
- SetAnimation $B9A0BA (A = number) takes the first entry at once; Animate $B9A101 once a frame; SetKongAnimation $B9A0AC notes the number where $72 points and adds $87 unless that is $1480; SetAnimationOfNew $B9A078; AnimateKeepState $B9A0E2 (+38 stays).
- A script entry: time byte, picture word (+24). A first byte from $80 is a command (table $B9A15A):
  $80 wait (a routine decides: it jumps to $B9A1B0 = go on, or $B9A1B7 = ask again next step); $81 routine, carry set = go to; $82 go to; $83/$84 call a routine (with a value), which may move the place ($B9A221); $85 set the routine in +48; $86/$88 call a routine, then as $87; $87/$89 another animation (bit 15: a Kong's); $8A/$8B 5 pictures on/back each time to a limit; $8C/$8D go to a part and back (the way back in a field); $8E sound ($B28012); $8F +58 and bits of +26; $90 an entry with a second picture for bit 15 of +4A; $91 a value into a field; $92 as $8A with two limits; $93 time and picture by chance ($808018); $94 pictures up or down by bits of a byte; $95-$98 entries that also place a held thing ($186D/$186F) or $188D/$188F; $99 remove the object; $9A from the start.
- In C: everything but the routines that scripts name from $B9A641 on. Those are called as the original's code, and only if they are one of the 155 that some script names with $81, $83, $84 or $86 (called_routines[] in c/engine_anim.c, an ASSUME: an invented place in a script names anything). After command $80 the rest of that step is the original's, because its routines do not return. During that rest +48 holds $A225 (a bare `rts`) if the object has an after-step routine, and the C calls the real one afterwards, unless the rest has set another (command $85) or cleared it. Before 22:00 the rest ran the after-step routine itself, and an invented +48 that cleared itself there passed the ASSUME, which was asked afterwards. Command $99 (remove) asks that the data bank is one where the blocks are (RemoveObject works through it); only animation $2A3 removes before its first picture.
- Compared in play: all commands but $8F's clearing branch and the "time not yet over" branches of $95, $96, $98 (never seen running in the original either).
- Known FAIL with invented values only (--fuzz 60, levels 58, 48): animate and animate_keep_state when the checker invents +48: an address that is no routine is then run as code (seen: $B9BE59, the middle of a routine; $CBD5; $F7xx), and the two sides differ in what such code finds. An ASSUME limits +48 to $A595-$DFFF; a finer test would need the list of all routines.

Coverage of c/engine_level.c (`tools/ccov.py`, levels 27 and 58, seed 4, --fuzz 60): 0 of 111 lines never compared. Conditions that went one way only: no free block or no place for tiles (5 places), the holder's type $134 ($059B bit 8), and in the tests 7, 8, 10, 11, 12 the combination "condition holds but the place is out of range" or its reverse.

- The after-step routines (+48): 99, the list in c/engine_anim.c (is_after_step_routine(), public in c/object.h). Found by reading every script from its start to the next one's start, also behind jumps and ends (build/scratch/engine/animsweep.py): parts of scripts are entered only by code that moves +46 (animation $3B's part at $3FEA names $B66F; seen in levels 112, 113, 123). Following the jumps alone gave 96. The same reading gives the routines of the other commands: $80: 22 (and a few that are probably misread data), $81: 34, $83: 112, $84: 7, $86: 5.
- Was a FAIL, invented values only (levels 58, 48, 123, --fuzz 60, the checker of 2026-12-24 evening): set_animation_of_new $B9A078, 84 differences of 9240 invented calls, some with "the C: wai without an NMI at $B9035D"; the states have about 25 invented bytes (NewObject, the stack page, $42). Cause found (kongs): the invented state has an animal (MountType $7E) and a carried Kong, or a MountType that is no animal; then the routines after a step $B9A833 and $B9A6F0 set an animation that calls them again, until the stack is gone (the return addresses reach $0074-$0081). Not reached in play: the reasons are at animation_ends() in c/kong_calls.h. The C asks it as an ASSUME in set_animation_step and animate_step (animal_animations_end()); with it set_animation_of_new: `1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 3 runs, 0 broken; 8735 comparisons`. Plays with animals (levels 149, 110, 130, replay sign42) do not break it.
- `tools/ccov.py show -w`, levels 58, 48, --fuzz 60: 11 of 263 lines never compared: command $8F's bits of +26 with +58 not 0, command $94 going up, command $96 with a held thing; 8 conditions went one way only. No level known for them.

- The entries for the Kongs and their animals, in C since 2026-12-24 evening (c/engine_anim.c): $B9A01E (jump table $B9A00F) animation A of the kind that the object being run is: A + table $B9B1BB[(type - $234) / 2]; $B9A035 the same for the animal that is ridden ($7C), set as a Kong's animation with the table 8 bytes lower ($B9B1B3, 15 words), the active Kong's wanted animation put back afterwards; $B9A067 a Kong's animation in the row of the animal in MountType $7E; $B9A089 a Kong's animation unless it is the wanted one already; $B9A091 the animation of the Kong that follows. Checked in invented calls only (levels 58, 48, 123: none of them is called there): 3 FORCED, 2 THIN, 0 differences.

### The routines that scripts name, by command (bank $B9)
Found by reading of all 790 scripts (build/scratch/engine/animsweep.py). In C are those below $B9A641 (c/engine_anim.c) except $B9A1B7 and $B9A625; the others ($B9A641-$B9BFFF) have no owner that works on them (2026-12-24, 21:30). What each command hands over and reads back (c/engine_anim.c, run_script() and call_routine()):

| command | bytes | the routine gets | and gives back |
|---|---|---|---|
| $80 address | 3 | A = its address, X = the object, Y = the place behind the command, data bank $B9, carry clear; on the stack: the caller's data bank, the script's bank $F9, the place | does not return: `jmp $B9A1B0` = go on behind the command; `jmp $B9A1B7` = the time left becomes 0 and the step ends, +46 is not moved, so the command is asked again at the next step |
| $81 address, target | 5 | A = its address, X = CurObject, Y = the place of the target word, data bank $B9, carry clear; on the stack the place and $F9 (it may change the place there) | `rts`; carry set = go to the target, clear = go on behind it |
| $83 address | 3 | as $81; +46 is already behind the command | `rts`; if it has moved +46 (a new animation) the step ends there |
| $84 address, word | 5 | as $83, but A = the word | as $83 |
| $85 address | 3 | nothing now: the address goes to +48, and the routine runs after every step with A = its address, X = the object, data bank $B9; on the stack the object and the caller's data bank | `rts` |
| $86 address, ... | 3 + | as $81 | `rts`; then the script goes on as command $87 (another animation) from the place on the stack |

- $80 (23): A1B7 A96D A97B A99A A9B3 A9BA A9C1 A9CB A9F5 AA6C AD9E B08A B3D2 B582 B662 B68B B85B B879 B8FF B94D B9C4 BA29 BA6A. Five more words stand in parts that are data read as a script: 068A 088A 2805 2D05 6C8D.
- $81 (34): A91E A928 A931 A93C A94F A962 A983 AA34 AB2F AC95 B000 B0BD B1E4 B30C B312 B31D B327 B335 B3B3 B4DF B8E8 B93F B963 B969 BA7A BA89 BC79 BC83 BD9B BDC0 BE18 BE25 BE2F BE45
- $83 (112): A5BC A5DE A5E0 A602 A607 A60B A683 A6F2 A8A7 A8B0 AA3F AA84 AAA4 AB12 AB62 ABC0 ABC8 ABCD ABD2 ABE6 ABF7 AC31 AD05 AD21 AD28 AD2F AD6C ADD2 ADFB AEAD AEC5 AF6E AF9C AFA4 AFB4 AFCD AFD8 AFDF AFE7 B015 B03C B063 B0C3 B1EF B1FE B22F B2D4 B340 B359 B372 B399 B3FD B413 B41B B423 B43A B45E B4EA B50D B533 B57B B837 B84C B88A B8F4 B90D B914 B921 B927 B92D B957 B98A B99A B9A2 B9D2 B9D9 BA37 BB02 BB0E BB14 BB19 BB1E BB23 BB3E BB4C BB4F BB54 BB60 BBAF BBC3 BBC6 BBC9 BC21 BDA8 BDB1 BDC8 BE03 BE0C BE11 BE54 BE6B BE7B BE8B BE93 BE9B BEC3 BED4 BEDC BEEA BEF3 BEFC BEFF
- $84 (7): A59B A5A0 A620 BC42 BCA0 BE85 BE88
- $85 (99): the list is after_step_routines[] in c/engine_anim.c.
- $86 (5): A5BC AB3F ABE6 ABF7 B3BE

## Movement programs (c/engine_programs.c, $B9E000-$B9EE4B)
- MoveByProgram $B9E02A: low byte of +5A = program (83 in the table $B9E042, 25 of them empty), high byte = the step the program is in; a program is entered with A = step * 2, X = program * 2, Y = the object. $B9E02E: the same with the pair in A.
- In C: the choice and programs 4 (fall and turn to the x speed), 5 (to and fro: step 0 notes home +5C and pace +62, step 1 turns at home - byte +61 and home + byte +60), 6 (up and down: +5E, +66, bytes +65 and +64), 7 (both), 8 (5's turn without pacing in x, then 6).
- c/engine_programs_a.c, the plain ones: 1-3 (go with both speeds, x only, y only), 12 (to and fro like 5 with other fields: home +62, pace +66, reach left byte +65, right byte +64; turns only past the left end), 13 and 53 (turn to both wanted speeds, go), 14 (the wanted speeds swing: every byte +19 frames, counted in +2D, the amount +1A that is added to the wanted x speed changes sign; +18, +2C, +1C for y; nothing moves), 15 (12's turning alone), 21 (falls), 29 (keeps x between $108 and the camera's largest x + $F8; at an end the speed is 0, and the wanted speed too with bit 1 of +28 when it wanted to go on), 58 (falls to the floor at +5E, then program 0), 59 (turns to the y speed, goes in y), 61 (falls $100 faster a frame, bounces on the floor at +6A and loses a quarter), 63 (goes, turns to the x speed). All leave by `rts`.
- Steps: programs 5-12, 15, 16, 22, 23, 27, 55, 56, 62 have a table of 2 steps, 67, 78, 82 of 3 (`program_steps` in c/engine_programs.c, an ASSUME); 17-20, 24-26, 69, 70 only ask whether the step is 0. 5-8, 12, 15, 16, 27, 55, 56, 62 read the step from +5B again, the others take A.
- A program answers with Y and the carry (MoveByProgram's callers read them): each case in C says what they are.
- c/engine_programs_b.c, the ones on the ground: 64 (falls, turns to its x speed, moves with the ground, stays in the level, is pushed by the slope), 65 (moves with the ground; more than 16 pixels under the water's surface $050F with a quarter of its speeds), 66 (64, and the wanted speed turns round at a wall), 67 (to and fro on the ground, 3 steps: home +5C, pace +62, reach bytes +61 left and +60 right; at a wall it turns and takes a new home so that the wall is the end of its reach; ground kind 6 moves it to step 2, never seen), 68 (turns, falls, moves), 74 and 75 (move first, then turn, fall (74), slope), 76 and 77 (move, and pace +62 and wanted speed turn round at a wall; 77 without falling), 78 (67 without falling), 79 (64 and the level's hook), 80 (floats: both speeds, moves, stays in the level), 81 (falls, moves, slope, hook), 82 (67 and the hook, never seen running). All leave by `rts`.
- The level's hook: `jml [$18B1]` with the carry clear when LevelFlags has bit 2; one of the four of c/world_load.c ($BB9A86 none, $BB9F1F, $BB9F88, $BB9FAF). Its carry and its Y are the answer of programs 79, 81, 82; world's run_level_hook() gives only the carry (the hooks leave $9F6C or 2 in Y), so the hook is still called as original(pointer).
- PlainSlopePush $B9F65E (slope_push() in c/engine_programs_b.c): for an object on the ground (bits 0 and 4 of +28 = 1) +36 = the push of the slope and the x speed is kept between two limits: 8 entries of 3 words (push, least, most) for the slopes 0-7 of +1C in the table $B9F6DA ($B9F70A with LevelFlags $0200); bit 15 of +1C = the other way. Level $24 has a current instead: +36 = $0507 for what stands at y $1A0 or below. SlopePush $B9F62E (slope_push_of_level()) chooses the table by the level first: $B9F76A in slippery levels (LevelFlags $0020/$0040); with bit 7 of LevelFlags2 only what is on the ground (+1A = 0) is pushed, by $B9F79A, or $B9F73A when the level entered is $42.
- MoveWithGround's Y and carry are named now (c/engine_ground.c: left_y, carry): the ground programs hand them on as their answer. Y is the ground's y on most ways; in two places (a ceiling, the step that ended inside the ground) it is what the ground's routine $B7C766 leaves: ask_ground() of area world gives it.
- c/engine_programs_c.c, throws, arcs, chases: 10 (round a circle: centre +5C/+5E, radius the high byte of +62, angle the byte +61 of the word +60 that grows by the x speed; leaves the data bank at $B9), 16 (up and down, +5C home, bytes +5F up and +5E down, pace +60; carry = turned), 17 (goes; at y +5C or below the y speed turns round, carry), 18 (goes in x to +5E; there: carry, x = +5E), 19 (a throw at the object +6C, which may move meanwhile), 20 (a throw to +62/+64 in byte +6A frames with gravity +66: $B9E711 works out the speeds with the hardware divider, x speed = distance * 256 / frames, y speed = the same - gravity * frames / 2; +6A counts down, at 0 the object is put on the place, carry), 24 (the same with the gravity upwards, goes on as program 20), 25 (along an arc at the height +5E until the angle +60 reaches +64, carry), 26 (20 without putting it on the place), 54 (the wanted speeds point at the active Kong: 8 times the distance, at most 8 times the kind's first number), 60 (falls by the numbers at AnimKong +8/+A to the floor +60, then program 0 and the next state), 62 (program 6 with a rest of 8 frames, +68, at each end), 69 (a throw that moves with the ground), 70 (walks to x +62, carry), 71 and 72 (walk towards the active Kong; pace +5E and rate +5C, or +66 and +64), 73 (wanted speed approached with rate 1, falls, moves with the ground).
- Programs 16-20, 24-26, 69 and 70 pull the return address of MoveBy's `jsr` and leave with `rtl` to MoveByProgram's caller, the carry as the answer. All they skip is MoveBy's `ldx CurObject`, and X is the object then anyway, so in C they are cases like the others.
- The sine table $B9F278 (256 words, a full turn; $B9F260 sine, $B9F26A cosine) and $B9E520 (times the radius in the high byte of $3E, by the hardware multiplier; the sign is turned over, probably the table is of minus sines).
- Never compared, not even with invented values (ccov, six levels, --fuzz 60): step 1 of program 16, step 1 and the rest of program 62, all of program 70 (14 of 180 lines). They are read, not checked. Searched for a real call with a private build that prints each program and step once (build/scratch/engine/progscan.sh, NATIVE=1, 3400 frames): levels 0-17 seed 1, levels 41, 42, 61, 74 seeds 1 and 3, the replays boss29-boss36, beetle29, attract: none of 16, 62, 70. The scan over all levels was stopped (the machine was overloaded: 40 s a level), so levels 18-160 and the other replays are not searched. Program 70 is asked for by $B6F849 (enemies' Step14JumperJumps, type $3C4, made at $B69945, in no level's list); 16 and 62 never ran in the coverage log.
- Programs that the searched plays ran (program/step): bosses: 1, 2, 3, 4, 6, 7, 13, 18, 20, 25, 26, 64, 68; attract: 0, 4, 9, 12, 79; level 59: 0, 1, 7, 9, 18, 26, 69.
- c/engine_programs_d.c, the last: 9 (along a path, below), 11 (a pendulum: the angle +60 swings between 0 and one byte of +64, the place on the circle as program 10), 22 and 23 (step 0 notes two heights, 16 times the signed bytes +5D and +5C from where it is; then it goes to one of them, 22 by the byte +68, 23 by whether the active Kong is above; it stops outside the stretch between the height and where it was, +60), 27 (program 7 with the reach in y 4 times the byte), 55 and 56 (to and fro in x or y over +60 pixels from home while +68 is not 0, else back home; turns with two sounds $763, $565 when +68 changes; waits at an end with the sound $764, noted in +42), 57 (see the bug below). All 83 programs are C now; the original's choosing is not entered any more.
- Program 9, the path: a list in the bank of the pointer $6A-$6C; +5C the place in it, +6A its end. 4 bytes an entry: a point (x, y; 0 = keep this one), or from $FFF5 a command with a word: $FFF5 sound (not for the Kong that follows), $FFF6 +1C, $FFF7 priority bits of +1E, $FFF8 speed += word, $FFF9 state, $FFFA field's offset and value (6 bytes), $FFFB swing: +66 and +58 (6 bytes), $FFFC rates +64, $FFFD go to, $FFFE speed +5E, $FFFF end of the program. +5E is the speed along the way (bit 15: points are steps); the wanted speed on the longer axis is the speed, on the other speed * lesser / greater distance (hardware, $B9E406), and +60 or +62 of the shorter axis is cleared: the point counts as reached when the longer axis is at it or past it. The speeds turn to the wanted ones with the two rates of +64 (25 at first). At the list's end: bit 15 of +38, program 0.
- The object's pointer $6A-$6C (numbers of the kind) is in bank $FF, or for the Kongs with program 9 in memory ($7E203C seen, level 48): program 9 reads its path through it. Program 9's rates of turning are the bytes +64/+65 (step 0 sets both to 25).
- Program 57 ($B9EB15, never seen running), probably a bug of the original, kept in C: it calls AddXSpeed with Y = 2 left by ApplyGravity (program 21 has a `txy` there), so it adds the word at $2C to $13-$15 and runs program 6's steps on the direct page ($18, $36, $5D, $60, $66-$69).
- Which level's things have which program in their spawn script (build/scratch/engine/progs.py; program: types, levels): 1: $384 (54, 109), $41C (49, 151, 47), $454 (66, 133); 3: level 45; 4: levels 40, 47, 66, 75, 38; 5: $27C (41), $2FC (62, 66, 72, 40, 47); 6: $030 (48), $27C (42, 59, 41, 40), $2FC; 7: $2FC, $300, $428, $430, $434, $484, $490; 8: $300 (63, 55, 149, 53); 10: $2FC (67, 41, 62, 72, 68); 11: $2FC (38, 66); 12: $37C (38, 105, 22); 13: $358 (61, 127), $448 (60, 71, 75, 117), $454 (68, 69, 131); 55, 56: $27C (59); 59: $29C (37, 40, 47, 38, 45); 64: $2D0, $2D8 (58), $3E0 (70, 72, 39, 65), $420 (69, 137); 66: $2F8 (42, 46, 40, 48, 50), $3C8 (37); 67: $2F8, $3C8, $3F8, $414, $418, $428; 68: $3D0 (71); 75: $2C0 (51, 52), $2D4 (52, 145, 20); 76: $3F8, $414, $418, $428; 77: $454 (69, 68); 78: $428 (122, 20, 52); 79: $2C0, $2CC, $2D4; 82: $3F8 (58), $418 (57).
- No level's thing asks for these by its script: 2, 9, 14-27, 29, 53, 54, 57, 58, 60-63, 65, 69-74, 80, 81 (28 and 30-52 are empty). Of them the coverage log saw running (so code sets them or calls them): 2, 9, 14, 18, 20, 21, 24, 25, 26, 29, 58, 61, 65, 69, 70, 78-81 probably; never seen running at all: 10 partly, 11, 15, 16, 17, 19, 22, 23, 27, 53-57, 59, 60, 62, 63, 71, 73, 82.
- The FAIL of program 69 while it was the original's (level 47, invented x $01FF, "the C: brk executed at $B7A006") is gone since it is C; its cause was not found.
- Invented values (--fuzz 60) and the programs that are still the original's: an invented GroundRoutine/MapGroundRoutine ($1963/$1965) or a CurObject that is no block makes the ground's code run bytes that are no code; they read the stack, which is deeper on the C's side. Both are an ASSUME now (the pointers only for programs 64-82, which move with the ground; before a level is loaded they are 0 and program 18 runs). The second was seen only with an invented CurObject; that the stack is the cause there is probably so, not shown.
- Not found at the default fuzz: a planted `0x0108` -> `0x0109` in program 29 (levels 58, 40); found with --fuzz 60 (level 60, 58).

## Open
- Hit boxes never seen running: $BCE343, $BCE82F, $BCE847 (jump table $BCE2D1, $BCE2DA, $BCE2E3) are in C and compared in invented calls only. $BCE453 and $BCE464 (two more box routines) have no known entry at all and are not in C.
- Strike is called in level 48 (type $0D0) and 68 (type $160), not in 40, 58, 72, 149.
- StandOnBox: the planted fault in carry_rider ("+3" to "+4") passed the old checker; with sums noted as limits (lead, 2026-12-24) it fails: levels 47, 40, --fuzz 60, 18 differences.
- Spawn $BB8F61: with --fuzz 60 (levels 40, 58, 72, 149) 114 differences of 8549 invented calls, none in real calls. The states have many invented values at once (CurObject no object, NewObject, the stack page, palettes); the differences include CurObject itself. Probably the animation that the script starts (original, $B9A003) calls routines that are C of other areas in one run and original in the other. Not understood. Not reproduced since: NATIVE_SEED 1058, 2058, 3058, 4058 with 1500 samples and two later whole-area runs have no FAIL. In the stored case both sides wrote over the direct page, differently (the original $6E/$70, the C NewObject): an invented block address near page 0, probably.
- MoveWithGround: thresholds on computed differences are not reached by invented values. Two planted faults passed ccheck (levels 40, 58): "up to 3 pixels" changed to 16, and the 4 pixels down a slope changed to 3. A third (index of the landing speeds) failed with 1 difference of 3617 comparisons. So these branches are read, not compared.
- MoveWithGround: the lead's planted fault `UndersideY - OBJ_Y_BEFORE < 0x10` -> `< 0x11` passes ccheck even with --fuzz 200: the case of an underside at or just below the old y is not compared at its limit. No level known that gets there.
- run_deferred_calls: was a FAIL with invented values (level 41; replay throw32: the trail's words got $BA8E in the original, the return address that the loop pushes). Cause: an invented entry of the list is no routine, and such code reads the stack, where the C's call has another return address. Since 22:45 an entry must be one of the 21 routines that the listing hands to DeferCall (is_deferred_routine() in c/engine.c; all 21 calls have a constant just before, build/scratch/engine/deferred.py). The called routine also gets the carry set and the flags of `ldx` now (a routine added without `clc`: a sprite one pixel off, invented values only).
- `tools/ccov.py show build/engine engine -w` (six levels): 29 of 793 lines never compared, 21 of 172 conditions never went every way: no free block / no free place (engine.c:121, 136; engine_spawn.c:362-404), the list's end in insert_in_order (207, 216), a second place in remove_object (262), forget_place's fifth held object (313), wall_ahead and the underside in move_with_ground (88, 117, 119, 128, 130), $1958 negative in palette_source (86), one script command of 17, script_is_rom, script_of_kind. No level found for them yet.
- WasStruck: the case $1862 not 0 (no ForgetPlace) was never compared. $1862 is raised by types $3B4, $3E0, $428, $454 before their contact with a Kong and cleared by LoadOwnHitBox, so WasStruck sees it only when a struck object runs after one of them. A planted fault (always ForgetPlace) passed ccheck on levels 40, 58, 41, 72, 104, 149, on 70, 72, 51, 68, 55, 63 with --fuzz 30 and on 40, 58 with --fuzz 100.
- In general: tools/ccov.py counts lines, not both ways of a condition; other conditions may have a way that no comparison took.
- The meaning of +26's special values, +20 against +22, +2C, +32, +58, bit 15 of +38: probably as written in c/object.h.
- Animation commands and movement programs one by one; the numbers of a kind beyond word 4.
- What each type is.
- The write callback of Mesen2 on a range of memory never fired in our script (build/scratch/engine/objdump.lua, WR=1), so "who writes which field" was not measured.

- RunObjects, the differences with invented values, and what each was (2026-12-24, 21:30 to 22:45; real calls were equal throughout):
  1. "original() does not return", "brk executed", "leaves to $808006": an invented routine word (+2) or bank (+4, +5). Now an ASSUME: a routine the game gives (is_object_routine()), and +4 = +5.
  2. Memory, CGRAM and registers with "leaves to $808003/$000000": an invented OamPos of $01F2; the file menu's objects write sprites through it, onto the stack. ASSUME: OamPos is not in the stack's page.
  3. One byte of scratch or of a sprite: the overflow flag at an object's entry (from the loop's `adc #$6E`; the C left the caller's). Read only by bytes that are no routine (`bvs`). The C clears it now.
  4. $26 and the trail: A and Y = $1480 and the carry after the loop's last comparison; the Kongs' routine that follows read Y in an invented state. The C sets them now.
  5. One hardware write of 8960: an invented hook of the level ($18B1 = $BBA0xx) run by a Kong. ASSUME: one of the four hooks, or none yet.
  6. Left (30 of 301136 invented calls: 29 in level 40, 1 in the replay levelw_tomap; before these repairs 242 of 58516 in levels 58, 149): `K:0000/0080` and nothing else. With K compared that way in a private copy of the checker (build/scratch/engine/native_try.c, NATIVE_KFIX) level 40 has 0 differences instead of 29. An invented state of a block (the file menu's types, whose routine jumps through a table by +38) goes on in bank $00, the mirror of $80, and neither side comes back: the original's side is stopped at $008003, the C's at $8083C3. The game cannot get there (probably: no state is beyond its type's table). The checker's part is the lead's (pc/src/native.c): proposed, when both sides left the routine, to compare K with bit 7 set on both sides.
- The Kong and animal entries $B9A01E, $B9A035, $B9A089, $B9A091 and the small script routines $B9A59B-$B9A620 have no real call yet (levels 58, 48, 123, 149, 43, 110). kongs named levels with animals: 149 (bird), 130 (fish), 110 (spider), replay sign42, levels 31, 103 (elephant); and with kongs' C in place its callers do not run, so only the original's callers count.
- The replay boss33 runs a block of type $464 with the routine $BBD577 (address - 1), which is no type's: $BBD4A0 writes it into +2 with the bank word $BBBB. Two more places write a constant into +2: $BED2CF ($DC06) and $BEE74F ($E820, bank word copied from the object that makes it). run_object()'s ASSUME allows the types' routines and these three (is_object_routine() in c/engine_run.c). Writes of +2 from a table were not searched for; playcheck reports the ASSUME if a play has one.
- Level 149: the frame counter moves during one object's routine in a real call; which type, and why (a wait inside it, probably), not looked up.
- ccov and a spoil test were not repeated for engine_anim.c's new routines, engine_run.c and engine_programs_d.c beyond the one spoil of program 9 (found, 30 differences).

## Checked by
2026-12-24, after the lead's new input and level jump. `tools/ccheck.py engine --exe build/engine/dkc3_headless --jobs 2 --levels 40,58,41,72,104,149 --seeds 1`: `engine: 40 PASS, 3 FORCED, 1 WEAK, 1 FAIL, 1 NODATA of 46 routines; 6 runs, 0 broken; 141032 comparisons; 1233 of 1250 instructions run`.
The FAIL was leave_if_away (a 16-bit wrap of the place's index with an invented place of $FFFF); after the fix `tools/ccheck.py engine_away` with the same levels: `engine_away: 3 PASS, 0 FORCED, 0 WEAK, 0 FAIL, 0 NODATA of 3 routines; 6 runs, 0 broken; 16367 comparisons; 108 of 108 instructions run`. The whole area was not run again after that fix.
FORCED: free_sprite_slots, give_palette_back (in this run only called from C), remove_other_object. WEAK: sixteenth (a pure function). NODATA: unfreeze $BBB9E4 (never called; forced calls change nothing).
`tools/results.py engine`: 0 of 46. `NATIVE_POISON=1 tools/playcheck.py --only engine --levels 40,149 --frames 2500`: `3 of 3 plays identical, 1400 fingerprints, 73153 calls of C`.
Each of the five files was spoiled once and ccheck failed. `tools/ccov.py` was run for the first three files only (levels 40, 149): 22 of 281 lines never compared: the body of run_deferred_calls, find_free_object without a free block, take_sprite_slot without a free place, the second and third place in remove_object, a hit in find_next_object_in_box, rate 18, and wrappers that only C calls. Not measured for engine_spawn.c and engine_away.c.
The lead planted six faults (levels 44, 63, 20, 125, seed 3): five found, one not (see Open).
Later the same day (the checker now aims at limits and at sums; --fuzz 60):
- engine_boxes, levels 40, 58, 149: `15 PASS, 2 FORCED, 0 WEAK, 0 FAIL, 1 NODATA of 18 routines; 3 runs, 0 broken; 184089 comparisons; 661 of 661 instructions run`.
- engine_contact (16 routines), levels 47, 40, 58: `12 PASS, 4 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 16 routines; 3 runs, 0 broken; 138033 comparisons; 403 of 411 instructions run`; levels 48, 68, 43: `6 PASS, 5 FORCED, 4 THIN, 0 WEAK, 0 FAIL, 1 NODATA`. ccov: 37 of 300 lines never compared (listed under "Contact with a Kong").
- engine_level, levels 58, 48: `1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 2 runs, 0 broken; 17183 comparisons; 54 of 54 instructions run`.
- engine_anim, level 58, default fuzz: `5 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 5 routines; 1 runs, 0 broken; 5766 comparisons; 1243 of 1615 instructions run`; with --fuzz 60, levels 58, 48: `3 PASS ... 2 FAIL` (animate, animate_keep_state; see "Animation").
- whole area, levels 58, 48 (before the level and animation files): `50 PASS, 18 FORCED, 6 THIN, 0 WEAK, 0 FAIL, 5 NODATA of 79 routines; 2 runs, 0 broken; 349006 comparisons; 2535 of 2592 instructions run`.
- `tools/results.py engine`: 0 of 88. `NATIVE_POISON=1 tools/playcheck.py --only engine --levels 40,48`: `3 of 3 plays identical, 1400 fingerprints, 189750 calls of C`.
- Planted faults that were found: boxes (2), contact (carry_rider's +4C; KongContact's bounce speed and mask), level (list base), animation (Kong 2's offset, entry length).
After the stricter checker of 20:13 (what the original writes without reading is junk before the C runs), all with --fuzz 60:
- engine_anim (28 routines now), levels 58, 48, 123, 149, 43, 110: `8 PASS, 18 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 28 routines; 6 runs, 0 broken; 176934 comparisons; 3325 of 3325 instructions run`. Repaired for it: the after-step ASSUME of command $80 is asked after the handed-over rest (a command $85 there sets +48); the routine of command $80 must be one of 23; the carry of command $99; the animals' condition above. Real calls: $B9A067 (33). THIN: $B9A01E, $B9A620. FORCED: $B9A035, $B9A089, $B9A091 and the small routines of $B9A59B-$B9A620 (no real call in these levels).
- engine_contact, levels 58, 48, 47, 43, 112, 123: `12 PASS, 4 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 16 routines; 6 runs, 0 broken; 144345 comparisons; 403 of 411 instructions run`, after kong_contact's Y for the "special" answer was written (the puff's block, or the active Kong; without a puff not reproduced).
- engine_spawn, levels 58, 48, 149: `12 PASS, 2 FORCED, 1 THIN, 1 WEAK, 0 FAIL, 0 NODATA of 16 routines; 3 runs, 0 broken; 47544 comparisons; 4021 of 4025 instructions run` (command $FA is the C set_animation_of_new now).
- engine_boxes, engine_ground, engine_level (levels 58, 48, 47, 43, 112, 123), engine_away, engine_move (58, 48, 47, 149), engine_programs, engine_programs_b (58, 48, 123, 149, 47, 43): no FAIL in the runs that held them; their own summary lines were printed together with files that failed then, so they are not quoted.
- engine_run, levels 58, 149: `FAIL engine_run $BBB8A5 run_objects: 4291 calls, 1478 compared, 68571 changed something, 97012 with invented values (26588 impossible), 3331 differences, 0 forced | 110 of 110 instructions`. All real calls are equal. The differences are invented states in which a routine does not end with `jml [$04F5]` ("A routine that does not come back"); open until the checker stops both sides at the same place.
- engine.c's routines: with real calls only (--fuzz 0 --force 0, six levels) no difference; not run with invented values after 20:13.
- playcheck with NATIVE_POISON: levels 104, 111, 118, 123, 58, 149, 110, 130: `9 of 9 plays identical, 4100 fingerprints, 449316 calls of C, 0 places where the game itself breaks an ASSUME`; replays boss33, boss29, levelw_exit1 and level 58 with the last loop: `5 of 5 plays identical, 4979 fingerprints, 569034 calls of C, 0 places`; before that levelw_died, levelw_room, exitpause, sign42 with the same C except the loop's ASSUME: identical.
After 21:30 (c/engine_anim.c and c/engine_run.c taken over from a session that was cut off; then the whole area again, every file by itself with --fuzz 60; real calls are in every "compared"):
- engine_anim, levels 35, 58, 48, 123, 149, 43, 110, replays throw32, boss33: `engine_anim: 16 PASS, 12 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 29 routines; 9 runs, 0 broken; 404031 comparisons; 3353 of 3353 instructions run`. THIN: $B9A01E. FORCED: $B9A035 and the small script routines $B9A5A9-$B9A60E: no real call in these plays. Repaired for it: see "Animation" (command $80, the 155 called routines, command $99); the level's sound ($B9A59B, $B9A5A0) takes a number below 89 (the table $BFF09D; an invented one reads hardware); $B9A625 gives X and Z.
- engine.c's 23 routines (by name), levels 58, 48, 149, 40, replays sign42, throw32, boss33: `20 PASS, 2 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 23 routines; 7 runs, 0 broken; 291762 comparisons; 431 of 439 instructions run`. FORCED: $BB975F, $BB9776 (the Kongs' palettes renewed one by one; only $BB9772, both, is called, 2 real calls). THIN: $BBB880. Repaired: free_sprite_slot reads the place once (an invented block lay on the table); the deferred calls (see Open).
- engine_away, levels 58, 48, 47, 149, replay sign42: `5 PASS, 3 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 10 routines; 5 runs, 0 broken; 83633 comparisons; 320 of 320 instructions run`. FORCED: $BBAB04, $BBADC1, $BBABFC; THIN: $BBAB3B, $BBAC30: no real call in these plays (the last three never ran in the coverage log at all).
- engine_boxes, levels 40, 58, 149: `16 PASS, 4 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 22 routines; 3 runs, 0 broken; 201438 comparisons; 811 of 812 instructions run`. FORCED: $BCE3FC (real calls in replays, not in these levels), $BCE5AE, $BCE82F, $BCE847; THIN: $BCE343, $BCE3B7.
- engine_contact, levels 58, 48, 47, 43, 112, 123, replay sign42: `13 PASS, 5 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 19 routines; 7 runs, 0 broken; 182215 comparisons; 420 of 428 instructions run`. FORCED: $BEC0CB, $BEC1B1, $BEC1E0, $BEC1E4, $BEC25E (Strike and the puff run in levels 48 and 68 by types $0D0, $160, not met in these plays). NODATA: $BEC2DD (never ran; a question without a write). Repaired: the Y that the puff leaves is reproduced in every case now (the box copied last, or what the spawning leaves; 141 differences in level 112 before); find_next_object_in_box asks for OtherObject in the low memory.
- engine_ground, levels 58, 48, 47, replays sign42, beetle29: `3 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 3 routines; 5 runs, 0 broken; 61175 comparisons; 433 of 433 instructions run` (put_beside_kong: 52 real calls in the replay sign42).
- engine_level, levels 58, 48: `1 PASS, ... 0 FAIL ... of 1 routines; 2 runs, 0 broken; 17657 comparisons`. engine_move, levels 58, 48, 47, 149: `8 PASS, ... 0 FAIL ... of 8 routines; 4 runs, 0 broken; 220223 comparisons; 120 of 120 instructions run`.
- engine_programs, levels 58, 48, 123, 149, 47, 43: `2 PASS, ... of 2 routines; 6 runs, 0 broken; 103706 comparisons`; engine_programs_b: `2 PASS, ... of 2 routines; 6 runs, 0 broken; 72678 comparisons; 146 of 146 instructions run`. engine_programs_a, _c, _d have no NATIVE of their own: their programs are compared inside move_by_program.
- engine_spawn, levels 58, 48, 149, replay boss33: `13 PASS, 4 FORCED, 1 THIN, 1 WEAK, 0 FAIL, 0 NODATA of 19 routines; 4 runs, 0 broken; 116657 comparisons; 4503 of 4508 instructions run`. FORCED: $BB8F2C, $BB8F59, $BB8FDD, $BB9144; THIN: $BB9474; WEAK: $BB9441 (a pure function). Repaired: take_sprite_slots asks for a block above the direct page.
- engine_run, levels 58, 149, 48, 40, replays boss33, sign42, throw32, attract, levelw_tomap: `engine_run: 1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 1 FAIL, 0 NODATA of 2 routines; 9 runs, 0 broken; 213696 comparisons; 130 of 130 instructions run`; the FAIL: `run_objects: 53641 calls, 8177 compared, 212170 changed something, 301136 with invented values (97113 impossible), 30 differences, 0 forced`, all of them `K:0000/0080` (Open, RunObjects 6). c/engine_run.c is therefore NOT published: build/good has the loop of 21:06.
- `tools/results.py engine`: `0 of 140 routines`; `--pushed`: notes only.
- `NATIVE_POISON=1 tools/playcheck.py --only engine`, levels 58, 149, 110, 130, 35, 123, 48, 43, 40, 32, 47, 112 and 26 replays (boss29-boss36, beetle29, sign42, sign73, throw32, trail28, attract, exitpause, levelw_*, itema, itemva), with the tree's C: `39 of 39 plays identical, 25903 fingerprints, 3927898 calls of C, 0 places where the game itself breaks an ASSUME`. The published set (the old loop, without $BBB9B0), levels 58, 149, replays boss33, sign42, throw32: `6 of 6 plays identical, 5689 fingerprints, 618094 calls of C, 0 places`.
- Planted faults: engine_run.c ($63 -> $64 in count_palette_time): level 58, `1794 differences`; engine_anim.c (the after-step routine not called after command $80): levels 58, 123, animate `215 differences`, animate_keep_state `7`.
- `tools/ccov.py show build/engine engine -l -w` after engine_anim and engine_run on levels 58, 123, 48, 149 and the replay boss33: engine_anim.c 7 of 352 lines never run (command $8F's bits of +26, three wrappers that only C calls, the end of is_called_routine); engine_run.c 0 of 80; conditions one way only: the routines $BEDC06/$BEE820 in is_object_routine, the data banks below $40 and $7E.
- Published: c/engine_anim.c at 22:21; every file of the area except c/engine_run.c at 23:05.
- After the lead's repair of the checker (K with bit 7 set once both sides have left): engine_run, levels 58, 149, 48, 40, replays boss33, sign42, throw32, attract, levelw_tomap, --fuzz 60: `engine_run: 2 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 2 routines; 9 runs, 0 broken; 213696 comparisons; 130 of 130 instructions run`. c/engine_run.c published at 23:17. Its ASSUME on an object's routine was played in the 39 plays above only; a routine written into +2 from a table would show as "ASSUME BROKEN in play".
- Found by menu (replay m_save, file_menu $80974E, "hardware write 4 of 6/4"): when the tile queue is full, the spawn script takes the last entry out again by clearing $1568 + UploadQueueUsed - 8 through the data bank $BB; with an invented UploadQueueUsed of $12xx that is $BB2760, no memory, and the C wrote memory. The game keeps UploadQueueUsed at $70 or less (probably: world's queue stops there), so the C asks that the word lies below $2000 (c/engine_spawn.c). After it file_menu: `fails 0`; engine_spawn again `13 PASS, 4 FORCED, 1 THIN, 1 WEAK, 0 FAIL`. The group's number is asked to be 1 to 32 now (the table of $1780 has 32 words); engine_away again `5 PASS, 3 FORCED, 2 THIN, 0 WEAK, 0 FAIL`. Plays: `7 of 7 plays identical, 3179 fingerprints, 373898 calls of C, 0 places` (levels 58, 48, 47, 149, replays sign42, m_save). Both published at 23:21.
- 2026-12-25, a fault in real play, found by sound (replay end_cast, the ending with the cast; `tools/culprit.py all --replay end_cast`: animate; first difference at logic frame 5210). An object of type $318 (block $08E6) is animated though it never got an animation: +40, +46, +42 are 0. The original takes the first byte of an entry as the high byte of the word one byte before the place; at place 0 that word begins at $F9FFFF, so the byte comes from $FA0000 (a time of $72). The picture is the word at $F90001 ($0100, no picture's number), +46 becomes 3, and from then on the table at $F90003 is read as a script. The C had an ASSUME "place >= 1" there and read the byte from $F90000. Now first8() in c/engine_anim.c does what the original does, and the ASSUME is gone. Probably a bug of the original; kept. The picture $0100 is drawn: that is what breaks world's ASSUMEs at world_draw.c:59 and :67 in the same frame 5235 (real play, not a consequence of the C: they stay broken with the repaired C).
- With it and everybody's published C: `NATIVE_POISON=1 tools/playcheck.py --levels 58,149 --replays end_cast,end_turns,end_again,boss33,m_save,sign42`: `9 of 9 plays identical, 13864 fingerprints, 1517342 calls of C, 2 places where the game itself breaks an ASSUME` (the two of world_draw.c). engine_anim, levels 35, 58, 48, 123, 149, 43, 110, replays throw32, boss33, end_cast, attract, m_save, levelw_tomap, --fuzz 60: `engine_anim: 18 PASS, 10 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 29 routines; 13 runs, 0 broken; 627342 comparisons; 3353 of 3353 instructions run`. In between animate_keep_state had 4 differences in end_cast with invented values: an invented ground pointer ($1964/$1965 -> $B7FDAC, no routine) used by the script routine $B9ADFB, which puts a thing beside the Kong; animate and set_animation ask now that the two pointers are the loading's or both 0. Published at 01:07.
- 2026-12-25, put_beside_kong ($B9F7CA) with the object 0, real play (replay an_kong37, a Kong's animations $32 and $B9 in level 37, logic frame 5105): the animations' routines that end a team throw (c/anims_carry.c) put "the carried thing" ($186B) beside the Kong also when nothing is carried. The original then works on the direct page: x and y of the "thing" are the words at $12 and $16, and they are written. The C does the same; its ASSUME named blocks only and names 0 now, too. `tools/ccheck.py put_beside_kong --replays an_kong37 --fuzz 60`: `PASS ... 4 calls, 4 compared, 823 changed something, 1353 with invented values (534 impossible), 0 differences`. engine_ground, levels 58, 48, 47, replays sign42, beetle29, an_kong37: `3 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 3 routines; 6 runs, 0 broken; 77289 comparisons; 433 of 433 instructions run`. The replay's stop in world's drawing ("brk executed at $80F105") is not engine's: with `--only engine` the play is `1 of 1 plays identical, 1336 fingerprints, 250456 calls of C, 0 places`.
- The carried object $186B with an invented address in the stack page (items, replay itemvc): it cannot be asked when an animation begins. Tried: an ASSUME at the head of animate and set_animation was "wrong" in a real call of an_kong37, because the Kong's animation $3C sets $186B before anything reads it and the checker fills such a word with junk before the C runs. So it is asked where the value is used: command $96 here (held_is_sane()), and anims' routines ask it already (c/anims_carry.c:10 carried(), :159, :170; c/anims_walk.c:61). A routine of another area that animates and is checked without anims' C in place needs its own ASSUME, as items has (c/items_collect.c:290).
- engine_anim, levels 35, 58, 48, 123, 149, 110, replays throw32, boss33, end_cast, attract, itemvc, an_kong37, sign42, --fuzz 60: `engine_anim: 21 PASS, 7 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 29 routines; 13 runs, 0 broken; 674790 comparisons; 3353 of 3353 instructions run`. Plays with everybody's published C, levels 58, 149, 37, replays end_cast, itemvc, sign42, throw32: `8 of 8 plays identical, 6509 fingerprints, 1168087 calls of C, 0 places where the game itself breaks an ASSUME`. Published at 02:53.
- 2026-12-25, found by scene with invented values: (1) spawn_from_level had no ASSUME for the grid; with an invented $15FB the square is none of the 192 words at $15FE. Now: $15FA below $100 and the square below 192, where the word is read. (2) The table of the groups' lists ($1780) with an invented address: an ASSUME (group_table_exists() in c/engine.h: $4180 to $6140), not C for what the original reads then, because only the loading writes $1780 ($BBA5A9) and always into the lists' area $7E4180-$7E617F; asked in look_at_place and in the holder's routines. (3) Shared in headers now: object_routine_exists() (c/engine.h; was is_object_routine() in c/engine_run.c, renamed because c/scene.h has a static copy of that name), held_is_sane() (c/engine_anim.h), spawn_leaving() (c/engine_spawn.h: spawn() that also gives what the original leaves in X and Y).
- After it, --fuzz 60: engine_level, levels 58, 48, 71, 47, 27, replay levelw_tomap: `1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 1 routines; 6 runs, 0 broken; 49935 comparisons; 54 of 54 instructions run`; engine_away `5 PASS, 3 FORCED, 2 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 10`; engine_run `2 PASS ... 0 FAIL ... of 2`; engine_spawn `13 PASS, 4 FORCED, 1 THIN, 0 WEAK, 0 FAIL, 1 NODATA of 19`. Plays with everybody's published C, levels 58, 71, 47, 149, replays tov, too, toa, end_cast, itemvc: `10 of 10 plays identical, 8684 fingerprints, 1500535 calls of C, 0 places where the game itself breaks an ASSUME`. Published at 05:30.
- 2026-12-25, the state at the object's turn (asked for by scene and sound). run_object() ASSUMEs that the state (+38) is one the routine has when the routine is the type's own
  (`screen_object_is_sane()`, sound's; the Kongs: the word below 120). With the program of 07:53 the loop's own check had new FAILs in invented calls, each from code of another area that the loop
  calls as the original's; what was done, in the order found:
  - ActiveKong `$04F9` invented in the stack page or one byte before a block (`$1919`, `$7E40xx`: $B9 for $BB; `$7EE1AA`): ASSUME before the Kongs' code after the objects that it is a block or 0.
  - QueueRead `$0434` = $FDBB ("hardware write 0 of 3/3: 2141=0F/2141=C0"): the loop calls sound's C of the effect queue, which has the ASSUME (c/sound.c).
  - Request `$17C6` = $C0FE ("the C: brk executed at $B80051"): the loop calls kongs' C of the request, which has the ASSUME (c/kong_requests.c). That C can leave the level: the loop puts the
    `jsl`'s bytes on the stack and stops when the stack pointer says that it left (a real call in level 37 failed before that: "S:01F6/01F9").
  - the high byte of a ground routine `$1966` = $B6 ("the C reads the sound ports more often than the original at $BB9FBC", level 58): ASSUME at the loop's head, as animate_step() has it.
- The loop after it, `tools/ccheck.py run_objects,run_object_once --fuzz 60`: levels 58, 149, 48, 40, replays boss33, sign42, throw32, attract, levelw_tomap, leave_done23, levelw_died, levelw_exit1, animal58:
  `2 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 2 routines; 13 runs, 0 broken; 246592 comparisons; 130 of 130 instructions run`; levels 31, 34, 75, 30, 37, 71, replays an_animal37, end_cast, tov,
  m_save, itemvc, boss29: `2 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 2 routines; 12 runs, 0 broken; 236724 comparisons`. Before (program of 07:53, the first list without the four leaving
  scenarios): `1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 1 FAIL, 0 NODATA of 2 routines; 9 runs, 0 broken; 204309 comparisons` (run_objects 4 differences). The fuzz finds other samples with each program.
- What it does for scene's and sound's frames: nothing as they are. Their C calls the loop as `original(0xBB85C1)`, and under original() the comparison runs no C (pc/src/native.c), so no ASSUME of this file
  is asked. scene_frames, --fuzz 60, scene's 14 levels, before and after: `11 PASS, 20 FORCED, 0 THIN, 0 WEAK, 8 FAIL, 0 NODATA of 39 routines; 14 runs, 0 broken; 427752 comparisons` and `... 8 FAIL ...
  427791 comparisons` (level_frame 113 and 113 differences). queen_frame, cave_frame (attract seed 3, replays tov, s_queen, end_again, end_turns, end_cast, leave_room): queen_frame 39 differences before, 106
  after (other samples: "cop executed at $4BB9C1" in both); cave_frame PASS in both.
- `run_all_objects(back)` (c/engine.h) is the loop for a frame's C: it puts the frame's `jsl` on the stack, leaves out the ASSUME about OamPos (a level's frame sets it after the loop without reading it:
  junk in real calls) and returns false when the level was left. A trial with scene.h and sound_intro.c changed to call it (private copies, build/scratch/engine/build2.sh, a made-up return address) did
  not make their numbers better: scene_frames `7 PASS, 23 FORCED, 1 THIN, 0 WEAK, 8 FAIL, 0 NODATA of 39 routines; 14 runs, 1 broken` (level 36: time limit; level_frame 118, logic_waterfalls_56 290:
  "the C: brk executed at $B30007", an object's routine that returns through the frame's return address, which was made up here), queen_frame 98. Not followed further. The first trial, without the
  `jsl` on the stack and with the OamPos ASSUME, gave 20 FAIL.
- The routine after an animation's step (+48) of sound's cave object cannot be asked at the object's turn: the object's routine writes it before reading it when it sets a new animation, so in a real
  call of a frame's comparison junk lies there. after_step() (c/engine_anim.c) asks where it is used, which only counts where animate runs as C.
- Whole plays with it and everybody's published C (`NATIVE_POISON=1 tools/playcheck.py`, the last program): all levels `162 of 162 plays identical, 65300 fingerprints, 9689390 calls of C, 0 places where the
  game itself breaks an ASSUME`; 38 scenarios (tours tov, too, toa-tof, tkl, tna, thb, talka; endings end_cast, end_turns, end_again, end_contest, end_played, s_queen, s_endtext; animals, bosses, leaving,
  menu): `38 of 38 plays identical, 41563 fingerprints, 6472704 calls of C, 0 places where the game itself breaks an ASSUME`. The program before the ground routines' ASSUME: 286 plays in ten runs
  (all levels, 60 more tours and scenarios), all identical, 0 places. `tools/results.py engine`: 0 of 140. Published 2026-12-25 09:28.
- 2026-12-25, constant() (c/object.h), found by kongs (docs/kongs.md, Third round). Read against the instruction: `lda [$6A],y` adds Y to the three bytes at $6A-$6C as one 24-bit number (into the
  next bank, no wrap), and the last byte the processor reads before the two data bytes is the pointer's bank byte from $6C (D is 0, so no cycle lies between). Where nothing answers the low byte is
  therefore the bank byte and the high byte the low byte just read. mem16() left the bus as some earlier read had it. constant() now reads through word_after(bank byte, address), which sets the bus
  byte as the processor does. Only an invented pointer gets there; a real one is in bank $FF.
  - `--fuzz 60`, levels 35, 58, 48, 40, 47, replays throw32, boss33, animal58: `engine_move: 8 PASS, 0 FORCED, 0 THIN, 0 WEAK, 0 FAIL, 0 NODATA of 8 routines; 8 runs, 0 broken; 406806 comparisons; 120 of
    120 instructions run`; `engine_programs: 1 PASS, 0 FORCED, 0 THIN, 0 WEAK, 1 FAIL, 0 NODATA of 2 routines; 8 runs, 0 broken; 161595 comparisons` (the program before the change, same runs: `0 PASS ... 2
    FAIL`; move_by_program "Y:0198/0000" is gone). The FAIL left, move_by 1 difference "Y:0000/1990" (replay animal58, invented calls only): program 79 with an invented WallList `$18AE/$18AF` = $46, $B6;
    the Y comes from the level's hook, which is world's C (run_level_hook(), c/world_load.c). Probably the same kind of read, of a list where nothing answers; not looked at further, told to the lead.
    c/engine_programs_c.c has no NATIVE line of its own; its one constant(0) runs under move_by_program.
  - Plays with everybody's published C, `NATIVE_POISON=1 tools/playcheck.py`: levels spread `15 of 15 plays identical, 6500 fingerprints, 1038913 calls of C, 0 places where the game itself breaks an
    ASSUME`; levels 35, 58, 48, 40, 47, 31, 71, 149, 84, 27 `11 of 11 plays identical, 4900 fingerprints, 838599 calls of C, 0 places`; 20 replays (tours, endings, animals, bosses, leaving, menu) `20 of 20
    plays identical, 20416 fingerprints, 2923474 calls of C, 0 places`.
  - Planted faults (private programs, build/scratch/engine/m8): (a) the Kongs' bound in run_object() 120 -> 40: found, "the C: ASSUME(W16(o + 0x38) < 40) is wrong" in real calls (18 differences) and
    "ASSUME BROKEN in play ... first attract ... frame 2399"; (b) the loop does not stop when the request left the level: found, 14 differences ("S:01F2/01F5"), and `0 of 5 plays identical`; (c) constant()
    with the bus byte 0 for the bank byte: found in invented calls, `engine_move: 5 PASS, 0 FORCED, 0 THIN, 0 WEAK, 3 FAIL` (apply_gravity 45, turn_to_x_target 38 differences).
  - Other areas' files that call constant(): c/anims_animals.c, anims_carry.c, anims_hurt.c, anims_kong.c, enemies_fish.c, enemies_movers.c, enemies_steps.c, enemies_walkers.c, items_carried.c, kong.c,
    kong_buttons.c, kong_more_states.c, kong_requests.c, kong_rocket.c, kong_states.c, kong_team.c, kong_things.c, kong.h. Not rechecked here.
  - Published 2026-12-25 12:16.
