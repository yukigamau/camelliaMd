"""Run the actual extracted app, then exercise its UI code against packaged libraries."""
import ctypes as c,os,time,subprocess,statistics,shutil,sys,json,zipfile,hashlib
from ctypes import wintypes as w
from pathlib import Path
build=Path(sys.argv[1]).resolve()
version=next(line.split("=",1)[1] for line in (build/"CMakeCache.txt").read_text(encoding="utf-8",errors="replace").splitlines() if line.startswith("CMAKE_PROJECT_VERSION:STATIC="))
arch=next(line.split("=",1)[1] for line in (build/"CMakeCache.txt").read_text(encoding="utf-8",errors="replace").splitlines() if line.startswith("CAM_ARCH:STRING="))
z=Path(__file__).resolve().parents[1]/"release"/version/f"camelliaMd-{version}-windows-{arch}.zip"
base=build/("解压复测 "+str(time.time_ns()))
base.mkdir()
with zipfile.ZipFile(z) as f:
	assert f.testzip() is None
	f.extractall(base)
folder=base/"camelliaMd"
app=folder/"camelliaMd.exe"
sample=folder/"examples/sample.md"
original=sample.read_bytes()
env=os.environ.copy()
env["PATH"]=r"C:\Windows\System32;C:\Windows"
for name in list(env):
	if name.upper().startswith(("QT_","QML","CMAKE_","RUST","CARGO")): del env[name]
u=c.WinDLL("user32")
k=c.WinDLL("kernel32")
ps=c.WinDLL("psapi")
class Memory(c.Structure):
	_fields_=[("size",w.DWORD),("faults",w.DWORD)]+[(n,c.c_size_t) for n in
		"peakWS ws peakPaged paged peakNonPaged nonPaged page peakPage private".split()]
class Entry(c.Structure):
	_fields_=[("size",w.DWORD),("cnt",w.DWORD),("pid",w.DWORD),("heap",c.c_size_t),
		("mod",w.DWORD),("threads",w.DWORD),("parent",w.DWORD),("priority",w.LONG),
		("flags",w.DWORD),("exe",w.WCHAR*260)]
k.CreateToolhelp32Snapshot.restype=w.HANDLE
def children(pid):
	snap=w.HANDLE(k.CreateToolhelp32Snapshot(2,0))
	entry=Entry()
	entry.size=c.sizeof(entry)
	found=[]
	ok=k.Process32FirstW(snap,c.byref(entry))
	while ok:
		if entry.parent==pid: found.append(entry.exe)
		ok=k.Process32NextW(snap,c.byref(entry))
	k.CloseHandle(snap)
	return found
def measure(args):
	start=time.perf_counter()
	proc=subprocess.Popen([app,*args],env=env,cwd=base)
	handle=w.HANDLE(proc._handle)
	windows=[]
	@c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
	def check(hwnd,_):
		pid=w.DWORD()
		u.GetWindowThreadProcessId(w.HWND(hwnd),c.byref(pid))
		if pid.value==proc.pid and u.IsWindowVisible(w.HWND(hwnd)):
			title=c.create_unicode_buffer(500)
			u.GetWindowTextW(w.HWND(hwnd),title,500)
			if 'camelliaMd' in title.value:
				windows.append((hwnd,title.value))
		return True
	try:
		while not windows and time.perf_counter()-start<12:
			assert proc.poll() is None,proc.returncode
			u.EnumWindows(check,0)
			if not windows:time.sleep(.005)
		assert windows,"No visible editor window"
		hwnd,title=windows[0]
		assert not args or 'sample.md' in title,title
		assert u.WaitForInputIdle(handle,5000)==0
		ready=(time.perf_counter()-start)*1000
		print("Started",proc.pid,round(ready,1),"ms",flush=True)
		helpers=set()
		for _ in range(60):
			helpers.update(children(proc.pid))
			time.sleep(.1)
		rows=[]
		for _ in range(5):
			assert proc.poll() is None
			assert not children(proc.pid),"helper still running"
			mem=Memory()
			mem.size=c.sizeof(mem)
			assert ps.GetProcessMemoryInfo(handle,c.byref(mem),mem.size)
			rows.append([mem.ws,mem.private])
			time.sleep(.25)
		assert u.PostMessageW(w.HWND(hwnd),0x10,0,0)
		assert proc.wait(timeout=6)==0
		result=dict(start_ms=round(ready,2),working_set_mib=round(statistics.median(x[0] for x in rows)/2**20,2),
			private_commit_mib=round(statistics.median(x[1] for x in rows)/2**20,2),bytes_samples=rows,
			observed_helpers=sorted(helpers))
		print(result,flush=True)
		return result
	finally:
		if proc.poll() is None:proc.terminate();proc.wait()
report=dict(zip_bytes=z.stat().st_size,sha256=hashlib.sha256(z.read_bytes()).hexdigest(),extracted=str(folder))
report['blank']=measure([])
assert (folder/'data/settings/camelliaMd.ini').is_file()
assert not (folder/'camelliaMd.ini').exists()
report['sample']=measure([sample])
assert original==sample.read_bytes()
assert (folder/'data/histroy/history.json').is_file()
assert not (folder/'camelliaMd.ini.history.json').exists()
# Test legacy upgrade in a separate, fresh extraction.
legacy=base/'旧版升级'
with zipfile.ZipFile(z) as f:
	f.extractall(legacy)
legacy/='camelliaMd'
old_ini=legacy/'camelliaMd.ini'
old_history=legacy/'camelliaMd.ini.history.json'
old_ini.write_text('[view]\nshowBreaks=false\noutline=false\ndoubleBreak=false\n',encoding='ascii')
old_history.write_bytes((folder/'data/histroy/history.json').read_bytes())
app=legacy/'camelliaMd.exe'
measure([])
prefs=(legacy/'data/settings/camelliaMd.ini').read_text(encoding='utf-8')
assert all(key+'=false' in prefs for key in ('showBreaks','outline','doubleBreak'))
assert json.loads((legacy/'data/histroy/history.json').read_text('utf-8'))==json.loads(old_history.read_text('utf-8'))
app=folder/'camelliaMd.exe'
assert 'camelliaRender.exe' in report['sample']['observed_helpers']
(build/"metrics.json").write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding="utf-8")
# Keep the pristine extraction unchanged. Use a disposable mirror for the Qt Test harness.
mirror=base/"集成测试"
shutil.copytree(folder,mirror)
shutil.copyfile(build/"gui_tests.exe",mirror/"gui_tests.exe")
qt=Path(os.environ.get("QT_ROOT","C:/Qt/6.12.1/msvc2022_64"))
shutil.copyfile(qt/"bin/Qt6Test.dll",mirror/"Qt6Test.dll")
subprocess.run([mirror/"gui_tests.exe","examples/sample.md"],env=env,cwd=mirror,check=True,timeout=45)
subprocess.run([mirror/"gui_tests.exe","--dpi"],env=env,cwd=mirror,check=True,timeout=15)
shutil.copyfile(qt/"plugins/platforms/qoffscreen.dll",mirror/"platforms/qoffscreen.dll")
subprocess.run([mirror/"gui_tests.exe","-platform","offscreen","--drop030"],env=env,cwd=mirror,check=True,timeout=20)
subprocess.run([mirror/"gui_tests.exe","-platform","offscreen","--features210"],env=env,cwd=mirror,check=True,timeout=20)
subprocess.run([mirror/"gui_tests.exe","-platform","offscreen","--markdown029"],env=env,cwd=mirror,check=True,timeout=20)
subprocess.run([mirror/"gui_tests.exe","-platform","offscreen","--code"],env=env,cwd=mirror,check=True,timeout=20)
subprocess.run([mirror/"gui_tests.exe","--native-code"],env=env,cwd=mirror,check=True,timeout=15)
subprocess.run([mirror/"gui_tests.exe","--style"],env=env,cwd=mirror,check=True,timeout=15)
subprocess.run([mirror/"gui_tests.exe","--resize"],env=env,cwd=mirror,check=True,timeout=15)
for arg in ("--v020","--projection","--information","--start","--controls","--writing","--fontmath","--caption","--preferences","--appearance","--preedit","--breaks","--navigation"):
	subprocess.run([mirror/"gui_tests.exe",arg]+(["--keep-exports"] if arg=="--projection" else []),env=env,cwd=mirror,check=True,timeout=20)
shutil.copyfile(mirror/"v020-font-inheritance.png",build/"portable-v020-font-inheritance.png")
for view in ("active-math","markup","compact","table","script","encoding","info","start","html","hex","choice-scroll","submenu","restored","task","latex-list","accent","header","scroll","glass-light","files","glass","general","writing","paths","components","colors","formulas","about","typeface","caption","acrylic","history","resume","wallpaper","light","zoom","maximized","appearance","breaks","source","settings","outline","menu"):
	shutil.copyfile(mirror/(view+"-ui.png"),build/("portable-"+view+".png"))
shutil.copyfile(mirror/"style-ui.png",build/"portable-style.png")
shutil.copyfile(mirror/"code-ui.png",build/"portable-code.png")
shutil.copyfile(mirror/"sample-ui.png",build/"portable-ui.png")
print("PASS: extracted package UI, file, IME, undo, selection, rendering and failure tests")

import re, xml.etree.ElementTree as ET
for mode in (6,7):
	with zipfile.ZipFile(mirror/f"mode{mode}.docx") as pkg:
		assert pkg.testzip() is None and "word/media/image1.png" in pkg.namelist()
		for name in pkg.namelist():
			if name.endswith((".xml",".rels")): ET.fromstring(pkg.read(name))
		assert (b"<w:rPr>" in pkg.read("word/document.xml")) == (mode==6)
for mode,pages in ((4,1),(5,2)):
	data=(mirror/f"mode{mode}.pdf").read_bytes()
	assert len(re.findall(rb"/Type\s*/Page\b",data))==pages
print("PASS: PDF pagination and DOCX packaging, artwork and formatting")
