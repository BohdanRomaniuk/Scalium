# Simulator sources

`python build.py --simulator` (from `src/Scalium`) puts these into one page. How to use the page:
[Simulator](../README.md#simulator).

| | |
|---|---|
| `index.html` | The page: sensors, clock, the 2D and 3D pictures, all looks side by side, the picks. |
| `sim.cpp` | Drives the engine (`lib/stairs`) the way `src/main.cpp` does. |
| `shows.h`, `shows.cpp` | Looks for any occasion: Ukraine, gradients over all the stairs, light shows, living pictures. Only proposed: the controller does not have them. |
| `redrawn.cpp` | A new version of each of the controller's 20 looks, drawn over the whole staircase. Only proposed, too. |
| `shows_kit.h` | What both are drawn with: places in metres, waves, soft edges, colour loops. |
| `shows_sim.cpp` | Makes these looks a module for the page. |
| `shows_check.cpp` | Checks them against the rules for the firmware's looks: never dark, no jumps, no jump when the effect clock restarts, warm looks warm. Every build runs it. |
| `engine.wasm` | The engine of 1.7.0 with the 24 proposed looks and 6 ways the steps come on, as built on 22 December 2026. |

`engine.wasm` is here because the sources of those looks (`proposals.h`, its C++ and the longer
`sim.cpp`) have not been pushed yet. While the file exists the page uses it, so **a change in
`lib/stairs` or `sim.cpp` does not reach the page**. Once the sources are here, delete it: the
build then takes the engine it compiles.

To add a look, write its function in `shows.cpp` and add a line to `kShows`; a new
version of a look the controller has goes into `redrawn.cpp` and `kRedrawn`.
