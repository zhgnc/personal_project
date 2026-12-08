#!/bin/bash
set -euo pipefail 
# -e failure causes immeidate exit 
# -u unset variables cause errors 
# -o if any part of the pipeline fails the whole pipeline fails

info()    { echo -e "\e[1;4;32m$*\e[0m"; }   # Green, bold, underlined
error()   { echo -e "\e[1;4;31m$*\e[0m"; }   # Red, bold, underlined

# The repo root is the folder above this script, so it works from any folder
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

# The `default` preset in CMakePresets.json builds into build/default
BUILD_DIR="$ROOT_DIR/build/default"

# The first configure also builds the pinned third party libraries into .deps/
# Arguments go to CMake for this run only, e.g. -DSIM_OPTIMIZATION=-O1
cmake --preset default "$@"

# Recompiles all of the sim code from scratch. The third party libraries in .deps/ are not rebuilt
if cmake --build --preset default --clean-first; then
  info "Build Success!!!"
else
  error "Build Failed ❌"
  exit 1
fi

# Run the executable and check its exit status
echo && echo
EXECUTABLE="$BUILD_DIR/MyCode"

if [ ! -f "$EXECUTABLE" ]; then
  error "Executable Not Found. Cannot Run ❌"
  exit 1
fi

info "Running $EXECUTABLE"
if "$EXECUTABLE"; then
  info "Program Ran Successfully!"
else
  error "Program Failed During Execution. Runtime Error ❌"
  exit 1
fi