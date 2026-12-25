DKC3 ON THE PC
==============

This is a program for playing Donkey Kong Country 3: Dixie Kong's Double Trouble!
(Super NES, 1996) on a PC. It is the program only. The game itself, its pictures,
music and levels, comes from your own ROM of the game, which is not included.
@CODE@

You need the American version 1.0 (English and French), as an unpacked .sfc or
.smc file of 4 MB. Its SHA-1 checksum is
d737e90d91dba8620fd5c2985eb6ff2cda7f23f9. Other versions are refused, and the
program says what it thinks the file is.

This program is not made, approved or supported by Nintendo or Rare, and has no
connection with them. Donkey Kong Country 3 belongs to its owners.

This is an early package. Its logic was compared with the original in an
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
it. You can also put the ROM beside the program, or give its name on the command
line. The program checks the file and keeps a copy of it, dkc3.sfc, with your
other files (see below), so that it does not ask again. Nothing is sent anywhere.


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

  menu                    Esc                  Select + Start held
  help                    F1
  quick save, quick load  F5, F7
  rewind (hold)           R
  fullscreen              F11 or Alt+Enter
  reset (asks first)      F9

In the menu: arrows and Enter, Esc goes back. All keys and buttons can be changed
under Controls. A second controller is player 2.

The game's rules are never changed. Saved states (Save state, Load state, F5,
F7) are moments you keep yourself. The game also saves in its own way, as on the
console.


THE PROGRAM WITHOUT A WINDOW
----------------------------
@HEADLESS@ plays without picture and sound and prints numbers that
describe the console's memory after each frame. It is what the program's tests
use; you do not need it for playing.


YOUR FILES
----------
Linux: ~/.local/share/dkc3/   Windows: %APPDATA%\dkc3\   (menu, Files, shows the
folder). Start the program with --folder PATH to keep them elsewhere.

  dkc3.sfc        the copy of your ROM. Please do not pass it on: it belongs to
                  the game's owners
  dkc3.srm        the cartridge's battery memory: the game's own saves
                  (.bak: how it was at the last start)
  dkc3.ini        settings
  states/         saved states


IF SOMETHING IS WRONG
---------------------
  The ROM is refused          the program says why. It must be the American
                              version 1.0, unpacked (not a .zip), unchanged
  Crackling sound             menu, Sound, Sound delay: Safe
  A torn line in the picture  menu, Video, Avoid tearing (vsync): On
  Controller not recognised   put a gamecontrollerdb.txt next to the program
  The settings are a mess     close the program and delete dkc3.ini


LICENCES
--------
The folder "licences" holds the licences of the parts written by others: SDL2
for window, sound and controllers, LakeSnes for the sound chip@MINGW@.
The program itself is under the MIT licence.
