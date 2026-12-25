/* The Kongs, 13: a Kong's turn, $B89F2C-$B89F4F: the routines of the types $22C and $230, which the objects' loop runs, and the table of the 120 states. docs/kongs.md */
#include "kong.h"

void native_state_free_flight(void), native_state_walk(void), native_state_air(void), native_state_roll(void), native_state_05(void), native_state_absent(void), native_state_air_2(void),
     native_state_rope_across(void), native_state_rope_across_end(void), native_state_0a(void), native_state_rope_up(void), native_state_rope_up_end(void), native_state_fallen(void),
     native_state_bounce(void), native_state_carry(void), native_state_carry_air(void), native_state_set_down(void), native_state_throw(void), native_state_hook(void), native_state_15(void),
     native_state_handle_up(void), native_state_handle_up_end(void), native_state_swim(void), native_state_skip_water(void), native_state_leave_fall(void), native_state_leave_walk(void),
     native_state_in_barrel(void), native_state_barrel_shot(void), native_state_leave_swim(void), native_state_wait_fade(void), native_state_wait_bonus_end(void), native_state_pushed(void),
     native_state_handle_lift(void), native_state_ride_walk(void), native_state_ride_air(void), native_state_ride_surface(void), native_state_ride_carry(void),
     native_state_ride_carry_air(void), native_state_ride_duck(void), native_state_ride_throw(void), native_state_ride_suck(void), native_state_ride_cry(void), native_state_ride_charge(void),
     native_state_fly(void), native_state_fly_strike(void), native_state_fly_turn(void), native_state_fly_pushed(void), native_state_fly_hurt(void), native_state_ride_fallen(void),
     native_state_follow(void), native_state_follow_into(void), native_state_with_other(void), native_state_hurt(void), native_state_hurt_run(void), native_state_hurt_flee(void),
     native_state_takeover_wait(void), native_state_takeover(void), native_state_tag_arc(void), native_state_rocket(void), native_state_team_wait(void), native_state_climb_shoulders(void),
     native_state_team_walk(void), native_state_on_shoulders(void), native_state_put_down(void), native_state_get_down(void), native_state_team_catch(void), native_state_team_air(void),
     native_state_team_throw(void), native_state_46(void), native_state_thrown_away(void), native_state_thrower_waits(void), native_state_thrown(void), native_state_thrown_landed(void),
     native_state_catch_up(void), native_state_thrown_fetched(void), native_state_thrown_stands(void), native_state_fly_to_thrown(void), native_state_thrown_heavy(void),
     native_state_thrown_fell(void), native_state_thrown_rolls(void), native_state_on_ball(void), native_state_thrown_holds(void), native_state_fly_to_leaver(void),
     native_state_leaver_waits(void), native_state_still(void), native_state_in_vehicle(void), native_state_in_vehicle_other(void), native_state_wait_start(void),
     native_state_wait_start_2(void), native_state_vehicle_out(void), native_state_vehicle_gone(void), native_state_mount_lost(void), native_state_handle_other(void),
     native_state_updraft(void), native_state_swap_1(void), native_state_swap_2(void), native_state_dive(void), native_state_dive_pick(void), native_state_dive_carry(void),
     native_state_dive_turn(void), native_state_ride_67(void), native_state_ride_68(void), native_state_69(void), native_state_duck(void), native_state_6b(void), native_state_6c(void),
     native_state_6d(void), native_state_swap_water_1(void), native_state_swap_water_2(void), native_state_script_hidden(void), native_state_script_stand(void), native_state_script_float(void),
     native_state_script_walk(void), native_state_script_other(void), native_state_script_start(void), native_state_script_jump(void), native_state_script_cheer(void);

/* In the order of the table $B8A191 (address, flags), of which the C reads only the flags: state_flags(). enum KongState has the names and what each is. */
static void (*const states[STATE_COUNT])(void) = {
    /* 00 */ native_state_free_flight, native_state_walk, native_state_air, native_state_roll, native_state_roll, native_state_05, native_state_absent, native_state_air_2,
    /* 08 */ native_state_rope_across, native_state_rope_across_end, native_state_0a, native_state_rope_up, native_state_rope_up_end, native_state_fallen, native_state_roll, native_state_bounce,
    /* 10 */ native_state_carry, native_state_carry_air, native_state_set_down, native_state_throw, native_state_hook, native_state_15, native_state_handle_up, native_state_handle_up_end,
    /* 18 */ native_state_swim, native_state_skip_water, native_state_leave_fall, native_state_leave_walk, native_state_in_barrel, native_state_barrel_shot, native_state_leave_swim, native_state_wait_fade,
    /* 20 */ native_state_wait_bonus_end, native_state_pushed, native_state_handle_lift, native_state_ride_walk, native_state_ride_air, native_state_ride_surface, native_state_ride_carry, native_state_ride_carry_air,
    /* 28 */ native_state_ride_duck, native_state_ride_throw, native_state_ride_suck, native_state_ride_cry, native_state_ride_charge, native_state_fly, native_state_fly_strike, native_state_fly_turn,
    /* 30 */ native_state_fly_pushed, native_state_fly_hurt, native_state_ride_fallen, native_state_follow, native_state_follow_into, native_state_with_other, native_state_hurt, native_state_hurt_run,
    /* 38 */ native_state_hurt_flee, native_state_takeover_wait, native_state_takeover, native_state_tag_arc, native_state_rocket, native_state_team_wait, native_state_climb_shoulders, native_state_team_walk,
    /* 40 */ native_state_on_shoulders, native_state_put_down, native_state_get_down, native_state_team_catch, native_state_team_air, native_state_team_throw, native_state_46, native_state_thrown_away,
    /* 48 */ native_state_thrower_waits, native_state_thrown, native_state_thrown_landed, native_state_catch_up, native_state_thrown_fetched, native_state_thrown_stands, native_state_fly_to_thrown, native_state_thrown_heavy,
    /* 50 */ native_state_thrown_fell, native_state_thrown_rolls, native_state_on_ball, native_state_thrown_holds, native_state_fly_to_leaver, native_state_leaver_waits, native_state_still, native_state_on_ball,
    /* 58 */ native_state_in_vehicle, native_state_in_vehicle_other, native_state_wait_start, native_state_wait_start_2, native_state_vehicle_out, native_state_vehicle_gone, native_state_mount_lost, native_state_handle_other,
    /* 60 */ native_state_updraft, native_state_swap_1, native_state_swap_2, native_state_dive, native_state_dive_pick, native_state_dive_carry, native_state_dive_turn, native_state_ride_67,
    /* 68 */ native_state_ride_68, native_state_69, native_state_duck, native_state_6b, native_state_6c, native_state_6d, native_state_swap_water_1, native_state_swap_water_2,
    /* 70 */ native_state_script_hidden, native_state_script_stand, native_state_script_float, native_state_script_walk, native_state_script_other, native_state_script_start, native_state_script_jump, native_state_script_cheer,
};

/* The state does the whole turn, up to the jump back to the loop. As the loop does not call this, this does not call the state: both are jumps. */
static void kong_turn(u16 data, u16 data_of_the_other)
{
    AnimKong = data;
    W16(0x0074) = data_of_the_other;
    u16 k = this_object();
    Constants = OBJ_CONSTANTS(k);
    cpu.db = 0xB8;
    u16 state = OBJ_STATE(k);
    ASSUME(state < STATE_COUNT);
    cpu.a = cpu.x = state * 4;                  /* what the state finds in the registers: its place in the table, and the Kong */
    cpu.y = k;
    states[state]();
}
NATIVE(0xB89F2C, kong_1_turn, OBJ, 0) { kong_turn(KONG_1_DATA, KONG_2_DATA); }
NATIVE(0xB89F34, kong_2_turn, OBJ, 0) { kong_turn(KONG_2_DATA, KONG_1_DATA); }
