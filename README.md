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
Cloning over SSH needs an SSH key added to your GitHub account; GitHub's
[Connecting to GitHub with SSH](https://docs.github.com/en/authentication/connecting-to-github-with-ssh)
walks through making one and adding it.
```bash
git clone git@github.com:zhgnc/personal_project.git
cd personal_project
```
Run the rest of the commands from this folder: on Windows in PowerShell or Command Prompt, on Linux/macOS
in any terminal. MSYS2's terminal only finds Docker after you add Docker Desktop's `resources/bin` folder to
its `PATH` in `~/.bashrc`.

### 3. Start the container
Start Docker Desktop and wait until it shows the engine is running. Then
```bash
docker compose up -d --build
```
Docker reads `compose.yaml`, builds the image from `docker/Dockerfile`, and starts a container from it in
the background. The first build takes several minutes because it compiles the third party libraries. After
that the image is reused, and the same command takes seconds.

### 4. Open a shell in it, then build, run, and plot
```bash
docker compose exec dev bash
```
Your terminal is now a Linux shell inside the container, in `/workspace`, which is your repo folder:
```bash
./bash_scripts/build_all_and_run.sh
python projects/attitude_filter/post_processing/plot_all_results.py
```
The results are in `projects/attitude_filter/results/` and the figures in
`projects/attitude_filter/post_processing/figures/`, so you can open them on your machine.

### 5. Close it
`exit` leaves the container's shell; the container keeps running, so `docker compose exec dev bash` gets you
back in. To stop it:
```bash
docker compose down
```
Your build is kept, so the next `docker compose up -d --build` takes seconds and
`./bash_scripts/build_updated_and_run.sh` only rebuilds what changed.

### What the pieces are
- **Image**: a read-only Linux install built from `docker/Dockerfile`. `--build` rebuilds it on every `up`
  when the Dockerfile or the files it copies changed, rerunning only the steps from the first changed one
- **Container**: a running copy of the image, the `dev` service in `compose.yaml`. Anything installed in it
  by hand is lost when it is removed; to keep a tool, add it to the Dockerfile
- **Repo folder**: mounted at `/workspace`. It is the same folder, not a copy, so the container builds the
  edits you make on your machine, and what it writes shows up on your machine
- **`build/`**: kept in a Docker volume named after the folder, e.g. `personal_project_build`, so container
  builds survive `docker compose down` and never mix with a build on your machine

### Docker commands
| Command                                             | What it does                                                   |
|-----------------------------------------------------|----------------------------------------------------------------|
| `docker compose up -d --build`                      | Build the image if it changed and start the container          |
| `docker compose exec dev bash`                      | Open a shell in the container. Open as many as you like        |
| `docker compose exec dev ./tests/run_unit_tests.sh` | Run one command in the container without opening a shell       |
| `docker compose ps`                                 | Show this folder's container and whether it is running         |
| `docker compose down`                               | Stop and remove the container. The image and `build/` stay     |
| `docker compose down -v`                            | Also delete the `build/` volume, so the next build starts over |
| `docker system df`                                  | Disk used by images, containers, volumes, and the build cache  |
| `docker builder prune`                              | Delete the build cache, so the next image build starts over    |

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
