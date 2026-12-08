## The container
`compose.yaml` in the repo root describes the container, and `Dockerfile` here describes the image it runs:
a Linux install with gcc, CMake, Ninja, the pinned third party libraries in `/opt/deps`, and the Python
packages in `requirements.txt`.

- **Image**: a read-only Linux install built from `Dockerfile`. `docker compose up -d --build` rebuilds it
  when the Dockerfile or the files it copies changed, rerunning only the steps from the first changed one
- **Container**: a running copy of the image, the `dev` service in `compose.yaml`. Anything installed in it
  by hand is lost when it is removed; to keep a tool, add it to the Dockerfile
- **Repo folder**: mounted at `/workspace`. It is the same folder, not a copy, so the container builds the
  edits you make on your machine, and what it writes shows up on your machine
- **`build/`**: kept in a Docker volume named after the repo folder, e.g. `personal_project_build`, so
  container builds survive `docker compose down` and never mix with a build on your machine

## Docker commands
Run these from the repo root, outside the container.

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

Docker Desktop shows the same images, containers, and volumes, plus each build's log and an **Exec** tab on
each container that opens a shell in it.
