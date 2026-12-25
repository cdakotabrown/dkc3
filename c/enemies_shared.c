/* What the enemies share: how they leave, how they are beaten, the second place of a swaying thing, and small helpers ($B68000-$B680DB, $B6840E-$B68450,
 * $B6F186-$B6F3FA, $B6F4E0-$B6F54B). docs/enemies.md. $B68000-$B68056 are jumps to these for other banks. */
#include "enemies.h"

/* ---- types that do nothing of their own, and the ends that most types share ---- */

NATIVE(0xB68057, idle_thing, OBJ, 0) { }                                                       /* types 000, 128 */

/* $B6805A: types 138, 278: something that only stands there (probably a picture drawn by other means) */
NATIVE(0xB6805A, standing_thing, OBJ, 0) { this_object(); leave_if_away(); }

/* $B68061: types 270, 274 */
NATIVE(0xB68061, moving_picture, OBJ, 0) { entered_object(); run_movement(); run_animation(); leave_if_away(); }
/* $B68065: types 268, 26C */
NATIVE(0xB68065, animated_picture, OBJ, 0) { this_object(); run_animation(); leave_if_away(); }
/* $B6806C, $B68073, $B6807A: types 060, 064; 008; 00C: an animation that ends by itself (probably) */
NATIVE(0xB6806C, short_animation, OBJ, 0)   { entered_object(); run_animation(); }
NATIVE(0xB68073, short_animation_2, OBJ, 0) { entered_object(); run_animation(); }
NATIVE(0xB6807A, short_animation_3, OBJ, 0) { entered_object(); run_animation(); }

/* $B6F231 */
void leave_or_animate(void) { if (!leave_if_away()) run_animation(); }
NATIVE(0xB6F231, leave_or_animate, OBJ, 0) { leave_or_animate(); }

/* $B6BF79: is gone as soon as it is out of the picture */
void remove_or_animate(void) { if (!remove_if_away()) run_animation(); }
NATIVE(0xB6BF79, remove_or_animate, OBJ, 0) { remove_or_animate(); }

/* ---- being beaten ---- */

/* $B68085: from now on it only shows `animation`: it will not come back, is drawn in front of everything, and nothing can touch it */
void begin_defeat(u16 animation)
{
    start_animation(animation);
    original(0xBBAD15, RTL);                                /* forget_place(); its carry flag is handed on to the callers */
    u16 o = this_object();
    OBJ_PLACE(o) = 0;
    OBJ_PLACE_FLAGS(o) = 5;
    OBJ_ATTR(o) |= ATTR_PRIORITY;
    OBJ_ORDER(o) = 0xF4;
    OBJ_COLLIDES(o) = 0;
}
NATIVE(0xB68085, begin_defeat, RTS, X | C) { begin_defeat(cpu.a); cpu.x = CurObject; }
NATIVE(0xB68081, begin_defeat_far, RTL, X | C) { begin_defeat(cpu.a); cpu.x = CurObject; }

/* $B680A9: up, and to the side that OtherObject looks to: who has beaten it */
void throw_off(void)
{
    EnemiesToBeat--;
    u16 speed = looks_left(known_object(OtherObject)) ? -0x100 : 0x100;             /* whoever struck it: a sender is always an object (strike() writes it) */
    u16 o = this_object();
    OBJ_XTARGET(o) = OBJ_XSPEED(o) = speed;
    OBJ_YSPEED(o) = -0x800;
    OBJ_MOVEMENT(o) = 4;
}
NATIVE(0xB680A9, throw_off, RTS, X | C) { throw_off(); cpu.x = CurObject; }
NATIVE(0xB680A5, throw_off_far, RTL, X | C) { throw_off(); cpu.x = CurObject; }

/* $B680C9: falls with the numbers of the first kind in the table until it is out of the picture */
#define FALLING_CONSTANTS rom16(0xFF1BC2)
void fall_away(void)
{
    OBJ_CONSTANTS(this_object()) = FALLING_CONSTANTS;
    if (is_away()) remove_object_one_slot();
}
NATIVE(0xB680C9, fall_away, OBJ, 0) { fall_away(); }

/* $B6878B: the original also throws away the return address of the routine that asks for the contact, so that the object's routine is over */
void be_beaten(u16 state, u16 animation)
{
    OBJ_STATE(CurObject) = state;
    begin_defeat(animation);
    throw_off();
    fall_away();
}

/* $B696A0: the state after it: flies up and falls. Many types jump there */
void beaten_flies(void) { run_movement(); run_animation(); fall_away(); }
NATIVE(0xB696A0, beaten_flies, OBJ, 0) { beaten_flies(); }

/* ---- two places: where it is drawn (OBJ_X, OBJ_Y) and where it would be without what pushes it down or aside (+2C, +32) ---- */
#define SPLIT_X(o) OBJ_2C(o)
#define SPLIT_Y(o) OBJ_32(o)

/* $B6840E */
void split_place(void)
{
    u16 o = this_object();
    OBJ_X_BEFORE(o) = SPLIT_X(o) = OBJ_X(o);
    OBJ_Y_BEFORE(o) = SPLIT_Y(o) = OBJ_Y(o);
    OBJ_VISIBLE(o) = (OBJ_VISIBLE(o) & HIDDEN) | 0x8001;
    OBJ_58(o) = 0;
}
NATIVE(0xB6840E, split_place, RTL, X) { split_place(); cpu.x = CurObject; }

static void move_at_split_place(u16 o)
{
    OBJ_X(o) = SPLIT_X(o);
    OBJ_Y(o) = SPLIT_Y(o);
    run_movement();
    u16 x = OBJ_X(o), y = OBJ_Y(o);
    OBJ_X(o) = SPLIT_X(o); SPLIT_X(o) = x;
    OBJ_Y(o) = SPLIT_Y(o); SPLIT_Y(o) = y;
}

/* $B68429: the movement program moves the second place; the object is where that was a frame before */
void move_split_place(void)
{
    u16 o = this_object();
    OBJ_X_BEFORE(o) = OBJ_X(o);
    OBJ_Y_BEFORE(o) = OBJ_Y(o);
    move_at_split_place(o);
}
NATIVE(0xB68429, move_split_place, RTS, X) { move_split_place(); cpu.x = CurObject; }

/* $B68450: the same, but the place before is written afterwards, for a program that changes it (probably) */
void move_split_place_keep(void)
{
    u16 o = this_object();
    u16 x = OBJ_X(o), y = OBJ_Y(o);
    move_at_split_place(o);
    OBJ_Y_BEFORE(o) = y;
    OBJ_X_BEFORE(o) = x;
}
NATIVE(0xB68450, move_split_place_keep, RTS, X) { move_split_place_keep(); cpu.x = CurObject; }

/* ---- where things are ---- */

/* $B6F186: inside the picture or up to 16 pixels outside */
bool on_screen(u16 o)
{
    return (u16)(OBJ_X(o) - CameraX + 0x10) < 0x110 && (u16)(OBJ_Y(o) - CameraY + 0x10) < 0x110;
}
NATIVE(0xB6F186, on_screen, RTL, X | Y | C) { cpu.c = !on_screen(known_object(cpu.x)); }                  /* all callers pass an object */

/* $B6F1A3: asks the Kong that was found for action $2A, and says in GameFlags2 which of the two it is */
void ask_kong_2A(void)
{
    GameFlags2 |= OtherObject == ActiveKong ? 0x0002 : 0x0006;
    ask_kong_action(0x2A);
}
NATIVE(0xB6F1A3, ask_kong_2A, RTS, X) { u16 x = cpu.x; ask_kong_2A(); cpu.x = x; }

/* $B6F1BD: is there a Kong in the box loaded last that can be taken? The box and who searches were set before. */
bool find_kong_in_box(void)
{
    test_is_known();
    cpu.a = 0x20;
    original(W16(0x1864) | (u32)W8(0x1866) << 16, RTL);
    if (!cpu.c) return false;
    if (FoundFlags & 4) return true;
    return (FoundFlags & 1) && !(OBJ_ANIM_FLAGS(OtherObject) & 0x4000);
}
NATIVE(0xB6F1BD, find_kong_in_box, RTL, X | C) { cpu.c = find_kong_in_box(); cpu.x = CurObject; }

/* the two boxes of the last comparison: $D0-$D6 the other's, $D8-$DE this one's; left, top, right, bottom */
#define OtherLeft   W16(0x00D0)
#define OtherTop    W16(0x00D2)
#define OtherRight  W16(0x00D4)
#define OtherBottom W16(0x00D6)
#define OwnLeft     W16(0x00D8)
#define OwnTop      W16(0x00DA)
#define OwnRight    W16(0x00DC)
#define OwnBottom   W16(0x00DE)
#define HitLeft     W16(0x1830)      /* the box loaded last */
#define HitTop      W16(0x1832)
#define HitRight    W16(0x1834)
#define HitBottom   W16(0x1836)

/* $B6F1EA: does the fixed box `box`, laid on this object, meet the box of `other`? Like $BEC003, which takes this object's own box. */
bool touches_with_box(u16 other, u16 box)
{
    u16 o = CurObject;
    OtherObject = CurObject = other;
    load_hit_box();
    want_own_box();                             /* to $D0 */
    CurObject = o;
    fixed_hit_box(box);
    if (OtherRight < HitLeft || HitRight < OtherLeft) return false;
    OwnRight = HitRight;                        /* so far it is written even when they do not meet */
    if (HitBottom < OtherTop) return false;
    OwnBottom = HitBottom;
    if (OtherBottom < HitTop) return false;
    OwnLeft = HitLeft;
    OwnTop = HitTop;
    return true;
}
NATIVE(0xB6F1EA, touches_with_box, RTL, X | Y | C)
{
    this_object(); known_object(cpu.y);         /* the caller has just checked that there is one */
    cpu.c = touches_with_box(cpu.y, cpu.a); cpu.x = CurObject; cpu.y = OtherObject;
}

/* $B6F272 */
void put_at_same_place(u16 o, u16 other) { OBJ_X(other) = OBJ_X(o); OBJ_Y(other) = OBJ_Y(o); }
NATIVE(0xB6F272, put_at_same_place, RTL, X | Y) { put_at_same_place(known_object(cpu.x), other_object(cpu.y)); }       /* 0: a barrel without its runner writes to $12 and $16 */

/* $B6F327: false when it is closer than AimX, AimY to the point: two words, x and y, at the address `point` */
bool far_from_point(u16 o, u16 point)
{
    return magnitude(W16(point) - OBJ_X(o)) >= AimX || magnitude(W16(point + 2) - OBJ_Y(o)) >= AimY;
}
NATIVE(0xB6F327, far_from_point, RTS, X | C)
{
    ASSUME(cpu.y < 0x1F00);                     /* two fields of the object, +60 and +62 */
    cpu.c = far_from_point(known_object(cpu.x), cpu.y);
}

/* $B6F3AB: is `other` inside the area? `area` = the address of four words: left, right, top, bottom. Then AimX tells on which side of this object it is:
 * bit 0 = to the right, bit 1 = below (or level with it). */
bool object_in_box(u16 area, u16 other)
{
    AimX = 0;
    if (OBJ_X(other) < W16(area) || OBJ_X(other) >= W16(area + 2) || OBJ_Y(other) < W16(area + 4) || OBJ_Y(other) >= W16(area + 6)) return false;
    AimX = (OBJ_Y(other) >= OBJ_Y(CurObject)) << 1 | (OBJ_X(other) >= OBJ_X(CurObject));
    return true;
}
NATIVE(0xB6F3AB, object_in_box, RTL, X | Y | C)
{
    ASSUME(cpu.a < 0x1F00);                     /* scratch words or variables of a level */
    this_object();
    cpu.c = object_in_box(cpu.a, known_object(cpu.y)); cpu.x = CurObject;
}

/* ---- facing and speed ---- */

/* $B6F23E */
void set_priority(u16 o, u16 priority) { OBJ_ATTR(o) = (OBJ_ATTR(o) & ~ATTR_PRIORITY) | (priority & ATTR_PRIORITY); }
NATIVE(0xB6F23E, set_priority, RTS, X | Y | C) { set_priority(known_object(cpu.x), cpu.a); }

/* $B6F262: the target speed is turned to the side it looks to */
void target_follows_facing(u16 o) { if (((OBJ_ATTR(o) ^ OBJ_XTARGET(o)) << 1) & 0x8000) OBJ_XTARGET(o) = negate(OBJ_XTARGET(o)); }
NATIVE(0xB6F262, target_follows_facing, RTS, X | Y | C) 
{
    cpu.c = (OBJ_ATTR(known_object(cpu.x)) ^ OBJ_XTARGET(cpu.x)) >> 15;     /* the shift that puts bit 14 on top; some callers add with it */
    target_follows_facing(cpu.x);
}

/* $B6F284 */
void look_at_kong(u16 o)
{
    if (OBJ_X(o) < OBJ_X(ActiveKong)) OBJ_ATTR(o) &= ~ATTR_FLIP_X;
    else OBJ_ATTR(o) |= ATTR_FLIP_X;
}
NATIVE(0xB6F284, look_at_kong, RTS, X | Y | C) 
{
    cpu.y = known_object(ActiveKong);
    cpu.c = OBJ_X(known_object(cpu.x)) >= OBJ_X(cpu.y);
    look_at_kong(cpu.x);
}

/* $B6F29D, $B6F2A5 */
void flip_x(u16 o) { OBJ_ATTR(o) ^= ATTR_FLIP_X; }
void flip_y(u16 o) { OBJ_ATTR(o) ^= ATTR_FLIP_Y; }
NATIVE(0xB6F29D, flip_x, RTS, 0) { flip_x(known_object(cpu.x)); }
NATIVE(0xB6F2A5, flip_y, RTS, 0) { flip_y(known_object(cpu.x)); }

/* $B6F2B1, $B6F2C9: at most `limit` in either direction */
static u16 limited(u16 speed, u16 limit)
{
    if (minus(speed)) return negate(limit) >= speed ? negate(limit) : speed;
    return limit >= speed ? speed : limit;
}
void limit_x_speed(u16 o, u16 limit) { OBJ_XSPEED(o) = limited(OBJ_XSPEED(o), limit); }
void limit_y_speed(u16 o, u16 limit) { OBJ_YSPEED(o) = limited(OBJ_YSPEED(o), limit); }
NATIVE(0xB6F2B1, limit_x_speed, RTS, X | Y) { cpu.y = OBJ_XSPEED(known_object(cpu.x)); limit_x_speed(cpu.x, cpu.a); }       /* Y: the speed before */
NATIVE(0xB6F2C9, limit_y_speed, RTS, X | Y | C) 
{
    u16 speed = cpu.y = OBJ_YSPEED(known_object(cpu.x));
    cpu.c = (minus(speed) ? negate(cpu.a) : cpu.a) >= speed;
    limit_y_speed(cpu.x, cpu.a);
}
NATIVE(0xB6F2AD, limit_x_speed_far, RTL, X | Y) { cpu.y = OBJ_XSPEED(known_object(cpu.x)); limit_x_speed(cpu.x, cpu.a); }
NATIVE(0xB6F2C5, limit_y_speed_far, RTL, Y) { cpu.y = OBJ_YSPEED(known_object(cpu.x)); limit_y_speed(cpu.x, cpu.a); }

/* ---- groups: things of a level's list that belong together ---- */

/* $B6F2DD: index into a table of words; groups count from 1 */
u16 group_index(u16 o) { return ((swap_bytes(OBJ_PLACE_FLAGS(o)) & 0x1F) - 1) * 2; }
NATIVE(0xB6F2DD, group_index, RTS, A | X | Y) { cpu.a = group_index(this_object()); cpu.x = CurObject; }

/* $B6F2E8: the first thing of this object's group that is there now and is of this type; 0 = none */
u16 find_in_group(u16 type)
{
    AimX = type;
    u16 list = W16((u16)(group_index(this_object()) + GroupTable));
    for (u16 place; (place = W16(list)) != 0; list += 2) {
        u16 state = W16(PLACE_STATE + (u16)((place - 1) * 2));
        u16 object = state & 0x1FFF;
        if (!minus(state) && object != 0 && word_after(0x00, object) == type) return object;      /* its OBJ_TYPE; an invented $1FFF reads past low memory */
    }
    return 0;
}
static u16 end_of_group(void) { u16 list = W16((u16)(group_index(this_object()) + GroupTable)); while (W16(list) != 0) list += 2; return list; }
NATIVE(0xB6F2E8, find_in_group, RTS, X | Y | Z)
{
    cpu.y = find_in_group(cpu.a);
    cpu.x = cpu.y != 0 ? CurObject : end_of_group();
    cpu.z = cpu.y == 0;
}

/* $B6F348: number n in a row of bits: the bit, and which byte it is in */
#define BIT_MASKS 0xF361
u16 bit_of(u16 n, u16 *byte) { *byte = n >> 3; return b6w(BIT_MASKS + (n & 7) * 2); }
NATIVE(0xB6F348, bit_of, RTS, A | X | Y | C) { u16 byte; cpu.c = cpu.a >> 2 & 1; cpu.a = bit_of(cpu.a, &byte); cpu.y = byte; }
/* $B6F359: only the mask, for the number in Y. $B68003 leads here for the other banks, but it ends with `rts`: nobody calls it from there, and
 * nobody could with a `jsl`. */
NATIVE(0xB6F359, mask_of_bit, RTS, A | Y | C) { cpu.c = cpu.y >> 15; cpu.y *= 2; cpu.a = word_after(BIT_MASKS >> 8, ((u32)cpu.db << 16 | BIT_MASKS) + cpu.y); }
NATIVE(0xB68003, enter_mask_of_bit, RTS, A | Y | C) { native_mask_of_bit(); }

/* ---- something that is made again and again: so many, one every so many frames, then a pause ----
 * +5C left of this round, +5D of a round, +5E frames until the next, +5F frames between two, +60 the pause, +62 left of the pause */
#define TIMER_LEFT(o)     W8((o) + 0x5C)
#define TIMER_ROUND(o)    W8((o) + 0x5D)
#define TIMER_FRAMES(o)   W8((o) + 0x5E)
#define TIMER_BETWEEN(o)  W8((o) + 0x5F)

/* type 484 has these fields 16 bytes lower and passes its address - 16 */
static u16 timer_of(u16 o) { ASSUME(is_object(o) || is_object(o + 0x10)); return o; }

/* $B6F371: from the level's list come the numbers in +5C and +5E */
void start_spawn_timer(u16 o)
{
    TIMER_ROUND(o) = TIMER_LEFT(o);
    TIMER_BETWEEN(o) = TIMER_FRAMES(o);
    TIMER_FRAMES(o) = 1;
}
NATIVE(0xB6F371, start_spawn_timer, RTS, X | Y) { start_spawn_timer(timer_of(cpu.x)); }

/* $B6F381: once per frame; true = now */
bool spawn_timer(u16 o)
{
    if (OBJ_62(o) != 0) { OBJ_62(o)--; return false; }
    if (--TIMER_FRAMES(o) != 0) return false;
    TIMER_FRAMES(o) = TIMER_BETWEEN(o);
    if (--TIMER_LEFT(o) == 0) {
        TIMER_LEFT(o) = TIMER_ROUND(o);
        TIMER_FRAMES(o) = 1;
        OBJ_62(o) = OBJ_60(o);
    }
    return true;
}
NATIVE(0xB6F381, spawn_timer, RTS, X | Y | C) { cpu.c = spawn_timer(timer_of(cpu.x)); }

/* ---- others ---- */

/* $B6F3EB: removes another object, with what it holds */
void remove_known_object(u16 other)
{
    u16 o = CurObject;
    CurObject = other;
    remove_object();
    CurObject = o;
}
NATIVE(0xB6F3EB, remove_known_object, RTS, X) { known_object(cpu.y); remove_known_object(cpu.y); cpu.x = CurObject; }
NATIVE(0xB6F3E7, remove_known_object_far, RTL, X) { known_object(cpu.y); remove_known_object(cpu.y); cpu.x = CurObject; }

/* $B6F4E6: writes a line of the level's text into the map at $7EF580 in the middle of its 32 columns; `line` = index into the list of lines at $7EA7BA */
static void write_text_line(u16 line)
{
    Tmp1C = Tmp1E = 0;
    u16 text = W16((0xA7BA + line)) + 0xA9DE;
    W16(0x42) = 0xF580; W16(0x44) = 0x7E;
    Tmp20 = W16(0x0547) != 0 ? 0x3000 : 0x2000;             /* added to each letter: priority and palette */
    Tmp1A = W8(text);                             /* its first byte: how many lines it has (probably) */
    W16(0x42) += (u16)((u8)(5 - Tmp1A) << 8) >> 2;
    cpu.a = cpu.y = W16(0x42); cpu.x = text;
    original(0xB48006, RTL);
}
NATIVE(0xB6F4E0, write_text_line, RTL, 0) { u8 db = cpu.db; write_text_line(cpu.x); cpu.db = db; }

/* $B6F536: the map of that text is filled with blanks */
static void clear_text_map(void) { for (u16 i = 0; i < 0x102; i += 2) W16(0xF5C0 + i) = 0x2000; }
NATIVE(0xB6F536, clear_text_map, RTS, X) { clear_text_map(); cpu.x = 0xF6C0; }                     /* behind what `mvn` has read */
NATIVE(0xB6F532, clear_text_map_far, RTL, X) { clear_text_map(); cpu.x = 0xF6C0; }

/* ---- never seen running: nothing in the ROM calls their places in the jump table ($B68006, $B68009, $B6800F) ---- */

/* $B69232: a multiple of 16 below n (n: a multiple of 16) */
static u16 random_step_of_16(u16 n) { return random_below(n >> 4, n >> 3 & 1) << 4; }
NATIVE(0xB69232, random_step_of_16, RTL, A | X) { cpu.a = random_step_of_16(cpu.a); }

/* $B6F3DA */
static void remember_place(u16 o) { W16(0x1C31) = OBJ_X(o); W16(0x1C2F) = OBJ_Y(o); }
NATIVE(0xB6F3DA, remember_place, RTL, X) { remember_place(this_object()); cpu.x = CurObject; }

/* $B6F3F8: strike() of c/engine_contact.c without the puff: the message goes to the first object of the kinds in `mask` that the box meets */
static bool strike_silently(u16 mask, u16 message)
{
    W16(0x003E) = message;
    if (!find_touching(mask)) return false;
    u16 o = CurObject, other = known_object(OtherObject);
    OBJ_MESSAGE(other) |= message;
    OBJ_SENDER(other) = ((((OBJ_ATTR(o) ^ OBJ_XSPEED(o)) & 0x4000) ^ OBJ_XSPEED(o)) & 0xC000) + o - STATUS_BLOCK;
    return true;
}
NATIVE(0xB6F3F8, strike_silently, RTL, X | C) { this_object(); cpu.c = strike_silently(cpu.a, cpu.y); cpu.x = CurObject; }
