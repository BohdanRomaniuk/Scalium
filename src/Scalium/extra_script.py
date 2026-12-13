"""PlatformIO extra script for the ESP32 build (see platformio.ini).

1. The firmware version comes from version.txt in the repository root, the one place it is
   written. It reaches the code as SCALIUM_VERSION.
2. Next to firmware.bin, firmware-full.bin is made: bootloader, partition table and the app
   in one image, written at address 0 for a first install over USB. It is laid out exactly as
   PlatformIO's own USB upload writes the separate pieces.
"""
import re
from pathlib import Path

Import("env")  # noqa: F821 - provided by PlatformIO

VERSION_FILE = Path(env.subst("$PROJECT_DIR")).parent.parent / "version.txt"
version = VERSION_FILE.read_text(encoding="utf-8").strip()
if not re.fullmatch(r"\d+\.\d+\.\d+", version):
    raise SystemExit(f"{VERSION_FILE}: expected a version like 1.2.3, found {version!r}")
env.Append(CPPDEFINES=[("SCALIUM_VERSION", env.StringifyMacro(version))])


def full_image(source, target, env):
    app = Path(str(target[0]))
    pieces = []
    for offset, image in env.get("FLASH_EXTRA_IMAGES", []):
        pieces += [offset, env.subst(image)]
    pieces += [env.subst("$ESP32_APP_OFFSET"), str(app)]
    esptool = Path(env.PioPlatform().get_package_dir("tool-esptoolpy")) / "esptool.py"
    command = [
        env.subst("$PYTHONEXE"), str(esptool), "--chip", "esp32", "merge_bin",
        "--output", str(app.with_name("firmware-full.bin")),
        "--flash_mode", env.subst("${__get_board_flash_mode(__env__)}"),
        "--flash_freq", env.subst("${__get_board_f_image(__env__)}"),
        "--flash_size", "4MB",
        *pieces,
    ]
    return env.Execute(env.VerboseAction(" ".join(f'"{part}"' for part in command), "Full flash image"))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", full_image)
