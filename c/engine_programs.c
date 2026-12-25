/* The object engine, part 9: movement by program ($B9E000-$B9EE4B). docs/objects.md
 * The low byte of OBJ_MOVEMENT (+5A) chooses one of 83 programs (table $B9E042; 25 of them are the empty one), the high byte is the step that the
 * program itself is in. A program is entered with A = step * 2, X = program * 2, Y = the object.
 * In C so far: the choice and programs 4-8. The others are still the original's (53 routines between $B9E0E9 and $B9EE4C); each that is
 * ported gets its case in program_in_c(). */
#include "game.h"
#include "object.h"
#include "engine.h"
#include "engine_programs.h"
#include "engine_ground.h"

enum { PROGRAM_COUNT = 83 };

/* the fields that the programs keep for themselves */
#define HOME_X(o)        W16((o) + 0x5C)      /* where the object was when the program began */
#define HOME_Y(o)        W16((o) + 0x5E)
#define REACH_RIGHT(o)   W8((o) + 0x60)       /* how far from there it goes: right, left, down, up (set by the spawn script) */
#define REACH_LEFT(o)    W8((o) + 0x61)
#define REACH_DOWN(o)    W8((o) + 0x64)
#define REACH_UP(o)      W8((o) + 0x65)
#define PACE_X(o)        W16((o) + 0x62)      /* the speed it paces with; its sign is where it goes */
#define PACE_Y(o)        W16((o) + 0x66)
#define STEP_WORD(o)     W16((o) + 0x5B)      /* the original counts the step up as a word */

/* $B9E142, $B9E14E: to and fro in x. Step 0 notes the home and the speed wanted; step 1 turns round at either end of the reach. */
static void pace_x(u16 o)
{
    if (OBJ_MOVEMENT_STEP(o) == 0) {
        HOME_X(o) = OBJ_X(o);
        PACE_X(o) = OBJ_XTARGET(o);
        STEP_WORD(o)++;
        return;
    }
    ASSUME(OBJ_MOVEMENT_STEP(o) == 1);                    /* the table has two entries */
    bool turn = OBJ_XTARGET(o) & 0x8000 ? (u16)(HOME_X(o) - REACH_LEFT(o)) >= OBJ_X(o) : (u16)(HOME_X(o) + REACH_RIGHT(o)) < OBJ_X(o);
    if (turn) OBJ_XTARGET(o) = PACE_X(o) = -PACE_X(o);
}
static void turn_x_at_ends(u16 o)                         /* $B9E14E alone */
{
    bool turn = OBJ_XTARGET(o) & 0x8000 ? (u16)(HOME_X(o) - REACH_LEFT(o)) >= OBJ_X(o) : (u16)(HOME_X(o) + REACH_RIGHT(o)) < OBJ_X(o);
    if (turn) OBJ_XTARGET(o) = PACE_X(o) = -PACE_X(o);
}

/* $B9E198, $B9E1A4: the same up and down */
static void turn_y_at_ends(u16 o)
{
    bool turn = OBJ_YTARGET(o) & 0x8000 ? (u16)(HOME_Y(o) - REACH_UP(o)) > OBJ_Y(o) : (u16)(HOME_Y(o) + REACH_DOWN(o)) < OBJ_Y(o);
    if (turn) OBJ_YTARGET(o) = PACE_Y(o) = -PACE_Y(o);
}
static void pace_y(u16 o)
{
    if (OBJ_MOVEMENT_STEP(o) == 0) {
        HOME_Y(o) = OBJ_Y(o);
        PACE_Y(o) = OBJ_YTARGET(o);
        STEP_WORD(o)++;
        return;
    }
    ASSUME(OBJ_MOVEMENT_STEP(o) == 1);
    turn_y_at_ends(o);
}

/* $B9E1F3, $B9E207: both at once */
static void pace_both(u16 o)
{
    if (OBJ_MOVEMENT_STEP(o) == 0) {
        HOME_X(o) = OBJ_X(o); HOME_Y(o) = OBJ_Y(o);
        PACE_X(o) = OBJ_XTARGET(o); PACE_Y(o) = OBJ_YTARGET(o);
        STEP_WORD(o)++;
        return;
    }
    ASSUME(OBJ_MOVEMENT_STEP(o) == 1);
    turn_x_at_ends(o);
    turn_y_at_ends(o);
}

/* the carry that ApplyGravity ($B9EE78) leaves: of the addition while the speed is upwards, else whether the speed was cut */
static bool gravity_carry(u16 o)
{
    u16 gravity = constant(CONST_GRAVITY), sum = gravity + OBJ_YSPEED(o);
    return sum & 0x8000 ? sum < gravity : sum >= constant(CONST_FALL_MAX);
}

/* The programs that are C. False: this one is still the original's. A program leaves Y and carry to the caller of MoveByProgram. */
static bool program_in_c(u16 program, u16 movement, u16 o)
{
    switch (program) {
    case 0: cpu.c = 0; return true;                                                            /* $B9E0E8: none; the carry is that of the choosing */
    case 4:                                                                                    /* $B9E124: falls, and turns to its x speed */
        add_speeds(o); turn_to_x_target();
        cpu.c = gravity_carry(o); apply_gravity(); cpu.y = CONST_FALL_MAX;
        return true;
    case 5: pace_x(o); add_x_speed(o); cpu.c = turn_to_x_target(); cpu.y = o; return true;     /* $B9E12D: to and fro */
    case 6: pace_y(o); add_y_speed(o); cpu.c = turn_to_y_target(); cpu.y = o; return true;     /* $B9E183: up and down */
    case 7: pace_both(o); add_speeds(o); turn_to_x_target(); cpu.c = turn_to_y_target(); cpu.y = o; return true;      /* $B9E1DB: both */
    case 8: turn_to_x_target(); add_x_speed(o); pace_y(o); add_y_speed(o); cpu.c = turn_to_y_target(); cpu.y = o; return true;      /* $B9E20D */
    default: return programs_a(program, OBJ_MOVEMENT_STEP(o), o) || programs_b(program, movement >> 8, o)
            || programs_c(program, movement >> 8, o) || programs_d(program, movement >> 8, o);
    }
}

/* How many steps each program has: the length of the table that it jumps through with its step. 0 = it has no such table (17-20, 24-26, 69 and
 * 70 only ask whether the step is 0). Behind a table there is code or another table, so a larger step is no program.
 * OWN: the program reads the step from the object's OBJ_MOVEMENT again, the others take what MoveBy was given. */
enum { OWN = 0x80 };
static const u8 program_steps[PROGRAM_COUNT] = {
    [5] = 2 | OWN, [6] = 2 | OWN, [7] = 2 | OWN, [8] = 2 | OWN, [9] = 2, [10] = 2, [11] = 2, [12] = 2 | OWN, [15] = 2 | OWN, [16] = 2 | OWN,
    [22] = 2, [23] = 2, [27] = 2 | OWN, [55] = 2 | OWN, [56] = 2 | OWN, [62] = 2 | OWN, [67] = 3, [78] = 3, [82] = 3,
};
static bool step_exists(u16 program, u16 movement, u16 o)
{
    u8 steps = program_steps[program];
    return steps == 0 || (steps & OWN ? OBJ_MOVEMENT_STEP(o) : movement >> 8) < (steps & 0x7F);
}

/* $B9E02E: `movement` = program and step, as in OBJ_MOVEMENT. A program that is not C yet may leave by another way than its `rts` (it is seen
 * to), so the original is entered behind its first instruction and does the choosing itself. */
void move_by(u16 movement)
{
    u16 program = movement & 0x00FF, o = CurObject;
    ASSUME(program < PROGRAM_COUNT && is_object(o));                  /* behind the table there is code; one of the 28 blocks */
    ASSUME(step_exists(program, movement, o));                         /* see program_steps */
    cpu.y = o;
    /* Programs 64-82 ask for the ground, through the level's two pointers into bank $B7; an invented pointer runs bytes that are no code
     * and that read the stack, which is deeper here than in the original (seen with programs 66 and 76). Before a level is loaded the
     * pointers are 0, and other programs run. */
    ASSUME(program < 64 || ground_routines_exist());
    /* The numbers of the kind are in bank $FF: the loop over the objects sets the bank ($BBB8xx, c/object.h), and program 9 takes its path
     * from the same pointer. Seen in play besides: the Kongs with $7E203C (a path in memory, with program 9; level 48). An invented bank of
     * 0 or 8 makes them hardware (seen: the sound ports, read more often by the C than by the original) or the stack page, and so does a
     * low address in bank $7E (probably; only the bank was seen to do it). */
    ASSUME(ConstantsBank == 0xFF || (ConstantsBank == 0x7E && Constants >= 0x2000));
    if (!program_in_c(program, movement, o)) {
        /* program 9 turns to its speeds with the rates in the bytes +64 and +65 (step 0 sets both to 25 first): 26 rates exist (approach_x_target), a larger one jumps
         * through what lies behind the table (seen: invented $C4 and $B9; the two sides then differ) */
        ASSUME(program != 9 || (movement >> 8) == 0 || (W8(o + 0x64) < 26 && W8(o + 0x65) < 26));
        cpu.a = cpu.y = movement; set_nz(movement);
        original(0xB9E02F, RTL);
    }
    cpu.x = CurObject;
}
NATIVE(0xB9E02E, move_by, RTL, X | Y | C) { move_by(cpu.a); }

/* $B9E02A: the object being run moves as its program says */
void move_by_program(void)
{
    ASSUME(CurObject < 0x1F00);
    move_by(OBJ_MOVEMENT(CurObject));
}
NATIVE(0xB9E02A, move_by_program, RTL, X | Y | C) { move_by_program(); }
