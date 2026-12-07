## Description
This codebase for personal project development and includes a custom math library, app scheduler, and 
other custom infastructure.

## Quick start: the attitude filter sim
The attitude filter sim is the example project. It runs 10 Monte Carlo runs and writes one HDF5 file per
run to `projects/attitude_filter/results/`. It builds and runs in a dev container: a Linux environment,
defined in `.devcontainer/`, with the pinned compiler, CMake, Python packages, and third party libraries
already installed. The only things you install are Git, Docker Desktop, and VS Code.

### 1. Install the tools (once)
1. [Git](https://git-scm.com/downloads)
2. [Docker Desktop](https://www.docker.com/products/docker-desktop/). On Windows, keep the WSL 2 option. If
   Docker Desktop says WSL needs to be installed or updated, run `wsl --install` or `wsl --update` and restart
3. [VS Code](https://code.visualstudio.com/download) and its
   [Dev Containers](https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.remote-containers) extension

### 2. Clone and open the repo
```bash
git clone https://github.com/zhgnc/personal_project.git
```
Start Docker Desktop and wait until it shows the engine is running. In VS Code, use `File > Open Folder...`
and pick the `personal_project` folder.

### 3. Reopen the folder in the container
VS Code finds `.devcontainer/devcontainer.json` and shows a popup: *Folder contains a Dev Container
configuration file*. Click **Reopen in Container**. If you missed it, press `Ctrl Shift P` and run
`Dev Containers: Reopen in Container`.

The first time, Docker builds the image from `.devcontainer/Dockerfile`. That takes several minutes because
it compiles the third party libraries; click *show log* in the notification to watch it. Later opens reuse
the image and take seconds. You are in the container when the bottom left corner of VS Code says
`Dev Container: personal_project`.

### 4. Build, run, and plot
Open a terminal with `Terminal > New Terminal`. It is a Linux shell inside the container, in the repo folder.
```bash
./build_all_and_run.sh
python projects/attitude_filter/post_processing/plot_all_results.py
```
The results are in `projects/attitude_filter/results/` and the figures in
`projects/attitude_filter/post_processing/figures/`.

### How the container fits together
- **Image**: a read-only Linux install built from `.devcontainer/Dockerfile`. It is built the first time you
  open the container and reused after that
- **Container**: a running copy of the image. Anything changed inside it is lost when it is rebuilt, except
  in the two places below
- **Repo folder**: your clone, mounted at `/workspaces/personal_project`. It is the same folder, not a copy,
  so edits, results, and figures show up both inside and outside the container
- **`build/`**: kept in the Docker volume `personal-project-build`, so the container's builds survive
  rebuilds and never mix with files on your machine

`Dev Containers: Reopen Folder Locally` goes back to your machine and stops the container. Nothing in the
repo or in `build/` is lost.

Run `Dev Containers: Rebuild Container` after a change to `.devcontainer/`, `requirements.txt`,
`cmake/dependency_versions.cmake`, or `cmake/dependencies/`. Docker reuses every step of the Dockerfile
before the first one whose input changed, so only the later steps run again. A tool installed by hand inside
the container is gone after a rebuild; to keep it, add it to the Dockerfile.

### Without VS Code
The same image works from any terminal. From the repo folder in PowerShell or a Linux/macOS shell:
```bash
docker build -t personal-project-dev -f .devcontainer/Dockerfile .
docker run -it --rm -v "${PWD}:/workspaces/personal_project" -v personal-project-build:/workspaces/personal_project/build -w /workspaces/personal_project personal-project-dev bash
```
`docker build` makes an image named `personal-project-dev` from the Dockerfile. `docker run` starts a
container from it with the repo and the build volume mounted, and opens a bash shell in the repo folder.
`exit` leaves the shell; `--rm` then deletes the container, but not the image or the volume. In Git Bash,
put `MSYS_NO_PATHCONV=1` in front of `docker run` and use `$(pwd -W)` instead of `${PWD}`.

### Useful Docker commands
| Command                                   | What it does                                                           |
|-------------------------------------------|------------------------------------------------------------------------|
| `docker images`                           | List the images                                                        |
| `docker ps`                               | List the running containers                                            |
| `docker volume ls`                        | List the volumes. `personal-project-build` is the container's `build/` |
| `docker system df`                        | Disk used by images, containers, volumes, and the build cache          |
| `docker volume rm personal-project-build` | Delete the container's `build/`. The next build makes a new one        |
| `docker builder prune`                    | Delete the build cache, so the next image build starts from scratch    |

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
