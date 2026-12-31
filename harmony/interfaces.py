"""Expose the project's C++ module interfaces as headers for the Clang 15 NDK."""
from pathlib import Path
import re
import sys

source, output = map(Path, sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
modules = {}
for path in source.glob("*.ixx"):
    code = path.read_text("utf8")
    name = re.search(r"^export module ([\w.:]+);", code, re.M)[1]
    modules[name] = path.stem + ".h"

def include(match):
    name = match[1]
    if name.startswith(":"):
        name = "cam.ui" + name
    return '#include "' + modules[name] + '"'

for path in source.iterdir():
    if path.suffix not in (".ixx", ".cpp"):
        continue
    code = path.read_text("utf8")
    if not code.startswith("module;"):
        continue
    code = code.removeprefix("module;")
    if path.suffix == ".ixx":
        code = re.sub(r"^export module [\w.:]+;", "", code, flags=re.M)
        code = code.replace("export namespace ", "namespace ")
        if "export {" in code:
            start, rest = code.split("export {", 1)
            code = start + rest[:rest.rindex("}")]
        dest = output / (path.stem + ".h")
        code = "#pragma once\n" + code
        if path.stem == "app_resources":
            code = code.replace("#include <qt_windows.h>", "#include <qt_windows.h>\n#undef small")
    else:
        code = re.sub(r"^module ([\w.]+);", include, code, flags=re.M)
        dest = output / path.name
    code = re.sub(r"^(?:export )?import ([\w.:]+);", include, code, flags=re.M)
    # Qt's filename helpers drop the provider authority on HarmonyOS.
    if "QFileDialog::get" in code:
        code = '#include "picker.h"\n' + code.replace("QFileDialog::get", "harmony::get")
    if not dest.exists() or dest.read_text("utf8") != code:
        dest.write_text(code, encoding="utf8", newline="\n")

