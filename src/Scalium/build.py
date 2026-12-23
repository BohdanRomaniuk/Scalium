#!/usr/bin/env python3
"""Build, test and install the Scalium staircase firmware.

    python build.py                           build -> firmware/
    python build.py --test                    run the tests on this computer first
    python build.py --upload                  then flash over USB (port auto-detected)
    python build.py --upload --port COM5
    python build.py --ota 192.168.1.50        then install over Wi-Fi on a controller running Scalium
    python build.py --over-wled 192.168.1.50  then install over Wi-Fi on a controller running WLED
    python build.py --monitor                 then show what the controller reports over USB
    python build.py --simulator               only the simulator: a page that runs the engine in a browser

The build is reproducible because every input is pinned: PlatformIO and its Python
packages by requirements.txt, the compiler, SDK and libraries by platformio.ini, the
simulator's compiler by simulator/requirements.txt.
"""
import argparse
import base64
import json
import os
import re
import secrets
import shutil
import ssl
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
VENV = HERE / ".venv"  # private PlatformIO install, safe to delete
PYTHON = VENV / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
BUILT = HERE / ".pio" / "build" / "esp32"
VERSION_FILE = HERE.parent.parent / "version.txt"  # the firmware version, one place for it
SIMULATOR = HERE / "simulator"


def run(*command, **kwargs):
    print("\n>", *command, flush=True)
    subprocess.run([str(part) for part in command], check=True, **kwargs)


def trust_windows_certificates(env):
    """Let the downloads work behind antivirus HTTPS scanning or a corporate proxy.

    Those re-sign TLS traffic with their own root certificate. Windows trusts it, but
    pip, PlatformIO and git bring their own CA lists and fail with "unable to get local
    issuer certificate". Give them the standard CA list plus the roots Windows trusts.
    Certificate verification stays on.
    """
    standard = subprocess.check_output(
        [str(PYTHON), "-c", "from pip._vendor import certifi; print(certifi.where())"], text=True
    ).strip()
    windows = ssl.create_default_context().get_ca_certs(binary_form=True)
    bundle = VENV / "ca-bundle.pem"
    bundle.write_bytes(
        Path(standard).read_bytes() + "".join(map(ssl.DER_cert_to_PEM_cert, windows)).encode("ascii")
    )
    for variable in ("REQUESTS_CA_BUNDLE", "GIT_SSL_CAINFO"):
        env[variable] = str(bundle)


def version():
    text = VERSION_FILE.read_text(encoding="utf-8").strip()
    if not re.fullmatch(r"\d+\.\d+\.\d+", text):
        sys.exit(f"{VERSION_FILE}: expected a version like 1.2.3, found {text!r}")
    return text


def send_firmware(url, firmware, file_field, fields=(), headers=None):
    """Upload the firmware the way a browser form does. Returns the controller's answer."""
    boundary = "----scalium" + secrets.token_hex(16)
    body = b""
    for name, value in fields:
        body += f'--{boundary}\r\nContent-Disposition: form-data; name="{name}"\r\n\r\n{value}\r\n'.encode()
    body += (
        f'--{boundary}\r\nContent-Disposition: form-data; name="{file_field}"; filename="firmware.bin"\r\n'
        "Content-Type: application/octet-stream\r\n\r\n"
    ).encode()
    body += firmware.read_bytes() + f"\r\n--{boundary}--\r\n".encode()
    request = urllib.request.Request(url, data=body, method="POST", headers=dict(headers or {}))
    request.add_header("Content-Type", f"multipart/form-data; boundary={boundary}")
    print(f"Sending {firmware.name} ({firmware.stat().st_size:,} bytes) to {url} ...", flush=True)
    try:
        with urllib.request.urlopen(request, timeout=180) as reply:
            return reply.read().decode("utf-8", "replace")
    except urllib.error.HTTPError as error:
        answer = re.sub(r"<[^>]+>", " ", error.read().decode("utf-8", "replace"))
        sys.exit(f"\nThe controller refused ({error.code}): {' '.join(answer.split())[:300]}")
    except OSError as error:
        sys.exit(f"\nNo connection to {url}: {error}")


def read_json(url, attempts=3):
    """A busy controller sometimes misses one request, so ask up to three times."""
    for attempt in range(attempts):
        try:
            with urllib.request.urlopen(url, timeout=10) as reply:
                return json.load(reply)
        except (OSError, ValueError) as error:
            if attempt == attempts - 1:
                sys.exit(f"\nNo usable answer from {url}: {error}")
            print(f"No answer from {url} yet ({error}), asking again...", flush=True)


def install_over_wifi(host, firmware):
    status = read_json(f"http://{host}/api/status")
    if "version" not in status or "phase" not in status:
        sys.exit(f"\nThe device at {host} does not look like a Scalium controller.")
    print(f"\nThe controller at {host} runs Scalium {status['version']}.")
    headers = {"X-Requested-With": "scalium"}
    send_firmware(f"http://{host}/update", firmware, "firmware", headers=headers)
    print("Installed. The controller restarts with the new firmware.")


def install_over_wled(host, firmware):
    info = read_json(f"http://{host}/json/info")
    if info.get("brand") != "WLED":
        sys.exit(f"\nThe device at {host} does not look like a WLED controller.")
    print(f"\nThe controller at {host} runs WLED {info.get('ver', '?')}.")
    # WLED only accepts its own builds unless told to skip that check, like the
    # "Ignore firmware validation" box on its update page. The field must come first.
    send_firmware(f"http://{host}/update", firmware, "update", fields=[("skipValidation", "1")])
    print(
        "Installed. The controller restarts as Scalium and opens the Wi-Fi network\n"
        '"Scalium-Setup": join it with a phone to enter your Wi-Fi details (README.md).'
    )


def build_simulator(env):
    """Compile the engine (lib/stairs) to WebAssembly and put it into the simulator page.

    The result is one HTML file with nothing to download: it opens from disk in any browser
    with WebGL 2.
    """
    run(PYTHON, "-m", "pip", "install", "--quiet", "--disable-pip-version-check",
        "-r", SIMULATOR / "requirements.txt", env=env)
    work = HERE / ".pio" / "simulator"
    work.mkdir(parents=True, exist_ok=True)
    zig_env = dict(env, ZIG_GLOBAL_CACHE_DIR=str(work / "zig-cache"), ZIG_LOCAL_CACHE_DIR=str(work / "zig-local"))
    stairs = HERE / "lib" / "stairs" / "src"
    zig = [PYTHON, "-m", "ziglang", "c++", "-std=gnu++17", "-O2", "-I", stairs, "-I", HERE / "include"]

    looks = [SIMULATOR / "shows.cpp", SIMULATOR / "redrawn.cpp"]
    # The proposed looks follow the same rules as the firmware's: checked on this computer.
    check = work / ("shows_check.exe" if os.name == "nt" else "shows_check")
    run(*zig, "-pthread", SIMULATOR / "shows_check.cpp", *looks, stairs / "stairs" / "noise.cpp", "-o", check, env=zig_env)
    run(check)

    def compile_wasm(name, *sources):
        wasm = work / f"{name}.wasm"
        run(*zig, "-target", "wasm32-wasi", "-mexec-model=reactor", "-fno-exceptions", "-fno-rtti", "-fvisibility=hidden",
            f'-DSCALIUM_VERSION="{version()}"', *sources, *sorted((stairs / "stairs").glob("*.cpp")),
            "-Wl,--export-dynamic", "-Wl,--gc-sections", "-Wl,--strip-debug", "-o", wasm, env=zig_env)
        return wasm

    engine = compile_wasm("scalium", SIMULATOR / "sim.cpp")
    shows = compile_wasm("shows", SIMULATOR / "shows_sim.cpp", *looks)
    # The page's stage and the looks proposed first are in an engine built before, because their
    # sources are not in the repository yet (simulator/README.md). Without that file the page
    # looks for them in the engine just compiled.
    stage = SIMULATOR / "engine.wasm"

    page = (SIMULATOR / "index.html").read_text(encoding="utf-8")
    for placeholder, value in (("/*FIRMWARE*/", base64.b64encode(engine.read_bytes()).decode("ascii")),
                               ("/*STAGE*/", base64.b64encode(stage.read_bytes()).decode("ascii") if stage.exists() else ""),
                               ("/*SHOWS*/", base64.b64encode(shows.read_bytes()).decode("ascii")),
                               ("/*VERSION*/", version())):
        if page.count(placeholder) != 1:
            sys.exit(f"simulator/index.html: expected {placeholder} once")
        page = page.replace(placeholder, value)
    out = HERE / "firmware" / f"Scalium_{version()}_simulator.html"
    out.parent.mkdir(exist_ok=True)
    out.write_text(page, encoding="utf-8", newline="\n")
    print(f"\nSimulator: {out} ({out.stat().st_size:,} bytes), open it in a browser")


def main():
    parser = argparse.ArgumentParser(description="Build, test and install the Scalium firmware.")
    parser.add_argument("--test", action="store_true", help="run the tests on this computer before building")
    parser.add_argument("--upload", action="store_true", help="flash the ESP32 over USB after building")
    parser.add_argument("--port", help="serial port, e.g. COM5 (default: auto-detect)")
    parser.add_argument("--ota", metavar="ADDRESS", help="install over Wi-Fi on a controller running Scalium")
    parser.add_argument("--over-wled", metavar="ADDRESS", help="install over Wi-Fi on a controller running WLED")
    parser.add_argument("--monitor", action="store_true",
                        help="show what the controller reports over USB: sensors and decisions (Ctrl+C ends it)")
    parser.add_argument("--simulator", action="store_true",
                        help="build only the simulator, a page that runs the engine and its looks in a browser")
    args = parser.parse_args()

    env = os.environ.copy()
    env.update(PYTHONIOENCODING="utf-8", PYTHONUTF8="1")  # PlatformIO prints characters a Windows console may lack
    if not PYTHON.exists():
        run(sys.executable, "-m", "venv", VENV)
    if os.name == "nt":
        trust_windows_certificates(env)
    run(PYTHON, "-m", "pip", "install", "--quiet", "--disable-pip-version-check",
        "-r", HERE / "requirements.txt", env=env)

    if args.simulator:
        build_simulator(env)
        return

    pio = [PYTHON, "-m", "platformio"]
    if args.test:
        run(*pio, "test", "--environment", "native", cwd=HERE, env=env)
    run(*pio, "run", "--environment", "esp32", cwd=HERE, env=env)

    firmware = HERE / "firmware" / f"Scalium_{version()}.bin"
    full = firmware.with_name(f"Scalium_{version()}_full.bin")
    firmware.parent.mkdir(exist_ok=True)
    shutil.copy(BUILT / "firmware.bin", firmware)
    shutil.copy(BUILT / "firmware-full.bin", full)
    print(f"\nFirmware: {firmware} ({firmware.stat().st_size:,} bytes)")
    print(f"For a first install over USB, at address 0: {full} ({full.stat().st_size:,} bytes)")

    if args.upload:
        port = ["--upload-port", args.port] if args.port else []
        run(*pio, "run", "--environment", "esp32", "--target", "upload", *port, cwd=HERE, env=env)
    if args.ota:
        install_over_wifi(args.ota, firmware)
    if args.over_wled:
        install_over_wled(args.over_wled, firmware)
    if args.monitor:
        port = ["--port", args.port] if args.port else []
        run(*pio, "device", "monitor", "--environment", "esp32", *port, cwd=HERE, env=env)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(f"\nFailed (exit code {error.returncode}): {error.cmd[0]}")
    except KeyboardInterrupt:
        pass  # Ctrl+C is how the monitor is ended
