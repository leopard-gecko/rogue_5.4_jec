# Optional native Windows Unicode file probe
From the source root in MSYS2 UCRT64:
```sh
gcc -std=gnu89 -DPDC_WIDE=1 -DPDC_FORCE_UTF8=1 -I/ucrt64/include/pdcurses -Isrc -Ijec -Iwindows \
    tests/win_files_native.c windows/jec_windows.c windows/jec_win_modes.c -lshell32 -ladvapi32 -o win_files_native.exe
./win_files_native.exe '冒険者⚔🍎.save'
```
Alternatively run the probe from Windows Terminal / PowerShell:
```powershell
.\win_files_native.exe '冒険者⚔🍎.save'
```
The probe creates a new temporary directory, tests the actual Unicode file
adapter, and removes its own test files. It tests binary contents, exclusive
open, identity (including case and relative alias detection), exclusive record creation, atomic Unicode replacement (including failed replacement), deletion by handle, lock/unlock, Unicode argv and environment.
It does not play the game or validate the save/record format. Use the Windows
README's manual game test for that.
