## Description
This codebase for personal project development and includes a custom math library, app scheduler, and 
other custom infastructure.

## Quick start: the attitude filter sim
The attitude filter sim is the example project. It runs 10 Monte Carlo runs and writes one HDF5 file per
run to `projects/attitude_filter/results/`. It builds in the dev container, which has the pinned
compiler, CMake, Python packages, and third party libraries already installed.

1. Install [VS Code](https://code.visualstudio.com/download),
   [Docker Desktop](https://www.docker.com/products/docker-desktop/), and the VS Code
   [Dev Containers](https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.remote-containers) extension
2. Open the repo in VS Code and run `Dev Containers: Reopen in Container` from `Ctrl Shift P`. The first
   image build takes several minutes because it compiles the third party libraries
3. In the container's terminal run `./build_all_and_run.sh`

### Plot the results
```bash
python projects/attitude_filter/post_processing/plot_all_results.py
```
The figures are saved to `projects/attitude_filter/post_processing/figures/`.

## Everyday commands
| Command                       | What it does                                         |
|-------------------------------|------------------------------------------------------|
| `./build_all_and_run.sh`      | Configure, rebuild all of the sim code, run the sim  |
| `./build_updated_and_run.sh`  | Rebuild only what changed, run the sim               |
| `./run.sh`                    | Run the last build                                   |
| `./tests/run_unit_tests.sh`   | Build and run the unit tests                         |

The scripts wrap the presets in `CMakePresets.json`, which also work directly:
```bash
cmake --preset default            # Configure into build/default
cmake --build --preset default    # Build MyCode and unit_tests
ctest --preset default            # Run the unit tests
```
The `debug` preset is the same build without optimization (`-O0`) in `build/debug`.

## Build options
| Option                   | Default | What it does                              |
|--------------------------|---------|-------------------------------------------|
| `SIM_OPTIMIZATION`       | `-O2`   | Optimization flag for the sim code        |
| `SIM_WARNINGS_AS_ERRORS` | `ON`    | Treat compiler warnings as errors         |
| `BUILD_TESTING`          | `ON`    | Build the unit tests                      |

Override one with `-D`, e.g. `cmake --preset default -DSIM_OPTIMIZATION=-O3`. The value sticks in that
build directory until you change it or delete the directory. For your own presets, create a
`CMakeUserPresets.json` (git ignores it) that inherits from `default`:
```json
{
    "version": 6,
    "configurePresets": [
        { "name": "fast", "inherits": "default", "cacheVariables": { "SIM_OPTIMIZATION": "-O3" } }
    ]
}
```
The third party library versions and their SHA256 checksums are pinned in `cmake/dependency_versions.cmake`.
