#!/usr/bin/env python3
"""Build (and optionally flash) the staircase WLED firmware.

    python build.py                     build -> firmware/
    python build.py --upload            build, then flash over USB (port auto-detected)
    python build.py --upload --port COM5
    python build.py --erase --upload    wipe the ESP32 first (use for a first install)

The build is reproducible because every input is pinned: WLED by the git submodule,
PlatformIO by WLED's requirements.txt, and the compiler, SDK and libraries by WLED's
platformio.ini. What gets built is defined by platformio_override.ini next to this file.
"""
import argparse
import json
import os
import shutil
import ssl
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
WLED = HERE / "WLED"  # git submodule, pinned to a WLED release
VENV = HERE / ".venv"  # private PlatformIO install, safe to delete
PYTHON = VENV / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
ENV_NAME = "esp32_staircase"  # defined in platformio_override.ini


def run(*command, **kwargs):
    print("\n>", *command, flush=True)
    subprocess.run([str(part) for part in command], check=True, **kwargs)


def trust_windows_certificates(env):
    """Let the downloads work behind antivirus HTTPS scanning or a corporate proxy.

    Those re-sign TLS traffic with their own root certificate. Windows trusts it, but
    pip, PlatformIO, git and npm bring their own CA lists and fail with "unable to get
    local issuer certificate". Give them the standard CA list plus the roots Windows
    trusts. Certificate verification stays on.
    """
    standard = subprocess.check_output(
        [str(PYTHON), "-c", "from pip._vendor import certifi; print(certifi.where())"], text=True
    ).strip()
    windows = ssl.create_default_context().get_ca_certs(binary_form=True)
    bundle = VENV / "ca-bundle.pem"
    bundle.write_bytes(
        Path(standard).read_bytes() + "".join(map(ssl.DER_cert_to_PEM_cert, windows)).encode("ascii")
    )
    for variable in ("REQUESTS_CA_BUNDLE", "GIT_SSL_CAINFO", "NODE_EXTRA_CA_CERTS"):
        env[variable] = str(bundle)


def main():
    parser = argparse.ArgumentParser(description="Build the staircase WLED firmware.")
    parser.add_argument("--upload", action="store_true", help="flash the ESP32 over USB after building")
    parser.add_argument("--erase", action="store_true", help="erase the whole flash before uploading")
    parser.add_argument("--port", help="serial port, e.g. COM5 (default: auto-detect)")
    args = parser.parse_args()

    env = os.environ.copy()
    if not PYTHON.exists():
        run(sys.executable, "-m", "venv", VENV)
    if os.name == "nt":
        trust_windows_certificates(env)
    if not (WLED / "platformio.ini").exists():
        run("git", "submodule", "update", "--init", "WLED", cwd=HERE, env=env)
    run(PYTHON, "-m", "pip", "install", "--quiet", "--disable-pip-version-check",
        "-r", WLED / "requirements.txt", env=env)

    shutil.copy(HERE / "platformio_override.ini", WLED)
    pio = [PYTHON, "-m", "platformio", "run", "--environment", ENV_NAME]
    port = ["--upload-port", args.port] if args.port else []

    run(*pio, cwd=WLED, env=env)

    version = json.loads((WLED / "package.json").read_text(encoding="utf-8"))["version"]
    firmware = HERE / "firmware" / f"WLED_{version}_ESP32_Staircase.bin"
    firmware.parent.mkdir(exist_ok=True)
    shutil.copy(WLED / ".pio" / "build" / ENV_NAME / "firmware.bin", firmware)
    print(f"\nFirmware: {firmware} ({firmware.stat().st_size:,} bytes)")

    if args.erase:
        run(*pio, "--target", "erase", *port, cwd=WLED, env=env)
    if args.upload:
        run(*pio, "--target", "upload", *port, cwd=WLED, env=env)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(f"\nFailed (exit code {error.returncode}): {error.cmd[0]}")
