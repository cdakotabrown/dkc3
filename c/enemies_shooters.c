/* Who shoots ($B6BB47-$B6BDFC). docs/enemies.md. The shots leave with the animation: steps 58 and 60 in c/enemies_steps.c */
#include "enemies.h"

/* ---- $B6BB47: type 448 ----
 * +5C-+62 its spawn timer, +64 what it shoots (low byte), +66 its place, +68 the shot's speed, +6A how far the shot flies, +6C frames until it can throw the Kong up
 * again; +18 not 0: it does not go back and forth; +1A, +1C the tiles of its shots, once they are known */
#define SHOOTER_PAUSE(o) OBJ_6C(o)
#define ShooterBelow     W16(0x1B6B)      /* the one that shoots from below the picture */
#define ShooterKept      W16(0x054F)      /* its +64 is kept here for the next try in level $4A */
enum { LEVEL_WITH_SHOOTER = 0x4A, SHOOTER_BEATEN = 4, SHOTS = 0xFC4E, SHOT_TILES = 0xFC65 };
enum { SHOOTER_CARRIES_BY_PICTURE = 0xBD63, SHOOTER_CARRIES = 0xBD81 };

/* $B6BD63, $B6BD81: when all objects have run: it can be stood on; three boxes, by its picture */
static void shooter_carries_by_picture(void)
{
    u16 picture = OBJ_FRAME(this_object()) - 0x3552;
    stand_on_fixed_box(minus(picture) ? 0x25 : picture == 0 ? 0x26 : 0x27);
}
NATIVE(0xB6BD63, shooter_carries_by_picture, RTL, 0) { shooter_carries_by_picture(); }
NATIVE(0xB6BD81, shooter_carries, RTL, 0) { this_object(); stand_on_box(cpu.a); }

static void shooter_shows(u16 how_it_carries)
{
    if (leave_if_away()) return;
    defer_call(how_it_carries, 0xB6);
    run_animation();
}

/* $B6BDC0: throws the Kong up who comes from above */
static void shooter_throws_kong(u16 o)
{
    load_hit_box();
    NoContactEffect++;
    u16 kong;                                               /* what the contact leaves in Y: the original stores that */
    if (kong_contact_who(0x8455, 0x8455, &kong) == KONG_NOT_TOUCHED) return;
    if (!ask_kong_action(0x0F)) return;
    AskedBy = kong;
    SHOOTER_PAUSE(o) = 4;
    AskedXSpeed = 0;
    AskedYSpeed = -0x670;
    AskedValue = 0;
}
NATIVE(0xB6BDC0, shooter_throws_kong, RTS, X) { shooter_throws_kong(this_object()); cpu.x = CurObject; }

/* the beginning of $B6BD86 and $B6BDAE: only one kind of attack beats it; then its routine is over */
static bool shooter_beaten(void)
{
    if (was_struck(0x20) != STRUCK) return false;
    be_beaten(SHOOTER_BEATEN, 0x282);
    return true;
}
static bool shooter_contact(u16 o)                         /* $B6BD86 */
{
    if (shooter_beaten()) return true;
    if ((u16)(OBJ_Y(o) - 0x20) < OBJ_Y(ActiveKong)) shooter_throws_kong(o);
    SHOOTER_PAUSE(o) = 0;
    return false;
}
static bool shooter_contact_paused(u16 o)                  /* $B6BDAE */
{
    if (shooter_beaten()) return true;
    if (SHOOTER_PAUSE(o) != 0) SHOOTER_PAUSE(o)--; else shooter_throws_kong(o);
    return false;
}

/* $B6BCFB, $B6BD08 */
static void shooter_is_kept(u16 o) { if (LevelNumber == LEVEL_WITH_SHOOTER) ShooterKept = OBJ_64(o); }
NATIVE(0xB6BCFB, shooter_is_kept, RTS, X | Y) { shooter_is_kept(known_object(cpu.x)); }
static void shooter_takes_place(u16 o) { if (W8(o + 0x64) == 2) OBJ_62(o) = OBJ_2C(o); }
NATIVE(0xB6BD08, shooter_takes_place, RTS, X) { shooter_takes_place(known_object(cpu.x)); }

/* $B6BD17: makes a shot of its kind. Its pictures share their place in VRAM with all others of the kind ($155E changes when new ones are loaded); where that is stays in +1C,
 * and each kind has its own first tile in it. -> NewObject */
void spawn_shot(u16 o)
{
    u8 kind = OBJ_64(o);
    u16 loaded = W16(0x155E);
    spawn_no_slot(b6w(SHOTS + kind * 2));
    u16 shot = NewObject;
    OBJ_60(shot) = 1;
    if (W16(0x155E) != loaded || OBJ_GROUND_BELOW(o) == 0) {
        OBJ_GROUND(o) = OBJ_ATTR(shot);
        OBJ_GROUND_BELOW(o) = 1;
    }
    W8(shot + 0x1E) = b6b(SHOT_TILES + kind * 2) + W8(o + 0x1C);
}
NATIVE(0xB6BD17, spawn_shot, RTS, X | Y) { ASSUME(W8(known_object(cpu.x) + 0x64) < 11); ASSUME(cpu.x == CurObject); spawn_shot(cpu.x); cpu.x = CurObject; cpu.y = NewObject; }

/* $B6BDEE */
static void shooter_contact_below(void) { fixed_hit_box(0x28); kong_contact(0x0459); }
NATIVE(0xB6BDEE, shooter_contact_below, RTS, X) { this_object(); shooter_contact_below(); cpu.x = CurObject; }

static void shooter_from_below(u16 o)
{
    shooter_is_kept(o);
    if (!spawn_timer(o)) return;
    if (!is_away()) play_sound(0x60C);
    shooter_takes_place(o);
    spawn_shot(o);
    u16 shot = NewObject;
    OBJ_X(shot) = OBJ_X(o) - 8;
    OBJ_Y(shot) = CameraY + 0x110;
    OBJ_5E(shot) = OBJ_6A(o);
    OBJ_YSPEED(shot) = OBJ_68(o);
}
static void shooter(u16 o, u16 state)
{
    switch (state) {
    case 0:
        start_spawn_timer(o);
        OBJ_STATE(o)++;
        OBJ_66(o) = OBJ_X(o);
        if (facing_differs(OBJ_68(o), OBJ_ATTR(o))) OBJ_68(o) = negate(OBJ_68(o));
        split_place();
        return;
    case 1:                                                 /* waits for the next shot */
        if (shooter_contact(o)) return;
        if (spawn_timer(o)) {
            OBJ_STATE(o)++;
            if (OBJ_GROUND_Y(o) != 0) { OBJ_STATE(o) = 8; start_animation(0x286); }
            else start_animation(0x27C);
            defer_call(SHOOTER_CARRIES_BY_PICTURE, 0xB6);
        } else shooter_shows(SHOOTER_CARRIES_BY_PICTURE);
        return;
    case 2: {                                               /* the shot throws it back ($B6FBC7); when that is over it goes to its place again */
        if (shooter_contact_paused(o)) return;
        if (OBJ_GROUND_Y(o) == 0) move_split_place();
        u16 speed = OBJ_XSPEED(o);
        if (minus(speed)) speed += 0x80;
        if (facing_differs(speed - 0x40, OBJ_ATTR(o))) { leave_or_animate(); return; }
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = looks_left(o) ? -0xC0 : 0xC0;
        OBJ_STATE(o)++;
        start_animation(0x27D);
        return;
    }
    case 3:
        if (OBJ_ANIMATION(o) != 0x27E) { shooter_shows(SHOOTER_CARRIES); return; }
        if (OBJ_GROUND_Y(o) == 0) {
            if (shooter_contact(o)) return;
            move_split_place();
            if (facing_differs(OBJ_X(o) - OBJ_66(o), OBJ_ATTR(o))) { shooter_shows(SHOOTER_CARRIES_BY_PICTURE); return; }
        }
        OBJ_XSPEED(o) = 0;
        OBJ_STATE(o) = 1;
        start_animation(0x281);
        split_place();
        shooter_shows(SHOOTER_CARRIES_BY_PICTURE);
        return;
    case SHOOTER_BEATEN:
        beaten_flies();
        return;
    case 5:                                                 /* the one that shoots upwards: only one at a time */
        if (ShooterBelow != 0) { suspend_place(); forget_place(); remove_object(); return; }
        start_spawn_timer(o);
        OBJ_STATE(o)++;
        ShooterBelow = o;
        if (LevelNumber == LEVEL_WITH_SHOOTER && ShooterKept != 0) OBJ_64(o) = ShooterKept;
        return;
    case 6:
        shooter_is_kept(o);
        if ((u16)(CameraY + 0x110) < OBJ_Y(o)) {            /* the picture has left it: from now on the shots come from the lower edge */
            OBJ_COLLIDES(o) = 0;
            OBJ_VISIBLE(o) = HIDDEN;
            OBJ_STATE(o)++;
            give_palette_back(o);
            shooter_from_below(o);
            return;
        }
        shooter_contact_below();
        if (!spawn_timer(o)) { run_animation(); return; }
        if (!is_away()) play_sound(0x60C);
        shooter_takes_place(o);
        start_animation(0x27F);
        return;
    case 7:
        shooter_from_below(o);
        return;
    case 8:
        if (!shooter_contact_paused(o)) leave_or_animate();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6BB47, shooter, OBJ, 0) { known_object(ActiveKong); ASSUME(W8(entered_object() + 0x64) < 11 || entered_state() < 6); shooter(CurObject, entered_state()); }

/* ---- $B6BDFD: types 0EC and 44C, the shots ----
 * +5C what it does: 0 breaks at once, 1 is knocked away, 2 bursts; +5E how far it flies (X, or Y when it flies upwards), +60 frames before it can touch anything, +6C bits:
 * is there another one in it? */
enum { SHOT_BREAKS, SHOT_IS_KNOCKED_AWAY, SHOT_BURSTS, SPAWN_FROM_SHOT = 0x1CC };

static void shot_breaks(void) { play_sound(0x60C); original(0xBEC030, RTL); remove_object(); }      /* $B6BE40 */
static void shot_knocked_away(u16 o)                        /* $B6BE91 */
{
    OBJ_XSPEED(o) = OBJ_X(o) >= OBJ_X(ActiveKong) ? 0x500 : -0x500;
    OBJ_XTARGET(o) = 0;
    OBJ_COLLIDES(o) = 0;
    OBJ_YSPEED(o) = 0x100;
    OBJ_ATTR(o) |= ATTR_PRIORITY;
    OBJ_STATE(o)++;
}
static bool shot_touched(u16 how) { return was_struck(0x18) != NOT_STRUCK || kong_contact(how) != KONG_NOT_TOUCHED; }
/* $B6BF85: the Kong is thrown sideways with the shot's Y speed (that is what the original does) */
static bool shot_throws_kong(u16 o)
{
    if (!ask_kong_action(0x0E)) return false;
    AskedXSpeed = OBJ_YSPEED(o);
    return true;
}
/* true = its routine is over */
static bool shot_contact(u16 o)
{
    load_hit_box();
    ASSUME(OBJ_5C(o) <= 2);
    switch (OBJ_5C(o)) {
    case SHOT_BREAKS:
        if (!shot_touched(0x0808) && !strike(0x40, 0x10)) return false;
        shot_breaks();
        return true;
    case SHOT_IS_KNOCKED_AWAY:
        if (ShooterBelow != 0) {
            if (was_struck(0x18) != NOT_STRUCK) { shot_knocked_away(o); return true; }
            if (kong_contact(0x8808) != KONG_NOT_TOUCHED) {
                play_sound(0x76D);
                if (shot_throws_kong(o) || shot_touched(0x0808)) { shot_knocked_away(o); return true; }
            }
        } else if (shot_touched(0x0808)) { shot_knocked_away(o); return true; }
        if (!strike(0x40, 0x0410)) return false;
        shot_knocked_away(o);
        return true;
    default:
        AimX = 0;
        if (!shot_touched(0) && (!strike(0x40, 0x38) || OBJ_TYPE(OtherObject) == 0x448)) return false;       /* not by a shooter */
        bomb_bursts();
        return true;
    }
}
static void shot(u16 o, u16 state)
{
    if (state == 1) { run_movement_program(4); remove_if_away(); return; }
    ASSUME(state == 0);                                     /* NO_SUCH_STATE */
    ASSUME(OBJ_MOVEMENT(o) == 1);                           /* all five spawn scripts of the types 0EC and 44C say so, and only state 1 runs another one */
    if (OBJ_60(o) != 0) OBJ_60(o)--;
    else if (shot_contact(o)) return;
    run_movement();
    bool far;
    if (OBJ_XSPEED(o) != 0) far = !minus((u16)(OBJ_X(o) - OBJ_5E(o)) ^ OBJ_XSPEED(o));
    else {
        if (minus(OBJ_Y(o) + 0x1E - CameraY)) { remove_object(); return; }
        far = minus(OBJ_Y(o) - OBJ_5E(o));
    }
    if (!far) { if (OBJ_ANIMATION(o) != 0) run_animation(); return; }
    if (remove_if_away()) return;
    switch (OBJ_5C(o)) {
    case SHOT_BREAKS:
        shot_breaks();
        return;
    case SHOT_IS_KNOCKED_AWAY: {
        bool more = OBJ_6C(o) & 1;
        OBJ_6C(o) >>= 1;
        if (!more) { shot_knocked_away(o); return; }
        remove_known_object(o);
        spawn(SPAWN_FROM_SHOT);
        OBJ_XTARGET(NewObject) = OBJ_XSPEED(NewObject) = OBJ_XSPEED(o);
        OBJ_AWAY_TIME(NewObject) = 0x4040;
        return;
    }
    default:
        bomb_bursts();
    }
}
NATIVE(0xB6BDFD, shot, OBJ, 0) { known_object(ActiveKong); ASSUME(OBJ_5C(entered_object()) <= 2); shot(CurObject, entered_state()); }

/* ---- $B6BF99: type 450, a switch that changes what the shooter shoots (the two bytes of its +64 change places) and shows it ----
 * +5C not 0: it belongs to the one that shoots from below; +5E frames until it can be used again */
enum { SWITCH_BOX = 0x2C, SWITCH_LOOKS = 0xC027 };          /* for each kind of shot: animation, palette */
static u16 shooter_of_switch(u16 o) { return OBJ_5C(o) != 0 ? ShooterBelow : find_in_group(0x448); }          /* $B6C014 */
static void shot_switch(u16 o, u16 state)
{
    u16 shooter;
    switch (state) {
    case 0:
        fixed_hit_box(SWITCH_BOX);
        if (find_kong_in_box() || was_struck(0x1000) != NOT_STRUCK) {
            play_level_sound(0x2E);
            OBJ_5E(o) = 0x19;
            OBJ_STATE(o)++;
            shooter = shooter_of_switch(o);
            if (shooter == 0 && OBJ_5C(o) == 0) break;
            OBJ_64(shooter) = swap_bytes(OBJ_64(shooter));
            goto shows;
        }
        goto looks;
    case 1:                                                 /* until its time is over and no Kong is in it */
        if (OBJ_5E(o) != 0 && --OBJ_5E(o) != 0) goto looks;
        fixed_hit_box(SWITCH_BOX);
        if (!find_kong_in_box()) OBJ_STATE(o)--;
    looks:
        shooter = shooter_of_switch(o);
        if (shooter == 0 && OBJ_5C(o) == 0) break;
    shows: {
        u16 look = SWITCH_LOOKS + W8(shooter + 0x64) * 4;
        if (b6w(look) == OBJ_ANIMATION(o)) break;
        set_palette_of(o, b6w(look + 2));
        start_animation(b6w(look));
        break;
    }
    case 2:
        break;
    default: NO_SUCH_STATE;
    }
    leave_if_away();
}
NATIVE(0xB6BF99, shot_switch, OBJ, 0) { known_object(ActiveKong); other_object(ShooterBelow); shot_switch(entered_object(), entered_state()); }
