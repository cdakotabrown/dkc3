# Pictures, drawing, unpacking, colours
C: `c/world_draw.c`, `c/world_unpack.c`. Overview: [world.md](world.md).

## A picture
Table $BC8000, 5 bytes an entry: address, bank, a word that picks the hit box. The number in an object (+$24) is the offset in it. Numbers from $8000: a table of the same form in $7F at [$7FFFFE] + (number & $7FFF).

| byte | |
|---|---|
| 0 | number of 16 x 16 sprites |
| 1, 2 | number of 8 x 8 sprites, their first tile |
| 3, 4 | the same for a second lot |
| 5 | tiles to be sent to VRAM |
| 6, 7 | place of a second piece of them, its number (low 4 bits) |
| 8... | x, y of each sprite, then the tiles (32 bytes each) |

Numbers below $0673 bring no tiles, and their sprites start at byte 5. Pictures in two parts have a second head at 8-$D and their sprites from $E.

## Drawing ($B78857)
$B785BA (levels): sprite buffer cleared, what the enemies put in front ($B6804B), status display, objects, words, bananas; the first one is nearest. $B78845 (other screens): the same without bananas, words second. The objects come in the order of the list at $1524: its first word is nearest.
A new picture is taken only if there is upload time left in this frame: (tiles) * 32 + 50 against `$80`; otherwise the old one stays, so an animation can lag behind its object. Queue: $1562, 8 bytes an entry (size, VRAM, source, bank | $8000), 0 = end. It counts as full from $70 bytes on, but a picture in two parts
still adds its second entry: 15 entries are possible (area scene saw it in play, on the map's first frame).

Object fields: +20 picture whose tiles are in VRAM, +22 the one drawn in this frame, +24 the one wanted, +1E attributes, +26 way of drawing:
0 normal, $C000 not drawn, $8000 | n: 0 place on the screen, 1 shifted by +58 (x) and +59 (y), 2 two parts (palette of the second in +26 & 0E00), 3 ropes of 8 pixels at both sides, 4 composed from lists, 5 the row of things that were won or are carried ($0609, object $18E7), 6 a column,
7 two parts with priority, 8 a ring, 9 a circle of 16, $A ropes of 16 pixels.

The time is counted for the number $8000, too (none, of a set): its entry is read like any other, and with an address where nothing answers `lda [$28],y` and `adc [$28],y` ($B788B9, $B788BF) read the
pointer's bank byte. The C took what the bus had held before (map_frame, `$1561` 00/0D, invented calls only; repaired in `take_upload_time()` on 2026-12-25).

Oddities of the original, kept: a normal picture stands one pixel further left than its object; behind a sprite outside of the screen the next one is a pixel lower in one kind of list, and the last place is not counted;
when the sprite table is full in the middle of a picture, tiles may be queued that do not belong to it; the words of a screen that stands still ($B785FC) are a list of sprites, and level $0F has two lists, the first one drawn by a call of the whole rest: with one of the screens that show a panel of 6 x 7 sprites behind the words (`$05E3` = $18-$1D, $24, $28) the panel would come twice (not seen in play; the C does it since 12-25, found with an invented screen number); way 7 takes palette 0E00 when it is mirrored; the upper half of byte 7 counts as upload time.

Way 4: +$24 holds the numbers of the lists, not of a picture (seen on the map: type $0198, $0001 ... $0701, 8 frames each). The original still looks up a picture with that number and, from $0673 on, counts its upload time; nothing of
it is drawn. Way 6 likewise: +$24 is only something that is not 0 (seen: $0001, type $015C, level 132). Ways 5, 8 and 9 draw nothing of +$24 either (read in the code).
Numbers of pictures are 5 * n, those from $8000 on, too. But the drawing takes any number as an offset into its table, and the game makes numbers that are none (both found in replays, 2026-12-25):
- **$0100, the ending with the cast** (end_cast, end_again): an object of type $318 is animated without an animation (objects.md, "Checked by"). The "entry" is the last four bytes of entry $FF and the first of entry $104:
  $4AC002, which is the ROM's $CAC002 through the lower mirror (banks $40-$7D show what $C0-$FD show). Five zero bytes there say "no sprites", the number is below $0673, so no tiles: nothing is drawn.
- **A set's picture without the set** (an_kong37: a Kong's animation in a level that has not loaded his set). The table's place, the word at $7FFFFE, is 0; the entry is read from the map at $7F0000 + number and said $000000,
  $00A000, $0D009A and $000C00 there: the "picture" is the direct page, code, or the objects' memory, and some of them get sprites drawn.
  Two things of the original show only here. For the question "does it bring tiles?" the plain way compares not the number but the place in the table ($B78957: X is number + [$7FFFFE]) with $0673; with a real table
  that is always above, with no table it is below, and the picture is drawn with the short head and without tiles (the C had it with tiles: `brk executed at $80F105` in the replay). And a picture in low memory is read
  while the drawing changes it (the count runs down in the head, y is written before x is read, the place in the sprite table stays in X until the picture is done): `draw_sprites` does it in that order since 12-25.
  Its hit box is nonsense, too: the bananas' boxes ($B7EB9A) read the masks of their rows far behind the tables then, up to $B82000 and on, where nothing answers: the C reads through the bus there now.
  The 220 empty entries of the ROM's table ($0681-$0B27: address 0, bank 0) would give the direct page, too; no play has asked for one.
The C's ASSUMEs about a picture say now only what is not written: a picture in low memory on another way than the plain one; a picture where nothing answers (what a read gives there depends on the reading
instruction); and a picture whose sprites run over the end of its bank (the original's two pointers, for x and for y, wrap there each by itself; invented $7FF8 and $7FD0 get there and differ). Two more since the invented samples of 12-25 (each was one difference in about a million comparisons, none met in play): the head of a
picture is copied to $1E-$25 word after word, so a picture that lies on those bytes (invented: at $1D) is its own head half written: the C copies it in the same order now. And a picture below $0200 whose sprites
reach the stack page reads the original's own return addresses as x and y (invented: at $37 with 128 and at $30 with 105 sprites; the bytes from $01F8 on differ): the C has no return addresses, so the ASSUME
leaves out a picture below $0200 that has room in the sprite table and whose drawn sprites end behind $00FF. The real ones of an_kong37 (at $000000, 170 to 192 "sprites", no room: nothing read) pass it. The table ends with $43F8 (what follows are no addresses of pictures). The largest picture in it has 52 sprites; $09D3 is a packed one, so its first bytes are no head.

## Unpacking
$BB8632 (to $7F), $BB861E (to $7E), $BB8615 (to `$0452`; does not make the tables at $7E2000 and $7E2100 it needs): X = source, Y = bank, A = target; result X = length. The data are a row of nibbles; a head of $27 bytes: two bytes for commands 4-5, two for 7-8, a word for 6, 16 words for F.

| | |
|---|---|
| 0 n | n bytes as they are; n = 0: the end |
| 1, 2 | one, two bytes as they are |
| 3 n b, 4 n, 5 n | n + 3 times the byte b, or one of the head's |
| 6, 7, 8 | a word, a byte, a byte from the head |
| 9 n | a word from n + 2 back |
| A n dd, B n ddd, C n dddd | n + 3 bytes from before: distance n + 3 + dd, $103 + ddd, dddd |
| D, E | the last byte, the last word again |
| F n | word n of the head |

The same packing and the same routine as in DKC2 (compared instruction by instruction: 573 of 586 the same; the start differs).

$BB8A6F: maps of tiles. Byte 0: bits 5-7 for all words, bits 0-2 = which of the bits 13, 14, 15 come as a pass of their own; word: number of words; then a stream of bits, highest first. Each pass adds a field to all words:
bits 13/14/15 (command 2 bits: run flag, value; run length 6 bits), palette (4 bits, run length 4), number of the tile (12 bits: 00 one, 01 a run of 6 bits' length, 10 counting up, 11 counting down, 4 bits' length). Length 0 ends a pass.
Bug of the original: only the first pass uses the target, all others start at $7F0000; every caller says 0.

$BB8CF6: a set of blocks for VRAM (table $FD1B03, 7 bytes each: bank with the way of packing in bits 6-7, address, VRAM address | $8000 if packed, size). $BB8CC4: values for registers (table $FD294E).
$BBBAAE: a set of pictures (list in bank $B9, table $B9B775) unpacked for special numbers.

## Colours
$BB8DE8 (table $FD54E9), $BB8DF4 (table $FD3201), $BB8DFE (address in bank $FD): X groups of 4 colours from Y on. LevelFlags 4000 and 0008 also make a grey or tinted copy at $7E2D80.
$BBBC73: all sprite palettes ($DAC bytes from $FD341B) changed into $7E3180: 4000 tinted, 2000 half as bright, 1000 inverted with more contrast, 8000 redder.
Bugs of the original: in the brightness of a colour, blue is taken one bit too low; the grey and tint routines and $BBBC73 leave another data bank behind ($8E, $BC).
