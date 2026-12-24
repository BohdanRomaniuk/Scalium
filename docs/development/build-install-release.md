# Build, install, release

Read this before changing `build.py`, `extra_script.py`, `platformio.ini`, `partitions.csv`,
`requirements.txt` or `.github/workflows/`, before installing in a way you have not used yet, and
when a build or an update fails. The commands are in `CLAUDE.md` and in [Build, test,
install](../../src/Scalium/README.md#build-test-install). Paths are relative to `src/Scalium/`
unless they begin with the repository's root folders.

## Every input is pinned

- PlatformIO and its Python packages in `requirements.txt`, the ESP32 platform and FastLED (by
  commit) in `platformio.ini`, Zig in `simulator/requirements.txt`. **Why:** a build next year gives
  the same firmware.
- The ESP32 platform is the exact one the WLED build uses, so the two share one toolchain.
- To move to newer Python packages follow the comment at the top of `requirements.txt`; a single
  raised number leaves the rest at versions it was never tested with.

## The version is written in one place

- `version.txt`. `extra_script.py` hands it to the code as `SCALIUM_VERSION`; `build.py` names the
  files by it; the release takes its tag from it.
- **Why it works:** all three refuse anything but `1.2.3`, and `config.h` stops the build with an
  `#error` if the version is missing. No file can claim another version than the firmware reports.
- **Where:** 1.5.2 (`1f89b71`).

## Two images: one for updates, one for a blank board

- `Scalium_<version>.bin` is the app alone, for Wi-Fi. `Scalium_<version>_full.bin` holds
  bootloader, partition table and app, for address `0x0` over USB.
- `full_image()` takes the pieces and their addresses from PlatformIO's own upload settings. **Why
  it works:** the full image is what a USB upload would write, also after a change of platform.
  Addresses written by hand could drift apart from it.
- Do not mix them up: at `0x0` the app alone overwrites the bootloader, and the full image is not a
  valid file for an update over Wi-Fi.

## The flash layout is WLED's

- WLED keeps its settings in `spiffs`; Scalium keeps its own in `nvs` and never touches `spiffs`.
  **Why it works:** flashing WLED again without erasing brings the old setup back as it was, and
  either firmware can install the other over Wi-Fi.
- So no `--erase` when changing from WLED, no other table, and nothing of Scalium's in `spiffs`.
  Going back to WLED or erasing needs the owner's go-ahead.
- Two app slots of 1.5 MB each: the firmware has to fit into one.
- **Where:** `partitions.csv`. No test compares it with WLED's (`tools/WLED_ESP32_4MB_1MB_FS.csv` in
  the submodule).

## Updates over Wi-Fi cannot leave the stairs dark

- New firmware goes to the slot that is not running. The controller changes over only when the file
  is complete and passes the chip's check (`handleUpdateData()` in `src/web.cpp`).
- Firmware that crashes three times in a row, each time within 30 s, gives way to the one before it.
  The count is in memory that outlives a restart but not a power cut.
- A drop in the supply voltage restarts the chip too, but does not count: it says nothing about the
  firmware.
- **Guard:** `test_three_crashes_in_a_row_go_back`, `test_a_healthy_run_forgives_earlier_crashes`,
  `test_a_crash_now_and_then_never_goes_back`. That the slot really changes, only the device shows.
- **Where:** `lib/stairs/src/stairs/boot_guard.*` counts, `src/boot_guard.cpp` changes over.

## `build.py` asks what it is talking to before it sends firmware

- `--ota` wants Scalium's `/api/status`, `--over-wled` wants WLED's `/json/info`. **Why:** a wrong
  address should not get this firmware.
- A busy controller sometimes misses a request, so `read_json()` asks three times. One failed answer
  is not a broken controller.
- WLED accepts foreign firmware only with `skipValidation`, and that field has to come **before**
  the file in the form (`install_over_wled()`).

## Certificates: add the ones Windows trusts, never switch the check off

- Antivirus software that scans HTTPS signs every connection with its own certificate. Windows
  trusts it; pip, PlatformIO and git bring lists of their own and fail with "unable to get local
  issuer certificate".
- `trust_windows_certificates()` writes one list, the usual one plus Windows', and names it in
  `REQUESTS_CA_BUNDLE` and `GIT_SSL_CAINFO`. **Why it works:** only the build's own processes see
  these variables, and every connection is still checked.
- Outside `build.py`, for git: `git -c http.sslBackend=schannel ...` for the one command. The advice
  in `src/wled/README.md` to set this globally does not apply here; see `CLAUDE.md`.
- On Windows PlatformIO prints characters the console may lack, and can fail on them. `build.py`
  sets `PYTHONIOENCODING` and `PYTHONUTF8` for that; set them yourself when calling PlatformIO
  directly.

## The tests build without the hardware libraries

- `env:native` compiles only `lib/stairs`. FastLED does not build there on Windows, see
  [led-output-and-power.md](led-output-and-power.md). Keep `lib_deps` of the two environments apart.
- What the tests therefore cannot see: everything in `src/`. Faults that showed only on the board
  are in [web-page-and-api.md](web-page-and-api.md).

## Pull requests are checked, releases are started by hand

- `check.yml` (shown as *PR-Build*) runs the same `build.py --test` and `--simulator` as on a PC and
  keeps the files. It does not need the WLED submodule.
- `release.yml` first ran by itself whenever `version.txt` changed on the main branch (`1f89b71`).
  Every firmware change raises the version, so every merge of one would publish a release. The owner
  decides that, not a merge: since `3678632` it needs a pushed tag `v<version>` or **Run workflow**.
- The tag has to match `version.txt`, or the run stops. A version that has a release is left alone,
  so running it twice does no harm.
- GitHub offers **Run workflow** only for workflows on the default branch: a new one cannot be tried
  from its own branch that way.

## The WLED build leaves WLED's source alone

- `src/wled/build.py` copies `platformio_override.ini` into the submodule at every build. Edit it in
  `src/wled/`; the copy is overwritten.
- **Why it works:** the submodule stays at a release tag, so moving to a newer WLED is a new pin and
  not a merge.
