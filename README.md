## Description
A C++ 23 modular simulation framework for closed loop engineering design and analysis of dynamic systems and algorithms. Each model and algorithm is its own app that runs in the sim. The framework handles all configuration, app execution, data passing, HDF5 logging, multithreading, and Monte Carlo capabilities to minimize user written boilerplate code. YAML files are used for simulation and app configuration. These YAML files control all aspects of the sim, how each app runs, what config data an app receives, and how telemetry is wired between apps.

The simulation uses Docker to ensure a consistent development environment along with providing an easy to use templated math library. The library was validated against Eigen and is custom built to work with the sim's configuration, data passing, and logging capabilities.

## Quick start
To run an example project, `projects/attitude_filter/`, execute the following commands. If you want to view the Dockerfile before building information is located here [docker/Dockerfile](docker/Dockerfile) and [docker/README.md](docker/README.md). Then to view the simulation config before executing the sim, it is located here: `projects\attitude_filter\config_files\sim_config.yaml`.

1. Install [Git](https://git-scm.com/downloads) and [Docker Desktop](https://www.docker.com/products/docker-desktop/)
   - On Windows, make sure WSL 2 is installed for Docker `wsl --install`
   - Close and reopen all terminals after all installations
   - After reloading terminal, verify `git`, `docker`, and `wsl` installations using `git --version`, `docker --version`, and `wsl --version`
   - `--version` comands will fail if the software is installed but not on the path

2. Clone the repo: `git clone git@github.com:zhgnc/personal_project.git`
   - After cloning navigate into repository: `cd personal_project`
   - Cloning over SSH needs a key on your GitHub account. See [Connecting to GitHub with SSH](https://docs.github.com/en/authentication/connecting-to-github-with-ssh) to create a new key

3. Start Docker Desktop
   - Should see `Engine running` in the bottom left hand corner of the gui next to the whale icon
   - If it says `Resource saver mode` instead of `Engine running`, click the play button

4. Build the image and start the container
   - Run `docker compose up -d --build` in terminal
     - This will happen if Docker Desktop isn't open or Docker is not in `Engine running` mode (assuming installation was verified earlier)
   - The first build takes several minutes because it compiles the third party libraries but afterwards should take seconds

5. Open container in terminal
   - Run `docker compose exec dev bash`

6. Build and run project code
   - Run `./bash_scripts/build_all_and_run.sh` to compile and run code
   - Run `python projects/attitude_filter/post_processing/plot_all_results.py` to generate plots
   - The data from the sim is saved to HDF5 files in `projects/attitude_filter/results/` and the plots will be in `projects/attitude_filter/post_processing/figures/`
   - To view sim config open `projects\attitude_filter\config_files\sim_config.yaml`

7. Close Docker after running sim
   - Run `exit` to leave the Docker container
   - Execute `docker compose down` to shut down container once you're out of it
   - Your build is kept for next time and can be relaunched with `docker compose up -d --build` and reentered with `docker compose exec dev bash` like before

## Available bash scripts
Run these in the container's shell:

| Command                                   | What it does                                        |
|-------------------------------------------|-----------------------------------------------------|
| `./bash_scripts/build_all_and_run.sh`     | Rebuild all of the sim code and run the sim         |
| `./bash_scripts/build_updated_and_run.sh` | Rebuild code that changed and run the sim           |
| `./bash_scripts/run.sh`                   | Rerun the last build                                |
| `./tests/run_unit_tests.sh`               | Build and run the unit tests                        |

The scripts wrap the presets in `CMakePresets.json`. The `debug` preset is the same build without optimization, in `build/debug`. Below are also a few build options with their default values.

| Option                   | Default | What it does                              |
|--------------------------|---------|-------------------------------------------|
| `SIM_OPTIMIZATION`       | `-O2`   | Optimization flag for the sim code        |
| `SIM_WARNINGS_AS_ERRORS` | `ON`    | Treat compiler warnings as errors         |
| `BUILD_TESTING`          | `ON`    | Build the unit tests                      |

To override a build option for a single use use the following command: `./bash_scripts/build_all_and_run.sh -DSIM_OPTIMIZATION=-O1`. Then to change a default build option for good, edit its value in `CMakePresets.json`.
