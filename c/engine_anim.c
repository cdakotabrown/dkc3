/* The object engine, part 8: animation ($B9A000-$B9A594). docs/objects.md
 * An animation is a script in bank $F9; the table at $F90100 has 4 bytes for each: the script's address and flags for OBJ_ANIM_FLAGS. A script
 * is a row of entries of 3 bytes: how long (a byte, in frames) and which picture (a word, for OBJ_FRAME). A first byte from $80 is a command
 * with its own arguments. The object keeps: +40 the animation's number, +46 the place in the script, +42 the time that is left (1/256 frames),
 * +44 how much time a frame takes away ($100), +48 a routine of bank $B9 that is called after every step (or 0).
 * The original's code is in bank $B9 and has the script's bank in DB while it reads; routines named by a script are called with DB = $B9. */
#include "game.h"
#include "object.h"
#include "engine.h"
#include "engine_ground.h"
#include "engine_anim.h"

enum { NO_ROUTINE = 0xA225 };       /* a bare `rts` in bank $B9 (the end of $B9A221) */
enum { SCRIPTS = 0xF90000, ANIMATIONS = 0xF90100, CODE = 0xB90000, SECOND_KONGS = 0x0087, FIRST_KONG_ANIMATION = 0x1480, ANIMATION_COUNT = 877 };
#define OBJ_ANIM_NUMBER(o)  W16((o) + 0x40)
#define OBJ_ANIM_TIME(o)    W16((o) + 0x42)
#define OBJ_ANIM_SPEED(o)   W16((o) + 0x44)
#define OBJ_ANIM_AT(o)      W16((o) + 0x46)
#define OBJ_ANIM_ROUTINE(o) W16((o) + 0x48)
#define Pointer    W16(0x0042)        /* scratch: the routine that is called, a limit */
#define Pointer2   W16(0x0044)
#define Slowed     W16(0x00F8)        /* not 0 (the name DeepWater in the listing is the same word): animations run at three quarters of their speed */
#define Held       W16(0x186B)        /* an object that the Kong holds, or 0; $186D/$186F: where it is held */
#define Rider      W16(0x007C)        /* not 0: $188D/$188F get a place, too */

static u8  script8(u16 at)  { return rom8(SCRIPTS + at); }
static u16 script16(u16 at) { ASSUME(at != 0xFFFF); return rom16(SCRIPTS + at); }

/* the routines of other areas, still the original's */
static u16 random_number(void) { original(0x808018, RTL); return cpu.a; }
static void play_sound(u16 sound) { cpu.a = sound; original(0xB28012, RTL); }

/* A routine of bank $B9 that a script names. The original has the script's place and its data bank on the stack while it runs, and such a
 * routine may change the place there ($B9A221): so both are put there. Returns the place as it is afterwards. */
static bool is_called_routine(u16 a);
static u16 call_routine(u16 routine, u16 a, u16 at)
{
    ASSUME(is_called_routine(routine));
    push16(at); push8(0xF9);
    cpu.db = 0xB9; cpu.a = a; cpu.x = CurObject; cpu.y = at; cpu.c = 0; set_nz(at);      /* the flags as the original has them here */
    original(CODE + routine, RTS);
    cpu.db = pull8();
    return pull16();
}

typedef enum { STEP_DONE, STEP_HANDED_OVER } Step;

static Step set_animation_step(u16 number);
static Step set_kong_animation_step(u16 number);

/* The original has no end when a Kong is carried while an animal is ridden (or MountType is no animal): the routines after a step $B9A833
 * and $B9A6F0 set an animation that calls them again, until the stack is gone (seen with invented values: the return addresses reach
 * $0074-$0081). Not reached in play, kongs gives the reasons at animation_ends() in c/kong_calls.h. Asked wherever a step can end. */
static bool animal_animations_end(void)
{
    u16 kind = W16(0x007E) - 0x0234, carried = W16(0x186B);          /* MountType; what the active Kong carries */
    return W16(0x007E) == 0 || (kind <= 12 && kind % 4 == 0 && carried != 0x0878 && carried != 0x08E6);
}

/* The routines that OBJ_ANIM_ROUTINE can hold: those that command $85 of the scripts names, all 99 of them. Found by reading every script of
 * the table $F90100 (877 animations, 790 scripts) from its start to the next script's start, command after command, also behind jumps and
 * ends: some parts are entered only by code that moves OBJ_ANIM_AT (animation $3B's part at $3FEA with $B66F; seen in level 123), so
 * following the jumps alone misses them (it gave 96). $B2FF is also put there by the routine $B2E7 itself ($B9B2F5). Nothing else in bank
 * $B9 writes +48; the other banks' writes are types that use +48 for something else. Any other address is not a routine, and what the
 * processor does there is not this routine's business. */
static const u16 after_step_routines[] = {
    0xA5E3, 0xA65D, 0xA6A0, 0xA6C7, 0xA833, 0xAA07, 0xAA15, 0xAA24, 0xAAEE, 0xAAFA, 0xAB24, 0xAB97, 0xABA2, 0xAC04, 0xAC15, 0xACA9,
    0xACD1, 0xAD36, 0xAD41, 0xADAA, 0xADC7, 0xB0A2, 0xB1CC, 0xB1D1, 0xB20C, 0xB21B, 0xB2A5, 0xB2E7, 0xB2FF, 0xB473, 0xB487, 0xB49A,
    0xB4D0, 0xB514, 0xB525, 0xB547, 0xB55C, 0xB592, 0xB667, 0xB66F, 0xB690, 0xB698, 0xB841, 0xB8D5, 0xB933, 0xBA23, 0xBA43, 0xBA52,
    0xBA5E, 0xBA96, 0xBA9C, 0xBAA2, 0xBAA8, 0xBAAE, 0xBB46, 0xBB5A, 0xBB66, 0xBB6C, 0xBB72, 0xBB78, 0xBB7E, 0xBB8A, 0xBB96, 0xBBA9,
    0xBBCF, 0xBBDA, 0xBBEA, 0xBBEF, 0xBBF4, 0xBBF9, 0xBBFE, 0xBC03, 0xBC08, 0xBC0D, 0xBC17, 0xBC1C, 0xBC26, 0xBC30, 0xBC35, 0xBC3A,
    0xBC3F, 0xBC47, 0xBC4C, 0xBC51, 0xBC5B, 0xBC60, 0xBC6A, 0xBC6F, 0xBC74, 0xBC98, 0xBC9D, 0xBCA5, 0xBCB7, 0xBD14, 0xBD33, 0xBDD7,
    0xBEA9, 0xBF05, 0xBF37,
};
/* The routines that command $80 names: 23, found by the same reading (five more words there are not in bank $B9's code and stand in parts
 * that are data read as a script: $068A, $088A, $2805, $2D05, $6C8D) */
static const u16 wait_routines[] = {
    0xA1B7, 0xA96D, 0xA97B, 0xA99A, 0xA9B3, 0xA9BA, 0xA9C1, 0xA9CB, 0xA9F5, 0xAA6C, 0xAD9E, 0xB08A, 0xB3D2, 0xB582, 0xB662, 0xB68B,
    0xB85B, 0xB879, 0xB8FF, 0xB94D, 0xB9C4, 0xBA29, 0xBA6A,
};
/* The routines that the commands $81, $83, $84 and $86 name: 155, by the same reading. They return with `rts`. A place in the script that is
 * none (seen with an invented one: $CE2D, where bytes read as command $84 name $E201) makes the processor run something that is no routine. */
static const u16 called_routines[] = {
    0xA59B, 0xA5A0, 0xA5BC, 0xA5DE, 0xA5E0, 0xA602, 0xA607, 0xA60B, 0xA620, 0xA683, 0xA6F2, 0xA8A7, 0xA8B0, 0xA91E, 0xA928, 0xA931,
    0xA93C, 0xA94F, 0xA962, 0xA983, 0xAA34, 0xAA3F, 0xAA84, 0xAAA4, 0xAB12, 0xAB2F, 0xAB3F, 0xAB62, 0xABC0, 0xABC8, 0xABCD, 0xABD2,
    0xABE6, 0xABF7, 0xAC31, 0xAC95, 0xAD05, 0xAD21, 0xAD28, 0xAD2F, 0xAD6C, 0xADD2, 0xADFB, 0xAEAD, 0xAEC5, 0xAF6E, 0xAF9C, 0xAFA4,
    0xAFB4, 0xAFCD, 0xAFD8, 0xAFDF, 0xAFE7, 0xB000, 0xB015, 0xB03C, 0xB063, 0xB0BD, 0xB0C3, 0xB1E4, 0xB1EF, 0xB1FE, 0xB22F, 0xB2D4,
    0xB30C, 0xB312, 0xB31D, 0xB327, 0xB335, 0xB340, 0xB359, 0xB372, 0xB399, 0xB3B3, 0xB3BE, 0xB3FD, 0xB413, 0xB41B, 0xB423, 0xB43A,
    0xB45E, 0xB4DF, 0xB4EA, 0xB50D, 0xB533, 0xB57B, 0xB837, 0xB84C, 0xB88A, 0xB8E8, 0xB8F4, 0xB90D, 0xB914, 0xB921, 0xB927, 0xB92D,
    0xB93F, 0xB957, 0xB963, 0xB969, 0xB98A, 0xB99A, 0xB9A2, 0xB9D2, 0xB9D9, 0xBA37, 0xBA7A, 0xBA89, 0xBB02, 0xBB0E, 0xBB14, 0xBB19,
    0xBB1E, 0xBB23, 0xBB3E, 0xBB4C, 0xBB4F, 0xBB54, 0xBB60, 0xBBAF, 0xBBC3, 0xBBC6, 0xBBC9, 0xBC21, 0xBC42, 0xBC79, 0xBC83, 0xBCA0,
    0xBD9B, 0xBDA8, 0xBDB1, 0xBDC0, 0xBDC8, 0xBE03, 0xBE0C, 0xBE11, 0xBE18, 0xBE25, 0xBE2F, 0xBE45, 0xBE54, 0xBE6B, 0xBE7B, 0xBE85,
    0xBE88, 0xBE8B, 0xBE93, 0xBE9B, 0xBEC3, 0xBED4, 0xBEDC, 0xBEEA, 0xBEF3, 0xBEFC, 0xBEFF,
};
static bool is_wait_routine(u16 a)
{
    for (unsigned i = 0; i < sizeof wait_routines / sizeof wait_routines[0]; i++) if (wait_routines[i] == a) return true;
    return false;
}
static bool is_called_routine(u16 a)
{
    for (unsigned i = 0; i < sizeof called_routines / sizeof called_routines[0]; i++) if (called_routines[i] == a) return true;
    return false;
}
bool is_after_step_routine(u16 a)
{
    for (unsigned i = 0; i < sizeof after_step_routines / sizeof after_step_routines[0]; i++) if (after_step_routines[i] == a) return true;
    return false;
}

/* $B9A13B: the object's own routine, after every step */
static void after_step(u16 o)
{
    cpu.a = OBJ_ANIM_ROUTINE(o); cpu.x = o;
    if (cpu.a == 0) return;
    ASSUME(is_after_step_routine(cpu.a));
    u8 db = cpu.db;
    push8(db); push16(o);
    Pointer = cpu.a;
    cpu.db = 0xB9; set_nz(cpu.a);
    original(CODE + Pointer, RTS);
    cpu.x = pull16();
    cpu.db = pull8();
}

/* $B9A13A: the end of a step */
static Step leave_script(u16 o, u16 at, bool carry) { cpu.y = at; cpu.c = carry; cpu.db = pull8(); after_step(o); return STEP_DONE; }

/* time is added; true: the entry's time has come (the time left is not negative) */
/* Routines that scripts name ask the ground (seen: $B9ADFB puts a thing beside the Kong). The level's two pointers are what the loading
 * put there, or nothing yet; an invented one runs bytes of bank $B7 that are no routine, and those read the stack. */
/* What the Kong carries ($186B) is nothing or a block. The scripts of a Kong that carries write its fields (command $96 here, the
 * routines of c/anims_carry.c, which ask the same): with an address in the stack page (invented: $01EC, animation $53) that is the
 * stack. It is asked where the value is used, not when an animation begins: a script may set $186B before anything reads it (the
 * Kong's animation $3C in the replay an_kong37), and the checker fills such a word with junk before the C runs. */
bool held_is_sane(void) { return Held == 0 || (Held >= 0x0200 && Held < 0x1F00); }
static bool ground_is_sane(void) { return (W16(0x1963) == 0 && W16(0x1965) == 0) || ground_routines_exist(); }

/* The first byte of an entry or command. The original takes it as the high byte of the word one byte before the place, and at place 0
 * that word begins at $F9FFFF, so the byte is $FA0000: not the script's bank. It happens: an object that never got an animation (+46 = 0)
 * and is animated all the same (type $318 in the ending with the cast, replay end_cast, logic frame 5235) takes its time from there and
 * the word at $F90001 as its picture, which is no picture's number; from then on it reads the table at $F90003 as a script. */
static u8 first8(u16 at) { return at == 0 ? rom8(0xFA0000) : script8(at); }
static bool add_time(u16 o, u16 at) { OBJ_ANIM_TIME(o) += first8(at) << 8; return !(OBJ_ANIM_TIME(o) & 0x8000); }
/* the carry of that addition, which the original leaves to its caller */
static bool time_carry(u16 o, u16 at) { return OBJ_ANIM_TIME(o) < (u16)(first8(at) << 8); }

/* $B9A11A: the script from `at` until an entry or a command ends the step. The caller's data bank is on the stack (as the original has it). */
static Step run_script(u16 o, u16 at)
{
    cpu.db = 0xF9;
    for (;;) {
        ASSUME(o >= 0x0200 && o < 0x1F00 && at < 0xFFE0);
        u8 first = first8(at);
        if (first < 0x80) {                                   /* an entry: time, picture */
            if (!add_time(o, at)) { at += 3; continue; }
            OBJ_FRAME(o) = script16(at + 1);
            OBJ_ANIM_AT(o) = at + 3;
            return leave_script(o, at + 3, time_carry(o, at));
        }
        ASSUME(first <= 0x9A);
        u16 args = at + 1;
        switch (first) {
        case 0x80: {
            /* Wait: a routine decides. It does not return: it jumps to $B9A1B0 (go on behind this command) or to $B9A1B7 (the time left
             * becomes 0 and the step ends; +46 was not moved, so the command is asked again at the next step). Until those routines are C,
             * the rest of this step is the original's: its stack is rebuilt (the data bank that the caller had, the script's, the place).
             * The routines (all in bank $B9, none in C yet): they end at $B9A975/78, $B9A9AD/B0, $B9A9B7, $B9A9BE, $B9A9C8, $B9A9F2,
             * $B9AA04, $B9AA7E/81, $B9B09C/9F, $B9B58C/8F, $B9B6C5, $B9B6CE, $B9B6D9, $B9B855/58, $B9B864, $B9B880, $B9B907/0A,
             * $B9B951/54, $B9B9CC/CF, $B9BA31/34. */
            Pointer = script16(args);
            u16 next = args + 2;
            if (Pointer == 0xA1B7) {
                /* $B9A1B7 itself as the routine: wait for ever. It is the end that the other routines jump to: it takes the place and the
                 * script's bank off the stack, the time left becomes 0 and the step ends; +46 stays on this command. */
                o = CurObject;
                ASSUME(o >= 0x0200 && o < 0x1F00);
                OBJ_ANIM_TIME(o) = 0;
                return leave_script(o, next, false);
            }
            ASSUME(is_wait_routine(Pointer));                 /* seen with an invented place in the script: $3C02, no code */
            /* The handed-over rest ends with the object's routine after the step ($B9A13B). That call is kept for the C: meanwhile the
             * field names a bare `rts` ($B9A225), which the original calls instead. If the rest does not write the field (command $85, or a
             * new animation, which clears it), the object's own routine is put back and called here, as after every other step. Without
             * this an address that is no routine was run by the rest before anybody could ask (seen with an invented $A067, which sets an
             * animation and so clears the field again; $B9EA: `adc ($18,s),y`). */
            u16 kept = OBJ_ANIM_ROUTINE(o);
            if (kept != 0) OBJ_ANIM_ROUTINE(o) = NO_ROUTINE;  /* without a routine the original calls nothing, and $42 stays as the rest left it */
            u8 stack[4] = { pull8(), 0xF9, next >> 8, next & 0xFF };      /* the caller's data bank comes off and goes back above the return */
            cpu.a = Pointer; cpu.x = o; cpu.y = next; cpu.db = 0xB9; cpu.c = 0; set_nz(next);
            original_pushed(CODE + Pointer, RTL, stack, 4);
            bool untouched = kept != 0 && OBJ_ANIM_ROUTINE(o) == NO_ROUTINE;
            if (untouched) OBJ_ANIM_ROUTINE(o) = kept;
            ASSUME(CurObject == o);                           /* the reader takes the object from there again; no wait routine was seen changing it */
            if (untouched) after_step(o);
            else ASSUME(OBJ_ANIM_ROUTINE(o) == 0 || is_after_step_routine(OBJ_ANIM_ROUTINE(o)));      /* set by a command $85 of the rest */
            return STEP_HANDED_OVER;
        }
        case 0x81:                                            /* a routine decides: carry set = go to the address, clear = go on */
            Pointer = script16(args);
            at = call_routine(Pointer, Pointer, args + 2);
            o = CurObject;
            at = cpu.c ? script16(at) : at + 2;
            break;
        case 0x82: at = script16(args); break;                /* go to */
        case 0x83: case 0x84: {                               /* call a routine ($84: with a value in A); the step ends if it moved +46 itself */
            u16 a;
            Pointer = a = script16(args);
            at = args + 2;
            if (first == 0x84) { a = script16(at); at += 2; }
            OBJ_ANIM_AT(o) = at;
            at = call_routine(Pointer, a, at);
            o = CurObject;
            ASSUME(o >= 0x0200 && o < 0x1F00);
            if (at != OBJ_ANIM_AT(o)) { cpu.a = at; return leave_script(o, cpu.y, at >= OBJ_ANIM_AT(o)); }
            break;
        }
        case 0x85: OBJ_ANIM_ROUTINE(o) = script16(args); at = args + 2; break;      /* the routine after every step */
        case 0x86: case 0x88:                                 /* call a routine, then as $87 */
            Pointer = script16(args);
            args = call_routine(Pointer, Pointer, args + 2);
            /* fall through */
        case 0x87: case 0x89: {                               /* another animation; bit 15: one of the Kong's */
            u16 number = script16(args);
            cpu.db = pull8();
            return number & 0x8000 ? set_kong_animation_step(number & 0x7FFF) : set_animation_step(number);
        }
        case 0x8A:                                            /* 5 pictures further each time, up to a limit */
            OBJ_ANIM_TIME(o) += script8(args) << 8;
            OBJ_FRAME(o) += 5;
            at = args;
            if (OBJ_FRAME(o) >= script16(args + 1)) OBJ_ANIM_AT(o) = at = args + 3;
            if (!(OBJ_ANIM_TIME(o) & 0x8000)) return leave_script(o, at, false);
            at--;
            break;
        case 0x8B:                                            /* 5 pictures back each time, down to a limit */
            OBJ_ANIM_TIME(o) += script8(args) << 8;
            OBJ_FRAME(o) -= 5;
            at = args;
            if ((u16)(OBJ_FRAME(o) - 1) < script16(args + 1)) OBJ_ANIM_AT(o) = at = args + 3;
            if (!(OBJ_ANIM_TIME(o) & 0x8000)) return leave_script(o, at, at == args);
            at--;
            break;
        case 0x8C: {                                          /* go to a part of the script; the way back is kept in a field of the object */
            u16 field = o + script8(args);
            ASSUME(field < 0x1F00);
            W16(field) = args + 3;
            at = script16(args + 1);
            o = CurObject;
            break;
        }
        case 0x8D: {                                          /* and back */
            u16 field = o + script8(args);
            ASSUME(field < 0x1F00);
            at = W16(field);
            break;
        }
        case 0x8E:                                            /* a sound */
            cpu.db = 0xB9; cpu.y = args;
            play_sound(script16(args));
            cpu.db = 0xF9;
            o = CurObject;
            at = args + 2;
            break;
        case 0x8F:                                            /* +58, and bits of +26 */
            W16(o + 0x58) = script16(args);
            if (W16(o + 0x58) != 0) W16(o + 0x26) |= 0x8001;
            else {                                            /* never seen running */
                u16 bits = W16(o + 0x26) & 0xCFF0;
                if (bits < 0xCFF0) bits &= 0x4FF0;
                W16(o + 0x26) = bits;
            }
            at = args + 2;
            break;
        case 0x90:                                            /* an entry with two pictures: the second while bit 15 of OBJ_ANIM_FLAGS is set */
            OBJ_ANIM_TIME(o) = script8(args) << 8;
            OBJ_FRAME(o) = script16(OBJ_ANIM_FLAGS(o) & 0x8000 ? args + 3 : args + 1);
            OBJ_ANIM_AT(o) = args + 5;
            return leave_script(o, args, false);
        case 0x91: {                                          /* a value into a field of the object */
            u16 field = o + script16(args);
            ASSUME(field < 0x1F00);
            W16(field) = script16(args + 2);
            o = CurObject;
            at = args + 4;
            break;
        }
        case 0x92:                                            /* as $8A, with a second limit while bit 15 of OBJ_ANIM_FLAGS is set */
            OBJ_ANIM_TIME(o) += script8(args) << 8;
            Pointer = script16(OBJ_ANIM_FLAGS(o) & 0x8000 ? args + 3 : args + 1);
            OBJ_FRAME(o) += 5;
            at = args;
            if (OBJ_FRAME(o) >= Pointer) OBJ_ANIM_AT(o) = at = args + 5;
            if (!(OBJ_ANIM_TIME(o) & 0x8000)) return leave_script(o, at, false);
            at--;
            break;
        case 0x93: {                                          /* an entry by chance: a time between two bytes, one of several pictures */
            u16 chance = Pointer = random_number();
            reg8(0x4202, chance & 0xFF);
            reg8(0x4203, script8(args + 1) - script8(args));
            u16 time = (regr8(0x4217) | regr8(0x4218) << 8) + script16(args);
            o = CurObject;
            OBJ_ANIM_TIME(o) += (time & 0xFF) << 8;
            reg8(0x4202, W8(0x0043));
            reg8(0x4203, script8(args + 4));
            reg8(0x4202, regr8(0x4217));
            reg8(0x4203, 5);
            OBJ_FRAME(o) = script16(args + 2) + (regr8(0x4216) | regr8(0x4217) << 8);
            OBJ_ANIM_AT(o) = args + 5;
            return leave_script(o, args, false);
        }
        case 0x94: {                                          /* pictures up while bits of a byte are set, down while not (for the Kong: of the active Kong) */
            OBJ_ANIM_TIME(o) += script8(args) << 8;
            Pointer = script8(args + 3) + script16(args + 1);
            u16 whose = Pointer2 = CurObject == W16(0x04FD) ? W16(0x04F9) : CurObject;
            u16 field = script8(args + 4) + whose;
            ASSUME(field < 0x1F00);
            u16 frame;
            if (W16(field) & script16(args + 5) & 0x00FF) {
                frame = OBJ_FRAME(CurObject) + 5;
                if (frame > Pointer) frame = script16(args + 1);
            } else {
                frame = OBJ_FRAME(CurObject) - 5;
                if (frame < script16(args + 1)) frame = Pointer;
            }
            o = CurObject;
            OBJ_FRAME(o) = frame;
            OBJ_ANIM_AT(o) = args + 6;
            return leave_script(o, args, false);
        }
        case 0x95:                                            /* an entry that also says where the active Kong holds a thing */
            if (!add_time(o, args)) { at = args + 7; break; } /* never seen running */
            OBJ_FRAME(o) = script16(args + 1);
            if (Held != 0 && o == W16(0x04F9)) { W16(0x186D) = script16(args + 3); W16(0x186F) = script16(args + 5); }
            OBJ_ANIM_AT(o) = args + 7;
            return leave_script(o, args, false);
        case 0x96:                                            /* the same, and the held thing's picture */
            if (!add_time(o, args)) { at = args + 9; break; } /* never seen running */
            OBJ_FRAME(o) = script16(args + 1);
            if (Held != 0) {
                ASSUME(held_is_sane());
                OBJ_FRAME(Held) = script16(args + 3);
                o = CurObject;
                W16(0x186D) = script16(args + 5); W16(0x186F) = script16(args + 7);
            }
            OBJ_ANIM_AT(o) = args + 9;
            return leave_script(o, args, false);
        case 0x97: case 0x98:                                 /* an entry with a place for $188D/$188F ($98: and where a thing is held) */
            if (!add_time(o, args)) { at = args + (first == 0x97 ? 7 : 11); break; }
            OBJ_FRAME(o) = script16(args + 1);
            if (Rider != 0) { W16(0x188D) = script16(args + 3) + W16(0x1885); W16(0x188F) = script16(args + 5) + W16(0x1889); }
            if (first == 0x98 && Held != 0) { W16(0x186D) = script16(args + 7); W16(0x186F) = script16(args + 9); }
            OBJ_ANIM_AT(o) = args + (first == 0x97 ? 7 : 11);
            return leave_script(o, args, false);
        case 0x99: {                                          /* the object is removed */
            void native_remove_object(void);
            cpu.y = args; cpu.db = pull8();
            /* RemoveObject gives palette and tiles back through the data bank, which is the caller's again. Under a bank without the low
             * memory it would give nothing back; the only caller with such a bank is a spawn script's command $FA ($FF), and the only
             * animation that removes its object before the first picture, $2A3, stands in no spawn script (bank $FF holds no FA A3 02). */
            ASSUME(cpu.db < 0x40 || cpu.db == 0x7E || (cpu.db >= 0x80 && cpu.db < 0xC0));
            cpu.c = 0;                                        /* from the command's number * 2; RemoveObject leaves it so on some ways */
            o = CurObject;
            OBJ_ANIM_ROUTINE(o) = 0;
            native_remove_object();
            ASSUME(cpu.x < 0x1F00);
            after_step(cpu.x);
            return STEP_DONE;
        }
        default:                                              /* $9A: from the start */
            o = CurObject;
            ASSUME(OBJ_ANIM_NUMBER(o) < ANIMATION_COUNT);
            at = OBJ_ANIM_AT(o) = script16(0x0100 + OBJ_ANIM_NUMBER(o) * 4);
            break;
        }
    }
}

/* $B9A0BA */
static Step set_animation_step(u16 number)
{
    u16 o = CurObject;
    ASSUME(o >= 0x0200 && o < 0x1F00 && number < ANIMATION_COUNT);      /* a block: lower, its fields would lie on the scratch words. Behind the table the scripts begin: an invented $31A2 ran one as a table entry */
    ASSUME(animal_animations_end());
    ASSUME(ground_is_sane());
    push8(cpu.db);
    OBJ_ANIM_NUMBER(o) = number;
    OBJ_ANIM_FLAGS(o) = (OBJ_ANIM_FLAGS(o) & 0x8000) | rom16(ANIMATIONS + number * 4 + 2);
    u16 at = OBJ_ANIM_AT(o) = rom16(ANIMATIONS + number * 4);
    OBJ_ANIM_SPEED(o) = 0x0100;
    OBJ_ANIM_TIME(o) = 0;
    OBJ_ANIM_ROUTINE(o) = 0;
    return run_script(o, at);
}

/* $B9A0AC: the animation of the Kong being run: the number is noted where AnimKong points; the second Kong's animations are $87 further */
static Step set_kong_animation_step(u16 number)
{
    ASSUME(AnimKong < 0x1F00 && (cpu.db < 0x40 || cpu.db == 0x7E || (cpu.db >= 0x80 && cpu.db < 0xC0)));      /* written through the data bank */
    W16(AnimKong) = number;
    cpu.y = AnimKong;
    return set_animation_step(AnimKong == FIRST_KONG_ANIMATION ? number : number + SECOND_KONGS);
}

/* $B9A101 */
static Step animate_step(void)
{
    u16 o = CurObject;
    ASSUME(o >= 0x0200 && o < 0x1F00);
    ASSUME(animal_animations_end());
    ASSUME(ground_is_sane());
    if (Slowed != 0) {
        u16 less = (OBJ_ANIM_SPEED(o) >> 2) - OBJ_ANIM_SPEED(o);
        OBJ_ANIM_TIME(o) += less;
        cpu.c = OBJ_ANIM_TIME(o) < less;
    } else {
        cpu.c = OBJ_ANIM_TIME(o) >= OBJ_ANIM_SPEED(o);
        OBJ_ANIM_TIME(o) -= OBJ_ANIM_SPEED(o);
    }
    if (OBJ_ANIM_TIME(o) != 0 && !(OBJ_ANIM_TIME(o) & 0x8000)) { after_step(o); return STEP_DONE; }
    push8(cpu.db);
    return run_script(o, OBJ_ANIM_AT(o));
}

/* The animation `number` begins for the object being run: its first entry is taken at once. */
void set_animation(u16 number) { set_animation_step(number); }
NATIVE(0xB9A0BA, set_animation, RTL, A | X | Y | C) { set_animation_step(cpu.a); }

void set_kong_animation(u16 number) { set_kong_animation_step(number); }
NATIVE(0xB9A0AC, set_kong_animation, RTL, A | X | Y | C) { set_kong_animation_step(cpu.a); }

/* Once a frame for each object that is animated: the time runs, and when it is used up the script goes on. */
void animate(void) { animate_step(); }
NATIVE(0xB9A101, animate, RTL, A | X | Y | C) { animate_step(); }

/* $B9A0E2: the same, but OBJ_STATE stays what it was */
void animate_keep_state(void)
{
    u16 o = CurObject;
    ASSUME(o >= 0x0200 && o < 0x1F00);
    u16 state = OBJ_STATE(o);
    push16(state);
    animate_step();
    ASSUME(cpu.x < 0x1F00);
    OBJ_STATE(cpu.x) = cpu.a = pull16();
}
NATIVE(0xB9A0E2, animate_keep_state, RTL, A | X | Y | C) { animate_keep_state(); }

/* $B9A078: for the object that was just made */
void set_animation_of_new(u16 number)
{
    W16(0x006E) = CurObject;
    CurObject = NewObject;
    set_animation_step(number);
    cpu.x = CurObject = W16(0x006E);
}
NATIVE(0xB9A078, set_animation_of_new, RTL, A | X | Y | C) { set_animation_of_new(cpu.a); }

/* ---- small routines that animation scripts and types call ($B9A5BC-$B9A61F); X = the object ---- */

/* $B9A5BC: the object looks the other way */
static void turn_round(u16 o) { ASSUME(o < 0x1F00); OBJ_ATTR(o) ^= ATTR_FLIP_X; }
NATIVE(0xB9A5BC, turn_round, RTS, A) { turn_round(cpu.x); cpu.a = OBJ_ATTR(cpu.x); }

/* $B9A5C4: the object being run looks where its +30 points (left when it is negative); nothing while that is 0 */
static void look_along_30(void)
{
    u16 o = CurObject;
    ASSUME(o < 0x1F00);
    if (W16(o + 0x30) == 0) return;
    OBJ_ATTR(o) = (((W16(o + 0x30) >> 1) ^ OBJ_ATTR(o)) & ATTR_FLIP_X) ^ OBJ_ATTR(o);
}
NATIVE(0xB9A5C4, look_along_30, RTS, A | X) { look_along_30(); cpu.x = CurObject; cpu.a = W16(cpu.x + 0x30) == 0 ? 0 : OBJ_ATTR(cpu.x); }

/* $B9A5DE, $B9A5E3: +2A and +30 (probably the speed in x and what it shall become), or only +2A, become 0 */
static void stop_both(u16 o) { ASSUME(o < 0x1F00); W16(o + 0x2A) = 0; W16(o + 0x30) = 0; }
NATIVE(0xB9A5DE, stop_both, RTS, 0) { stop_both(cpu.x); }
static void stop_2a(u16 o) { ASSUME(o < 0x1F00); W16(o + 0x2A) = 0; }
NATIVE(0xB9A5E3, stop_2a, RTS, 0) { stop_2a(cpu.x); }

/* $B9A5E6: both are halved, with their signs kept */
static void halve_both(void)
{
    u16 o = CurObject;
    ASSUME(o < 0x1F00);
    W16(o + 0x2A) = (u16)((s16)W16(o + 0x2A) >> 1);
    W16(o + 0x30) = (u16)((s16)W16(o + 0x30) >> 1);
}
NATIVE(0xB9A5E6, halve_both, RTS, A | X) { cpu.x = CurObject; cpu.a = W16(cpu.x + 0x30); halve_both(); }

/* $B9A5F7: a number of the kind of object X (Y = which), through $42/$44 */
static u16 kind_constant(u16 o, u16 which)
{
    ASSUME(o < 0x1F00);
    Pointer = OBJ_CONSTANTS(o);
    Pointer2 = W16(0x006C);
    ASSUME((u32)Pointer + which < 0xFFFF);
    return mem16(((u32)W8(0x0044) << 16 | Pointer) + which);
}
NATIVE(0xB9A5F7, kind_constant, RTS, A | X | Y) { cpu.a = kind_constant(cpu.x, cpu.y); }

/* $B9A60E: if the object looks against its +30 (not 0), the Kong's animation Y begins */
static void turn_animation(u16 o, u16 number)
{
    ASSUME(o < 0x1F00);
    if (W16(o + 0x30) == 0) return;
    if (!(((W16(o + 0x30) >> 1) ^ OBJ_ATTR(o)) & ATTR_FLIP_X)) return;
    set_kong_animation_step(number);
}
NATIVE(0xB9A60E, turn_animation, RTS, 0) { turn_animation(cpu.x, cpu.y); }

void set_kong_animation_as_animal(u16 number);
/* ---- the rest of $B9A59B-$B9A624: routines that the scripts' commands $83 and $84 name; X = the object, A = the command's word ---- */

/* $B9A59B: the sound A of this kind of level (items' play_level_sound $BFF006). $B9A5A0: its number (level_sound $BFF000) is sent to the sound processor as it is ($B28027) */
/* The table $BFF09D has 89 lists, one for each sound (its first list begins where 89 words end); an invented number takes an address from
 * the lists themselves, and the list is then read from anywhere in bank $BF, hardware too. */
enum { LEVEL_SOUNDS = 89 };
static void script_level_sound(void) { ASSUME(cpu.a < LEVEL_SOUNDS); original(0xBFF006, RTL); }
NATIVE(0xB9A59B, script_level_sound, RTS, A | X | Y | C) { script_level_sound(); }
static void script_level_sound_sent(void) { ASSUME(cpu.a < LEVEL_SOUNDS); original(0xBFF000, RTL); original(0xB28027, RTL); }
NATIVE(0xB9A5A0, script_level_sound_sent, RTS, A | X | Y | C) { script_level_sound_sent(); }

/* $B9A5A9: the camera's y is not as in water any more (CameraFlags $2000), world's CameraNormal follows. Never seen running. */
static void camera_as_on_land(void) { cpu.a = 0x2000; W16(0x0474) &= ~0x2000; original(0xB7D7FB, RTL); }
NATIVE(0xB9A5A9, camera_as_on_land, RTS, A | X | Y | C) { camera_as_on_land(); }

/* $B9A5B4: the object is turned upside down. Never seen running. */
static void turn_over(u16 o) { ASSUME(o < 0x1F00); OBJ_ATTR(o) ^= 0x8000; }
NATIVE(0xB9A5B4, turn_over, RTS, A) { turn_over(cpu.x); cpu.a = OBJ_ATTR(cpu.x); }

/* $B9A5D5: the animation's speed (+44) is $100 again. $B9A5DB: +2E = 0. $B9A5E0: +30 = 0. $B9A60B: the next step of the movement program
 * (+5A, the whole word is counted up). $B9A5D5, $B9A5DB, $B9A60B never seen running. */
static void normal_animation_speed(u16 o) { ASSUME(o < 0x1F00); W16(o + 0x44) = 0x0100; }
NATIVE(0xB9A5D5, normal_animation_speed, RTS, A) { normal_animation_speed(cpu.x); cpu.a = 0x0100; }
static void stop_2e(u16 o) { ASSUME(o < 0x1F00); W16(o + 0x2E) = 0; }
NATIVE(0xB9A5DB, stop_2e, RTS, 0) { stop_2e(cpu.x); }
static void stop_30(u16 o) { ASSUME(o < 0x1F00); W16(o + 0x30) = 0; }
NATIVE(0xB9A5E0, stop_30, RTS, 0) { stop_30(cpu.x); }
static void script_next_movement(u16 o) { ASSUME(o < 0x1F00); W16(o + 0x5A)++; }
NATIVE(0xB9A60B, script_next_movement, RTS, 0) { script_next_movement(cpu.x); }

/* $B9A602: kongs' $B88090. $B9A607: the Kong carries nothing any more (Carried $186B; never seen running). */
static void script_kongs_90(void) { original(0xB88090, RTL); }
NATIVE(0xB9A602, script_kongs_90, RTS, A | X | Y | C) { script_kongs_90(); }
static void carry_nothing(void) { W16(0x186B) = 0; }
NATIVE(0xB9A607, carry_nothing, RTS, 0) { carry_nothing(); }

/* $B9A625: how the speed in x (+2A) stands to the wanted one (+30), for the routines from $B9A65D on that choose an animation by it:
 * 0 both are 0, 2 only the wanted one is 0, 4 only the speed is 0; else by size without the signs: 6 the speed is greater, 8 smaller,
 * $A equal. $1A = the wanted one's size. */
static u16 speed_against_wanted(u16 o)
{
    ASSUME(o < 0x1F00);
    s16 wanted = (s16)W16(o + 0x30), speed = (s16)W16(o + 0x2A);
    if (wanted == 0) return speed == 0 ? 0 : 2;
    Tmp1A = wanted < 0 ? -wanted : wanted;
    if (speed == 0) return 4;
    u16 size = speed < 0 ? -speed : speed;
    return size < Tmp1A ? 8 : size == Tmp1A ? 0x000A : 6;
}
NATIVE(0xB9A625, speed_against_wanted, RTS, A | X | Z) { cpu.a = speed_against_wanted(cpu.x); cpu.z = cpu.a == 0; }      /* the callers branch on it at once, and go on with X ($B9A688) */

/* $B9A620: a Kong's animation A in the row of the animal ($B9A067) */
NATIVE(0xB9A620, script_animation_as_animal, RTS, A | X | Y | C) { set_kong_animation_as_animal(cpu.a); }

/* ---- the entries for the Kongs and the animals they ride ($B9A00F-$B9A01B) ----
 * The animals (types from $234, 4 apart) have their animations in the same order, each kind from its own first one: the table $B9B1B3 (15
 * words) gives that first number by type. Two of the entries read it 8 bytes further ($B9B1BB), that is: two types on. */
enum { FIRST_ANIMATIONS = 0xB9B1B3, FIRST_ANIMATIONS_END = 0xB9B1D1, ANIMAL_TYPES = 0x0234 };
#define Mount      W16(0x007C)        /* the animal that is ridden, or 0 */
#define MountType  W16(0x007E)        /* its type; without Mount: what the Kongs have been turned into */
static u16 first_animation(u32 table, u16 type)
{
    u16 at = (u16)(type - ANIMAL_TYPES) >> 1;
    ASSUME(type >= ANIMAL_TYPES && !(at & 1) && table + at + 1 < FIRST_ANIMATIONS_END);      /* behind the table there is code */
    return rom16(table + at);
}

/* $B9A01E ($B9A00F): animation `number` of the kind that the object being run is */
void set_animation_of_kind(u16 number)
{
    u16 o = CurObject;
    ASSUME(o < 0x1F00);
    W16(0x003E) = number;
    set_animation_step(first_animation(FIRST_ANIMATIONS + 8, W16(o)) + number);
}
NATIVE(0xB9A01E, set_animation_of_kind, RTL, A | X | Y | C) { set_animation_of_kind(cpu.a); }

/* $B9A035 ($B9A012): animation `number` for the animal that is ridden, if there is one. It is set as a Kong's (SetKongAnimation notes the
 * number in the active Kong's data, +0), and that word of the Kong is put back afterwards. AnimKong stays on the active Kong's data. */
void set_mount_animation(u16 number)
{
    u16 data = ActiveKongData, current = CurObject, mount = Mount;
    ASSUME(data < 0x1F00 && mount < 0x1F00);
    W16(0x003E) = number;
    AnimKong = data;
    u16 wanted = W16(data);
    if (mount != 0) {
        CurObject = mount;
        set_kong_animation_step(first_animation(FIRST_ANIMATIONS, W16(mount)) + number);
    } else cpu.y = 0;
    CurObject = current;
    W16(data) = cpu.a = wanted;
    cpu.x = current;
}
NATIVE(0xB9A035, set_mount_animation, RTL, A | X | Y | C) { set_mount_animation(cpu.a); }

/* $B9A067 ($B9A015): a Kong's animation `number` in the row of the animal that MountType says */
void set_kong_animation_as_animal(u16 number)
{
    set_kong_animation_step(number + first_animation(FIRST_ANIMATIONS + 8, MountType));
}
NATIVE(0xB9A067, set_kong_animation_as_animal, RTL, A | X | Y | C) { set_kong_animation_as_animal(cpu.a); }

/* $B9A089 ($B9A018): a Kong's animation, unless it is the one that is wanted already. X stays what it was then. */
void set_kong_animation_if_new(u16 number)
{
    ASSUME(AnimKong < 0x1F00);
    if (W16(AnimKong) == number) { cpu.a = number; cpu.y = AnimKong; cpu.c = 1; return; }
    set_kong_animation_step(number);
}
NATIVE(0xB9A089, set_kong_animation_if_new, RTL, A | X | Y | C) { set_kong_animation_if_new(cpu.a); }

/* $B9A091 ($B9A01B): the animation of the Kong that follows, whoever is being run */
void set_other_kong_animation(u16 number)
{
    u16 current = CurObject, kong = AnimKong;
    CurObject = OtherKong;
    AnimKong = W16(0x04FF);
    set_kong_animation_step(number);
    cpu.x = CurObject = current;
    cpu.y = AnimKong = kong;
}
NATIVE(0xB9A091, set_other_kong_animation, RTL, A | X | Y | C) { set_other_kong_animation(cpu.a); }
