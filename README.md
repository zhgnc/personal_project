## Description
This codebase for personal project development and includes a custom math library, app scheduler, and 
other custom infastructure.

## Quick start: the attitude filter sim
The attitude filter sim is the example project. It runs 10 Monte Carlo runs and writes one HDF5 file per
run to `projects/attitude_filter/results/`. It builds and runs in a Docker container: a Linux environment
with the pinned compiler, CMake, Python packages, and third party libraries already installed. You only
install Git and Docker Desktop, and you keep editing the code on your machine with any editor.

### 1. Install the tools (once)
1. [Git](https://git-scm.com/downloads)
2. [Docker Desktop](https://www.docker.com/products/docker-desktop/). On Windows, keep the WSL 2 option. If
   Docker Desktop says WSL needs to be installed or updated, run `wsl --install` or `wsl --update` and restart

### 2. Clone the repo
```bash
git clone https://github.com/zhgnc/personal_project.git
cd personal_project
```
Run the rest of the commands from this folder: on Windows in PowerShell or Command Prompt, on Linux/macOS
in any terminal. MSYS2's terminal can't see Windows programs like Docker by default.

### 3. Build the image
Start Docker Desktop and wait until it shows the engine is running. Then
```bash
docker build -t sim -f docker/Dockerfile .
```
This builds an image named `sim` from `docker/Dockerfile`. The first build takes several minutes because it
compiles the third party libraries.

### 4. Create the container and open it
```bash
docker run -it --name sim -v "${PWD}:/workspace" -v sim_build:/workspace/build -w /workspace sim bash
```
In Command Prompt, use `%cd%` instead of `${PWD}`. Your terminal is now a Linux shell inside the container,
in `/workspace`, which is your repo folder. Build and run the sim, then plot it:
```bash
./bash_scripts/build_all_and_run.sh
python projects/attitude_filter/post_processing/plot_all_results.py
```
The results are in `projects/attitude_filter/results/` and the figures in
`projects/attitude_filter/post_processing/figures/`, so you can open them on your machine.

### 5. Close it and open it again
`exit` leaves the shell and stops the container. The container and your build are kept, so later you open
the same container with
```bash
docker start -ai sim
```

### What the pieces are
- **Image** `sim`: a read-only Linux install built from `docker/Dockerfile`
- **Container** `sim`: your copy of the image, made once by `docker run` and reopened by `docker start`.
  Anything installed in it by hand is lost when it is deleted; to keep a tool, add it to the Dockerfile
- **Repo folder**: mounted at `/workspace` by the first `-v`. It is the same folder, not a copy, so the
  container builds the edits you make on your machine, and what it writes shows up on your machine
- **Volume** `sim_build`: holds `build/` (the second `-v`), so container builds never mix with a build on
  your machine

### After a change to `docker/`, `cmake/dependency_versions.cmake`, or `cmake/dependencies/`
Rebuild the image, delete the old container, and create a new one from the new image with step 4:
```bash
docker build -t sim -f docker/Dockerfile .
docker rm sim
```
Docker caches each step of the Dockerfile, so only the steps from the first changed one run again.

### Docker commands
| Command                      | What it does                                                        |
|------------------------------|---------------------------------------------------------------------|
| `docker ps -a`               | List the containers, running or stopped                             |
| `docker exec -it sim bash`   | Open a second shell in the running container                        |
| `docker images`              | List the images                                                     |
| `docker volume ls`           | List the volumes                                                    |
| `docker system df`           | Disk used by images, containers, volumes, and the build cache       |
| `docker volume rm sim_build` | Delete the container's `build/`. The next build starts from scratch |
| `docker builder prune`       | Delete the build cache, so the next image build starts from scratch |

Docker Desktop shows the same images, containers, and volumes, plus each build's log and an **Exec** tab
on each container that opens a shell in it.

## Everyday commands
Run these in the container's shell:

| Command                                   | What it does                                        |
|-------------------------------------------|-----------------------------------------------------|
| `./bash_scripts/build_all_and_run.sh`     | Configure, rebuild all of the sim code, run the sim |
| `./bash_scripts/build_updated_and_run.sh` | Rebuild only what changed, run the sim              |
| `./bash_scripts/run.sh`                   | Run the last build                                  |
| `./tests/run_unit_tests.sh`               | Build and run the unit tests                        |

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
