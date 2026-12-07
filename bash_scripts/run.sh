#!/bin/bash
set -euo pipefail

info()    { echo -e "\e[1;4;32m$*\e[0m"; }   # Green, bold, underlined
error()   { echo -e "\e[1;4;31m$*\e[0m"; }   # Red, bold, underlined

# The repo root is the folder above this script, so it works from any folder
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"
EXECUTABLE="$ROOT_DIR/build/default/MyCode"

if [ ! -f "$EXECUTABLE" ]; then
  error "Executable not found. Please build first."
  exit 1
fi

info "Running $EXECUTABLE"
echo
"$EXECUTABLE"