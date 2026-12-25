/* The screens before the game, $B284D6-$B28F5B: the mode $B284D6 makes one of them ready (TitlePart), each has its own frame. docs/sound.md
 *   0  the first picture: a mode 7 plane that is zoomed, three objects on it; music 0x16
 *   1  the title: the letters fall in one after the other and turn; the picture scrolls down
 *   2  a scene with the Kong (music 0x18), as long as the demonstrations that follow are short; then the first demonstration
 *   3  a still picture for 90 frames
 *   4  after the ending's cast: the title's screen with a text that scrolls (its frame $B293EF is not in C)
 * A, B or Start ends a screen (not while the console has just been switched on and the pictures have not all been shown). */
#include "game.h"
#include "kernel.h"
#include "object.h"
#include "engine.h"
#include "engine_spawn.h"
#include "world.h"
#include "sound.h"
#include "boot.h"
#include "screens.h"

void send_uploads(void);                        /* area scene, $B3D843 */

#define TitlePart        W16(0x00BA)
#define Language         W16(0x06D6)
#define SceneTime        W16(0x15E2)            /* names of the area scene; here: the palette bits of the text's letters, */
#define SceneNow         W16(0x15E4)            /* the place in the text, */
#define SceneLine        W16(0x15EC)            /* and the frame in which the screen fades out */
#define CameraY          W16(0x1973)
#define DemosLength      W16(0x1D37)            /* how long part 2 lasts */
#define ZoomY            W16(0x005C)            /* mode 7: scale of y and of x, 1/256, larger = smaller picture */
#define ZoomX            W16(0x005E)
#define ZoomAngle        W8(0x0066)             /* 256 = once round */
/* the title's letters, in $7E: 17 places of a word each */
#define LetterTimer      W16(0x7EA25A)          /* frames until the next letter starts */
#define LetterStep       W16(0x7EA25C)          /* place in the list at $B28AF6: pairs of a time and a letter */
#define LETTER_TURN(i)   W16(0x7EA25E + (i))    /* 0 = free; else where it is on its way round, from $E0 down to $20 */
#define LETTER_X(i)      W16(0x7EA280 + (i))
#define LETTER_NUMBER(i) W16(0x7EA2A2 + (i))
#define LETTER_DEPTH(i)  W16(0x7EA2C4 + (i))    /* drawing order */
#define LetterObject     W16(0x7EA258)          /* the one object that draws them all */

enum { MODE_TITLE = 0x84D6, FRAME_PLAIN = 0x8370, FRAME_LEVEL = 0x8344, BUTTONS_END = PAD_B | PAD_START | PAD_A, LETTER_PLACES = 0x22 };
enum { RUN_OBJECTS = 0xBB85C1 };

/* The engine's loop stays the original's (c/engine.c); an object in it may end the frame. An object's routine is the one of its type: set_type() copies it
 * from the table, and nothing on these screens was seen to write another one (no play breaks this). With an invented one the loop runs anything, and the
 * original does not come back in a way that can be compared; the same with a state that the routine does not have. */
/* How many states the routine of a type has; 0 = not known. 182 of the 312 routines begin with `jmp (list,x)` (X = state * 2), the list follows
 * at once and the code of a state follows the list: the list ends where the lowest address in it lies. With a state past the list the processor
 * jumps to whatever the next bytes say; seen with an invented state $84 in a type of four ($1E0, the queen's cave): the code it reached
 * took the loop's return address off the stack, and then the original and the C cannot go on alike, because the C has no such address there. */
static unsigned states_of(u16 type)
{
    u32 bank = (u32)type_bank(type) << 16;
    u16 routine = type_routine(type) + 1;
    if (rom8(bank | routine) != 0x7C /* jmp (list,x) */) return 0;
    u16 list = rom16(bank | (u16)(routine + 1));
    if (list != (u16)(routine + 3)) return 0;
    u32 end = 0x10000;
    unsigned n = 0;
    for (; list + 2 * n < end; n++) {
        u16 to = rom16(bank | (list + 2 * n));
        if (to > list && to < end) end = to;
    }
    return n;
}
bool screen_object_is_sane(u16 o)
{
    u16 type = OBJ_TYPE(o);
    if (type >= TYPE_COUNT * 4 || OBJ_ROUTINE(o) != type_routine(type) || OBJ_ROUTINE_BANK(o) != type_bank(type) * 0x0101) return false;    /* both bytes: +4 becomes the data bank, +5 the bank the routine runs in */
    unsigned states = states_of(type);
    return states == 0 || (OBJ_STATE(o) & 0xFF) < states;
}
void run_screen_objects(void)
{
    for (u16 o = OBJECTS_FIRST; o < OBJECTS_END; o += OBJECT_SIZE) ASSUME(OBJ_TYPE(o) == 0 || screen_object_is_sane(o));
    original(RUN_OBJECTS, RTL);
}

/* ---- the zoom: mode 7 with a scale for each direction and an angle (nobody sets the angle here) ---------- */
enum { SINES = 0xB288B9, M7A = 0x211B, M7B = 0x211C };          /* 256 signed bytes: 128 * sine, but 127 where it would be 128 */

/* $B288AE, $B288AB: false = it is 1, for which the table has no value */
static bool below_one(u8 angle, s8 *sine)
{
    if (angle == 0x40) return false;
    *sine = rom8(SINES + angle);
    return true;
}
/* $B28871, $B2888E: multiplied by the picture chip */
static u16 times_sine(u16 scale, u8 angle)
{
    reg8(M7A, scale);
    reg8(M7A, scale >> 8);
    s8 sine;
    if (!below_one(angle, &sine)) return scale;
    reg8(M7B, sine);
    return (s16)scale * sine >> 7;
}
static u16 times_cosine(u16 scale, u8 angle) { return times_sine(scale, angle + 0x40); }
static void scale_result(u16 v) { cpu.y = v & 0xFF; cpu.x = v >> 8; }
NATIVE(0xB28871, times_sine, RTS, X | Y) { scale_result(times_sine(cpu.x << 8 | cpu.y, cpu.a)); }
NATIVE(0xB2888E, times_cosine, RTS, X | Y) { scale_result(times_cosine(cpu.x << 8 | cpu.y, cpu.a)); }

/* $B28830: $68 A, $64 B, $62 C, $60 D of the matrix */
static void make_matrix(void)
{
    W16(0x68) = times_cosine(ZoomX, ZoomAngle);
    W16(0x64) = times_sine(ZoomX, ZoomAngle);
    W16(0x62) = -times_sine(ZoomY, ZoomAngle);
    W16(0x60) = times_cosine(ZoomY, ZoomAngle);
}
NATIVE(0xB28830, make_matrix, RTS, 0) { make_matrix(); }

/* $B28800 */
static void set_zoom(void)
{
    make_matrix();
    static const u8 word[4] = { 0x68, 0x64, 0x62, 0x60 };
    for (int i = 0; i < 4; i++) { reg8(M7A + i, W8(word[i])); reg8(M7A + i, W8(word[i] + 1)); }
}
NATIVE(0xB28800, set_zoom, RTL, 0) { set_zoom(); cpu.x &= 0xFF; cpu.y &= 0xFF; }

/* ---- what the screens share ------------------------------------------------------------------------------ */

/* $B28521: no HDMA */
void no_hdma(void) { UploadLimit = 0x1300; DmaAndHdma = 0x0001; }
NATIVE(0xB28521, no_hdma, RTS, 0) { no_hdma(); }

/* $B2852D: five HDMA channels for the title; their tables are at $B285B1-$B285FF and point into $7EA15A and $7EA258 */
static void title_hdma(void)
{
    static const struct { u16 mode_and_register, table; } channel[5] = {
        { 0x1042, 0x85F9 }, { 0x2C00, 0x85F2 }, { 0x3200, 0x85B8 }, { 0x3100, 0x85B1 }, { 0x1242, 0x85F9 } };
    UploadLimit = 0x1300;
    for (int i = 0; i < 5; i++) {
        u16 at = 0x4310 + 0x10 * i;
        reg16(at, channel[i].mode_and_register);
        reg16(at + 2, channel[i].table);
        reg8(at + 4, 0xB2);
        reg8(at + 7, 0x7E);
    }
    DmaAndHdma = 0x3E01;
}
NATIVE(0xB2852D, title_hdma, RTS, 0) { title_hdma(); }

/* $B28603: the fade to black, once. Returns what the original leaves in A, which is compared where a frame ends. */
u16 begin_fade_out(void)
{
    bool begun = FadeBegun & 1;
    FadeBegun |= 1;
    if (begun) return 1;
    set_brightness(0x820F);
    return 0x820F;
}
NATIVE(0xB28603, begin_fade_out, RTS, 0) { cpu.a = begin_fade_out(); }

/* $B28612: one step of the fade; true when the screen is black and nothing fades any more */
bool screen_fade_is_over(void)
{
    ASSUME(W16(0x1D89) == 0 || flash_rows_in_reach());          /* then run_fade() goes on in the original's begin_flash ($808550): c/boot.c */
    run_fade();
    return Brightness == 0 && FadeStep == 0 && FadeCount == 0;
}
NATIVE(0xB28612, screen_fade_is_over, RTS, Z) { cpu.z = screen_fade_is_over(); }

/* $B2850E: the next of the screens */
static void next_part(u16 part)
{
    TitlePart = part;
    ModeRoutine = MODE_TITLE;
    W16(0x0050) = 0xB2;
    cpu.a = FRAME_PLAIN; cpu.x = MODE_TITLE; cpu.y = 0x00B2;
    leave_to(0x80803C);
}

static void clear_screen(void)
{
    screen_off();
    reset_registers();
    clear_for_new_screen();
    clear_vram();
    clear_memory(0xA15A, 0x7E, 0x0660);
}

/* what the frames begin with: the uploads of the frame before, in the vertical blank */
static void send_to_picture_chip(void)
{
    send_uploads();
    send_palette();
}
static void show_picture(void)
{
    reg8(0x2100, Brightness);
    UploadUsed = 0;
    UploadQueueUsed = 0;
}
static bool no_fade_runs(void) { return FadeStep == 0; }
static bool end_button(void)
{
    read_pads();
    return Pad1New & BUTTONS_END;
}
/* the end of a frame: the screen fades out when its time is over; then the frame is over. The value is what the original leaves in A. */
static u16 fade_out_after(u16 frames)
{
    u16 a = ScreenTime >= frames ? begin_fade_out() : ScreenTime;
    leave_to(0x808006);
    return a;
}
static void draw_objects(void)
{
    run_screen_objects();
    begin_sprites();
    draw_all_objects();
}

/* ---- 0: the first picture ---------------------------------------------------------------------------------- */

static void setup_first_picture(void)
{
    clear_screen();                             /* once more */
    clear_order_list();
    load_tiles(0x40);
    load_registers(0x35);
    unpack(0x008E, 0xF6, 0x0000);
    reg16(0x2116, 0);
    for (u16 i = 0; i < 0x3400; i++) reg8(0x2119, W8(0x7F0000 + i));          /* mode 7's tiles are the high bytes */

    /* its map: a block of bytes, width and height in front, to the low bytes from $038B on */
    enum { MAP = 0xF60000, MAP_AT = 0x038B };
    u16 at = MAP_AT, read = 2, height = rom8(MAP + 1);
    reg8(0x2115, 0);
    do {
        reg16(0x2116, at);
        u16 width = rom8(MAP);
        do reg8(0x2118, mem8(MAP + read++)); while (--width != 0);
        at += 0x80;
    } while (--height != 0);
    W16(0x1A) = at; W16(0x1C) = MAP & 0xFFFF; W16(0x1E) = MAP >> 16; W16(0x20) = rom8(MAP); W16(0x21) = 0;       /* scratch */
    reg8(0x2115, 0x80);

    load_palette(0x21, 0, 0x20);
    no_hdma();
    reg8(0x210D, 0xFC); reg8(0x210D, 0xFF);     /* the plane: x = -4, y = -35, its centre at 128, 152 */
    reg8(0x210E, 0xDD); reg8(0x210E, 0xFF);
    reg8(0x211F, 0x80); reg8(0x211F, 0x00);
    reg8(0x2120, 0x98); reg8(0x2120, 0x00);
    reg8(0x211A, 0x80);
    spawn_two_slots(0x038E);
    W16(0x7EA15C) = NewObject;
    spawn(0x0390);
    spawn(0x0392);
    ZoomX = ZoomY = 0x01B0;
    play_song(0x16);
    StartFlags &= ~START_BUTTON;
    set_brightness(0x0200);
    load_picture_set(0x0A);
    cpu.a = 0x8751;
}

/* $B28751 */
static u16 frame_first_picture(void)
{
    reg16(0x420B, DmaAndHdma);
    for (u16 i = 0; W16(0x1568 + i) & 0x8000; i += 8) W16(0x1564 + i) |= 0x4000;         /* the waiting uploads: the sprites' tiles lie $4000 higher in VRAM here */
    send_to_picture_chip();
    show_picture();
    if (StartFlags != 0 && no_fade_runs() && end_button()) {
        StartFlags |= START_BUTTON;
        begin_fade_out();
    }
    ZoomX = ZoomY = ZoomX + CameraStepX;        /* an object sets the speed */
    set_zoom();
    draw_objects();
    hide_unused_sprites();
    if (!screen_fade_is_over()) return fade_out_after(0xE2);
    if (!(StartFlags & START_BUTTON)) next_part(1);
    else {
        StartFlags &= ~START_BUTTON;
        next_part(StartFlags & START_SEEN_ALL ? 2 : 3);
    }
    return cpu.a;
}
NATIVE(0xB28751, frame_first_picture, LEAVE, A) { cpu.a = frame_first_picture(); }

/* ---- 1: the title ------------------------------------------------------------------------------------------ */

/* $B289D3: the screen and its objects. Twelve of the letters' objects, the one that draws the turning letters, two pairs of others. */
static void make_title_screen(void)
{
    clear_screen();
    clear_order_list();
    load_tiles(0x41);
    load_registers(0x36);
    load_palette(0x20, 0, 0x20);
    title_hdma();
    for (W16(0x0400) = 12; W16(0x0400) != 0; W16(0x0400)--) {
        u16 i = W16(0x0400);
        spawn_no_slot(0x0384 + (i & 3) * 2);
        OBJ_Y(NewObject) = 0x7C;
        OBJ_X(NewObject) = rom8(0xB28B1F + i) - 3;
        OBJ_5C(NewObject) = 0x15FC + i * 2;     /* the word that tells it when its letter has arrived */
    }
    spawn_no_slot(0x038C);
    LetterObject = NewObject;
    OBJ_X(NewObject) = 0x20;
    OBJ_Y(NewObject) = 0xFFC0;
    OBJ_FRAME(NewObject) = 0x0118;
    spawn(0x0394);
    W16(0x84) = NewObject;
    spawn(0x0394);
    W16(0x86) = NewObject;
    OBJ_X(NewObject) = 0xF0;
    OBJ_ATTR(NewObject) ^= ATTR_FLIP_X;
    spawn(0x0396);
    W16(NewObject + 0x10) = W16(0x84);          /* whom it belongs to */
    spawn(0x0398);
    W16(NewObject + 0x10) = W16(0x86);
    for (int i = 0; i < 0x66; i += 2) LETTER_TURN(i) = 0;       /* three of the four lists */
    FrameCount = 0x88;
    LetterTimer = 0x141 - FrameCount;
    CameraY = 0xFFF0;
    reg8(0x210E, 0xF2); reg8(0x210E, 0x00);
    set_brightness(0x0200);
    load_picture_set(0x0A);
}
NATIVE(0xB289D3, make_title_screen, RTS, 0) { make_title_screen(); cpu.db = 0xB2; }

static void setup_title(void)
{
    make_title_screen();
    unpack_tile_map(0x15C6, 0xF3, 0x0000);
    cpu.a = 0x8B2C;
}

/* how fast the title scrolls and the letters turn: 1, from frame $258 on faster, up to 8 */
static u16 title_speed(void)
{
    u16 late = FrameCount - 0x258;
    if (late & 0x8000 || late >> 2 == 0) return 1;
    return late >> 2 < 8 ? late >> 2 : 8;
}

static u16 sine_256(u16 angle) { return rom16(0xB9F278 + (angle & 0xFF) * 2); }

/* $B291D6: one letter on its way: a step on, and drawn with the one object. Its picture is one of a turn, mirrored for the other half. */
static void draw_letter(u16 place)
{
    u16 turn = LETTER_TURN(place) - title_speed();
    LETTER_TURN(place) = turn;
    cpu.db = 0xB2;
    if (turn < 0x20) { LETTER_TURN(place) = 0; return; }       /* it has arrived */
    W16(0x1E) = turn;
    if (turn == 0xC0) {                         /* tell its own object, which then shows itself */
        u32 flag = 0xB90000 + 0x15FE + (u16)(LETTER_NUMBER(place) * 2);
        bus_write(flag, 1); bus_write(flag + 1, 0);
    }
    u16 size = (u16)(sine_256(turn) + 0x100) >> 2;
    u16 y = ((u16)((size >> 2) + size) >> 1) + 0x20;
    u16 depth = sine_256(turn + 0x40) + 0x100;
    u16 side = turn & 0xFC;
    if (side & 0x80) side ^= 0xFC;
    side -= 0x24;
    u16 picture = side & 0x8000 ? 0 : (side >> 2) + side + 0x118;
    if (!(side & 0x8000)) size = side;
    W16(0x1A) = size; W16(0x20) = y; W16(0x22) = depth; W16(0x24) = picture;          /* scratch */

    u16 object = LetterObject;
    ASSUME(object < 0x1F00);                    /* set by make_title_screen() from NewObject: an object's block */
    u16 swapped = (u16)((turn + 0x40) >> 3);
    swapped = swapped << 8 | swapped >> 8;
    OBJ_ATTR(object) = (OBJ_ATTR(object) & ~0x1000) | (swapped & 0x1000);       /* in front of or behind the picture */
    OBJ_ATTR(object) = (OBJ_ATTR(object) & ~ATTR_FLIP_Y) | ((turn << 8) & ATTR_FLIP_Y);
    OBJ_FRAME(object) = picture;
    OBJ_ORDER(object) = depth;
    LETTER_DEPTH(place) = depth;
    draw_object_at(object, LETTER_X(place), y);
    cpu.db = 0xB2;                              /* the original runs this with bank $B9 for the sines, and then sets its own */
}

/* $B28B2C */
static u16 frame_title(void)
{
    reg16(0x420B, DmaAndHdma);
    /* the next row of the picture's map, 32 tiles */
    reg16(0x2116, 0x7400 + (((CameraYLessOne + 0xA0) & 0xF8) << 2));
    for (u16 i = 0, from = (CameraYLessOne & 0x01F8) << 3; i < 0x20; i++, from += 2) reg16(0x2118, W16(0x7F0000 + from));
    send_to_picture_chip();
    show_picture();
    if (StartFlags != 0 && no_fade_runs() && end_button()) begin_fade_out();

    /* the picture stands at first, scrolls, waits for the letters, and scrolls on */
    if (FrameCount >= 0xAB && (u16)(FrameCount - 0x103) >= 0x3C) CameraYLessOne += title_speed();
    W16(0x1A) = CameraYLessOne - 0x10;
    for (int i = 0; i < 0xA2; i += 2) W16(0x7EA15A + i) = rom16(0xB2AFDE + i) + W16(0x1A);        /* the HDMA's table of scroll values */

    if (--LetterTimer == 0) {                   /* the next letter starts */
        u16 step = LetterStep;
        ASSUME(step < 0x7509);                  /* inside the ROM of bank $B2. The original adds the place to the full address: a far one reads
                                                   the next bank's memory and registers, not this ROM. (No end mark was found in the list's 21
                                                   pairs: after them it reads on into what follows, as the C does.) */
        LetterTimer = rom8(0xB28AF6 + step);
        u16 letter = rom8(0xB28AF7 + step);
        if (letter != 0xFF) {
            W16(0x84) = letter;
            LetterStep = step + 2;
            int place = 0;
            while (place != LETTER_PLACES && LETTER_TURN(place) != 0) place += 2;
            if (place != LETTER_PLACES) {
                LETTER_NUMBER(place) = letter;
                LETTER_X(place) = (rom8(0xB28B20 + letter) + 4) & 0xFF;
                LETTER_TURN(place) = 0xE0;
            }
        }
    }
    /* one pass of a sort by depth, so that the nearer ones are drawn first */
    for (int i = 0; i != 0x20; i += 2) {
        u16 depth = LETTER_DEPTH(i), next = LETTER_DEPTH(i + 2);
        if (!((u16)(depth - next) & 0x8000)) continue;
        u16 x = LETTER_X(i), number = LETTER_NUMBER(i), turn = LETTER_TURN(i);
        LETTER_DEPTH(i) = next;        LETTER_DEPTH(i + 2) = depth;
        LETTER_X(i) = LETTER_X(i + 2); LETTER_X(i + 2) = x;
        LETTER_TURN(i) = LETTER_TURN(i + 2);     LETTER_TURN(i + 2) = turn;
        LETTER_NUMBER(i) = LETTER_NUMBER(i + 2); LETTER_NUMBER(i + 2) = number;
        W16(0x1A) = depth; W16(0x1C) = x; W16(0x1E) = number; W16(0x20) = turn;         /* scratch */
    }
    draw_objects();
    for (int i = 0; i != LETTER_PLACES; i += 2)
        if (LETTER_TURN(i) != 0) { W16(0x34) = i; draw_letter(i); }
    hide_unused_sprites();
    if (!screen_fade_is_over()) return fade_out_after(0x0276);
    next_part((StartFlags & START_SEEN_ALL) && (StartFlags & START_WAS_RESET) ? 2 : 3);
    return cpu.a;
}
NATIVE(0xB28B2C, frame_title, LEAVE, A) { cpu.a = frame_title(); }

/* ---- 2: the scene before the demonstrations ---------------------------------------------------------------- */

/* $B28D82: which demonstrations follow. $06D1-$06D3 three drawn from the bag, $06D4 one of the first four in turn ($06D5 counts); a full bag gives
 * those four away first. The scene lasts $081C frames less the four lengths at +4 of their records ($FE8406). */
static void pick_demos(void)
{
    bool last;
    if ((BagLeft & 0xFF) == 15) {
        W16(0x06AF) |= 0x8080;
        W16(0x06B1) |= 0x8080;
        BagLeft -= 4;
    }
    W8(0x06D4) = W8(0x06D5) & 3;
    W8(0x06AF + W8(0x06D4)) = W8(0x06D4) | 0x80;
    W16(0x06D1) = draw_from_bag(&last);
    W16(0x06D2) = draw_from_bag(&last);
    W8(0x06D3) = draw_from_bag(&last);
    W8(0x06D5)++;
    u16 length = 0;
    for (int i = 3; i >= 0; i--) {
        u16 record = rom16(0xFE8406 + W8(0x06D1 + i) * 2);
        W16(0x1E) = record; W16(0x20) = 0x00FE;
        length += mem16(0xFE0000 + record + 4);
    }
    W16(0x22) = length; W16(0x24) = 0xFFFF;     /* scratch */
    DemosLength = 0x081C - length;
}
NATIVE(0xB28D82, pick_demos, RTS, 0) { pick_demos(); }

static void setup_scene(void)
{
    clear_screen();
    new_game();
    clear_order_list();
    load_tiles(0x42);
    load_registers(0x37);
    load_palette(0x1E, 0, 0x20);
    spawn_with_slots(0x0238, 3);
    spawn_two_slots(0x023C);
    spawn_hidden(0x023A);
    ActiveKong = NewObject;                     /* the picture follows this one */
    StartFlags &= ~START_BUTTON;
    pick_demos();
    no_hdma();
    play_song(0x18);
    set_brightness(0x0200);
    cpu.a = 0x8E05;
}

/* $B28E05 */
static u16 frame_scene(void)
{
    reg16(0x420B, DmaAndHdma);
    send_to_picture_chip();
    u16 leader = ActiveKong;
    ASSUME(leader < 0x1F00);                    /* set by setup_scene() from NewObject: an object's block */
    u16 y = -OBJ_Y(leader), x = OBJ_X(leader);
    reg8(0x210E, y); reg8(0x210E, y >> 8);
    reg8(0x210D, x); reg8(0x210D, x >> 8);
    show_picture();
    if (no_fade_runs() && end_button()) {
        StartFlags |= START_BUTTON;
        begin_fade_out();
    }
    /* The objects of this scene are of the types $FC ($B292BE) and $19C ($B29305): each routine jumps through a table of three states. A state behind
     * the table takes other bytes as an address (state $10 of $FC: the word at $B292FE, in the middle of an instruction), and what runs then uses
     * the stack with this frame's own way back on it, which the C does not have. Their states only count 0, 1, 2 (no play breaks this). */
    for (u16 o = OBJECTS_FIRST; o < OBJECTS_END; o += OBJECT_SIZE)
        ASSUME((OBJ_TYPE(o) != 0x00FC && OBJ_TYPE(o) != 0x019C) || (OBJ_STATE(o) & 0xFF) < 3);
    draw_objects();
    hide_unused_sprites();
    if (!screen_fade_is_over()) return fade_out_after(DemosLength);
    if (StartFlags & START_BUTTON) {            /* to the choice of a game ($809489) */
        ModeRoutine = 0x8045;
        W16(0x0050) = 0x80;
        cpu.a = FRAME_PLAIN;
    } else {                                    /* the first demonstration ($808EE6) */
        DemoMode = 1;
        ModeRoutine = 0x803F;
        W16(0x0050) = 0x80;
        cpu.a = FRAME_LEVEL; cpu.x = 0x803F; cpu.y = 0x0080;
    }
    leave_to(0x80803C);
    return cpu.a;
}
NATIVE(0xB28E05, frame_scene, LEAVE, A) { cpu.a = frame_scene(); }

/* ---- 3: the still picture ---------------------------------------------------------------------------------- */

static void setup_still_picture(void)
{
    load_tiles(0x43);
    load_registers(0x38);
    load_palette(0x23, 0, 4);
    no_hdma();
    set_brightness(0x0200);
    cpu.a = 0x8EE5;
}

/* $B28EE5: after it the title's scene (2) the first time, the first picture (0) from then on. A button counts only when all has been shown once:
 * then the choice of a game comes at once. X for that way out is set, but not compared (never seen running). */
static u16 frame_still_picture(void)
{
    reg16(0x420B, DmaAndHdma);
    send_to_picture_chip();
    show_picture();
    if (end_button()) StartFlags |= START_BUTTON;
    if (!screen_fade_is_over()) return fade_out_after(0x5A);
    bool shown = StartFlags & START_WAS_RESET, all_shown = StartFlags & START_SEEN_ALL;
    StartFlags |= START_WAS_RESET;
    if (shown) StartFlags |= START_SEEN_ALL;
    if (shown && all_shown) {
        if (StartFlags & START_BUTTON) { cpu.a = 0x8045; cpu.x = 0x0080; leave_to(0x808003); }
        else next_part(0);
    } else {
        StartFlags |= START_SEEN_ALL;
        next_part(2);
    }
    return cpu.a;
}
NATIVE(0xB28EE5, frame_still_picture, LEAVE, A) { cpu.a = frame_still_picture(); }

/* ---- the mode ---------------------------------------------------------------------------------------------- */

/* ---- 4: the title's screen once more, with a text below it ------------------------------------------------- */

/* $B2935C: after the ending's cast (replay end_cast, about logic frame 19360; who sets TitlePart to 4 was not looked for). Tune 4 of song 1, the
 * title's screen and objects, and letters for the third layer: $80 tiles of four planes at $FC0000 become tiles of two planes, a shape with a
 * shadow (first plane: plane 0 where planes 1 and 3 are the same; second plane: plane 1 or 2). The text is one of three by the language; its frame is
 * frame_end_text(). */
static void setup_end_text(void)
{
    enum { LETTERS = 0xFC0000 };
    play_song_part(0x0401);
    make_title_screen();
    reg16(0x2116, 0x7000);
    for (u16 tile = 0; tile < 0x1000; tile += 0x20)
        for (u16 row = tile; row < tile + 0x10; row += 2) {
            u8 plane0 = rom8(LETTERS + row), plane1 = rom8(LETTERS + row + 1), plane2 = rom8(LETTERS + row + 0x10), plane3 = rom8(LETTERS + row + 0x11);
            reg16(0x2118, (plane1 | plane2) << 8 | ((plane0 ^ plane1 ^ plane3) & plane0));
        }
    reg16(0x2116, 0x7400);
    for (int i = 0; i < 0x0400; i++) reg16(0x2118, 0x0035);    /* the layer is empty */
    load_palette(0x2D, 0, 4);
    static const struct { u16 text, line; } by_language[3] = { { 0x0000, 0x1D04 }, { 0x04DB, 0x1D04 }, { 0x09AC, 0x1E38 } };
    unsigned language = Language < 2 ? Language : 2;
    W16(0x15E4) = by_language[language].text;   /* where the text begins, and (probably) where its end is known */
    W16(0x15EC) = by_language[language].line;
    cpu.a = 0x93EF;
}

/* A byte of the text; a word is read each time, as the original does. Asked: the place stays in the ROM of bank $B2. The original adds the place to
 * the full address, so behind $5ED8 it reads the next bank's low memory and registers; where nothing answers, the processor gets the byte it
 * fetched last, which the C does not have. The three texts begin at 0, $04DB and $09AC. */
static u8 text_byte(u16 x)
{
    ASSUME(x < 0x5ED9);
    return mem16(0xB2A126 + x);
}
/* $B294D3: one line of the text (from `x` on in the list at $B2A126) is written into the third layer's map at `at`, in the middle of twenty places.
 * The line's first byte: 0 = an empty line; 1, 2, 3 = from here on the letters take palette 0, 1, 2 (kept in SceneTime); anything else is the
 * first letter already. The last letter has bit 7. A letter is two tiles, one above the other: the map is written downwards. The value is where the
 * next line begins. */
static u16 write_end_line(u16 at, u16 x)
{
    enum { LETTER_TILES = 0xB6F42C, VMAIN = 0x2115, DOWNWARDS = 0x81, ALONG = 0x80 };
    W16(0x1A) = at;
    reg8(VMAIN, DOWNWARDS);
    u8 first = text_byte(x);
    if (first == 0) {
        reg8(VMAIN, ALONG);
        return x + 1;
    }
    if (first <= 3) {
        SceneTime = 0x2000 + (first - 1) * 0x0400;
        x++;
    }
    W16(0x1E) = x;
    u16 end = x;
    while (!(text_byte(end++) & 0x80)) ;
    u16 room = 0x14 + ~(u16)(end - x);          /* 19 - the letters */
    W16(0x1A) = at += (room >> 1) + (room & 1);
    for (;;) {
        u8 letter = text_byte(x) & 0x7F;
        if (letter != ' ') {
            u16 tile = (mem16((LETTER_TILES + (u16)(letter - 0x21)) & 0xFFFFFF) & 0xFF) * 2 | SceneTime;
            reg16(0x2116, at);
            reg16(0x2118, tile);
            reg16(0x2118, tile + 1);
        }
        if (text_byte(x++) & 0x80) break;
        W16(0x1A) = ++at;
    }
    reg8(VMAIN, ALONG);
    return x;
}
NATIVE(0xB294D3, write_end_line, RTS, X) { cpu.x = write_end_line(cpu.a, cpu.x); }

/* $B293EF: the picture moves up by a dot every second frame (CameraYLessOne is used as the third layer's place). Every sixteen dots the next line
 * of the text is written twenty rows below the top of the map's window, and each frame the row at the top is emptied. The layer's place for each
 * line of the screen comes from one of two lists of 54 entries (three bytes each, added to as words: $B2B080 in the frames that move, $B2AFDE in the
 * others). When ScreenTime reaches SceneLine the screen fades out and tune 3 plays; when it is black the game's time is filed among the records
 * ($80805D), and the mode $80805A follows (the table of times). A at the plain end of the frame is not a result: $808006 loads it itself. */
static void frame_end_text(void)
{
    enum { ROW_OF_EMPTY = 0x20, EMPTY = 0x0035, HDMA_TABLE = 0x7EA15A, TABLE_SIZE = 0xA2 };
    reg16(0x420B, DmaAndHdma);
    bool moves = FrameCount & 1;
    if (moves && (CameraYLessOne & 0x0F) == 0)
        SceneNow = write_end_line((((CameraYLessOne + 0xA0) & 0xF8) << 2) + 0x7406, SceneNow);
    reg16(0x2116, ((CameraYLessOne & 0xF8) << 2) + 0x7400);
    for (int i = 0; i < ROW_OF_EMPTY; i++) reg16(0x2118, EMPTY);
    send_uploads();
    send_palette();
    show_picture();
    if (moves) CameraYLessOne++;
    u16 top = W16(0x1A) = CameraYLessOne - 0x10;
    u32 list = moves ? 0xB2B080 : 0xB2AFDE;
    for (u16 i = 0; i < TABLE_SIZE; i += 2) W16(HDMA_TABLE + i) = rom16(list + i) + top;
    draw_objects();
    hide_unused_sprites();
    if (!screen_fade_is_over()) {
        if (ScreenTime == SceneLine) {
            W16(0x04EC) = 0x880F;               /* Brightness and the fade: out */
            change_song_part(3);
        }
        leave_to(0x808006);
        return;
    }
    original(0x80805D, RTL);                    /* record_time() of the area menu */
    TitlePart = 0;
    cpu.a = 0x805A;
    cpu.x = 0x0080;
    leave_to(0x808003);
}
NATIVE(0xB293EF, frame_end_text, LEAVE, 0) { frame_end_text(); }

/* $B284D6: makes the screen TitlePart ready; its frame is the next mode */
static void title_mode(void)
{
    clear_screen();
    clear_order_list();
    FadeBegun = 0;
    ScreenTime = 0;
    ASSUME(TitlePart <= 4);                     /* the list has five entries */
    switch (TitlePart) {
    case 0: setup_first_picture(); break;
    case 1: setup_title(); break;
    case 2: setup_scene(); break;
    case 3: setup_still_picture(); break;
    case 4: setup_end_text(); break;
    }
    cpu.x = 0x00B2;
    leave_to(0x808003);
}
NATIVE(0xB284D6, title_mode, LEAVE, A | X) { title_mode(); cpu.db = 0xB2; }
