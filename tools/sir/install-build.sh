#!/usr/bin/env bash
# Install a batch build into James's exult-preview, or roll it back.
#
#   install-build.sh install  <batch-dir> <expected-head> <label> [--dry-run]
#   install-build.sh rollback <label> [--dry-run]
#
# install: refuses if the game is running, the install lock exists, the batch head differs from
# <expected-head>, the tree has tracked changes, or the binary is not built from that head or is
# NOT OPTIMISED. Takes the lock, backs up bin/exult and every changed share/exult file as
# *.before-<label>, copies, checks --version, releases the lock. Failure leaves the lock released
# and tells you to roll back.
# rollback: restores the *.before-<label> files listed in the manifest written by install.
# --dry-run: runs every check, prints the plan, touches nothing (no lock, no copies).
# Also refuses when the build needs a loose mod data file (tools/sir/required-mod-data.txt) that the mod folder lacks,
# or when the mod source has one that the game folder lacks. Files marked optional only warn when absent everywhere.
# Never touches exult-1.13, exult.cfg files or saves.
# Test overrides: SIR_ROOT, SIR_PREVIEW, SIR_LOCK, SIR_RUN_PATTERN, SIR_WORKFLOW_ID.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# Project root: SIR_ROOT, else the nearest ancestor of this script that holds tools/exult-src and
# tools/bin/exult-preview. Independent of cwd and git worktrees (a mod worktree has no exult-preview,
# so the walk continues up to the main project root).
if [ -z "${SIR_ROOT:-}" ]; then
  d=$SCRIPT_DIR
  while [ "$d" != / ]; do
    if [ -d "$d/tools/exult-src" ] && [ -d "$d/tools/bin/exult-preview" ]; then SIR_ROOT=$d; break; fi
    d=$(dirname "$d")
  done
  [ -n "${SIR_ROOT:-}" ] || { echo "REFUSING: no project root with tools/bin/exult-preview above $SCRIPT_DIR; set SIR_ROOT" >&2; exit 1; }
fi
if [ -z "${SIR_PREVIEW:-}" ] && [ ! -d "$SIR_ROOT/tools/bin/exult-preview" ]; then
  echo "REFUSING: $SIR_ROOT has no tools/bin/exult-preview (wrong SIR_ROOT?)" >&2; exit 1
fi
echo "Project root: $SIR_ROOT"
ROOT=$SIR_ROOT
P=${SIR_PREVIEW:-$ROOT/tools/bin/exult-preview}
LOCK=${SIR_LOCK:-$ROOT/.agents/tasks/install.lock}
RUN_PATTERN=${SIR_RUN_PATTERN:-exult-preview/bin/exult( |$)}
WORKFLOW=${SIR_WORKFLOW_ID:-manual}

die() { echo "REFUSING: $*" >&2; exit 1; }
usage() { sed -n '2,5p' "$0" >&2; exit 2; }

[ $# -ge 1 ] || usage
MODE=$1; shift
DRY=0
ARGS=()
for a in "$@"; do
  if [ "$a" = --dry-run ]; then DRY=1; else ARGS+=("$a"); fi
done

check_label() { [[ "$1" =~ ^[A-Za-z0-9._-]+$ ]] || die "label '$1' must match [A-Za-z0-9._-]+"; }
check_idle() {
  if pgrep -f "$RUN_PATTERN" >/dev/null; then die "James's game is running"; fi
  if [ -e "$LOCK" ]; then echo "REFUSING: $LOCK exists:" >&2; cat "$LOCK" >&2; exit 1; fi
}
take_lock() {
  echo "workflow=$WORKFLOW time=$(date '+%F %T') base=$1 mode=$MODE" > "$LOCK"
  trap 'rm -f "$LOCK"' EXIT
}

case "$MODE" in
install)
  [ ${#ARGS[@]} -eq 3 ] || usage
  BATCH=${ARGS[0]}; WANT=${ARGS[1]}; LABEL=${ARGS[2]}
  check_label "$LABEL"
  [ ${#WANT} -ge 7 ] || die "expected head '$WANT' is too short (need 7+ hex chars)"
  check_idle
  HEAD=$(git -C "$BATCH" rev-parse HEAD) || die "$BATCH is not a git checkout"
  case "$HEAD" in "$WANT"*) ;; *) die "batch head is $HEAD, expected $WANT";; esac
  [ -z "$(git -C "$BATCH" status --porcelain --untracked-files=no)" ] || die "batch tree has tracked changes"
  [ -x "$BATCH/exult" ] || die "$BATCH/exult missing or not executable"
  [ -x "$P/bin/exult" ] || die "$P/bin/exult missing"
  [ ! -e "$P/bin/exult.before-$LABEL" ] || die "backup *.before-$LABEL already exists (pick a new label)"
  [ ! -e "$P/.install-$LABEL.manifest" ] || die "manifest for label $LABEL already exists"
  BV=$("$BATCH/exult" --version 2>&1) || true
  case "$BV" in *"${WANT:0:9}"* | *"$WANT"*) ;; *) die "batch binary is not built from $WANT";; esac
  case "$BV" in *'NOT OPTIMISED'*) die "batch binary NOT OPTIMISED";; esac
  # Loose data files a feature needs (tools/sir/required-mod-data.txt: "marker<TAB>file"). They are not in any .flx and
  # this script does not copy them: the game reads them from the mod folder the preview links to, so they must already be
  # there. If the binary carries the marker and the mod lacks the file, the feature would silently do nothing (batch 13,
  # void fill, 4 Dec): refuse.
  # A third column "optional" marks a feature that does nothing without its data (engineering-policy rule 3): a missing
  # file is then a warning. A file that exists in the mod source (SIR_MOD_SRC) but not where the game reads it is always a
  # refusal (the round-3 bug: data existed but never reached the game).
  MODDATA=$P/share/exult/silverseed/mods/serpent_restored/data
  MODSRC=${SIR_MOD_SRC:-$ROOT/mod/serpent_restored/data}
  while IFS=$'\t' read -r marker file kind; do
    [ -n "${marker:-}" ] && [ "${marker#\#}" = "$marker" ] || continue
    grep -aq -- "$marker" "$BATCH/exult" || continue
    [ ! -f "$MODDATA/$file" ] || continue
    if [ -f "$MODSRC/$file" ]; then
      die "the mod has $file in $MODSRC but it is not in $MODDATA, so the game would not read it"
    elif [ "${kind:-}" = optional ]; then
      echo "WARNING: the build has '$marker' but the mod ships no $file; that feature stays inactive (stock behaviour)"
    else
      die "the build uses '$marker' but the mod has no $file in $MODDATA (merge the mod branch that ships it first)"
    fi
  done < "$SCRIPT_DIR/required-mod-data.txt"
  # Every file under share/exult that also exists in the build's data/ and whose content differs
  # (not only .flx; batch 2 failed on a data file the script did not expect). Backups and
  # *.slow-* leftovers are skipped. Names are paths relative to share/exult.
  CHANGED=()
  while IFS= read -r n; do
    [ -f "$BATCH/data/$n" ] || continue
    cmp -s "$BATCH/data/$n" "$P/share/exult/$n" || CHANGED+=("$n")
  done < <(cd "$P/share/exult" && find . -type f ! -name '*.before-*' ! -name '*.slow-*' | sed 's|^\./||' | sort)
  for n in "${CHANGED[@]+"${CHANGED[@]}"}"; do
    [ ! -e "$P/share/exult/$n.before-$LABEL" ] || die "backup $n.before-$LABEL already exists"
  done
  echo "Plan: install $HEAD from $BATCH as label '$LABEL'"
  echo "  binary: $P/bin/exult  (backup exult.before-$LABEL)"
  for n in "${CHANGED[@]+"${CHANGED[@]}"}"; do echo "  data:   share/exult/$n  (backup $n.before-$LABEL)"; done
  [ ${#CHANGED[@]} -gt 0 ] || echo "  data:   no changed .flx files"
  if [ "$DRY" = 1 ]; then echo "DRY RUN: nothing touched"; exit 0; fi
  take_lock "$HEAD"
  cp -p "$P/bin/exult" "$P/bin/exult.before-$LABEL"
  { echo "bin/exult"; for n in "${CHANGED[@]+"${CHANGED[@]}"}"; do echo "share/exult/$n"; done; } > "$P/.install-$LABEL.manifest"
  for n in "${CHANGED[@]+"${CHANGED[@]}"}"; do cp -p "$P/share/exult/$n" "$P/share/exult/$n.before-$LABEL"; done
  cp -p "$BATCH/exult" "$P/bin/exult"
  for n in "${CHANGED[@]+"${CHANGED[@]}"}"; do cp -p "$BATCH/data/$n" "$P/share/exult/$n"; done
  VER=$("$P/bin/exult" --version 2>&1) || true
  case "$VER" in *'NOT OPTIMISED'*) echo "FAIL: installed binary says NOT OPTIMISED. Run: $0 rollback $LABEL" >&2; exit 1;; esac
  case "$VER" in *"${WANT:0:9}"* | *"$WANT"*) ;; *) echo "FAIL: version mismatch. Run: $0 rollback $LABEL" >&2; exit 1;; esac
  echo "=== Installed $HEAD (label $LABEL) ==="
  echo "Untouched: exult-1.13, exult.cfg files, saves"
  echo "Rollback: $0 rollback $LABEL"
  ;;
rollback)
  [ ${#ARGS[@]} -eq 1 ] || usage
  LABEL=${ARGS[0]}
  check_label "$LABEL"
  check_idle
  MAN=$P/.install-$LABEL.manifest
  [ -f "$MAN" ] || die "no manifest $MAN (nothing installed under label $LABEL)"
  while read -r rel; do
    [ -f "$P/$rel.before-$LABEL" ] || die "backup $rel.before-$LABEL missing"
  done < "$MAN"
  echo "Plan: roll back label '$LABEL':"
  while read -r rel; do echo "  restore $rel from $rel.before-$LABEL"; done < "$MAN"
  if [ "$DRY" = 1 ]; then echo "DRY RUN: nothing touched"; exit 0; fi
  take_lock "rollback-$LABEL"
  while read -r rel; do cp -p "$P/$rel.before-$LABEL" "$P/$rel"; done < "$MAN"
  mv "$MAN" "$MAN.rolled-back"
  echo "=== Rolled back label $LABEL ==="
  echo "Backups kept as *.before-$LABEL"
  "$P/bin/exult" --version 2>&1 | head -3 || true
  ;;
*) usage;;
esac
