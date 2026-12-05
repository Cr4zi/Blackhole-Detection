#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NS3_DIR="$ROOT_DIR/ns-3.49"
SRC_DIR="$ROOT_DIR/src"
SCRATCH_DIR="$NS3_DIR/scratch/simulation"

if [[ ! -x "$NS3_DIR/ns3" ]]; then
    echo "Error: ns-3.49 submodule is not initialized." >&2
    echo "Run: git submodule update --init --depth=1" >&2
    exit 1
fi

sync_only=false
if [[ "${1:-}" == "--sync-only" ]]; then
    sync_only=true
fi

# Remove legacy single-file symlink if present
if [[ -L "$NS3_DIR/scratch/simulation.cc" ]]; then
    rm -f "$NS3_DIR/scratch/simulation.cc"
fi

# Refresh symlinks from src/ into ns-3.49/scratch/simulation/
mkdir -p "$SCRATCH_DIR"
find "$SCRATCH_DIR" -maxdepth 1 -type l -delete

shopt -s nullglob
src_files=("$SRC_DIR"/*.cc "$SRC_DIR"/*.h)
shopt -u nullglob

if [[ ${#src_files[@]} -eq 0 ]]; then
    echo "Error: no .cc or .h files found in $SRC_DIR" >&2
    exit 1
fi

for f in "${src_files[@]}"; do
    ln -sr "$f" "$SCRATCH_DIR/"
done

mkdir -p "$ROOT_DIR/results"

if [[ "$sync_only" == true ]]; then
    echo "Synced ${#src_files[@]} files from src/ into ns-3.49/scratch/simulation/."
    exit 0
fi

cd "$NS3_DIR"
if [[ ! -f "cmake-cache/CMakeCache.txt" ]]; then
    ./ns3 configure --enable-examples --enable-tests
fi

if [[ $# -eq 0 ]]; then
    ./ns3 run scratch/simulation/simulation --cwd "$ROOT_DIR"
else
    ./ns3 run scratch/simulation/simulation --cwd "$ROOT_DIR" -- "$@"
fi
