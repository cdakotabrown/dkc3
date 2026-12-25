/* Memory everybody uses, by name. Owner: lead. The same names are in cfg/ram.d/kernel.txt. */
#define FrameCount    W16(0x0000)
#define Random0       W16(0x0002)      /* the random numbers' 32 bits */
#define Random1       W16(0x0004)
#define Tmp1A         W16(0x001A)      /* scratch of whoever runs */
#define Tmp1C         W16(0x001C)
#define Tmp1E         W16(0x001E)
#define Tmp20         W16(0x0020)
#define FrameRoutine  W16(0x004A)      /* what the NMI jumps to */
#define NextFrameRoutine W16(0x004C)   /* goes to FrameRoutine when a frame's logic is over */
#define ModeRoutine   W16(0x004E)      /* what the present mode does in a frame; bank in $50 */
#define UploadProgram W16(0x0056)      /* index into $B380AC */
#define LogicProgram  W16(0x0058)      /* index into $B3A62E */
#define CurObject     W16(0x0070)      /* the object being run */
#define OamPos        W16(0x0082)      /* next free sprite in the buffer at $0200 */
#define LevelNumber   W16(0x00C0)
#define PlayTime0     W16(0x00C2)      /* frames in this level, 32 bits */
#define PlayTime1     W16(0x00C4)
#define PaletteTaken  W16(0x00E6)      /* queue of palettes for CGRAM: 16 entries of 4 bytes at PaletteQueue */
#define PaletteAdded  W16(0x00E8)
#define TwoPlayerMode W16(0x04C4)      /* 0 one player, 1 both together, 2 by turns (probably) */
#define PlayersTurn   W16(0x04C6)      /* by turns: 0 or 1 */
#define Pad1Held      W16(0x04CA)      /* bits as in $4218 */
#define Pad2Held      W16(0x04CC)
#define Pad1New       W16(0x04CE)
#define Pad2New       W16(0x04D0)
#define Pad1Released  W16(0x04D2)
#define Pad2Released  W16(0x04D4)
#define PadHeld       W16(0x04D6)      /* of the one who plays */
#define OtherPadHeld  W16(0x04D8)
#define PadNew        W16(0x04DA)
#define OtherPadNew   W16(0x04DC)
#define Brightness    W8(0x04EC)       /* as in $2100 */
#define FadeStep      W8(0x04ED)       /* frames for one step; bit 7: getting darker; 0 = no fade */
#define FadeCount     W8(0x04EE)
#define DemoMode      W16(0x0523)      /* 0 = played, 1 = a demonstration plays, other = one is recorded (development) */
#define DemoPos       W16(0x0525)
#define DemoTime      W16(0x0527)      /* frames until the next change of the pad */
#define DemoEnd       W16(0x052B)
#define DemoNumber    W16(0x052D)      /* times 2: index into the list at $FE8406 */
#define DemosLeft     W16(0x052F)
#define GameFlags     W16(0x05AF)      /* 0040 = paused, 0200 = left and right are exchanged for this frame */
#define GameFlags2    W16(0x05B1)      /* 0010 = pause is asked for */
#define WhoLeads      W16(0x05B3)      /* 0002: which Kong is in front (probably) */
#define StartLevel    W16(0x05B9)      /* the level as the map knows it (probably) */
#define LevelFlags       W16(0x0775)   /* of the level's record: 0004 a hook for each Kong, 0020/0040 slippery, 0080 a third strip of map, 0200 ground asks for priority, 0800 under water, 1000-8000 sprites' palettes */
#define LevelFlags2      W16(0x0777)   /* 0040 floating platforms are ground, too */
#define BagLeft       W16(0x06AD)      /* numbers that are still in the bag, minus 1 */
#define BagMask       W16(0x06CF)      /* highest number in the bag: 2^n - 1 */
