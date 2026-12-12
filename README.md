# Procedural Modeling of Japanese Urban Railway Networks

This is a final project for CS 33400 at Purdue University.

## Overview

The program generates an urban railway network from a procedurally generated population distribution
and shows it as a simple 3D model. Stations and lines are not given as input. They come out of a demand-flow
process: trips between zones are routed over the map, track is built where enough trips pass, the track is split
into lines, and stations are placed where enough people live within walking distance.
All inputs are read from a config file.

## Pipeline

`netgen` runs these stages and writes a check image for each of them.

| Stage | What it does | Output |
|---|---|---|
| Population | Sums exponentially decaying peaks (main center and subcenters), varies them with fractal noise, and bakes the result into a grid (40 km square, 100 m cells). | `population.png` |
| 0. Zones | Aggregates the grid into 1 km zones. The candidate graph has zone centers and zone corners as vertices. | `stage0_zones.png` |
| 1. Demand | Estimates trips between zones with a gravity model, `T_ij = s P_i P_j exp(-d_ij / D)`, scaled to one rail trip per person per day. | `stage1_demand.png` |
| 2. Flow | Routes the demand over shortest paths repeatedly. Edge cost grows with urban density (`kappa`) and falls with existing flow (`gamma`), so flows bundle. | `stage2_flow_iterNN.png` |
| 3. Track | Keeps edges that carry at least `theta` trips per day, keeps the largest connected part, and removes short dead ends. | `stage3_track.png` |
| 4. Lines | Looks for a ring line around the center first, then splits the rest into lines by following the straightest continuation at junctions. Open lines shorter than 4 km are removed. | `stage4_lines.png` |
| 5. Smoothing | Smooths each line (Taubin smoothing along the line, then Chaikin subdivision per track section) and checks that tracks do not cross outside junctions. | `stage5_smooth.png` |
| 6. Stations | Places stations at junctions and line ends, then adds stations greedily where the population not yet within 800 m is at least `sigma`. | `stage6_stations.png` |
| Export | Writes the network (population grid, tracks, lines, stations) as a line-based text file. The format is described in `src/io/NetworkFile.h`. | `network.txt` |

`viewer` reads `network.txt` and draws the ground (colored by population density), the tracks (line colors) and
the stations with OpenGL 3.3.

`railways` runs both in one go: it does everything `netgen` does, then opens the written `network.txt`
in the viewer.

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

Run the programs from the repository root. Output goes to `out/<config file name without extension>/`.

```sh
./build/railways configs/default.cfg        # generates, writes out/default/, then opens the 3D view
```

The two steps can also be run separately:

```sh
./build/netgen configs/default.cfg          # writes out/default/*.png and out/default/network.txt
./build/viewer out/default/network.txt      # opens the 3D view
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

A config file has one `key = value` per line, and `#` starts a comment. Keys that are left out use the code
defaults, and unknown keys are an error.

- `configs/default.cfg` lists every key with its default value and a short explanation.
  Population keys: `seed`, `total_population`, the main center decay, the subcenter count and ranges, and noise.
  Network keys: `distance_km` (D), `gamma`, `kappa`, `theta`, `sigma`.
- `configs/mono.cfg` is a single-center city (no subcenters). It checks that the ring line comes from the rules
  and not from the shape of the population.
- `configs/mono-kappa0.cfg` is the single-center city with `kappa = 0`. Compared with `mono.cfg`, it shows
  the effect of the density cost on the ring line.
- `configs/gamma-low.cfg` uses weaker flow aggregation (`gamma = 0.2`).
- `configs/large-city.cfg` has 12 million people instead of 4 million.
- `configs/seed2.cfg` changes only the random seed.

## Repository layout

| Path | Contents |
|---|---|
| `apps/` | Programs: `netgen`, `viewer`, `railways` |
| `src/population/`, `src/noise/` | Population grid and its generator, value noise |
| `src/network/` | Network stages 0 to 6 |
| `src/io/` | Config reader, PNG and check image output, network file writer |
| `src/pipeline/` | The whole generation run shared by `netgen` and `railways` |
| `src/viewer/` | Viewer shared by `viewer` and `railways`: network file reader, meshes, shaders, camera |
| `configs/` | Config files |
| `docs/decisions.md` | Design decisions (in Japanese) |
| `external/` | Third-party code only (see below) |

Code comments are written in Japanese.

## Third-party code

Only the following parts are third-party code. Details (versions, sources, licenses) are in `external/README.md`.

| Library | Use | License | Location |
|---|---|---|---|
| stb_image_write (Sean Barrett) | Writing PNG files | Public domain / MIT | `external/stb/` |
| canvas_ity (Andrew Kensler) | Drawing lines and shapes in the check images | ISC | `external/canvas_ity/` |
| Galogen (Google) | Generated the OpenGL 3.3 core function loader | Apache 2.0 | `external/galogen/` |
| GLM (G-Truc Creation) | Vector and matrix math in the viewer | Happy Bunny / MIT | `external/glm/` |
| GLFW | Window and input in the viewer | zlib | System package, not in this repository |

Everything else in this repository (`apps/`, `src/`, `configs/`, `CMakeLists.txt`) is my own work,
including the population generator, the network generation stages, the file format, and the viewer
(mesh building, shaders, camera, rendering).
