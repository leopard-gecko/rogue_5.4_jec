#!/bin/sh
set -eu
validate_name() {
case "$1" in ''|[.-]*|*[!a-zA-Z0-9_.-]*|configure|Makefile*|config.mk|settings.sh|LICENSE|README*|src) echo 'Invalid program name' >&2; exit 1;; esac
}
validate_name "$1"
data=${3:-$1}
validate_name "$data"
dir=$2
case "$dir" in '~') dir=$HOME;; '~/'*) dir=$HOME/${dir#??};; esac
case "$dir" in ''|*'"'*|*'\'*|*'
'*) echo 'Invalid directory' >&2; exit 1;; esac
case "$dir" in .) base=$data;; *) base=${dir%/}/$data;; esac
export LC_ALL=C
[ "${#base}" -le 74 ] || { echo 'Save path exceeds 79 bytes' >&2; exit 1; }
printf '#define JEC_BUILD 1\n#define JEC_SAVE "%s.save"\n#define SCOREFILE "%s.scr"\n' "$base" "$base"
