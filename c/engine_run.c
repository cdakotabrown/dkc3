/* The object loop: once a logic frame every object's routine. docs/objects.md, "A frame". */
#include "game.h"
#include "object.h"
#include "engine.h"
#include "engine_boxes.h"
#include "screens.h"
#include "engine_ground.h"
#include "ram.h"
#include "world.h"

enum { OBJECT_DONE = 0xB8EC, OBJECT_DONE_FROZEN = 0xB976 };        /* where `jml [$04F5]` of a type's routine comes out, bank $BB */
enum { FREEZE_KONGS_AS_THINGS = 0x0020 };            /* the other FREEZE_... are in object.h */
#define HeldOnVoice(i)  W16(0x0428 + (i) * 2)       /* sound's: the effect that shall sound on each voice */
#define NoUploadTime    W16(0x1D8B)

/* Area kongs', $B8806C (a jump to $B882E6): its C (c/kong_requests.c), which says what a request may be (one of the 45 numbers; an invented
 * $C0FE jumped through the table's far end: "brk executed at $B80051") */
void native_run_request(void);
static void kongs_after_objects(void) { native_run_request(); }
/* Area sound's, $B28015 (a jump to $B28196): its C (c/sound.c), which says what the queue's place may be (QueueRead <= 14; an invented $FDBB
 * sent another byte to the sound chip: $2141 = $0F, in the C $C0) */
void native_run_effect_queue(void);
static void run_effect_queue(void)    { native_run_effect_queue(); }

/* The blocks are read through the data bank, and that is the one the last routine left */
static bool objects_in_reach(void) { return cpu.db < 0x40 || cpu.db == 0x7E || (cpu.db >= 0x80 && cpu.db < 0xC0); }

/* Is this a routine that the game gives to a block (address - 1 and bank)? set_type() writes that of one of the 312 types (table $BB8084);
 * three places write another one into a block that lives on: $BBD4A0 ($BBD577; seen in the replay boss33, type $464), $BED2CF ($BEDC06)
 * and $BEE74F ($BEE820, with the bank word of the object that makes it). No other `sta` of a constant to +2 is in the listing. */
bool object_routine_exists(u16 routine, u8 bank)
{
    if (bank == 0xBB && routine == 0xD577) return true;
    if (bank == 0xBE && (routine == 0xDC06 || routine == 0xE820)) return true;
    for (u16 type = 4; type < 4 * TYPE_COUNT; type += 4) if (type_routine(type) == routine && type_bank(type) == bank) return true;
    return false;
}

/* $BBB8CE-$BBB8EB: into the routine of the object's type. It is not called: the loop pushes the address and "returns" there, and the routine
 * ends with `jml [$04F5]`, which is $BBB8EC (or $BBB976). What the routine gets: the object in CurObject and Y, its state * 2 in A and X, the
 * data bank of its block (+4), its constants in $6A; the carry is clear. */
static void run_object(u16 o)
{
    /* Asked: a routine the game gives (object_routine_exists), and the data bank (+4) is the routine's bank (+5). With an invented address the
     * processor runs something that is no routine (seen: $B88002, the middle of an instruction, which goes on in the battery memory;
     * $FF8FC9 and $FF7083, data), and what it does there is not this loop's business. */
    ASSUME(object_routine_exists(OBJ_ROUTINE(o), W8(o + 5)) && W8(o + 4) == W8(o + 5));
    /* The state (+38): where the routine is the type's own, it is one that the routine has. 182 of the 312 types begin with `jmp (list,x)`
     * and X = state * 2; the list's length is read from the ROM (screen_object_is_sane() of c/screens.h, area sound; for the other types
     * it asks nothing). The Kongs' two types take the whole word as one of their 120 states (STATE_COUNT in c/kong.h; state_flags() of
     * c/kong.c reads the table $B8A191 by it). Who writes +38: the routine itself (`inc $38,x`, constants), the spawn scripts (c/engine_spawn.c),
     * animation scripts (command $91 and routines), the Kongs' requests, and others that set a constant for a type they know. It is asked
     * here, at the object's turn: at a frame's head the comparison's junk can lie in a state that another object writes before this turn.
     * Seen invented: type $0054 with states $ECC2, $9079, $0111; type $03C4 with $73B9; a Kong's high byte $CC ("brk executed at $B80001"). */
    {
        u16 type = OBJ_TYPE(o);
        if (type % 4 == 0 && type < 4 * TYPE_COUNT && OBJ_ROUTINE(o) == type_routine(type) && W8(o + 5) == type_bank(type)) {
            ASSUME(screen_object_is_sane(o));
            if (type == TYPE_KONG_1 || type == TYPE_KONG_2) ASSUME(W16(o + 0x38) < 120);
        }
    }
    CurObject = o;
    W8(cpu.s) = W8(o + 5); W8(cpu.s - 1) = W8(o + 3); W8(cpu.s - 2) = W8(o + 2);        /* what the pushes leave below the stack */
    cpu.db = W8(o + 4);
    Constants = W16(o + 6);
    cpu.a = cpu.x = (u16)(OBJ_STATE(o) & 0xFF) << 1;
    cpu.y = o;
    set_nz(cpu.a); cpu.c = 0;
    /* A routine may end the frame instead (the kernel's $808003, $808006, $80803C: an object ends the level). Then nothing of this loop goes
     * on, in the original as here: original() leaves the C for good (pc/src/native.c, run_c()). */
    original((u32)W8(o + 5) << 16 | (u16)(W16(o + 2) + 1), OBJ);
    ASSUME(objects_in_reach());
}

/* $BBB9B0: the routine of one object (Y) is run once, outside of the loop: the loading of a level does it with the active Kong
 * ($BB9BC9 and three more). The routine comes back through the same pointer, which stays set to here ($BBB9DC, an `rtl`) until the loop
 * sets its own. The registers are what the routine leaves. */
enum { OBJECT_DONE_ONCE = 0xB9DC };
void run_object_once(u16 o)
{
    ASSUME(o >= 0x0200 && o < 0x1F00);             /* a block: it is read through the data bank */
    W16(0x006B) = 0xFF1B;
    ObjectReturnBank = 0x00BB;
    ObjectReturn = OBJECT_DONE_ONCE;
    run_object(o);
}
NATIVE(0xBBB9B0, run_object_once, RTL, 0) { run_object_once(cpu.y); }

/* What the loop's last comparison leaves. The Kongs' routine that follows does not read it; with invented values it runs code that does
 * (seen: $26 and the trail got Y, $1480 in the original). */
static void loop_is_over(void) { cpu.a = cpu.y = OBJECTS_END; cpu.c = 1; cpu.z = 1; cpu.n = 0; cpu.v = 0; }

/* $BBB983 / $BBB8F9: what follows the objects in each frame */
/* The Kong that is steered is a block or nobody: ActiveKong is written from the two Kongs' addresses and from CurObject and NewObject (eight
 * places in the listing). The Kongs' code and the trail read the block through it. Invented: $0877 (one byte before a block: $7EE1AA differed),
 * $01xx (the stack page, where the C's stack is not the original's: the trail's `$1919` and `$7E40xx` got $B9 for $BB). */
static bool active_kong_is_a_block(void)
{
    return ActiveKong == 0 || (ActiveKong >= OBJECTS_FIRST && ActiveKong < OBJECTS_END && (ActiveKong - OBJECTS_FIRST) % OBJECT_SIZE == 0);
}

/* The other Kong is one of the two Kongs' blocks, or nobody yet: only $B89C7B and $B89C95 write OtherKong, both a constant. Invented: $01E6 (the stack
 * page: 266 differences in 309275 invented calls of $BB85C1, replay placesa, seed 2). */

/* back: the address behind the loop's `jsl $B8806C`. false: the level is left (kongs' run_request(): REQ_LEFT, or the picture has gone dark
 * while leaving). That does not come back: the jsl's three bytes stay on the stack, three more are taken below them, and nothing of this
 * loop goes on. The C of it says where the frame ends (leave_to()), and this file only has to stop. */
static bool after_objects(u16 back)
{
    ASSUME(active_kong_is_a_block());
    ASSUME(OtherKong == 0 || OtherKong == 0x0878 || OtherKong == 0x08E6);
    push8(0xBB); push16((u16)(back - 1));
    u16 s = cpu.s;
    kongs_after_objects();
    if (cpu.s != s) return false;
    cpu.s += 3;
    run_deferred_calls();
    record_trail();
    run_effect_queue();
    return true;
}

/* $BBB99A: while palettes wait for the vblank, it has $63 bytes less for graphics in this frame */
static void count_palette_time(void)
{
    cpu.a = NoUploadTime;
    if (NoUploadTime != 0 || PaletteTaken == PaletteAdded) return;
    cpu.a = UploadUsed = UploadUsed + 0x63;
}

/* $BBB90A: the loop while something stands still (FreezeFlags). Who runs:
 *   FREEZE_ALL: nobody.
 *   the active Kong: not with FREEZE_ACTIVE_KONG; with FREEZE_KONGS_AS_THINGS as the things below; else it runs.
 *   the other Kong: not with FREEZE_OTHER_KONG; with $0020 as the things below; else it runs.
 *   everything else, with one of FREEZE_THINGS ($0004, $0020): only types with TYPE_RUNS_WHEN_FROZEN in their flags; else it runs.
 * Then the time is counted down, and at 0 the flags are cleared. */
static bool runs_when_frozen(u16 o)
{
    u16 flags = FreezeFlags;
    if (o == ActiveKong) {
        if (!(flags & (FREEZE_ACTIVE_KONG | FREEZE_KONGS_AS_THINGS))) return true;
        if (flags & FREEZE_ACTIVE_KONG) return false;
    } else if (o == OtherKong) {
        if (!(flags & (FREEZE_OTHER_KONG | FREEZE_KONGS_AS_THINGS))) return true;
        if (flags & FREEZE_OTHER_KONG) return false;
    }
    if (!(flags & FREEZE_THINGS)) return true;
    ASSUME(W16(o) < TYPE_COUNT * 4);
    return type_flags(W16(o)) & TYPE_RUNS_WHEN_FROZEN;
}

/* A state of the Kongs ends the loop from inside: $4E has two ends that are `rtl` and not `jml [$04F5]` ($B8BBCB, $B8BBE3), and that takes the return address of this loop. So the loop's
 * caller goes on: no other object has a turn in this frame, and nothing of after_objects() is done. The C of that state cannot take the return address, since this loop is C and stands in the
 * middle of its own; it asks here. True: the state ends like any other, and the loop stops behind it. False: the loop is not running as C (the check of a single routine, where original()
 * runs without any C, and the Kongs' C alone in a play): then the state has to run the original's `rtl`. */
static bool loop_runs, loop_cut;
bool end_objects_loop(void)
{
    if (!loop_runs || native_mode != 1 /* the C is in place, not compared: a cut-off comparison leaves loop_runs set */) return false;
    return loop_cut = true;
}
/* one object's turn; true: the loop is over with it */
static bool last_turn(u16 o)
{
    loop_runs = true; loop_cut = false;
    run_object(o);
    loop_runs = false;
    return loop_cut;
}

/* false: the level was left (after_objects()) */
static bool run_objects_frozen(void)
{
    if (!(FreezeFlags & FREEZE_ALL)) {
        ObjectReturnBank = 0x00BB;
        ObjectReturn = OBJECT_DONE_FROZEN;
        for (u16 o = OBJECTS_FIRST; o != OBJECTS_END; o += OBJECT_SIZE) {
            cpu.x = W16(o);                     /* `ldx $00,y`: the type, for the table of flags */
            if (W16(o) == 0) continue;
            CurObject = o;
            if (o != OBJECTS_FIRST) cpu.v = 0;  /* as in run_objects() */
            if (runs_when_frozen(o) && last_turn(o)) return true;
            o = CurObject;                      /* the original goes on from CurObject: a routine that changes it changes the loop */
            ASSUME(is_object(o));
        }
        loop_is_over();
    } else { cpu.a = FREEZE_ALL; cpu.z = 0; cpu.n = 0; }
    if (!after_objects(0xB987)) return false;
    if (--FreezeTime != 0) { cpu.a = FreezeFlags & FREEZE_ALL; return true; }
    FreezeFlags = 0;
    count_palette_time();
    return true;
}

/* $BBB8A5 (others call $BB85C1): once a logic frame, from the level's logic program */
static bool run_objects_from(bool as_a_frames_part)
{
    ASSUME(objects_in_reach() && cpu.s >= 0x0140 && cpu.s < 0x0200);
    /* The objects' routines write sprites through OamPos (the file menu's do; seen with an invented $01F2). Below the buffer that is the
     * stack with this loop's way back; the kernel sets the pointer to the buffer's start each frame. Not asked under a frame's C
     * (run_all_objects()): a level's frame sets the pointer after this loop without reading it, so the comparison has junk there in real calls. */
    if (!as_a_frames_part) ASSUME(OamPos < 0x0100 || OamPos >= 0x0200);
    /* The level's two ground routines ($1963, $1965), which the objects' movement calls through: what the loading of a level puts there, or
     * nothing yet (the same as animate_step() of c/engine_anim.c asks). Nothing writes them while the objects run. Seen invented: the high
     * byte $1966 = $B6, "the C reads the sound ports more often than the original at $BB9FBC" (level 58). */
    ASSUME((W16(0x1963) == 0 && W16(0x1965) == 0) || ground_routines_exist());
    /* The level's hook, which the Kongs' routines call at the end of their turn: one of the four that the loading of a level sets
     * (c/world_load.c), or nothing yet. With an invented one ($BBA0xx seen) the Kong runs bytes that are no routine. */
    u16 hook = W16(0x18B1);
    ASSUME((hook == 0 && W8(0x18B3) == 0) || (W8(0x18B3) == 0xBB && (hook == 0x9A86 || hook == 0x9F1F || hook == 0x9F88 || hook == 0x9FAF)));
    clear_hit_boxes();
    W16(0x006B) = 0xFF1B;                       /* the bank of Constants, and the low byte of the address behind it */
    for (int i = 0; i < 4; i++) HeldOnVoice(i) = 0;
    if (FreezeFlags != 0) return run_objects_frozen();
    ObjectReturnBank = 0x00BB;
    ObjectReturn = OBJECT_DONE;
    for (u16 o = OBJECTS_FIRST; o != OBJECTS_END; o += OBJECT_SIZE) {
        if (W16(o) == 0) continue;
        if (o != OBJECTS_FIRST) cpu.v = 0;      /* from the addition that went on to this block; a routine does not read it, but an invented state runs bytes that do (`bvs`) */
        if (last_turn(o)) return true;
        o = CurObject;
        ASSUME(is_object(o));
    }
    loop_is_over();
    if (!after_objects(0xB8FD)) return false;
    count_palette_time();
    return true;
}
void run_objects(void) { (void)run_objects_from(false); }
NATIVE(0xBBB8A5, run_objects, RTL, 0) { run_objects(); }

/* For the C of a frame that has `jsl $BB85C1` (others' areas; `run_objects` is a static's name in c/map_frames.c). back: the address behind
 * that jsl. Its three bytes lie on the stack while the objects run: what ends the frame from in here leaves them there. Called like this and
 * not as original(0xBB85C1), the frame has this loop's ASSUMEs on its side in a comparison: routine, bank and state of each object at its turn.
 * false: the level was left by the Kongs' request (after_objects()); the frame's C must do nothing more then.
 * Tried with scene's and sound's frames on 2026-12-25 (docs/objects.md, Checked by): their FAILs in invented calls did not get fewer. */
bool run_all_objects(u32 back)
{
    push8(back >> 16); push16((u16)(back - 1));
    if (!run_objects_from(true)) return false;
    cpu.s += 3;
    return true;
}
