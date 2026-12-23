# Simulator sources

`python build.py --simulator` (from `src/Scalium`) puts these into one page. How to use the page:
[Simulator](../README.md#simulator).

| | |
|---|---|
| `index.html` | The page: sensors, clock, the 2D and 3D pictures, all looks side by side, the picks. |
| `sim.cpp` | Drives the engine (`lib/stairs`) the way `src/main.cpp` does. |
| `shows.h`, `shows.cpp` | Looks for any occasion: Ukraine, gradients over all the stairs, light shows, living pictures. Only proposed: the controller does not have them. |
| `redrawn.cpp` | A new version of each of the 20 looks the controller had in 1.7.0, drawn over the whole staircase. Only proposed, too. |
| `shows_kit.h` | What both are drawn with: places in metres, waves, soft edges, colour loops. |
| `shows_sim.cpp` | Makes these looks and the controller's a module for the page, which shows them one at a time. |
| `shows_check.cpp` | Checks them against the rules for the firmware's looks: never dark, no jumps, no jump when the effect clock restarts, warm looks warm. Every build runs it. |
| `engine.wasm` | The 24 looks proposed first, 6 ways the steps come on and the stage that shows them, as built on 22 December 2026 with the engine of 1.7.0. |

`engine.wasm` is here because the sources of all that (`proposals.h`, its C++ and the longer
`sim.cpp`) have not been pushed yet. The page takes nothing else from it: the controller is the
one in `lib/stairs`. Once the sources are here, delete the file, and the page finds them in the
engine the build compiles.

To add a look, write its function in `shows.cpp` and add a line to `kShows`; a new
version of a look the controller has goes into `redrawn.cpp` and `kRedrawn`. When the controller
gets a look of the same name, the page shows it as the controller's and no longer as proposed.
Then delete the copy here, and move its note to `NOTES` in `index.html`.
