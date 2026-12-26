/* The pair that jumps ($B69945-$B69F46): type 18C stands in the level and leads two enemies of type 3C4. One jumps while the other waits; how often and how far
 * comes from the level's list. docs/enemies.md */
#include "enemies.h"

/* ---- $B69945: type 18C, the leader. It is not drawn itself. ----
 * +38 state, +39 the state that one of the two puts there when it is done; +5C 0 or 2: whose turn it is; +5E, +60 the two; +62 where they start and how far apart;
 * +64 jumps left, +65 jumps of a round; +66 how far a jump goes (two bytes at first: how far down each may fall); +68 what the jumpers get as +5C; +6A a byte for each;
 * +6C the length of a round; +32 the speed of the walk */
enum { TYPE_PAIR = 0x18C, SPAWN_JUMPER = 0xCA };
#define PAIR_TURN(p)       OBJ_5C(p)
#define PAIR_JUMPS_LEFT(p) W8((p) + 0x64)
#define PAIR_JUMPS(p)      W8((p) + 0x65)
#define PAIR_LENGTH(p)     OBJ_6C(p)
#define JUMPER_PAIR(j)     OBJ_32(j)
#define JUMPER_SAYS(j)     OBJ_2C(j)         /* 1: it has landed, 2: it is where it should be */
#define JUMPER_AIM(j)      OBJ_62(j)

/* $B69C91, $B69C47, $B69C54: the one whose turn it is, and the other one */
u16 jumper_of_pair(u16 pair)       { return W16((u16)(pair + PAIR_TURN(pair)) + 0x5E); }
static u16 other_of_pair(u16 pair) { return W16((u16)(pair + (PAIR_TURN(pair) ^ 2)) + 0x5E); }
static u16 this_pair(void)         { u16 o = this_object(); ASSUME(PAIR_TURN(o) == 0 || PAIR_TURN(o) == 2); return o; }       /* set to 0 or 2 below, then only turned */
NATIVE(0xB69C91, jumper_of_pair, RTS, X | Y)      { ASSUME(OBJ_5C(known_object(cpu.x)) <= 2); this_object(); cpu.y = jumper_of_pair(cpu.x); cpu.x = CurObject; }
NATIVE(0xB69C47, jumper_of_this_pair, RTS, X | Y) { cpu.y = jumper_of_pair(this_pair()); cpu.x = CurObject; }
NATIVE(0xB69C54, other_of_this_pair, RTS, X | Y)  { cpu.y = other_of_pair(this_pair()); cpu.x = CurObject; }

/* $B69C9B, $B69BAD, $B69BB6, $B69C5D */
static void pair_changes_turn(u16 o)   { PAIR_TURN(o) ^= 2; }
static void pair_turns_jumps(u16 o)    { OBJ_66(o) = negate(OBJ_66(o)); }
static void pair_begins_round(u16 o)   { PAIR_JUMPS_LEFT(o) = PAIR_JUMPS(o); }
static void pair_turns_walk(u16 o)     { PAIR_LENGTH(o) = negate(PAIR_LENGTH(o)); OBJ_32(o) = negate(OBJ_32(o)); }
static void pair_state(u16 o, u8 state) { W8(o + 0x38) = state; }       /* $B69BA6: +39 stays */
NATIVE(0xB69C9B, pair_changes_turn, RTS, X) { pair_changes_turn(known_object(cpu.x)); }
NATIVE(0xB69BAD, pair_turns_jumps, RTS, X)  { pair_turns_jumps(known_object(cpu.x)); }
NATIVE(0xB69BB6, pair_begins_round, RTS, X) { pair_begins_round(known_object(cpu.x)); }
NATIVE(0xB69C5D, pair_turns_walk, RTS, X)   { pair_turns_walk(known_object(cpu.x)); }
NATIVE(0xB69BA6, pair_state, RTS, X)        { pair_state(known_object(cpu.x), cpu.a); }

/* $B69D08, $B69CF9 */
static u16 make_jumper(void)
{
    spawn(SPAWN_JUMPER);
    OBJ_CONTACT_WORD(NewObject) = 0x0101;                   /* on the ground, and before, too */
    return NewObject;
}
NATIVE(0xB69D08, make_jumper, RTS, X | Y) { this_object(); cpu.y = make_jumper(); cpu.x = CurObject; }
static void make_jumpers(u16 o)
{
    u16 one = OBJ_5E(o) = make_jumper();
    JUMPER_PAIR(one) = o;
    u16 two = OBJ_60(o) = make_jumper();
    JUMPER_PAIR(two) = o;
}
NATIVE(0xB69CF9, make_jumpers, RTS, X) { make_jumpers(this_object()); cpu.x = CurObject; }

/* $B69CDE: both look to where the leader looks. (The original ors all of his attributes into theirs.) */
static void jumpers_look_like_pair(u16 o)
{
    OBJ_ATTR(OBJ_5E(o)) = (OBJ_ATTR(OBJ_5E(o)) & ~ATTR_FLIP_X) | OBJ_ATTR(o);
    OBJ_ATTR(OBJ_60(o)) = (OBJ_ATTR(OBJ_60(o)) & ~ATTR_FLIP_X) | OBJ_ATTR(o);
}
static void need_jumpers(u16 o) { known_object(OBJ_5E(o)); known_object(OBJ_60(o)); }
NATIVE(0xB69CDE, jumpers_look_like_pair, RTS, X) { need_jumpers(known_object(cpu.x)); jumpers_look_like_pair(cpu.x); }

/* $B69BBF: the round's length is divided by the number of jumps; the first one stands half a jump, or +62, aside */
static void pair_measures(u16 o)
{
    PAIR_JUMPS(o) = PAIR_JUMPS_LEFT(o);
    u16 jump = hw_divide(PAIR_LENGTH(o), PAIR_JUMPS_LEFT(o), 0);
    jumpers_look_like_pair(o);
    u16 aside = OBJ_62(o);
    if (looks_left(o)) jump = negate(jump); else aside = negate(aside);
    OBJ_62(o) = jump << 1;
    Tmp1A = aside != 0 ? aside : negate(half(OBJ_62(o)));
    OBJ_X(OBJ_5E(o)) += Tmp1A;
}
NATIVE(0xB69BBF, pair_measures, RTS, X) { need_jumpers(known_object(cpu.x)); pair_measures(cpu.x); }

/* $B69C11: +66 and +6A are a byte for each; both begin in state 1 */
static void pair_shares_out(u16 o)
{
    u16 one = OBJ_5E(o), two = OBJ_60(o);
    W8(one + 0x66) = W8(o + 0x66);
    W8(one + 0x38) = 1;
    W8(two + 0x38) = 1;
    W8(two + 0x66) = W8(o + 0x67);
    W8(two + 0x6A) = W8(o + 0x6B);
    W8(one + 0x6A) = W8(o + 0x6A);
}
NATIVE(0xB69C11, pair_shares_out, RTS, X) { need_jumpers(known_object(cpu.x)); pair_shares_out(cpu.x); }

/* $B69C3B */
static void pair_sets_way(u16 o) { OBJ_66(o) = OBJ_62(o); OBJ_62(o) = OBJ_X(o) + PAIR_LENGTH(o); }
NATIVE(0xB69C3B, pair_sets_way, RTS, X) { pair_sets_way(known_object(cpu.x)); }

/* $B69C6E: this one goes on to its next place, one round further */
static void jumper_walks(u16 o, u16 jumper)
{
    JUMPER_AIM(jumper) += PAIR_LENGTH(o);
    OBJ_STATE(jumper) = 3;
    OBJ_XTARGET(jumper) = OBJ_32(o);
    NewObject = jumper;
    JUMPER_SAYS(jumper) = 0;
    OBJ_XSPEED(jumper) = 0;
    start_animation_of_new(0x1FA);
}
NATIVE(0xB69C6E, jumper_walks, RTS, X) { known_object(cpu.y); jumper_walks(known_object(cpu.x), cpu.y); }

/* $B69CA3: whose turn it is gets ready to jump; the last but two of a round is a special one. -> NewObject */
static void jumper_gets_ready(u16 o)
{
    u16 jumper = jumper_of_pair(o);
    JUMPER_SAYS(jumper) = 0;
    OBJ_STATE(jumper) = 2;
    JUMPER_AIM(jumper) = OBJ_X(jumper) + OBJ_66(o);
    OBJ_64(jumper) = OBJ_Y(jumper);
    NewObject = jumper;
    OBJ_5C(jumper) = OBJ_68(o);
    OBJ_6C(jumper) = PAIR_JUMPS_LEFT(o) == 2 ? 0x1F8 : 0x1F9;               /* the animation after it */
}
NATIVE(0xB69CA3, jumper_gets_ready, RTS, X) { ASSUME(cpu.x == this_pair()); known_object(jumper_of_pair(CurObject)); jumper_gets_ready(CurObject); cpu.x = CurObject; }

static void pair_waits_for_landing(u16 o);
/* $B699CC */
static void pair_jumps(u16 o)
{
    if (PAIR_JUMPS_LEFT(o) == 0) {                                          /* the round is over: back again, and the same one begins */
        pair_begins_round(o);
        pair_changes_turn(o);
        pair_turns_jumps(o);
        jumper_gets_ready(o);
        pair_changes_turn(o);
        OBJ_64(o)--;
        start_animation_of_new(0x1FB);
        return;
    }
    jumper_gets_ready(o);
    start_animation_of_new(0x1F9);
    pair_changes_turn(o);
    JUMPER_SAYS(jumper_of_pair(o)) = 0;
    pair_state(o, 2);
    OBJ_64(o)--;
    pair_waits_for_landing(o);
}
/* $B69A0E: until the one that has jumped is down */
static void pair_waits_for_landing(u16 o) { if (JUMPER_SAYS(other_of_pair(o)) & 1) pair_jumps(o); }

static void pair_waits_for_walk(u16 o);
/* $B69A52 */
static void pair_walks(u16 o)
{
    jumper_walks(o, OBJ_5E(o));
    jumper_walks(o, OBJ_60(o));
    pair_state(o, 6);
    pair_waits_for_walk(o);
}
/* $B69A64 */
static void pair_waits_for_walk(u16 o)
{
    if (!(JUMPER_SAYS(jumper_of_pair(o)) & 2)) return;
    pair_turns_walk(o);
    pair_changes_turn(o);
    pair_walks(o);
}
/* both walk to the other's place, kept in their +5E; then in state `next` */
static void pair_changes_places(u16 o, u16 next)
{
    jumper_walks(o, OBJ_5E(o));
    jumper_walks(o, OBJ_60(o));
    u16 one = OBJ_5E(OBJ_5E(o)), two = OBJ_5E(OBJ_60(o));
    JUMPER_AIM(jumper_of_pair(o)) = two;
    JUMPER_AIM(other_of_pair(o)) = one;
    OBJ_STATE(o) = next;
    pair_waits_for_walk(o);
}

/* true: both and the leader are out of reach. Only for a pair without a group */
static bool pair_is_away(u16 o)
{
    if (W8(o + 0x0B) & 0x1F) return false;
    if (!is_away()) return false;
    u16 run = this_object();            /* `jsl IsAwayFar` leaves the object being run in Y, and +5E is read from that; it is the leader in play */
    if (other_object(OBJ_5E(run)) != 0) { CurObject = OBJ_5E(run); if (!is_away()) return false; }
    if (other_object(OBJ_60(o)) != 0) { CurObject = OBJ_60(o); if (!is_away()) return false; }
    return true;
}
static void pair(u16 o, u16 state)
{
    AimX = o;
    bool away = pair_is_away(o);
    CurObject = o;
    if (away) {
        if (OBJ_5E(o) != 0) remove_known_object(OBJ_5E(o));
        if (OBJ_60(o) != 0) remove_known_object(OBJ_60(o));
        if ((OBJ_5E(o) | OBJ_60(o)) == 0) suspend_place();                  /* both were beaten */
        leave_if_away();
        return;
    }
    switch (state) {
    case 0:                                                 /* jump on one spot, there and back */
        make_jumpers(o);
        pair_measures(o);
        PAIR_TURN(o) = 0;
        pair_shares_out(o);
        pair_sets_way(o);
        OBJ_STATE(o) = 0;
        /* fall through */
    case 1:
        pair_jumps(o);
        return;
    case 2:
        pair_waits_for_landing(o);
        return;
    case 3:
        return;
    case 4:                                                 /* only walk, there and back */
        make_jumpers(o);
        jumpers_look_like_pair(o);
        PAIR_TURN(o) = 2;
        if (looks_left(o)) { pair_turns_walk(o); OBJ_62(o) = negate(OBJ_62(o)); }
        OBJ_X(OBJ_5E(o)) -= OBJ_62(o);
        JUMPER_AIM(OBJ_5E(o)) = OBJ_X(OBJ_5E(o));
        JUMPER_AIM(OBJ_60(o)) = OBJ_X(o);
        /* fall through */
    case 5:
        pair_walks(o);
        return;
    case 6:
        pair_waits_for_walk(o);
        return;
    case 7:                                                 /* jump there, walk back */
        make_jumpers(o);
        pair_measures(o);
        PAIR_TURN(o) = 0;
        pair_shares_out(o);
        if (looks_left(o)) pair_turns_walk(o);
        pair_turns_walk(o);
        OBJ_STATE(o) = 0x0800;
        pair_sets_way(o);
        OBJ_5E(OBJ_5E(o)) = OBJ_X(OBJ_5E(o));
        OBJ_5E(OBJ_60(o)) = OBJ_X(OBJ_60(o));
        pair_jumps(o);
        return;
    case 8:
        pair_changes_turn(o);
        pair_changes_places(o, 0x0906);
        return;
    case 9:
        pair_begins_round(o);
        pair_turns_jumps(o);
        pair_changes_turn(o);
        jumper_gets_ready(o);
        pair_changes_turn(o);
        OBJ_64(o)--;
        OBJ_STATE(o) = 0x0802;
        return;
    case 10:                                                /* walk there, jump back */
        make_jumpers(o);
        pair_measures(o);
        PAIR_TURN(o) = 0;
        pair_shares_out(o);
        if (looks_left(o)) pair_turns_walk(o);
        OBJ_STATE(o) = 0x0800;
        pair_sets_way(o);
        OBJ_5E(OBJ_5E(o)) = OBJ_X(OBJ_5E(o)) + PAIR_LENGTH(o);
        OBJ_5E(OBJ_60(o)) = OBJ_X(OBJ_60(o)) + PAIR_LENGTH(o);
        pair_changes_turn(o);
        pair_changes_places(o, 0x0B06);
        return;
    case 11:
        pair_begins_round(o);
        pair_turns_jumps(o);
        jumper_gets_ready(o);
        pair_changes_turn(o);
        OBJ_64(o)--;
        OBJ_STATE(o) = 0x0C02;
        return;
    case 12:
        pair_changes_places(o, 0x0B06);
        return;
    case 13:                                                /* one was beaten ($B69ED8) */
        suspend_place();
        forget_place();
        remove_object();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB69945, pair, OBJ, 0)
{
    u16 o = known_object(cpu.y), state = entered_state();   /* from Y: CurObject is written, but not read for a pair of a group */
    ASSUME(state <= 13);
    bool begins = state == 0 || state == 4 || state == 7 || state == 10 || state == 13 || state == 3;
    if (!begins) { need_jumpers(o); ASSUME(PAIR_TURN(o) == 0 || PAIR_TURN(o) == 2); }
    /* Freshly told to jump, the one whose turn it is has not landed; so a round never goes round in one frame. */
    pair(o, state);
}

/* ---- $B69D1A: type 3C4, one of the two ---- */
enum { JUMPER_BEATEN = 5, JUMPER_ALONE = 6 };

/* $B69D33: true: the leader's block has another object now, and this one goes, too */
static bool jumper_is_lost(u16 o)
{
    if (OBJ_TYPE(known_object(JUMPER_PAIR(o))) == TYPE_PAIR) return false;
    remove_object();
    return true;
}
/* the ends of $B69ED8 and $B69F1E: true = beaten */
static bool jumper_beaten(void) { play_sound(0x659); begin_defeat(0x1FC); throw_off(); fall_away(); return true; }
static bool jumper_contact(u16 o)
{
    if (was_struck(0x0420) == NOT_STRUCK) { touch_kong(0); return false; }
    OBJ_STATE(o) = JUMPER_BEATEN;
    u16 pair = JUMPER_PAIR(o);
    OBJ_STATE(pair) = 13;
    u16 other = OBJ_5E(pair) != o ? OBJ_5E(pair) : OBJ_60(pair);
    if (other != 0) OBJ_STATE(other) = JUMPER_ALONE;
    return jumper_beaten();
}
static bool jumper_contact_alone(u16 o)
{
    if (was_struck(0x0420) == NOT_STRUCK) { touch_kong(0); return false; }
    OBJ_STATE(o) = JUMPER_BEATEN;
    return jumper_beaten();
}

static void jumper(u16 o, u16 state)
{
    if (state <= 4) {
        if (jumper_is_lost(o) || jumper_contact(o)) return;
        if (state == 2) {                                   /* waits for +5C frames, then up */
            if (OBJ_ANIMATION(o) == 0x1FB || OBJ_ANIMATION(o) == 0x1FD || OBJ_5C(o) != 0) {
                if (OBJ_ANIMATION(o) != 0x1FB && OBJ_ANIMATION(o) != 0x1FD) OBJ_5C(o)--;
                run_animation();
                return;
            }
            OBJ_STATE(o) -= 2;
            start_animation(0x1F6);
            state = 0;
            if (jumper_is_lost(o) || jumper_contact(o)) return;             /* a second time in this frame */
        }
    } else if (state != JUMPER_BEATEN) {
        if (remove_if_away()) return;
        if (state == 6 || state == 7 || state == 8 || state == 10) { if (jumper_contact_alone(o)) return; }
    }
    switch (state) {
    case 0:                                                 /* in the air */
        run_movement();
        if (on_ground_now(o)) {
            W16(o + 0x29)++;                                /* OBJ_CONTACT_BEFORE, but 16 bits wide */
            JUMPER_SAYS(o) = W8(o + 0x64) != 0;
            OBJ_STATE(o) = 1;
            OBJ_MOVEMENT(o) = 0;
            play_sound(0x638);
        }
        break;
    case 1: case 7:
        break;
    case 3:                                                 /* walks until its movement program is through */
        if (run_movement()) { OBJ_XTARGET(o) = ~OBJ_XTARGET(o); OBJ_STATE(o)++; }    /* one less than the same speed back */
        break;
    case 4:                                                 /* ... and stops */
        run_movement();
        if (minus(OBJ_XSPEED(o) ^ OBJ_XTARGET(o))) {
            OBJ_XSPEED(o) = 0;
            OBJ_XTARGET(o) = 0;
            OBJ_MOVEMENT(o) = 0;
            OBJ_STATE(o) = 1;
            start_animation(0x1FD);
        }
        break;
    case JUMPER_BEATEN:
        run_movement();
        run_animation();
        OBJ_CONSTANTS(o) = rom16(0xFF1BC2);
        if (is_away()) {
            u16 pair = JUMPER_PAIR(o);
            if (OBJ_5E(pair) == o) OBJ_5E(pair) = 0; else OBJ_60(pair) = 0;
            remove_object_one_slot();
        }
        return;
    case JUMPER_ALONE:                                      /* the other one is beaten */
        if (!(OBJ_CONTACT_WORD(o) & 1)) { OBJ_STATE(o) = 8; OBJ_6C(o) = 0x200; break; }
        OBJ_STATE(o)++;
        start_animation(0x200);
        play_sound(0x638);
        return;
    case 8:                                                 /* was in the air: comes down first */
        run_movement();
        if (on_ground_now(o)) { OBJ_STATE(o)--; play_sound(0x638); }
        break;
    case 9: {                                               /* runs away from the Kong, or towards where it looks */
        OBJ_STATE(o)++;
        OBJ_5E(o) = b6w(0x9ECF);
        OBJ_5C(o) = b6b(0x9ED1);
        OBJ_XSPEED(o) = 0;
        if (!facing_differs(OBJ_X(known_object(ActiveKong)) - OBJ_X(o), OBJ_ATTR(o))) { OBJ_5E(o) = negate(OBJ_5E(o)); OBJ_XSPEED(o)--; }
        OBJ_XTARGET(o) = OBJ_5E(o);
        OBJ_MOVEMENT(o) = 0x47;
        start_animation(0x201);
        return;
    }
    case 10:
        run_movement();
        break;
    default: NO_SUCH_STATE;
    }
    run_animation();
}
NATIVE(0xB69D1A, jumper, OBJ, 0)
{
    ASSUME(entered_state() <= 10);
    u16 o = entered_object(), pair = known_object(JUMPER_PAIR(o));
    if (OBJ_TYPE(pair) == TYPE_PAIR) { other_object(OBJ_5E(pair)); other_object(OBJ_60(pair)); }
    jumper(o, entered_state());
}
