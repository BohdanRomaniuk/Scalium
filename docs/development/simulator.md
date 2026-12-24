# Simulator

Read this before changing anything in `src/Scalium/simulator/` or `build_simulator()` in
`src/Scalium/build.py`, before proposing a look there, and before trusting the simulator for a
decision. How to use the page is in [Simulator](../../src/Scalium/README.md#simulator), the files
are listed in [its README](../../src/Scalium/simulator/README.md).

## It runs the real engine, not a copy

- `lib/stairs` is compiled unchanged to WebAssembly, and `sim.cpp` drives it like `src/main.cpp`:
  pins, clock and test triggers in, a call every millisecond, pictures out. **Why it works:** what
  the page shows for a walk, a look or the power limit is what the controller does, and there is no
  second version to keep up.
- **What failed:** for a while the page took the controller from an `engine.wasm` built before. A
  change in `lib/stairs` did not reach the page. Since `d8bd1bc` every build compiles it.
- This is possible only because `lib/stairs` has no hardware in it. Keep it so.
- A few things **are** copies and have to be changed along: `engineConfig()` (from `main.cpp`),
  `sim_event_name()` (from `web.cpp`), the rounding and the power share in `shows_sim.cpp` (from
  `renderer.cpp`), and `BLEND_MS` in `index.html` (from `config.h`).
- **Guard:** the pull request check builds it. It does not compare the copies.

## Three modules, and `engine.wasm` is still needed

- *Firmware* (`sim.cpp`) is the controller. *Shows* (`shows_sim.cpp`) draws one look at a time, the
  controller's and the proposed ones. *Stage* is `engine.wasm`: the looks proposed first, the other
  ways the steps come on, and the stage that shows them.
- `engine.wasm` is an engine of 1.7.0 whose sources are not in the repository. **Do not delete it as
  a stale build product, and do not rebuild it from what is here:** the looks in it would be lost.
- Its 1.7.0 engine never decides what the controller does. The page takes only the stage from it and
  hands it the controller's settings (`tellStage()`).
- Once its sources are here, delete the file: the page then finds the stage in the engine just
  built.

## Zig is the compiler

- One pinned Python package (`ziglang`) brings Clang and a C library for WebAssembly, so it installs
  into `.venv` like everything else. The same compiler builds `shows_check` for the PC.
- The modules are built without exceptions and for `wasm32-wasi`. The page offers only three
  functions of the system (`wasi` in `index.html`), because the code prints nothing. Code that
  prints or opens files asks for more, and the module does not load.

## One file that opens from disk

- `build_simulator()` puts the modules into the page as text, in place of marks such as
  `/*FIRMWARE*/`. Each mark must be there exactly once, or the build stops. **Why:** a page opened
  from disk may not load other files, and this one also has to work without internet.
- `index.html` in the folder is a template. Opened directly, it only says so.

## Proposed looks keep the firmware's rules

- `shows_check.cpp` runs in every build: never dark, no jumps, no jump when the effect clock
  restarts, warm looks warm. **Why it works:** a look that is picked can move to `lib/stairs`
  without being invented again.
- It still has to be made quick for the ESP32, see [looks.md](looks.md). The simulator draws on a PC
  and shows nothing of that.
- The page matches looks by **name**. When the controller gets one, the page shows it as the
  controller's; then delete the copy here and move its note to `NOTES` in `index.html` (`23fad72`).
  With another name it shows up twice.
- Picks are saved by name too, because the numbers change when looks are added.

## 2D is the default, 3D is set up only when chosen

- **What failed:** 3D came first. It stuttered and froze on slower graphics cards, because every
  pixel worked out the light of every LED and its shadows in each frame.
- **Why it works now** (`13c0ef6`): the stairs are a mesh, the light goes into small light maps, and
  the shadows are kept until the shape of the stairs changes. What a frame costs hardly depends on
  the size of the window or on the camera.
- Textures are freed at every resize. Before, each one left its own behind.
- The resolution only ever goes down (`adaptResolution()`). Going up and down by itself was worse to
  look at than a softer picture.
- When the graphics card drops the view, the page goes back to 2D and says so.
- It is **not confirmed** that 3D is smooth on every computer. 2D is a plain canvas and needs no
  WebGL.

## What it cannot tell

- **Sensors:** its signals are clean, 3 s long, and never fire by themselves. Interference, short
  signals and the sensors' blind time are not in it. A fix for false lighting is proved by an engine
  test, see [sensors-and-walks.md](sensors-and-walks.md).
- **Brightness and colour:** a screen is not as bright as LEDs in a dark stairwell, and white looks
  warmer on it (calculated). Compare looks with each other, not with the stairs.
- **The rest of the controller:** Wi-Fi, the page, the WLED app and the time a picture takes to
  draw.
