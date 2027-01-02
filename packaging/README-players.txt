DKC3 ON THE PC
==============

This is a program for playing Donkey Kong Country 3: Dixie Kong's Double Trouble!
(Super NES, 1996) on a PC. The game's pictures, music, levels and texts are not
in it: they come from your own ROM of the game, which is not included.
@CODE@

You need the American version 1.0 (English and French), as an unpacked .sfc or
.smc file of 4 MB. Its SHA-1 checksum is
d737e90d91dba8620fd5c2985eb6ff2cda7f23f9. Other versions are refused, and the
program says what it thinks the file is.

This program is not made, approved or supported by Nintendo or Rare, and has no
connection with them. Donkey Kong Country 3 belongs to its owners.

This is an early package. The program was compared with the original in an
emulator, frame by frame, by scripts; nobody has played it through by hand yet.


STARTING
--------
Windows   Unpack the whole ZIP into a folder of your own, for instance on the
          desktop, not into "Program Files". Start dkc3.exe. Windows may say
          that it does not know the publisher: More info, Run anyway.
          Windows 10 (version 1903) or later, 64 bits.
Linux     tar xf @LINUX@, then start dkc3/dkc3
          64-bit PC (x86-64) with glibc @GLIBC@ or later. Nothing else has to be
          installed.

At the first start, drop your ROM file on the window, or press Enter to choose
it. The program takes what it needs out of it into a folder "assets"; that takes
a few seconds and is needed only once. After that the ROM is not needed again,
and the program keeps no copy of it. Nothing is sent anywhere. You can also put
the ROM beside the program, or give its name on the command line.

To play on another computer, copy the folder "assets" along with the program.


PLAYING
-------
                          Keys                 Controller (by position)
  move                    arrows               direction pad, left stick
  B (jump)                Z                    lower button
  Y (run, pick up)        A                    left button
  A                       X                    right button
  X                       S                    upper button
  L, R                    Q, W                 shoulder buttons
  Start                   Enter                Start
  Select                  right Shift          Back (Select)
                            or Backspace

  menu                    Esc                  Guide, or Select + Start held
                                                 for half a second
  help                    F1
  quick save, quick load  F5, F7
  rewind (hold)           R                    left trigger
  fast forward (hold)     Tab                  right trigger
[GAME_RETRY
  retry the level         F2                   press the right stick
]
  freeze, one picture on  P or Pause, N
  screenshot              F12
  fullscreen              F11 or Alt+Enter
  reset (asks first)      F9

In the menu: arrows and Enter, Esc goes back. All keys and buttons can be changed
under Controls. A second controller is player 2; player 2 can have keys, too.
With one controller for two players: Controls, Swap the controllers.


WHAT THE OPTIONS DO
-------------------
The game's rules are never changed. Each of these can be switched off.

  Less button delay    (Game) What a button does shows one picture (1/60 s)
                       sooner than the console could show it. On at first.
  No sprite limit      (Video) The console drew at most 32 sprites on a line.
                       On: all are drawn, so nothing is cut off where many
                       meet. Off at first.
  Fast forward         While you hold Tab or the right trigger the game runs
                       faster: 2 to 10 times, 4 at first (Game, Fast forward
                       speed). Nothing is skipped; it never happens by itself.
[GAME_RETRY
  Retry                F2 or a press on the right stick puts you back at the
                       start of the level, as you were then.
]
  Rewind               Hold R or the left trigger to go back in time (Game).
[GAME_RUMBLE
  Rumble               (Game) The controller shakes when a Kong is hit or lost,
                       a barrel shoots, a boss is hit, the ground shakes, and
                       after a long fall. Off at first.
]
[GAME_VOLUMES
  Volume, Music,       (Sound) How loud everything is, and the tunes and the
  Effects              effects on their own. 100 % is as on the console.
]
[!GAME_VOLUMES
  Volume               (Sound) How loud everything is. 100 % is as on the console.
]
  Save by itself       (Game) Keeps the start of the last three levels and the
                       moment when you close the program in the middle of a
                       game; the next start offers to go on there. They are
                       under Load state.
  Scaling, Pixel shape (Video) Sharp, whole steps, smooth, or the look of a TV.

Saved states (Save state, Load state, F5, F7) are moments you keep yourself.
The game also saves in its own way, as on the console. Loading a state never
changes what the game has saved.


YOUR FILES
----------
They are next to the program, or in your user folder if the program's folder
cannot be written to (menu, Files, "Open the folder with your files").

  assets/         what was taken from your ROM. Please do not pass it on: it
                  belongs to the game's owners, just like the ROM. The
                  files are pictures (PNG), sounds (WAV), texts and tables.
                  If you change one, the game uses it as it is and the
                  program tells you which files are not the ROM's
  dkc3.srm        the cartridge's battery memory: the game's own saves
                  (.bak: how it was at the last start)
  dkc3.ini        settings
  states/         saved states
  screenshots/


IF SOMETHING IS WRONG
---------------------
  The ROM is refused          the program says why. It must be the American
                              version 1.0, unpacked (not a .zip), unchanged
  It asks for the ROM again   a file in "assets" is missing or cannot be read
                              (the program names it); give it the ROM once
                              more, or put the file back
  Crackling sound             menu, Sound, Sound delay: Safe
  A torn line in the picture  menu, Video, Avoid tearing (vsync): On
  Buttons feel late           menu, Video, Avoid tearing (vsync): Off;
                              menu, Game, Less button delay: On
  Controller not recognised   put a gamecontrollerdb.txt next to the program
  Nothing can be saved        move the program to a folder of your own
  The settings are a mess     close the program and delete dkc3.ini


THE PROGRAM WITHOUT A WINDOW
----------------------------
@HEADLESS@ plays without picture and sound and prints numbers that
describe the console's memory after each frame. It is what the program's tests
use; you do not need it for playing.


LICENCES
--------
The folder "licences" holds the licences: SDL2 (window, sound, controllers),
LakeSnes (the sound chip)@MINGW@, and the MIT licence of this
program's own code (dkc3.txt, umihara-kawase.txt). The game's code and data are
their owners', whatever these licences say.
