Rogue 5.4 JEC — Windows
=========================

Rogue is a computer role-playing game that originated around 1980.
Explore a dungeon drawn with characters and symbols, fight monsters,
and seek the Amulet of Yendor. Rogue 5.4 is the final version of the
original Rogue. This port adds Japanese/English language switching,
color, Japanese and emoji input, display delays, and support for
modern operating systems.

SYSTEM REQUIREMENTS

Windows 10 / 11 (64-bit). Windows Terminal is recommended.
Use a terminal of at least 80 columns by 24 rows. The game area is
80 x 24.

INCLUDED FILES

  rogue.exe                             Standard edition
  rogue_original.exe                    Original-settings edition
  【運命の洞窟】への案内書.html           Japanese guide
  A Guide to the Dungeons of Doom.html  English guide
  LICENSE.TXT                           Copyright and license information
  README_ja.txt                         Japanese README
  README_en.txt                         This file

The standard and original-settings editions share the same gameplay.
Only their initial settings differ. The original-settings edition
starts with display settings closer to the original Rogue 5.4.

  Option                          Standard        Original settings
  -------------------------------------------------------------------
  Startup language                System locale   English
  Color                           On              Off
  Follow corridor bends           Off             Off
  Cursor                          Off             On

These settings can be changed in the in-game options screen (o).
Settings specified in ROGUEOPTS apply to either executable.

GETTING STARTED

1. Extract the ZIP into a folder of your choice. Use a writable
   folder so that the game can create save files.
   (Example: C:\Games\Rogue)

2. In File Explorer, double-click rogue.exe for the standard
   edition or rogue_original.exe for the original-settings edition.

   If the default save exists, a startup menu offers these choices:

     [R/Enter] Resume saved adventure
     [N]       Start a new adventure
     [F]       Choose another save file
     [Q]       Quit

   With no default save, a new game starts directly.
   F opens a file dialog; cancelling returns to the menu.
   Starting a new game does not delete the existing save.

3. Drag a save file onto rogue.exe (or rogue_original.exe)
   to resume that file directly.

4. To launch from a terminal, open the extracted folder, right-click
   and select "Open in Terminal". If that option is not available,
   enter powershell in the folder's address bar and press Enter.

   Standard edition:
       .\rogue.exe

   Original-settings edition:
       .\rogue_original.exe

   You can also use Command Prompt (cmd.exe). Launching with no
   arguments from an existing terminal starts a new game.

When launched by double-clicking, the program attempts to adjust
the terminal to 80 x 24. Resize it manually if necessary.
Launching from an existing terminal leaves its size unchanged.

During a game, press ! to open Windows Command Prompt. Type exit,
then press Return when prompted to return to Rogue.

SAVE FILES AND SCORES

Press S during play to save and exit. To resume the default saved
game from a terminal:

    .\rogue.exe -r

To resume a save file with another name or location:

    .\rogue.exe "adventure.save"

To view the high scores only:

    .\rogue.exe -s

For the original-settings edition, substitute rogue_original.exe
for rogue.exe. The save is removed after successful restoration.
Copy any saved game you want to keep before resuming it.

Both editions use the same default data filenames:

  Save file    rogue.save
  Score file   rogue.scr

These files use the working directory. When launched from File
Explorer, this is normally the executable's folder. Both editions
can resume the same saved game and share the high scores.
Avoid using the same save file in multiple games at the same time.
You can change the default save filename with file= in ROGUEOPTS.

Press r on the final score screen to start a new game.

To export a game record at the end of a game, set ROGUE_RECORD to
a filename. Valid game records created by the same edition can be
updated. Save/score paths and other existing files are not overwritten.

SETTING ENVIRONMENT VARIABLES IN WINDOWS

Use ROGUEOPTS to configure startup options. See the "Options"
section of the included guide for available settings and meanings.
Separate multiple settings with commas; for example, terse enables
brief messages.

Example of a temporary setting in PowerShell:

    $env:ROGUEOPTS = "language=en,terse"
    .\rogue.exe

Example in Command Prompt:

    set "ROGUEOPTS=language=en,terse"
    rogue.exe

These settings apply to the current terminal and programs launched
from it. They do not automatically apply to File Explorer launches.

To use the same settings every time, add ROGUEOPTS to your Windows
user environment variables:

  1. Press Win + R, enter sysdm.cpl and press Enter.
  2. Open "Advanced" -> "Environment Variables".
  3. Under "User variables", select "New" (or "Edit" if it exists).
  4. Enter ROGUEOPTS as the name and your settings as the value.
  5. Save with "OK". If necessary, sign out and sign in again.

Delete the user environment variable when you no longer need it.

GAME GUIDE AND LICENSE

For controls, display symbols, commands, items and options, open
"A Guide to the Dungeons of Doom.html" (English) or
"【運命の洞窟】への案内書.html" (Japanese) in your browser.
No Internet connection is required.

In option-screen text fields, Left and Right move the cursor,
Backspace removes the previous character, Delete removes the next,
Ctrl-U clears the field, Enter accepts and Esc cancels the edit.
Names, fruit and item labels are limited to 50 UTF-8 bytes; the save
path is limited to 79 bytes. Emoji appearance depends on the
terminal and font.

See LICENSE.TXT for copyright and license information.
