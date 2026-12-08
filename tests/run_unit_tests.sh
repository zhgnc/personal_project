#!/bin/bash
set -euo pipefail

# Run from the repo root. Builds the sim and the unit tests with the `default` preset, then runs the tests
cmake --preset default "$@"
cmake --build --preset default
ctest --preset default
