"""Stage the tested Windows Release without copying dev tools or test Qt modules."""
import os, sys, shutil, zipfile, subprocess
from pathlib import Path

root=Path(__file__).resolve().parents[1]
build=Path(sys.argv[1]).resolve()
qt=Path(os.environ.get("QT_ROOT","C:/Qt/6.12.1/msvc2022_64"))
gcc=Path(os.environ.get("GNU_ROOT","C:/Qt/Tools/mingw1510_64"))
cache=dict(line.strip().split("=",1) for line in (build/"CMakeCache.txt").read_text(encoding="utf-8", errors="surrogateescape").splitlines()
		   if "=" in line and not line.startswith(("#","//")))
arch=cache["CAM_ARCH:STRING"]
assert cache["CMAKE_BUILD_TYPE:STRING"]=="Release"
testlog=(build/"Testing/Temporary/LastTest.log").read_text(errors="replace")
if "Test Failed." in testlog or testlog.count("Test Passed.")<32:
	raise RuntimeError("Run the full CTest suite before packaging")
import tempfile
stage=Path(tempfile.mkdtemp(dir=build,prefix="portable-"))/"camelliaMd"
stage.mkdir(parents=True,exist_ok=False)
licenses=stage/"licenses"
def copy(src,dst):
	dst.parent.mkdir(parents=True,exist_ok=True)
	shutil.copyfile(src,dst)
for item in ["qtbase_zh_CN.qm","qtbase_zh_TW.qm","qtbase_ja.qm","camelliaMd.exe","camelliaRender.exe","camelliaScript.exe","camellia_diagram.dll"]:
	copy(build/item,stage/item)
for folder in ["res","examples"]:
	shutil.copytree(build/folder,stage/folder)
msvc=(qt/"lib/Qt6Core.lib").exists()
qt_dlls=["Qt6Core","Qt6Gui","Qt6Widgets","Qt6Svg","Qt6Qml","Qt6Network"]
if not msvc: qt_dlls.extend(["libgcc_s_seh-1","libstdc++-6","libwinpthread-1"])
for dll in qt_dlls:
	copy(qt/"bin"/(dll+".dll"),stage/(dll+".dll"))
for plugin in ["platforms/qwindows.dll","imageformats/qjpeg.dll","imageformats/qgif.dll","imageformats/qsvg.dll","tls/qschannelbackend.dll","styles/qmodernwindowsstyle.dll"]:
	copy(qt/"plugins"/plugin,stage/plugin)
(stage/"qt.conf").write_text("[Paths]\nPrefix=.\nPlugins=.\n",encoding="ascii")
vs=Path(os.environ["ProgramFiles"])/"Microsoft Visual Studio/18/Community/VC/Redist/MSVC"
crt=sorted(vs.glob(f"*/{arch}/Microsoft.VC*.CRT/vcruntime140.dll"))[-1].parent
for dll in (crt.glob("*.dll") if msvc else [crt/"vcruntime140.dll"]):
	copy(dll,stage/dll.name)
copy(root/"third_party/md4c/LICENSE.md",licenses/"MD4C.md")
copy(Path(cache["TEX:PATH"])/"LICENSE",licenses/"MicroTeX.txt")
copy(Path(cache["TS:PATH"])/"LICENSE",licenses/"Tree-sitter.txt")
copy(qt.parents[1]/"Licenses/LICENSE",licenses/"Qt/Qt-LICENSE.txt")
for name in ["qtbase","qtsvg","qtdeclarative"]:
	spdx=next((qt/"sbom").glob(name+"-*.spdx.json"))
	copy(spdx,licenses/"Qt"/spdx.name)
for lib in ([] if msvc else ["gcc","mingw-w64","winpthreads"]):
	shutil.copytree(gcc/"licenses"/lib,licenses/"MinGW"/lib)
for license,filename in [('COPYING3','GPL-3.0.txt'),('COPYING3.LIB','LGPL-3.0.txt')]:
	copy(gcc/"licenses/gcc"/license,licenses/"Qt"/filename)
tree=subprocess.check_output(["cargo","tree","--locked","--offline","--manifest-path",str(root/"bridge/Cargo.toml"),
							"--prefix","none","--format","{p}"],text=True)
reg=Path(os.environ.get("CARGO_HOME",Path.home()/".cargo"))/"registry/src"
for line in set(tree.splitlines()):
	name,version,*_=line.split()
	if name=="camellia_diagram": continue
	crate=next(reg.glob("*/"+name+"-"+version[1:]))
	notices=[p for p in crate.iterdir() if p.name.lower().startswith(("license","copying","notice")) and p.is_file()]
	if not notices: raise RuntimeError("No license for "+name)
	for p in notices: copy(p,licenses/"Rust"/crate.name/p.name)
copy(root/"LICENSE",stage/"LICENSE")
copy(root/"LICENSE",licenses/"camelliaMd.txt")
copy(root/"THIRD_PARTY_NOTICES.md",licenses/"THIRD_PARTY_NOTICES.md")
(stage/"README.md").write_text((root/"PORTABLE.md").read_text(encoding="utf8").replace("Windows x64",f"Windows {arch}"),encoding="utf8")
# Never ship a host DLL under another architecture's filename.
import struct
machine={"x86":0x14c,"x64":0x8664,"arm64":0xaa64}[arch]
for binary in [*stage.rglob("*.exe"),*stage.rglob("*.dll")]:
	with binary.open("rb") as f:
		f.seek(60)
		f.seek(struct.unpack("<I",f.read(4))[0])
		if f.read(4)!=b"PE\0\0" or struct.unpack("<H",f.read(2))[0]!=machine:
			raise RuntimeError(f"Unexpected architecture for {binary}, expected {arch}")
(root/"release").mkdir(exist_ok=True)
version=cache["CMAKE_PROJECT_VERSION:STATIC"]
target=root/"release"/version/f"camelliaMd-{version}-windows-{arch}.zip"
target.parent.mkdir(exist_ok=True)
with zipfile.ZipFile(target,"x",compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
	for p in sorted(stage.rglob("*")):
		if p.is_file(): z.write(p,p.relative_to(stage.parent))
print(target,target.stat().st_size,"bytes")
