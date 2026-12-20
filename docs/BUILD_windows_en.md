# Rogue 5.4 JEC — Windows

Targets Windows 10/11 x64. See the [Windows README](../windows/README_en.txt) for running the game, saved games, scores and startup options. Windows Terminal is recommended.

## Build from source

In the MSYS2 UCRT64 shell:

```sh
pacman -S --needed make diffutils mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-pdcurses
make
```

The PDCursesMod VT library is statically linked. No MSYS2 or additional PDCursesMod DLL is required to run the distributed executable.

- `make original`: original-settings edition (`rogue_original.exe`, sharing the standard data filenames)
- `make MASTER=1` or `make wizard`: enable wizard functionality
- `make PROGRAM=rogue`: executable basename (PROG is also supported)
- `make FILEDIR='C:/Games/Rogue'`: data directory; create a writable directory first
- `make clean`: remove Windows build objects and the named executable

The default save path including its filename must fit within 79 UTF-8 bytes. Use forward slashes in build-time paths. Do not embed a personal FILEDIR in redistributable builds.

## Distribution archives

```sh
make dist.src
make dist.win
```

The first target creates a source tar.gz and ZIP. The second creates a single ZIP with the standard and original-settings executables, Japanese and English READMEs and guides, and license notices. Packaging uses an isolated staging directory instead of modifying local build files, config.mk or saved games and scores. The Windows distribution uses the working directory for data files. PROGRAM controls the executable, ZIP, data filenames, and the data names in the staged READMEs and guides.

To cross-compile outside UCRT64, use `make -f Makefile.win` with CC and MINGW_PREFIX. Packaging requires zip or bsdtar.

## Testing

Windows x64 cross-builds and mock tests have been completed. See [the native test checklist (Japanese)](../tests/WINDOWS_TEST_ja.md) for remaining real-terminal, IME and file-operation testing.
