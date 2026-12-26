#!/bin/sh
# Package from an explicit source manifest. No in-tree build or data changes.
set -eu
cd "$(dirname "$0")/.."
root=$(pwd -P)
stage=$(mktemp -d "$root/.dist.XXXXXXXX")
trap 'rm -rf "$stage"' EXIT
trap 'exit 1' HUP INT TERM

copy_source()
{
    out=$1
    mkdir -p "$out/src" "$out/src/jec" "$out/scripts" "$out/src/windows" "$out/docs" "$out/homebrew/templates"
    cp LICENSE.TXT README.md README_mac_linux_ja.md README_mac_linux_en.md \
        rogue_ja.txt rogue_en.txt rogue_ja.html rogue_en.html \
        Makefile Makefile.win configure settings.sh "$out/"
    cp docs/BUILD_windows_ja.md docs/BUILD_windows_en.md "$out/docs/"
    cp src/*.c src/*.h "$out/src/"
    cp src/jec/*.c src/jec/*.h "$out/src/jec/"
    cp src/windows/*.c src/windows/*.h src/windows/README_ja.txt src/windows/README_en.txt \
        src/windows/rogue.rc src/windows/rogue.ico "$out/src/windows/"
    cp scripts/dist.sh "$out/scripts/"
    # CI generates Formulas from these templates inside the exact release tarball.
    cp homebrew/templates/*.rb.in "$out/homebrew/templates/"
    chmod 755 "$out/configure" "$out/settings.sh" "$out/scripts/dist.sh"
}

zip_tree()
{
    # MSYS2 includes bsdtar (libarchive); Unix commonly provides zip.
    (cd "$1"
     if command -v zip >/dev/null 2>&1; then
         zip -q -r "$2" "$3"
     elif command -v bsdtar >/dev/null 2>&1; then
         bsdtar --format zip -cf "$2" "$3"
     else
         echo 'Packaging requires zip or bsdtar.' >&2
         exit 1
     fi)
}

case "${1:-}" in
src)
    copy_source "$stage/Rogue54_JEC"
    (cd "$stage"; tar -czf rogue-src.tar.gz Rogue54_JEC)
    zip_tree "$stage" "$stage/rogue-src.zip" Rogue54_JEC
    mv -f "$stage/rogue-src.tar.gz" "$stage/rogue-src.zip" "$root/"
    printf '%s\n' 'Created rogue-src.tar.gz and rogue-src.zip'
    ;;
win|win-tree)
    mode=$1
    program=${2:-rogue}
    # Reject arbitrary paths or shell metacharacters in archive/exe names.
    case "$program" in ''|[.-]*|*[!A-Za-z0-9_-]*)
        echo 'PROGRAM for dist.win must be a simple executable base name.' >&2
        exit 1;;
    esac
    if [ "$mode" = win-tree ] && { [ -e "$root/dist-artifact" ] || [ -L "$root/dist-artifact" ]; }; then
        echo 'dist-artifact already exists; leaving it untouched.' >&2
        exit 1
    fi
    copy_source "$stage/build"
    # Never package a developer build, a wizard build, or their private
    # FILEDIR/config.mk. Only explicit cross-toolchain inputs are carried over.
    # Unset command-line variable propagation from the outer make.
    unset MAKEFLAGS MFLAGS MAKEOVERRIDES GNUMAKEFLAGS MAKEFILES
    unset CFLAGS CPPFLAGS LDFLAGS LDLIBS MASTER FILEDIR PROG PROGRAM WINDRES ORIGINAL DATA_PROGRAM
    set --
    if [ -n "${DIST_WINDRES:-}" ]; then set -- "WINDRES=$DIST_WINDRES"; fi
    "${DIST_MAKE:-make}" -C "$stage/build" -f Makefile.win \
        CC="${DIST_CC:-gcc}" MINGW_PREFIX="${DIST_MINGW_PREFIX:-/ucrt64}" \
        PROGRAM="$program" DATA_PROGRAM="$program" FILEDIR=. MASTER=0 ORIGINAL=0 "$@" all
    # Inspect the actual generated header, including the save path which
    # optimizing compilers can encode as multiple immediate operands.
    ./settings.sh "$program" . > "$stage/expected-settings.h"
    cmp -s "$stage/expected-settings.h" "$stage/build/.winobj/normal/settings.h" || {
        echo "Unexpected distribution data paths." >&2; exit 1;
    }
    dir='Rogue 5.4'
    mkdir "$stage/$dir"
    cp "$stage/build/$program.exe" LICENSE.TXT "$stage/$dir/"
    # Rebuild with only the original-style defaults and a different EXE name.
    # Keep both editions on the same data paths and save/score format.
    original=${program}_original
    "${DIST_MAKE:-make}" -C "$stage/build" -f Makefile.win \
        CC="${DIST_CC:-gcc}" MINGW_PREFIX="${DIST_MINGW_PREFIX:-/ucrt64}" \
        PROGRAM="$original" DATA_PROGRAM="$program" FILEDIR=. MASTER=0 ORIGINAL=1 "$@" all
    cmp -s "$stage/expected-settings.h" "$stage/build/.winobj/normal-original/settings.h" || {
        echo "Original edition has different distribution data paths." >&2; exit 1;
    }
    cp "$stage/build/$original.exe" "$stage/$dir/"
    # Substitute only the executable/data basename in staged documentation.
    # Add UTF-8 BOM and Windows line breaks for Windows text viewers.
    for lang in ja en; do
        # The Windows distribution includes only the HTML guide in each language.
        case "$lang" in
            ja) guide='【運命の洞窟】への案内書.html';;
            en) guide='A Guide to the Dungeons of Doom.html';;
        esac
        sed -e "s/rogue\\.save/$program.save/g" -e "s/rogue\\.scr/$program.scr/g" -e "s/rogue -r/$program -r/g" -e "s/rogue -s/$program -s/g" -e "s/rogue \&minus;s/$program \&minus;s/g" -e "s/rogue save_file/$program save_file/g" -e "s/rogue <i>save_file/$program <i>save_file/g" "rogue_$lang.html" > "$stage/$dir/$guide"
        { printf '\357\273\277'; awk -v name="$program" '{sub(/\r$/, ""); gsub(/rogue_original\.exe/, name "_original.exe"); gsub(/rogue\.exe/, name ".exe"); gsub(/rogue\.save/, name ".save"); gsub(/rogue\.scr/, name ".scr"); printf "%s\r\n", $0}' "src/windows/README_$lang.txt"; } > "$stage/$dir/README_$lang.txt"
    done
    if [ "$mode" = win-tree ]; then
        mkdir "$stage/dist-artifact"
        mv "$stage/$dir" "$stage/dist-artifact/"
        mv "$stage/dist-artifact" "$root/"
        printf '%s\n' 'Created dist-artifact/'
    else
        zip_tree "$stage" "$stage/$program-windows.zip" "$dir"
        mv -f "$stage/$program-windows.zip" "$root/"
        printf 'Created %s-windows.zip\n' "$program"
    fi
    ;;
*) printf '%s\n' 'Usage: scripts/dist.sh src | win [PROGRAM] | win-tree [PROGRAM]' >&2; exit 2;;
esac
