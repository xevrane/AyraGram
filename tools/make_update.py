#!/usr/bin/env python3
"""Packs the portable zip of a release, with the signed list that the updater in the app needs.

    python tools/make_update.py out/Release path/to/output --key path/to/private-key.pem

The key is an Ed25519 key. Its public half is in Telegram/SourceFiles/ayra/ui/ayra_updater.cpp.
Needs OpenSSL 3 for signing.
"""

import argparse
import base64
import hashlib
import json
import re
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UPDATER = ROOT / "Telegram/SourceFiles/ayra/ui/ayra_updater.cpp"


def app_version():
    text = (ROOT / "Telegram/SourceFiles/core/version.h").read_text(encoding="utf-8")
    return (
        int(re.search(r"AppVersion = (\d+);", text)[1]),
        re.search(r'AppVersionStr = "([\d.]+)";', text)[1],
    )


def public_key_in_app():
    text = UPDATER.read_text(encoding="utf-8")
    block = re.search(r"kPublicKey\[\] = \{(.*?)\};", text, re.S)[1]
    return bytes(int(x, 16) for x in re.findall(r"0x([0-9a-f]{2})", block))


def openssl(*args):
    return subprocess.run(["openssl", *map(str, args)], capture_output=True, check=True).stdout


def sign(key, data):
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder) / "data"
        source.write_bytes(data)
        return openssl("pkeyutl", "-sign", "-rawin", "-inkey", key, "-in", source)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("release", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--key", type=Path, required=True)
    options = parser.parse_args()

    if openssl("pkey", "-in", options.key, "-pubout", "-outform", "DER")[-32:] != public_key_in_app():
        sys.exit("This key does not belong to the public key in ayra_updater.cpp.")
    number, version = app_version()
    # Only these files. The folder can also hold tdata, which has a login.
    files = {
        "AyraGram.exe": options.release / "AyraGram.exe",
        "modules/x64/TelegramWidgetHelper.exe": options.release / "modules/x64/TelegramWidgetHelper.exe",
        "modules/x64/d3d/d3dcompiler_47.dll": options.release / "modules/x64/d3d/d3dcompiler_47.dll",
        "LICENSE.txt": ROOT / "LICENSE",
        "LEGAL.txt": ROOT / "LEGAL",
        "NOTICE.md": ROOT / "NOTICE.md",
    }
    contents = {name: path.read_bytes() for name, path in files.items()}
    if version.encode("utf-16-le") not in contents["AyraGram.exe"]:
        sys.exit(f"AyraGram.exe is not version {version}. Build it first.")
    listing = json.dumps({
        "app": "AyraGram",
        "platform": "windows-x64",
        "version": number,
        "files": {name: hashlib.sha256(data).hexdigest() for name, data in contents.items()},
    }, indent=1).encode()
    contents["update.txt"] = base64.b64encode(sign(options.key, listing)) + b"\n" + listing

    options.output.mkdir(parents=True, exist_ok=True)
    target = options.output / f"AyraGram-{version}-windows-x64-portable.zip"
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in contents.items():
            archive.writestr(f"AyraGram/{name}", data, zipfile.ZIP_DEFLATED, 9)
    print(target.name, target.stat().st_size, hashlib.sha256(target.read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
