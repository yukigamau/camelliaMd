"""Validate the unsigned Qt payload before staging it for signing."""
import json
from pathlib import Path
import re
import shutil
import sys
import zipfile

root = Path(__file__).resolve().parents[1]
hap = Path(sys.argv[1])
version = re.search(r"project\(camelliaMd VERSION ([\d.]+)", (root / "CMakeLists.txt").read_text("utf8"))[1]
with zipfile.ZipFile(hap) as archive:
    if archive.testzip() is not None:
        raise ValueError("HAP CRC check failed")
    manifest = json.loads(archive.read("module.json"))
    app = manifest["app"]
    if app["bundleName"] != "com.yukigamau.camelliamd" or app["versionName"] != version:
        raise ValueError("Unexpected bundle ID or version")
    major, minor, patch = map(int, version.split("."))
    if app["versionCode"] != major * 10000 + minor * 100 + patch:
        raise ValueError("Unexpected version code")
    if not {"phone", "tablet", "2in1"}.issubset(manifest["module"]["deviceTypes"]):
        raise ValueError("Missing device types")
    if app.get("debug"):
        raise ValueError("Debug build not allowed")
    labels = archive.read("resources.index")
    if any(title.encode("utf8") not in labels for title in ("山茶花MD", "camelliaMd")):
        raise ValueError("Missing localized launcher name")
    permissions = {p["name"]: p for p in manifest["module"]["requestPermissions"]}
    paste = permissions["ohos.permission.READ_PASTEBOARD"]
    if paste["usedScene"]["when"] != "inuse" or "ohos.permission.GET_NETWORK_INFO" in permissions:
        raise ValueError("Unexpected store permissions")
    libs = {n for n in archive.namelist() if n.endswith(".so")}
    for lib in ("camelliaMd", "camelliaBack", "camelliaScript", "Qt6Qml", "Qt6Core", "Qt6Gui", "Qt6Widgets", "Qt6Network", "Qt6Svg", "qohos", "c++_shared"):
        if f"libs/arm64-v8a/lib{lib}.so" not in libs:
            raise ValueError(f"Missing {lib}")
    script = archive.read("libs/arm64-v8a/libcamelliaScript.so")
    if b"CamelliaPreview\0" not in script:
        raise ValueError("Missing native preview entry")
    for name in libs:
        with archive.open(name) as f:
            header = f.read(20)
        if header[:6] != b"\x7fELF\x02\x01" or header[18:20] != b"\xb7\x00":
            raise ValueError(f"Not ARM64 ELF: {name}")
    if not archive.read("ets/modules.abc") or not labels:
        raise ValueError("Missing ArkTS or resources")
    print("Verified", len(libs), "ARM64 libraries,", app["bundleName"], version)
dest = root / "release" / version / "harmonyos"
dest.mkdir(parents=True, exist_ok=True)
result = dest / f"camelliaMd-{version}-harmonyos-arm64-unsigned.hap"
shutil.copyfile(hap, result)
print(result)
