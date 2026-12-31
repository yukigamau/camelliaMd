"""Bundle dependency notices for the in-app viewer, also on a clean build."""
import os
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
dest, tex, ts, qt = map(Path, sys.argv[1:5])
target = sys.argv[5:]
files = [root/"THIRD_PARTY_NOTICES.md", root/"LICENSE", root/"third_party/md4c/LICENSE.md",
         tex/"LICENSE", ts/"LICENSE", qt/"Licenses/LICENSE"]
files.extend(sorted((tex/"res").rglob("LICENSE*")))
for filename in ("COPYING3", "COPYING3.LIB"):
    candidates = sorted((qt/"Tools").glob("mingw*/licenses/gcc/" + filename))
    if candidates:
        files.append(candidates[-1])

home = Path(os.environ.get("CARGO_HOME", Path.home()/".cargo"))
tree = subprocess.check_output(["cargo", "tree", "--offline", "--locked", "--manifest-path",
                                str(root/"bridge/Cargo.toml"), "--prefix", "none", "--format", "{p}",
                                *target], text=True)
crates = set()
for line in tree.splitlines():
    name, version, *_ = line.split()
    if name != "camellia_diagram":
        crates.add(name + "-" + version[1:])
for crate in sorted(crates):
    folder = next((home/"registry/src").glob("*/" + crate))
    licenses = sorted(p for p in folder.iterdir() if p.is_file() and
                      p.name.lower().startswith(("license", "copying", "notice")))
    if not licenses:
        raise RuntimeError("Missing license: " + crate)
    files.extend(licenses)
text = "\n\n".join(f"=== {p.parent.name}/{p.name} ===\n{p.read_text('utf8', errors='replace')}"
                   for p in files if p.is_file())
dest.write_text(text, encoding="utf8")

