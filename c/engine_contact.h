/* c/engine_contact.c: contact between objects. Not yet part of engine.h because c/enemies.h has wrappers of some of these names. */
#ifndef ENGINE_CONTACT_H
#define ENGINE_CONTACT_H
enum { RIDER_NONE, RIDER_FIRM, RIDER_NEW };
bool strike(u16 mask, u16 message);      /* $BEC1B1 ($BEC000) */
bool touches_object(u16 other);          /* $BEC25E ($BEC003) */
int  stand_on_box(u16 number);           /* $BEC04E ($BEC018): RIDER_... */
int  stand_on_fixed_box(u16 number);     /* $BEC05C ($BEC01B) */
bool hand_box_to_kong(u16 number);       /* $BEC122 ($BEC00F) */
bool kong_takes(u16 message);            /* $BEC176 ($BEC012) */
void box_at_own_point(u16 object);       /* $BEC161 ($BEC02A) */
void contact_puff(void);                 /* $BEC1E4 ($BEC021) */
void contact_point(void);                /* $BEC237 */
/* the contact of the object being run with a Kong. KONG_NOT_TOUCHED, or what the type has to do: */
enum { KONG_NOT_TOUCHED = -1, KONG_HURT = 0 /* the Kong was asked to be hurt */, KONG_BOUNCED = 1 /* the two bounce apart */, KONG_BEAT_IT = 2 /* the Kong beat it */,
       KONG_ASKED_ONLY = 0x8000 /* the answer was not carried out (bit 15 of the argument) */ };
int  kong_contact(u16 how);                      /* $BEC2F9 ($BEC009): the same answers for both Kongs and every attack */
int  kong_contact_2(u16 first, u16 others);      /* $BEC2FA ($BEC00C) */
int  kong_contact_3(u16 first, u16 second, u16 others);   /* $BEC2FB ($BEC024) */
#endif
