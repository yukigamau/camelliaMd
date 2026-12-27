"""Collect license files for the Rust dependencies in a Linux release."""
import json
from pathlib import Path
import shutil
import subprocess
import sys

metadata = json.loads(subprocess.check_output([
    "cargo", "metadata", "--locked", "--offline", "--format-version", "1",
    "--filter-platform", "x86_64-unknown-linux-gnu", "--manifest-path", "bridge/Cargo.toml"
]))
for package in metadata["packages"]:
    if not package["source"]:
        continue
    folder = Path(package["manifest_path"]).parent
    target = Path(sys.argv[1]) / "Rust" / folder.name
    target.mkdir(parents=True, exist_ok=True)
    for file in folder.iterdir():
        if file.is_file() and file.name.lower().startswith(("license", "copying", "notice")):
            shutil.copyfile(file, target / file.name)
    if not any(target.iterdir()):
        raise RuntimeError(f"Missing license for {folder.name}")
