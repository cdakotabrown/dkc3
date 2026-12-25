/* c/engine_away.c: objects that left the screen. Not yet part of engine.h because c/enemies.h has wrappers of the same names. */
#ifndef ENGINE_AWAY_H
#define ENGINE_AWAY_H
#include "object.h"
bool leave_if_away(void);        /* $BBAB52: true = the object being run is gone or asleep */
bool is_away(void);              /* $BBAB2D (others call $BBAB29) */
bool remove_if_away(void);       /* $BBAB46 */
bool in_range(u16 margins);     /* $BBAAD4: is the point at $88/$8A within this row of the margins $BBA8BE (offset, 8 bytes a row)? */
#endif
