#!/usr/bin/env bash
#
# clean-builds.sh — remove all build output under Automata
# (the monorepo root + every project: fsm_studio, pda_studio, ui_repo, ...).
# Source files are never touched.
#
# Usage:
#   scripts/clean-builds.sh             # delete build output
#   scripts/clean-builds.sh --dry-run   # show what would be deleted, delete nothing
#   scripts/clean-builds.sh -n          # same as --dry-run
#   scripts/clean-builds.sh --deep      # also remove vcpkg_installed/ (restorable deps)
#   scripts/clean-builds.sh --deep -n   # preview a deep clean
#
set -euo pipefail

DRY_RUN=0
DEEP=0
for arg in "$@"; do
  case "$arg" in
    -n|--dry-run) DRY_RUN=1 ;;
    --deep)       DEEP=1 ;;
    *) echo "Unknown option: $arg" >&2
       echo "Usage: $0 [--dry-run|-n] [--deep]" >&2; exit 2 ;;
  esac
done

# Run from the repo root regardless of where the script is called from.
cd "$(dirname "$0")/.."
ROOT="$(pwd)"
echo "Scanning for build output under: $ROOT"
[ "$DRY_RUN" -eq 1 ] && echo "(dry run — nothing will be deleted)"
[ "$DEEP" -eq 1 ]    && echo "(deep — vcpkg_installed/ will also be removed)"

# Build-output directory names. -prune: match but do not descend. Never match inside .git.
NAME_ARGS=(
  -name 'build'          -o
  -name 'build-*'        -o
  -name 'out'            -o
  -name 'bin'            -o
  -name 'obj'            -o
  -name 'cmake-build-*'  -o
  -name 'CMakeFiles'     -o
  -name '.vs'            -o
  -name 'x64'            -o
  -name 'x86'            -o
  -name 'Debug'          -o
  -name 'Release'        -o
  -name '__pycache__'
)

# vcpkg_installed is always pruned (never descended into): in normal mode it is
# left untouched; in --deep mode it is matched for removal as a whole.
if [ "$DEEP" -eq 1 ]; then
  NAME_ARGS+=( -o -name 'vcpkg_installed' )
  PRUNE_ARGS=( -name '.git' )
else
  PRUNE_ARGS=( -name '.git' -o -name 'vcpkg_installed' )
fi

mapfile -t DIRS < <(
  find . -type d \( "${PRUNE_ARGS[@]}" \) -prune -o -type d \( "${NAME_ARGS[@]}" \) -prune -print | sort
)

# Stray CMake-generated config files sitting outside a build dir.
# Skip .git and vcpkg_installed (its internals are managed by vcpkg).
mapfile -t FILES < <(
  find . -type d \( -name '.git' -o -name 'vcpkg_installed' \) -prune -o -type f \( \
      -name 'CMakeCache.txt'      -o \
      -name 'cmake_install.cmake' -o \
      -name 'CTestTestfile.cmake' \
    \) -print | sort
)

if [ "${#DIRS[@]}" -eq 0 ] && [ "${#FILES[@]}" -eq 0 ]; then
  echo "Nothing to clean — already clean."
  exit 0
fi

for d in "${DIRS[@]}";  do echo "  dir   $d"; done
for f in "${FILES[@]}"; do echo "  file  $f"; done

if [ "$DRY_RUN" -eq 1 ]; then
  echo "Dry run complete. Re-run without --dry-run to delete."
  exit 0
fi

# Tolerate locked files (e.g. a .vs / build held by an open Visual Studio or Qt
# Creator): a failing rm must NOT abort the run (set -e), or everything sorted
# after it would be skipped. Attempt every target, then report any that survived.
set +e
for d in "${DIRS[@]}";  do rm -rf "$d" 2>/dev/null; done
for f in "${FILES[@]}"; do rm -f  "$f" 2>/dev/null; done
set -e

REMAIN=()
for d in "${DIRS[@]}";  do if [ -e "$d" ]; then REMAIN+=("$d"); fi; done
for f in "${FILES[@]}"; do if [ -e "$f" ]; then REMAIN+=("$f"); fi; done

if [ "${#REMAIN[@]}" -gt 0 ]; then
  echo "Removed build output, but these could not be fully deleted"
  echo "(likely open in Visual Studio / Qt Creator — close it and re-run):"
  for p in "${REMAIN[@]}"; do echo "  still present  $p"; done
  exit 1
fi
echo "Done — build output removed."
