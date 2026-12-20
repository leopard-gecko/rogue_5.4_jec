# Rogue 5.4 JEC — macOS / Linux

[日本語](README_mac_linux_ja.md) | [A Guide to the Dungeons of Doom](rogue_en.html) | [Plain text](rogue_en.txt)

You can install Rogue with Homebrew or build it from source.

Use a UTF-8 terminal at least 80 columns by 24 rows. The game area is fixed at 80 x 24.

## Installing with Homebrew

If you use Homebrew, install Rogue with the following command:

```sh
brew install leopard-gecko/game/rogue54
```

To keep saved games separate from those of other versions, create a dedicated working directory before starting the game.

```sh
mkdir -p "$HOME/Games/Rogue54"
cd "$HOME/Games/Rogue54"
rogue54
```

To use the wizard-capable edition, also start it from the dedicated working directory:

```sh
brew install leopard-gecko/game/rogue54-wizard
rogue54-wizard
```

This edition can coexist with the core Homebrew `rogue` Formula.

## Building from source

### Obtaining the source code

Download `rogue-src.tar.gz` from the [Releases](https://github.com/leopard-gecko/rogue_5.4_jec/releases) page. In the directory containing the downloaded file, run:

```sh
tar -xzf rogue-src.tar.gz
cd Rogue54_JEC
```

### macOS prerequisites

If the Xcode Command Line Tools are not already installed, install them with:

```sh
xcode-select --install
```

### Linux prerequisites

On Debian/Ubuntu, install the following packages:

```sh
sudo apt update
sudo apt install build-essential libncurses-dev libcrypt-dev
```

### Building and starting (macOS / Linux)

In the extracted source directory, run:

```sh
make
```

A successful build creates the `rogue` executable.

```sh
./rogue
```

You can play directly without installing the executable.

## Save files and scores

By default, the following files are created in the directory from which you start the game. Use a writable working directory.

| Filename | Contents |
|---|---|
| `rogue.save` | Saved game |
| `rogue.scr` | Scores |

Rogue 5.4.5 save and score files are incompatible with this edition. Use a separate working directory for each version. Saved games must be resumed with the standard or wizard-capable edition that created them. Scores can be shared when both editions use the same score filename.

| Action | Homebrew | Built from source |
|---|---|---|
| Start a new game | `rogue54` | `./rogue` |
| Resume a saved game | `rogue54 -r` | `./rogue -r` |
| Show scores | `rogue54 -s` | `./rogue -s` |
| Resume from another save | `rogue54 'adventure.save'` | `./rogue 'adventure.save'` |

For the wizard-capable Homebrew edition, replace `rogue54` with `rogue54-wizard`.

During play, press S to save and Q to quit. A save is removed after successful normal restoration. Press r on the game-over score screen to play again.

## Settings

```sh
ROGUEOPTS=language=ja ./rogue
ROGUEOPTS=language=en,nocolor ./rogue
ROGUEOPTS='language=en,name=Adventurer,fruit=apple' ./rogue
```

For the Homebrew editions, replace `./rogue` with `rogue54` or `rogue54-wizard`.

Separate multiple settings with commas. If the language is omitted or set to `language=auto`, Japanese or English is selected according to the locale. Color is enabled by default and the cursor during play is hidden by default. See [A Guide to the Dungeons of Doom](rogue_en.html) for options and commands. Japanese display requires a UTF-8 locale and wide-character curses.

## Optional build settings and installation

### Building with wizard support

```sh
make wizard
```

The executable is named `rogue`, just as in the regular build. To build it under a different name, use `make wizard PROGRAM=rogue54-wizard` (this also changes the default save and score filenames).

Run `make` to switch back to the regular build. To install with wizard support enabled, use `make MASTER=1 install`.

### Changing the executable name

To build an executable named `rogue54` instead of `rogue`, run:

```sh
make PROGRAM=rogue54
./rogue54
```

This setting applies only to the current make invocation. It also changes the default save filename to `rogue54.save` and the score filename to `rogue54.scr`. Existing files are not moved or renamed automatically.

### Standard installation

Run the following commands in the source directory to install the executable at the default location, `/usr/local/bin/rogue`. Running `configure` is not required.

```sh
make
make install
```

If you do not have write permission for the installation directory, use `sudo make install` instead of `make install`.

After installation, start the game from any writable working directory:

```sh
rogue
```

By default, saves and scores are stored in the directory from which the game is started. If `/usr/local/bin` is not in your PATH, start the game with `/usr/local/bin/rogue`.

An existing executable of the same name at the installation path will be overwritten. To install under a different name, use, for example, `make PROGRAM=rogue54 install` (with `sudo` if required).

### Custom installation and data directory

To install the executable in `~/.local/bin` and store saves and scores in `~/.rogue54`:

```sh
make clean
./configure --program=rogue --file-dir="$HOME/.rogue54" --prefix="$HOME/.local"
make
make install
"$HOME/.local/bin/rogue"
```

To change the executable name, specify a name such as `--program=rogue54` and use that name when starting the game. Use `--file-dir` to specify the data directory and `--prefix` to specify the installation prefix.

The complete default save path must fit within 79 UTF-8 bytes. An absolute data path is recommended. Run `make clean` before rebuilding with a different compiler or linker configuration.

[License](LICENSE.TXT)
