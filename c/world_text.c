/* Texts: packed with a tree of characters for each language (Huffman). $B79D2B-$B79EE4, tree at $B79EE5, texts in bank $FA. docs/world.md */
#include "world.h"

#define Language         W16(0x06D6)    /* 0-2 */
#define TextOut          W16(0x0020)    /* place in TEXT of the last character written; the caller sets it */
#define TextLines        W16(0x001E)    /* place in TEXT_LINES of the next line's address */
enum { TEXT = 0xA9DE, TEXT_LINES = 0xA7BC };
#define CharactersLeft   W16(0x0024)
#define LinesLeft        W8(0x0022)     /* of the text at hand; 0 = the next character begins a text and says how many it has */
#define Bits             W16(0x001C)
#define Node             W16(0x001A)
#define TextAt           W16(0x0042)

/* $B79D35: the group of texts `number` (from 1). A character 0 ends a line, and behind the last line of a text the place of the next text is noted.
 * Node: 0 or the character, then the nodes for bit 1 and for bit 0. A node whose nodes are 0 is a character. */
void unpack_texts(u16 number)
{
    ASSUME(Language < 3 && number >= 1 && number < 0x40);
    u16 entry = rom8(0xB79DF2 + Language) + (number - 1) * 4;
    CharactersLeft = rom16(0xB79DF5 + entry);
    u16 tree = W16(0x46) = rom16(0xB79DE6 + Language * 2);
    TextAt = rom16(0xB79DF7 + entry) + rom16(0xB79DEC + Language * 2);
    W16(0x44) = 0x00FA;
    W16(0x22) = 0;
    u32 nodes = 0xB70000 + 0x9EE5 + tree;
    u16 root = Node = rom16(nodes);
    for (;;) {
        Bits = rom16(0xFA0000 + TextAt);
        for (int left = 16; left > 0; ) {
            bool bit = Bits & 0x8000;
            u16 word = Bits;
            Bits <<= 1;
            u16 next = rom16(nodes + 2 + Node + (bit ? 0 : 2));
            if (next != 0) { Node = next; left--; continue; }
            u8 character = rom8(nodes + 1 + Node);
            W8(TEXT + TextOut) = character;
            if (LinesLeft == 0) LinesLeft = character = character < 5 ? character : 1;
            if (character == 0 && --LinesLeft == 0) { W16(TEXT_LINES + TextLines) = TextOut + 1; TextLines += 2; }
            Node = root;
            if (--CharactersLeft == 0) return;
            TextOut++;
            Bits = word;                /* the bit belongs to the next character */
        }
        TextAt += 2;
    }
}
NATIVE(0xB79D35, unpack_texts, RTL, 0) { unpack_texts(cpu.a); }

/* $B79D2B: group 15 behind what is there */
static void unpack_more_texts(void) { TextOut++; unpack_texts(15); }
NATIVE(0xB79D2B, unpack_more_texts, RTL, 0) { unpack_more_texts(); }
