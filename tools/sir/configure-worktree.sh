#!/usr/bin/env bash
# configure-worktree.sh: run ./configure so the build shares the ccache cache.
#
#   tools/sir/configure-worktree.sh [--asan] [--] [extra configure args]
#
# Run it from the worktree (or build directory) to configure. It finds
# ./configure there, or in the repository root that holds this script.
#
#   default   CFLAGS/CXXFLAGS "-g -O2", --enable-compiler --enable-mods
#   --asan    CFLAGS/CXXFLAGS "-g -O1 -fsanitize=address,undefined
#             -fno-omit-frame-pointer", same in LDFLAGS (policy rule 10)
#
# Sharing needs three ccache settings, kept once in
# ~/Library/Preferences/ccache/ccache.conf (this script checks them):
#   base_dir       the parent of all engine worktrees (tools/exult-src), so
#                  identical files in different worktrees hash the same
#   hash_dir       false, so the build directory is not part of the hash
#   compiler_check content
# ASan builds share the cache too: the flags are part of the hash, so they
# get their own entries, and a second ASan worktree reuses them.
# Build with plain "make -jN"; do not clear the cache between builds.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
# Parent of all engine worktrees; override with SIR_ENGINE_PARENT.
ENGINE_PARENT="${SIR_ENGINE_PARENT:-$(dirname "$REPO_ROOT")}"

asan=0
if [ "${1:-}" = "--asan" ]; then asan=1; shift; fi
if [ "${1:-}" = "--" ]; then shift; fi

command -v ccache >/dev/null || { echo "configure-worktree.sh: ccache missing (brew install ccache)" >&2; exit 2; }
cfg() { ccache -p | sed -n "s/^([^)]*) $1 = //p"; }
[ "$(cfg base_dir)" = "$ENGINE_PARENT" ] || ccache -o base_dir="$ENGINE_PARENT"
[ "$(cfg hash_dir)" = "false" ] || ccache -o hash_dir=false
[ "$(cfg compiler_check)" = "content" ] || ccache -o compiler_check=content

if [ -x ./configure ]; then conf=./configure
elif [ -x "$REPO_ROOT/configure" ]; then conf="$REPO_ROOT/configure"
else echo "configure-worktree.sh: no configure script; run autoreconf -i first" >&2; exit 2; fi

if [ "$asan" = 1 ]; then
	san="-fsanitize=address,undefined -fno-omit-frame-pointer"
	flags=("CFLAGS=-g -O1 $san" "CXXFLAGS=-g -O1 $san" "LDFLAGS=-fsanitize=address,undefined")
else
	flags=("CFLAGS=-g -O2" "CXXFLAGS=-g -O2")
fi

# Apple's bison is too old for the usecode compiler's -Wno-yacc; use Homebrew's.
yacc=()
[ -x /opt/homebrew/opt/bison/bin/bison ] && yacc=("YACC=/opt/homebrew/opt/bison/bin/bison -y")

exec "$conf" --enable-compiler --enable-mods "${flags[@]}" \
	CC="ccache clang" CXX="ccache clang++" "${yacc[@]}" "$@"
