# Procedural Modeling of Japanese Urban Railway Networks

## Overview

This project started as a final project for CS 33400 Fundamentals of Computer Graphics at Purdue University.

The program generates an urban railway network from a population distribution and shows it as a simple 3D model.
The population is either generated procedurally from parameters or read from a grid file.
All inputs are read from config files.

## Pipeline

`netgen` runs these stages and writes a check image for each of them.

| Stage | What it does | Output |
|---|---|---|
| Population | Either generates the population or reads a grid file. A generated population is also written out as a grid file. | `population.png`, `population.asc` (generated only) |
| 0. Zones | Aggregates the grid into 1 km zones. The candidate graph has zone centers and zone corners as vertices. | `stage0_zones.png` |
| 1. Demand | Estimates trips between zones with a gravity model, scaled to one rail trip per person per day. | `stage1_demand.png` |
| 2. Flow | Routes the demand over shortest paths repeatedly. Edge cost grows with urban density and falls with existing flow, so flows bundle. | `stage2_flow_iterNN.png` |
| 3. Track | Keeps edges used by enough trips per day, keeps the largest connected part, and removes short dead ends. | `stage3_track.png` |
| 4. Lines | Looks for a ring line around the center first, then splits the rest into lines by following the straightest continuation at junctions. Open lines shorter than 4 km are removed. | `stage4_lines.png` |
| 5. Smoothing | Smooths each line (Taubin smoothing along the line, then Chaikin subdivision per track section) and checks that tracks do not cross outside junctions. | `stage5_smooth.png` |
| 6. Stations | Places stations at junctions and line ends, then adds stations greedily where enough people not yet served live within 800 m. | `stage6_stations.png` |
| Export | Writes the network (population grid, tracks, lines, stations) as a line-based text file. | `network.txt` |

`viewer` reads `network.txt` and draws the ground (colored by population density), the tracks (line colors) and the stations with OpenGL 3.3.

`railways` runs both in one go: it does everything `netgen` does, then opens the written `network.txt` in the viewer.

## Requirements

Developed and tested on WSL (Ubuntu) with WSLg for the viewer window.

- g++ 14 or newer (C++23, `std::print`; developed with GCC 15.2)
- CMake 3.20 or newer
- GLFW 3.3 or newer and OpenGL, for the viewer only (`sudo apt install libglfw3-dev`)

If GLFW or OpenGL is not found, CMake skips `viewer` and `railways` and still builds `netgen`.

## Build

```sh
cmake -S . -B build
cmake --build build -j
```

This builds `build/netgen`, `build/viewer` and `build/railways`.

## Run

Run the programs from the repository root.
Output goes to `out/<name>/`, where `<name>` is the network config file name without `.net.cfg`.

```sh
./build/railways configs/networks/default.net.cfg   # generates, writes out/default/, then opens the 3D view
```

The two steps can also be run separately:

```sh
./build/netgen configs/networks/default.net.cfg     # writes out/default/population.asc, *.png and network.txt
./build/viewer out/default/network.txt              # opens the 3D view
```

Viewer controls:

| Input | Action |
|---|---|
| Left drag | Rotate |
| Right drag | Pan |
| Mouse wheel | Zoom |
| R | Reset the camera |
| Esc | Quit |

## Configuration

A config file has one `key = value` per line, and `#` starts a comment.
Keys that are left out use the code defaults, and unknown keys are an error.
There are two kinds of config files, told apart by the end of the file name:

- A network config (`<name>.net.cfg`) is what you pass to `netgen` and `railways`. It holds the network keys `distance_km`, `gamma`, `kappa`, `theta`, `sigma`, and the required `population` key. `population` is a path from the repository root to either a population config (`.pop.cfg`) or a population grid (`.asc`).
- A population config (`<name>.pop.cfg`) holds the generator keys: `seed`, the map size and cell size (`width_km`, `height_km`, `cell_size_m`), `total_population`, the main center decay, the subcenter count and ranges, and noise.

### Network config keys

| Key | Meaning | Default |
|---|---|---|
| `population` | Path from the repository root to a population config (`.pop.cfg`) or a population grid (`.asc`). Required. | none |
| `distance_km` | Typical travel distance D [km]. Demand between two zones falls by a factor of e every D km. | 12.0 |
| `gamma` | Strength of flow aggregation (0 ≤ gamma < 1). Higher values make busy edges cheaper, so flows bundle more. | 0.5 |
| `kappa` | Difficulty of building in dense urban areas. Edge cost grows with relative density times this value. | 3.0 |
| `theta` | Viability threshold [trips/day]. Track is built where at least this many trips pass per day. | 38000 |
| `sigma` | Station threshold [people]. A station is added where at least this many people not yet served live within 800 m. | 5000 |

### Population config keys

| Key | Meaning | Default |
|---|---|---|
| `seed` | Random seed. Changes the positions of the centers and the noise pattern. | 1 |
| `width_km`, `height_km` | Width (x) and height (y) of the map [km]. Whole numbers of km. | 40, 40 |
| `cell_size_m` | Cell size [m]. Must divide 1000 m (100, 250, 500 or 1000 m). | 100 |
| `total_population` | Total population [people]. The whole grid is scaled to this total, so a larger map with the same total has a lower peak density. | 4000000 |
| `main_decay_km` | Decay distance of the main center [km]. Density falls to 1/e at this distance. | 5.0 |
| `subcenter_count` | Number of subcenters. 0 gives a single-center city. | 6 |
| `sub_distance_min_km`, `sub_distance_max_km` | Range of distance from the main center to each subcenter [km]. | 4.0, 15.0 |
| `sub_weight_min`, `sub_weight_max` | Range of subcenter peak height (main center = 1). | 0.2, 0.5 |
| `sub_decay_min_km`, `sub_decay_max_km` | Range of subcenter decay distance [km]. | 1.5, 3.0 |
| `noise_amplitude` | Maximum relative variation of density from noise. | 0.35 |
| `noise_wavelength_km` | Size of the largest noise features [km]. | 6.0 |

### Population grid files

Population grids use the ESRI ASCII Grid format (`.asc`), which GIS tools such as GDAL can write.

- Values are people per cell (not density).
- Coordinates are in meters. Cells are square, and the cell size must divide 1000 m (100, 250, 500 or 1000 m).
- The position on Earth (`xllcorner` or `xllcenter`) is ignored; the bottom-left corner becomes the origin.
- NODATA cells count as 0 people.

A run with a generated population writes it to `out/<config name>/population.asc`.
A run that reads a grid file does not write it again, and removes any `population.asc` left there by an earlier run.
Point `population` at that file (or a copy of it) to reuse the same population.
Generated grids worth keeping go to `configs/grids/`, and real-world grids go to `data/`, which is not tracked by git.

### Presets

All population presets are grids in `configs/grids/`.
They were generated from `configs/populations/default.pop.cfg`, with at most one key changed.
`default.pop.cfg` itself is an example of a population config that lists every key; no preset uses it.

| Grid | Changed key | Used by |
|---|---|---|
| `default.asc` | none | `default`, `kappa-high`, `gamma-low`, `gamma-high`, `sigma-high` |
| `mono.asc` | `subcenter_count = 0` | `mono`, `mono-kappa0` |
| `sprawl.asc` | `main_decay_km = 8.0` | `sprawl` |
| `large-city.asc` | `total_population = 12000000` | `large-city` |

Network presets in `configs/networks/`.
Each one differs from `default.net.cfg` in its population, one network key, or both.

| Preset | Population | Changed key | What it shows |
|---|---|---|---|
| `default.net.cfg` | `default.asc` | none | The default city and network. |
| `mono.net.cfg` | `mono.asc` | none | A single-center city still gets a ring line, so the ring comes from the rules and not from the shape of the population. |
| `mono-kappa0.net.cfg` | `mono.asc` | `kappa = 0.0` | Without the density cost, the single-center city gets no ring line and the network is radial. |
| `kappa-high.net.cfg` | `default.asc` | `kappa = 8.0` | A higher density cost pushes flows out of the center, so the ring line grows larger and an outer loop appears. |
| `gamma-low.net.cfg` | `default.asc` | `gamma = 0.2` | Weak flow aggregation gives a fine mesh with many loops. |
| `gamma-high.net.cfg` | `default.asc` | `gamma = 0.8` | Strong flow aggregation gathers flows on fewer corridors, with few loops. |
| `sprawl.net.cfg` | `sprawl.asc` | none | A more spread-out population gives a larger ring line. |
| `large-city.net.cfg` | `large-city.asc` | none | `theta` and `sigma` are absolute, so a larger city gets much more track and many more stations. |
| `sigma-high.net.cfg` | `default.asc` | `sigma = 15000` | The track is the same as `default`; compare `stage6_stations.png` to see fewer, more widely spaced stations. |

## Repository layout

| Path | Contents |
|---|---|
| `apps/` | Programs: `netgen`, `viewer`, `railways` |
| `src/population/`, `src/noise/` | Population grid and its generator, value noise |
| `src/network/` | Network stages 0 to 6 |
| `src/io/` | Config reader, population grid reader and writer, PNG and check image output, network file writer |
| `src/pipeline/` | The whole generation run shared by `netgen` and `railways` |
| `src/viewer/` | Viewer shared by `viewer` and `railways`: network file reader, meshes, shaders, camera |
| `configs/` | Network presets, preset grids (`grids/`), an example population config |
| `docs/` | Design decisions and the current structure |
| `external/` | Third-party code only (sources and licenses in `external/README.md`) |
