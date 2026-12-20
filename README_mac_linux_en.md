# Rogue 5.4 JEC — macOS / Linux

[日本語](README_mac_linux_ja.md) | [A Guide to the Dungeons of Doom](rogue_en.html) | [Plain text](rogue_en.txt)

## Installing with Homebrew

To use the Homebrew distribution:

```sh
brew install leopard-gecko/game/rogue54
rogue54
```

The wizard-capable edition can be installed with `brew install leopard-gecko/game/rogue54-wizard` and started with `rogue54-wizard`. Both editions use the same default filenames, but saved games must be resumed with the edition that created them. Scores can be shared. Use a separate working directory for other versions, including 5.4.5. This edition can coexist with the core Homebrew `rogue` Formula. Rogue 5.4.5 save and score files are incompatible with this edition. For the Homebrew editions, replace `./rogue` with `rogue54` or `rogue54-wizard` in the examples below.

## Building and starting

Install the Xcode Command Line Tools on macOS, or the following packages on Debian/Ubuntu:

```sh
sudo apt install build-essential libncurses-dev libcrypt-dev
```

In the extracted source directory, run:

```sh
make
./rogue
```

Use a UTF-8 terminal at least 80 columns by 24 rows. The game area is fixed at 80 x 24.

## Resuming and scores

```sh
./rogue -r                 # Resume saved game
./rogue -s                 # Show scores
./rogue 'adventure.save'   # Resume from another save
```

During play, press S to save and Q to quit. The default files are `rogue.save` and `rogue.scr`, respectively. Start in a writable working directory. A save is removed after successful normal restoration. Press r on the game-over score screen to play again.

## Settings

```sh
ROGUEOPTS=language=ja ./rogue
ROGUEOPTS=language=en,nocolor ./rogue
ROGUEOPTS='language=en,name=Adventurer,fruit=apple' ./rogue
```

Separate multiple settings with commas. If the language is omitted or set to `language=auto`, Japanese or English is selected according to the locale. Color is enabled by default and the cursor during play is hidden by default. See [A Guide to the Dungeons of Doom](rogue_en.html) for options and commands. Japanese display requires a UTF-8 locale and wide-character curses.

## Optional installation and data directory

```sh
./configure --program=rogue --file-dir="$HOME/.rogue" --prefix="$HOME/.local"
make
make install
```

This example stores saves and scores in `~/.rogue` and installs the executable in `~/.local/bin`. The complete default save path must fit within 79 UTF-8 bytes. An absolute data path is recommended. Run `make clean` before rebuilding with a different compiler or linker configuration.

[License](LICENSE.TXT)
